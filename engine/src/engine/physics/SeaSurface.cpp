#include "engine/physics/SeaSurface.hpp"

#include "engine/world/ShoreMap.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

// Line-by-line counterpart of shaders/include/{waves,surf}.glsl. Change them together.
namespace ocean {

namespace {

constexpr float kSurfMinDepth = 0.35f, kSurfMaxDepth = 14.0f;
constexpr size_t kMaxRegions = 9; // more only while somebody is in each of them
constexpr double kRegionInUse = 5.0; // seconds since somebody was there

float hash12(glm::vec2 p) {
    glm::vec3 p3 = glm::fract(glm::vec3(p.x, p.y, p.x) * 0.1031f);
    p3 += glm::dot(p3, glm::vec3(p3.y, p3.z, p3.x) + 33.33f);
    return glm::fract((p3.x + p3.y) * p3.z);
}
float valueNoise(glm::vec2 p) {
    const glm::vec2 i = glm::floor(p), f = p - i, u = f * f * (3.0f - 2.0f * f);
    return std::lerp(std::lerp(hash12(i), hash12(i + glm::vec2(1, 0)), u.x),
                     std::lerp(hash12(i + glm::vec2(0, 1)), hash12(i + glm::vec2(1, 1)), u.x), u.y);
}
float depthAttenuation(float k, float depth) {
    return (1.0f - std::exp(-k * std::max(depth, 0.0f) * 1.2f)) * smoothstep(0.1f, 3.5f, depth);
}
float stormAttenuation(float depth, float height) {
    const float x = std::max(depth, 0.0f) / (1.8f * height), x2 = x * x;
    return x / std::sqrt(std::sqrt(1.0f + x2 * x2)) * smoothstep(0.1f, 3.5f, depth);
}
float surfWobble(glm::vec2 x) { return (valueNoise(x * 0.021f) - 0.5f) * 0.55f + (valueNoise(x * 0.09f + 31.0f) - 0.5f) * 0.07f; }
float surfWaveScale(float n, glm::vec2 x) {
    const float set = 0.78f + 0.22f * std::sin(n * 1.05f) + 0.3f * (hash12({n, 3.7f}) - 0.5f);
    return set * (0.65f + 0.7f * valueNoise(x * 0.045f + glm::vec2(n * 7.31f, -n * 3.77f)));
}

} // namespace

float surfHeight(const SeaSettings& s, float hs) { return (0.3f + 0.32f * hs) * s.surfScale; }

glm::ivec2 shoreRegionCell(glm::vec2 p) { return glm::ivec2(glm::floor(p / kShoreRegionCell)); }
glm::vec2 shoreRegionOrigin(glm::ivec2 cell) {
    return (glm::vec2(cell) + 0.5f) * kShoreRegionCell - 0.5f * kShoreRegionSpacing * static_cast<float>(kShoreRegionResolution);
}

SeaSurface::SeaSurface(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs, uint32_t seed, const SeaSettings& settings)
    : m_world(std::move(world)), m_jobs(jobs), m_seed(seed) {
    configure(settings);
}
SeaSurface::~SeaSurface() = default;

void SeaSurface::configure(const SeaSettings& settings) {
    m_settings = settings;
    m_weatherValid = false;
    m_settings.surfPeriod = std::max(settings.surfPeriod, 1.0f);
    m_waves.generate(m_seed, settings.waves);
    m_surfHeight = surfHeight(settings, m_waves.significantHeight());
    const float a = glm::radians(settings.waves.windDirectionDeg);
    m_windDir = {std::cos(a), std::sin(a)};
}

void SeaSurface::setTime(double seconds) {
    if (seconds != m_time) m_weatherValid = false;
    m_time = seconds;
    m_waves.setTime(seconds);
}

const WeatherField& SeaSurface::weatherField(glm::vec2 p) const {
    const glm::ivec2 cell = weatherCell(p, m_time, m_windDir);
    if (!m_weatherValid || cell != m_weatherCell) {
        m_weather = weatherAround(m_seed, m_settings.weather, m_windDir, cell, m_time);
        m_weatherCell = cell;
        m_weatherValid = true;
    }
    return m_weather;
}

// The shore has moved where the land was changed. It takes a while to work out, so only once they have stopped digging for a moment.
void SeaSurface::followEdits() {
    if (m_world->edits().serial() == m_editsSeen) return;
    for (const WorldEdits::Change& c : m_world->edits().changes(m_editsSeen)) {
        if (!c.land) continue;
        m_lastDug = std::chrono::steady_clock::now();
        for (auto& [cell, r] : m_regions)
            if (c.touches(r.origin, r.origin + kShoreRegionSize)) r.stale = true;
    }
}

void SeaSurface::prefetch(glm::vec2 p, bool wait) {
    followEdits();
    const glm::ivec2 cell = shoreRegionCell(p);
    Region& r = m_regions[{cell.x, cell.y}];
    r.lastUsed = m_time;
    const bool again = r.stale && std::chrono::steady_clock::now() - m_lastDug > kDigPause;
    if (r.ready && !r.job && !again) return;
    if (!r.job) {
        r.stale = false;
        r.origin = shoreRegionOrigin(cell);
        r.job = std::make_unique<AsyncHeightfield>(m_jobs);
        r.next = std::make_shared<std::vector<glm::vec3>>();
        r.job->request(m_world, r.origin, kShoreRegionSize, kShoreRegionResolution, 16,
                       [map = r.next, seaLevel = m_world->seaLevel()](const Heightfield& hf) {
                           const std::vector<uint64_t> packed = buildShoreMap(hf, seaLevel);
                           map->reserve(packed.size());
                           for (const uint64_t v : packed) map->push_back(glm::vec3(glm::unpackHalf4x16(v)));
                       });
    }
    if (wait) r.job->wait();
    if (r.job->take()) {
        r.ready = true;
        r.map = std::move(r.next);
        r.job.reset();
        if (m_regions.size() > kMaxRegions) { // forget the one unused for longest
            auto oldest = m_regions.end();
            for (auto it = m_regions.begin(); it != m_regions.end(); ++it)
                if (it->second.ready && !it->second.job && &it->second != &r && std::abs(m_time - it->second.lastUsed) > kRegionInUse && (oldest == m_regions.end() || it->second.lastUsed < oldest->second.lastUsed)) oldest = it;
            if (oldest != m_regions.end()) m_regions.erase(oldest);
        }
    }
}

const SeaSurface::Region* SeaSurface::regionAt(glm::vec2 p) const {
    const glm::ivec2 cell = shoreRegionCell(p);
    const auto it = m_regions.find({cell.x, cell.y});
    return it != m_regions.end() && it->second.ready ? &it->second : nullptr;
}

glm::vec3 SeaSurface::shoreMap(const Region* region, glm::vec2 xz) const {
    if (!region) return {-30.0f, 1000.0f, 1.0f};
    const glm::vec2 p = (xz - region->origin) / kShoreRegionSpacing;
    constexpr int n = static_cast<int>(kShoreRegionResolution);
    if (p.x < 0.0f || p.y < 0.0f || p.x > n - 1 || p.y > n - 1) return {-30.0f, 1000.0f, 1.0f};
    const glm::vec2 i = glm::floor(p), t = p - i;
    auto weights = [](float f, float* w) { // cubic B-spline
        const float f2 = f * f, f3 = f2 * f;
        w[0] = (1.0f - 3.0f * f + 3.0f * f2 - f3) / 6.0f;
        w[1] = (4.0f - 6.0f * f2 + 3.0f * f3) / 6.0f;
        w[2] = (1.0f + 3.0f * f + 3.0f * f2 - 3.0f * f3) / 6.0f;
        w[3] = f3 / 6.0f;
    };
    float wx[4], wz[4];
    weights(t.x, wx);
    weights(t.y, wz);
    const int ix = static_cast<int>(i.x) - 1, iz = static_cast<int>(i.y) - 1;
    glm::vec3 sum{0.0f};
    for (int z = 0; z < 4; ++z)
        for (int x = 0; x < 4; ++x)
            sum += (*region->map)[static_cast<size_t>(std::clamp(iz + z, 0, n - 1)) * kShoreRegionResolution +
                                  static_cast<size_t>(std::clamp(ix + x, 0, n - 1))] * (wx[x] * wz[z]);
    return sum;
}

glm::vec3 SeaSurface::surf(const Region* region, glm::vec2 x, float storm) const {
    if (!region || m_surfHeight <= 0.0f) return glm::vec3(0.0f);
    const glm::vec3 m = shoreMap(region, x);
    if (m.x < -kSurfMaxDepth || m.x > 3.0f) return glm::vec3(0.0f);
    const float e = 3.0f;
    const glm::vec2 grad{shoreMap(region, x + glm::vec2(e, 0)).y - shoreMap(region, x - glm::vec2(e, 0)).y,
                         shoreMap(region, x + glm::vec2(0, e)).y - shoreMap(region, x - glm::vec2(0, e)).y};
    const float len = glm::length(grad);
    const glm::vec2 dir = len > 1e-4f ? -grad / len : m_windDir;
    float exposure = std::lerp(0.35f, 1.0f, smoothstep(-0.6f, 0.6f, glm::dot(dir, m_windDir)));
    exposure *= std::lerp(0.12f, 1.0f, smoothstep(0.04f, 0.42f, m.z));
    const float height0 = m_surfHeight * (1.0f + 1.3f * storm) * exposure * smoothstep(0.05f, 0.4f, len);
    if (height0 <= 0.0f) return glm::vec3(0.0f);

    const float depth = std::max(-m.x, 0.0f), weight = 1.0f - smoothstep(4.0f, kSurfMaxDepth, depth);
    if (weight <= 0.0f) return glm::vec3(0.0f);
    const float period = m_settings.surfPeriod;
    const auto clock = static_cast<float>(std::fmod(m_time / static_cast<double>(period), 512.0));
    const float shoreU = clock + surfWobble(x), u = shoreU + m.y / period, n = std::floor(u + 0.5f), fr = u - n;

    const float offshore = height0 * weight * surfWaveScale(n, x);
    const float shoaled = offshore * std::clamp(std::pow(4.0f / std::max(depth, 0.3f), 0.25f), 0.8f, 1.5f);
    const float limit = 0.78f * depth, breaking = smoothstep(0.8f, 1.2f, shoaled / std::max(limit, 0.01f));
    const float height = std::min(shoaled, limit + 0.12f) * (1.0f - smoothstep(0.0f, 0.7f, m.x));
    const float resolution = 0.1f, wavelength = std::sqrt(9.81f * std::max(depth, kSurfMinDepth)) * period;
    const float back = std::max(std::lerp(0.10f, 0.15f, breaking), 1.5f * resolution / wavelength);
    const float frontMetres = std::lerp(0.10f * wavelength, 0.5f * height + 0.12f, smoothstep(0.0f, 0.7f, breaking));
    const float front = std::max(frontMetres, 1.5f * resolution) / wavelength;
    const float sech = 1.0f / std::cosh(std::min(std::abs(fr) / (fr < 0.0f ? front : back), 20.0f));
    const float profile = sech * sech * (1.0f - smoothstep(0.35f, 0.5f, std::abs(fr)));
    const float trough = 0.15f * std::min(height0 * weight, limit + 0.12f) * (1.0f - smoothstep(-0.4f, 0.3f, m.x));
    float eta = height * profile - trough;
    const float plunge = 4.0f * breaking * (1.0f - breaking);
    const float lean = height * profile * profile * (0.35f * breaking + 0.6f * plunge) / (1.0f + 2.0f * resolution);

    const float g = shoreU - std::floor(shoreU), surge = std::pow(g, 0.62f);
    const float swash = (0.12f + 0.62f * height0 * surfWaveScale(std::floor(shoreU), x)) * 4.0f * surge * (1.0f - surge) - 0.06f;
    const float sheet = 0.5f * (m.x + swash), k = 0.12f, h = std::clamp(0.5f + 0.5f * (sheet - eta) / k, 0.0f, 1.0f);
    if (m.x > -3.0f) eta = std::lerp(eta, sheet, h) + k * h * (1.0f - h);
    return {dir.x * lean, eta, dir.y * lean};
}

// The sea is calm in the lee of the land and grows the further out one sails; storms come in everywhere,
// and have waves enough of their own.
// travel: seconds that a wave takes from there to the nearest shore. All of it within reach of the shore map, which
// is at least 750 m. Counterpart: offing() in surf.glsl
float offing(float travel, float storm) { return std::lerp(0.45f, 1.3f - 0.3f * storm, smoothstep(3.0f, 30.0f, travel)); }

SeaSurface::Rest SeaSurface::rest(const Region* region, glm::vec2 x0, float smoothing) const {
    Rest r;
    const glm::vec3 map = shoreMap(region, x0);
    r.bed = map.x;
    const float depth = -map.x;
    const glm::vec2 drift{glm::dvec2(m_windDir) * (m_time * 2.0 * 0.006)};
    const float state = 0.6f + 0.8f * valueNoise(x0 * 0.006f - drift);
    const float gain = state * std::lerp(0.25f, 1.0f, smoothstep(0.03f, 0.45f, map.z));
    const WeatherAmounts w = weather(x0);
    const glm::vec2 gains = seaGains(w) * glm::vec2(offing(map.y, w.x), 1.0f);
    const float Q = m_waves.chop(gains);
    if (depth > 0.1f)
        for (const WaveComponentGPU& c : m_waves.gpuData()) {
            if (c.b.w > 0.0f && gains.y <= 0.0f) break;
            const float k = c.a.z, wavelength = 6.2831853f / k;
            const float felt = std::clamp(2.0f * wavelength / smoothing - 1.0f, 0.0f, 1.0f);
            if (felt <= 0.0f) continue;
            const float A = gain * (c.b.w > 0.0f ? gains.y : gains.x) * felt * c.a.w * (c.b.w > 0.0f ? stormAttenuation(depth, c.b.w) : depthAttenuation(k, depth));
            const float theta = k * (c.a.x * x0.x + c.a.y * x0.y) - c.b.y, s = std::sin(theta), co = std::cos(theta);
            r.displacement += glm::vec3(-Q * A * c.a.x * s, A * co, -Q * A * c.a.y * s);
            r.velocity += c.b.x * A * glm::vec3(Q * c.a.x * co, s, Q * c.a.y * co);
        }
    r.displacement += surf(region, x0, w.x);
    return r;
}

SeaSample SeaSurface::sample(glm::vec2 xz, float smoothing) const {
    const Region* region = regionAt(xz);
    // Which rest point has been displaced to xz? (fixed point; the surface is never folded)
    glm::vec2 x0 = xz;
    Rest r = rest(region, x0, smoothing);
    for (int i = 0; i < 6; ++i) {
        const glm::vec2 next = xz - glm::vec2(r.displacement.x, r.displacement.z);
        if (glm::length(next - x0) < 0.01f) break;
        x0 = next;
        r = rest(region, x0, smoothing);
    }
    return {r.displacement.y, r.velocity, r.bed};
}

} // namespace ocean
