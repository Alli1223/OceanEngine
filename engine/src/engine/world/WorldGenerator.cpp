#include "engine/world/WorldGenerator.hpp"

#include "engine/core/Hash.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kTwoPi = 6.28318530718f;

float smoothMin(float a, float b, float k) {
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
float smoothMax(float a, float b, float k) { return -smoothMin(-a, -b, k); }

float segmentDistance(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 ab = b - a;
    const float len2 = glm::dot(ab, ab);
    const float t = len2 > 1e-6f ? std::clamp(glm::dot(p - a, ab) / len2, 0.0f, 1.0f) : 0.0f;
    return glm::length(p - a - ab * t);
}

glm::vec2 direction(float angle) { return {std::cos(angle), std::sin(angle)}; }

template <typename Weight> size_t pickWeighted(size_t count, float u, Weight&& weight) {
    float total = 0.0f;
    for (size_t i = 0; i < count; ++i) total += std::max(weight(i), 0.0f);
    if (total <= 0.0f) return 0;
    float x = u * total;
    for (size_t i = 0; i < count; ++i) {
        x -= std::max(weight(i), 0.0f);
        if (x < 0.0f) return i;
    }
    return count - 1;
}

float pick(Rng& rng, Range r) { return rng.range(r.min, r.max); }

} // namespace

WorldGenerator::WorldGenerator(const WorldParams& params)
    : m_params(params), m_noise(hashCombine(params.seed, 1)), m_warpNoise(hashCombine(params.seed, 2)),
      m_detailNoise(hashCombine(params.seed, 3)), m_forestNoise(hashCombine(params.seed, 4)) {
    if (m_params.types.empty()) m_params.types = defaultIslandTypes();
}

std::optional<Island> WorldGenerator::islandInCell(int32_t cx, int32_t cz) const {
    const WorldParams& p = m_params;
    Rng rng(hash2i(cx, cz, p.seed), 0x1234u);
    const bool home = cx == 0 && cz == 0; // there is always an island next to the start
    if (!rng.chance(p.islandChance) && !home) return std::nullopt;

    Island is;
    is.cellX = cx;
    is.cellZ = cz;
    is.seed = rng.next();

    // Independent random streams: changing one setting doesn't reshuffle everything else.
    Rng kind(hashCombine(is.seed, 1)), shape(hashCombine(is.seed, 2)), people(hashCombine(is.seed, 3));
    is.type = static_cast<uint32_t>(pickWeighted(p.types.size(), kind.uniform(), [&](size_t i) { return p.types[i].weight; }));
    is.cover = static_cast<IslandCover>(pickWeighted(kIslandCoverCount, kind.uniform(), [&](size_t i) { return p.coverWeights[i]; }));
    // Size distribution skewed towards small islands, with the odd large one.
    is.radius = p.radius.min + (p.radius.max - p.radius.min) * std::pow(shape.uniform(), 1.35f);
    if (home) {
        is.type = static_cast<uint32_t>(std::clamp(p.homeType, 0, static_cast<int>(p.types.size()) - 1));
        is.cover = p.homeCover;
        is.radius = p.homeRadius;
    }
    // Every point only looks at its 3x3 neighbouring cells, so an island must not reach past them.
    const float reach = (0.95f * p.cellSize - p.shelfWidth - p.slopeWidth - 15.0f) / 1.6f;
    is.radius = std::clamp(is.radius, 30.0f, std::max(reach, 30.0f));

    const TerrainShape& terrain = p.types[is.type].terrain;
    is.peak = pick(shape, terrain.peak) * std::clamp(is.radius / 150.0f, 0.35f, 1.6f);
    is.beachWidth = pick(shape, terrain.beachWidth);
    is.cliffHeight = pick(shape, terrain.cliffHeight);
    const float jitter = std::max(0.5f * p.cellSize - 1.35f * is.radius, 0.0f) * 0.9f;
    is.center = (glm::vec2(static_cast<float>(cx), static_cast<float>(cz)) + 0.5f) * p.cellSize;
    const glm::vec2 offset{shape.range(-1.0f, 1.0f), shape.range(-1.0f, 1.0f)};
    if (!home) is.center += offset * jitter;

    is.village = is.cover != IslandCover::Barren && people.chance(p.villageChance);
    if (home) is.village = p.homeVillage;
    if (is.radius < 60.0f) is.village = false;
    shapeCoast(is);
    if (is.village) placeVillage(is);
    return is;
}

void WorldGenerator::shapeCoast(Island& is) const {
    const TerrainShape& t = m_params.types[is.type].terrain;
    Rng rng(hashCombine(is.seed, 4));
    const float R = is.radius, sizeFactor = std::clamp(R / 140.0f, 0.5f, 1.5f) * m_params.coastDetail;
    auto add = [&](glm::vec2 a, glm::vec2 b, float radius, bool land) {
        if (is.coastCount < is.coast.size()) is.coast[is.coastCount++] = {a, b, radius, land};
    };
    auto count = [&](IntRange r) {
        return static_cast<int>(static_cast<float>(rng.rangeInt(r.min, std::max(r.min, r.max))) * sizeFactor + 0.5f);
    };
    // Land first, then water cut into it. Spread around the island by stratified angles.
    auto spread = [&](int n, auto&& fn) {
        const float start = rng.range(0.0f, kTwoPi);
        for (int i = 0; i < n; ++i)
            fn(start + kTwoPi * (static_cast<float>(i) + rng.range(0.1f, 0.9f)) / static_cast<float>(n));
    };
    spread(count(t.peninsulas), [&](float a) {
        const float bend = rng.range(-0.35f, 0.35f);
        add(direction(a) * R * 0.75f, direction(a + bend) * R * rng.range(1.2f, 1.4f), R * rng.range(0.07f, 0.13f), true);
    });
    spread(count(t.islets), [&](float a) {
        const glm::vec2 c = direction(a) * R * rng.range(1.25f, 1.45f);
        add(c, c, rng.range(5.0f, 5.0f + 0.05f * R), true);
    });
    spread(count(t.bays), [&](float a) {
        const glm::vec2 d = direction(a);
        add(d * R * rng.range(0.95f, 1.1f), d * R * 1.7f, R * rng.range(0.22f, 0.36f), false);
    });
    spread(count(t.coves), [&](float a) {
        // A round pool inside the coast, and a channel out to sea.
        const glm::vec2 c = direction(a) * R * rng.range(0.66f, 0.8f);
        add(c, c, R * rng.range(0.1f, 0.16f), false);
        add(c, direction(a + rng.range(-0.25f, 0.25f)) * R * 1.6f, std::max(R * 0.045f, 5.0f), false);
    });
}

void WorldGenerator::placeVillage(Island& is) const {
    Rng rng(hashCombine(is.seed, 5));
    const float R = is.radius;
    is.villageDir = direction(rng.range(0.0f, kTwoPi));
    is.bayRadius = std::clamp(R * 0.27f, 24.0f, 48.0f);
    is.squareRadius = std::clamp(R * 0.3f, 24.0f, 46.0f);
    is.bay = is.center + is.villageDir * R * 0.92f;
    // The square lies far enough from the water for a beach in between.
    is.square = is.bay - is.villageDir * (is.bayRadius + is.squareRadius * 0.55f + is.beachWidth);
}

void WorldGenerator::islandsInBox(glm::vec2 min, glm::vec2 max, std::vector<Island>& out) const {
    const float cs = m_params.cellSize;
    const int32_t x0 = static_cast<int32_t>(std::floor(min.x / cs)) - 1;
    const int32_t x1 = static_cast<int32_t>(std::floor(max.x / cs)) + 1;
    const int32_t z0 = static_cast<int32_t>(std::floor(min.y / cs)) - 1;
    const int32_t z1 = static_cast<int32_t>(std::floor(max.y / cs)) + 1;
    for (int32_t z = z0; z <= z1; ++z)
        for (int32_t x = x0; x <= x1; ++x) {
            const auto is = islandInCell(x, z);
            if (!is) continue;
            const glm::vec2 closest = glm::clamp(is->center, min, max);
            const float r = is->influenceRadius(m_params);
            if (glm::dot(closest - is->center, closest - is->center) < r * r) out.push_back(*is);
        }
}

std::optional<Island> WorldGenerator::nearestIsland(glm::vec2 p, float searchRadius) const {
    std::vector<Island> found;
    islandsInBox(p - searchRadius, p + searchRadius, found);
    std::optional<Island> best;
    float bestD = searchRadius;
    for (const Island& is : found) {
        const float d = glm::length(is.center - p) - is.radius;
        if (d < bestD) {
            bestD = d;
            best = is;
        }
    }
    return best;
}

bool WorldGenerator::isOpenOcean(glm::vec2 min, glm::vec2 max) const {
    std::vector<Island> found;
    islandsInBox(min, max, found);
    return found.empty();
}

float WorldGenerator::seabed(glm::vec2 p) const {
    // Gentle dunes on the ocean floor.
    return -m_params.oceanDepth + 3.0f * m_noise.fbm(p * 0.004f, 3) + 0.4f * m_noise(p * 0.05f);
}

float WorldGenerator::coastDistance(const Island& is, glm::vec2 p) const {
    const float R = is.radius;
    const glm::vec2 offset{static_cast<float>(is.seed & 1023u) * 0.37f, static_cast<float>(is.seed >> 22) * 0.29f};
    const glm::vec2 local = p - is.center;
    // Domain warp for organic coastlines: large lobes, then metre-scale irregularity.
    const glm::vec2 q = local * (1.7f / R) + offset;
    const float amount = R * m_params.types[is.type].terrain.coastWarp;
    glm::vec2 w = glm::vec2(m_warpNoise.fbm(q, 3), m_warpNoise.fbm(q + 41.7f, 3)) * amount;
    w += glm::vec2(m_warpNoise.fbm(p * 0.028f, 2), m_warpNoise.fbm(p * 0.028f + 17.3f, 2)) * 11.0f;
    const glm::vec2 x = local + w;

    float s = R - glm::length(x);
    const float blend = 0.09f * R;
    for (uint32_t i = 0; i < is.coastCount; ++i) {
        const CoastFeature& f = is.coast[i];
        const float d = segmentDistance(x, f.a, f.b) - f.radius;
        s = f.land ? smoothMax(s, -d, blend) : smoothMin(s, d, blend);
    }
    if (is.village) {
        // Not warped: the square, beach and dock need dependable ground.
        s = smoothMax(s, is.squareRadius + is.beachWidth - glm::length(p - is.square), 14.0f);
        s = smoothMin(s, segmentDistance(p, is.bay, is.bay + is.villageDir * R) - is.bayRadius, 10.0f);
    }
    return s;
}

float WorldGenerator::islandHeight(const Island& is, glm::vec2 p) const {
    const WorldParams& wp = m_params;
    const TerrainShape& t = wp.types[is.type].terrain;
    const float R = is.radius;
    const float s = coastDistance(is, p);

    if (s >= 0.0f) {
        const float b = std::min(s / is.beachWidth, 1.0f);
        float h = 1.7f * b * (1.5f - 0.5f * b * b) + 0.012f * s;
        // The village stands on level ground, and hills start behind it.
        const float wild = is.village ? smoothstep(is.squareRadius * 0.95f, is.squareRadius * 2.0f, glm::length(p - is.square)) : 1.0f;
        if (wild <= 0.0f) return h + 0.12f * m_detailNoise(p * 0.2f);

        const float cliffs = smoothstep(1.0f - t.cliffs, 1.12f - t.cliffs, 0.5f + 0.9f * m_noise(p * 0.009f + 71.0f)) * wild;
        h += is.cliffHeight * cliffs * smoothstep(1.0f, 8.0f, s + 3.0f * m_detailNoise(p * 0.15f));

        const float hill = smoothstep(is.beachWidth * 0.7f, 0.62f * R, s) * wild;
        const float shapeScale = 2.4f / R;
        const float ridged = m_detailNoise.ridged((p - is.center) * shapeScale + 13.0f, 4);
        const float rolling = 0.55f + 1.1f * m_detailNoise.fbm((p - is.center) * shapeScale * 1.3f + 5.0f, 3);
        h += is.peak * hill * (0.3f + 0.85f * (rolling + (ridged - rolling) * t.ridges));
        h += m_detailNoise.fbm(p * 0.07f, 4) * t.roughness * 2.4f * smoothstep(is.beachWidth * 0.6f, is.beachWidth * 2.5f, s) * wild;
        return h;
    }
    // Underwater: shallow sandy shelf (where waves shoal and break), then the drop-off.
    const float u = -s;
    const float shelf = smoothstep(0.0f, wp.shelfWidth, u);
    float h = -wp.shelfDepth * shelf * (0.85f + 0.3f * m_noise(p * 0.03f));
    h -= 0.012f * u;
    h += 0.15f * m_detailNoise(p * 0.35f) * (1.0f - shelf); // sand ripples
    if (is.village) { // a channel for ships, deep enough for a galleon, through the bay to the pier
        const float aside = segmentDistance(p, is.bay - is.villageDir * is.bayRadius * 0.35f, is.bay + is.villageDir * R);
        h += (std::min(h, -5.9f) - h) * (1.0f - smoothstep(17.0f, 30.0f, aside)) * smoothstep(0.0f, 11.0f, u);
    }
    const float floorMix = smoothstep(wp.shelfWidth, wp.shelfWidth + wp.slopeWidth, u);
    return h + (seabed(p) - h) * floorMix;
}

float WorldGenerator::height(const Island& is, glm::vec2 p) const {
    const glm::vec2 d = p - is.center;
    const float r = is.influenceRadius(m_params);
    const float floor = seabed(p);
    return glm::dot(d, d) < r * r ? std::max(floor, islandHeight(is, p)) : floor;
}

glm::vec3 WorldGenerator::normal(const Island& is, glm::vec2 p, float eps) const {
    const float dx = height(is, p + glm::vec2(eps, 0.0f)) - height(is, p - glm::vec2(eps, 0.0f));
    const float dz = height(is, p + glm::vec2(0.0f, eps)) - height(is, p - glm::vec2(0.0f, eps));
    return glm::normalize(glm::vec3(-dx, 2.0f * eps, -dz));
}

float WorldGenerator::forest(const Island& is, glm::vec2 p) const {
    const float cover = kIslandCovers[static_cast<size_t>(is.cover)].forest;
    if (cover <= 0.0f) return 0.0f;
    const float n = 0.5f + 1.25f * m_forestNoise.fbm(p * 0.013f, 3);
    const float trees = smoothstep(1.0f - cover - 0.1f, 1.0f - cover + 0.1f, n);
    // People have cleared the land around their village.
    return is.village ? trees * smoothstep(is.squareRadius * 0.8f, is.squareRadius * 1.25f, glm::length(p - is.square)) : trees;
}

float WorldGenerator::groundCover(const Island& is, glm::vec2 p) const {
    const float plants = kIslandCovers[static_cast<size_t>(is.cover)].plants;
    if (plants <= 0.0f) return 0.0f;
    const float patches = plants < 1.0f ? smoothstep(-0.25f, 0.05f, m_forestNoise.fbm(p * 0.03f + 9.0f, 2)) : 1.0f;
    float cover = patches * (1.0f + forest(is, p));
    if (is.village) { // trodden earth on the square and the way down to the dock
        const float wobble = 1.5f * m_forestNoise(p * 0.3f);
        cover *= smoothstep(6.5f, 9.0f, glm::length(p - is.square) + wobble);
        cover *= smoothstep(1.3f, 2.6f, segmentDistance(p, is.square, is.bay) + wobble * 0.5f);
    }
    return cover;
}

float WorldGenerator::height(glm::vec2 p) const {
    float h = seabed(p);
    const float cs = m_params.cellSize;
    const auto cx = static_cast<int32_t>(std::floor(p.x / cs));
    const auto cz = static_cast<int32_t>(std::floor(p.y / cs));
    for (int32_t z = cz - 1; z <= cz + 1; ++z)
        for (int32_t x = cx - 1; x <= cx + 1; ++x) {
            const auto is = islandInCell(x, z);
            if (!is) continue;
            const glm::vec2 d = p - is->center;
            const float r = is->influenceRadius(m_params);
            if (glm::dot(d, d) < r * r) h = std::max(h, islandHeight(*is, p));
        }
    return h;
}

glm::vec3 WorldGenerator::normal(glm::vec2 p, float eps) const {
    const float dx = height(p + glm::vec2(eps, 0.0f)) - height(p - glm::vec2(eps, 0.0f));
    const float dz = height(p + glm::vec2(0.0f, eps)) - height(p - glm::vec2(0.0f, eps));
    return glm::normalize(glm::vec3(-dx, 2.0f * eps, -dz));
}

void WorldGenerator::fillHeightfield(Heightfield& hf, uint32_t rowBegin, uint32_t rowEnd) const {
    const float spacing = hf.spacing();
    // Islands are looked up once for the band instead of per sample.
    const glm::vec2 bandMin = hf.origin + glm::vec2(0.0f, static_cast<float>(rowBegin) * spacing);
    const glm::vec2 bandMax = hf.origin + glm::vec2(hf.size, static_cast<float>(rowEnd) * spacing);
    std::vector<Island> islands;
    islandsInBox(bandMin, bandMax, islands);
    for (uint32_t j = rowBegin; j < rowEnd; ++j)
        for (uint32_t i = 0; i < hf.resolution; ++i) {
            const glm::vec2 p = hf.origin + glm::vec2(static_cast<float>(i), static_cast<float>(j)) * spacing;
            float h = seabed(p);
            for (const Island& is : islands) {
                const glm::vec2 d = p - is.center;
                const float r = is.influenceRadius(m_params);
                if (glm::dot(d, d) < r * r) h = std::max(h, islandHeight(is, p));
            }
            hf.heights[size_t{j} * hf.resolution + i] = h;
        }
}

} // namespace ocean
