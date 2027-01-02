#include "engine/world/WorldGenerator.hpp"

#include "engine/core/Hash.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <atomic>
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
    static std::atomic<uint64_t> worlds{0};
    m_id = ++worlds;
    if (m_params.types.empty()) m_params.types = defaultIslandTypes();
    m_asMade = std::shared_ptr<const WorldGenerator>(new WorldGenerator(*this)); // before it has one itself
}

const std::optional<Island>& WorldGenerator::cell(int32_t cx, int32_t cz) const {
    struct Known {
        uint64_t world = 0;
        int32_t x = 0, z = 0;
        std::optional<Island> island;
    };
    thread_local std::vector<Known> known(256); // 16 x 16 cells
    Known& k = known[static_cast<size_t>((cx & 15) | ((cz & 15) << 4))];
    if (k.world != m_id || k.x != cx || k.z != cz) k = {m_id, cx, cz, makeIsland(cx, cz)};
    return k.island;
}

std::optional<Island> WorldGenerator::islandInCell(int32_t cx, int32_t cz) const { return cell(cx, cz); }

// At most one in a block of 4 x 4 cells, and in the middle of it: so there are never two side by side,
// and those next to it are in the same block.
std::optional<std::array<int32_t, 2>> WorldGenerator::giantNear(int32_t cx, int32_t cz) const {
    if (std::abs(cx) <= 1 && std::abs(cz) <= 1) return m_params.homeRadius > 480.0f ? std::optional(std::array<int32_t, 2>{0, 0}) : std::nullopt;
    const int32_t bx = cx >> 2, bz = cz >> 2; // rounds down
    Rng rng(hash2i(bx, bz, m_params.seed), 0x61a27u);
    if (!rng.chance(m_params.giantChance)) return std::nullopt;
    const std::array<int32_t, 2> at{bx * 4 + rng.rangeInt(1, 2), bz * 4 + rng.rangeInt(1, 2)};
    if (std::abs(at[0]) <= 2 && std::abs(at[1]) <= 2) return std::nullopt; // not next to the start
    return std::abs(at[0] - cx) <= 1 && std::abs(at[1] - cz) <= 1 ? std::optional(at) : std::nullopt;
}

std::optional<Island> WorldGenerator::makeIsland(int32_t cx, int32_t cz) const {
    const WorldParams& p = m_params;
    Rng rng(hash2i(cx, cz, p.seed), 0x1234u);
    const bool home = cx == 0 && cz == 0; // there is always an island next to the start
    const auto big = giantNear(cx, cz);
    const bool giant = big && (*big)[0] == cx && (*big)[1] == cz;
    if (!rng.chance(p.islandChance) && !home && !giant) return std::nullopt;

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
    } else if (giant) {
        is.radius = pick(shape, p.giantRadius);
        is.cover = std::max(is.cover, IslandCover::Sparse);
    } else if (big) {
        is.radius = std::min(is.radius, 70.0f + 0.2f * is.radius);
    }
    // Every point only looks at its 3x3 neighbouring cells, so an island must not reach past them.
    const float reach = (0.95f * p.cellSize - p.shelfWidth - p.slopeWidth - 15.0f) / 1.6f;
    is.radius = std::clamp(is.radius, 30.0f, std::max(giant ? 1.4f * reach : reach, 30.0f)); // huge ones lie in the middle of their cell

    const TerrainShape& terrain = p.types[is.type].terrain;
    is.peak = pick(shape, terrain.peak) * std::clamp(is.radius / 150.0f, 0.35f, giant ? 2.3f : 1.6f);
    is.beachWidth = pick(shape, terrain.beachWidth);
    is.cliffHeight = pick(shape, terrain.cliffHeight);
    const float jitter = std::max(0.5f * p.cellSize - 1.35f * is.radius, 0.0f) * 0.9f;
    is.center = (glm::vec2(static_cast<float>(cx), static_cast<float>(cz)) + 0.5f) * p.cellSize;
    glm::vec2 offset{shape.range(-1.0f, 1.0f), shape.range(-1.0f, 1.0f)};
    if (big && !giant) { // keep well away from it
        if (const int dx = cx - (*big)[0]; dx != 0) offset.x = static_cast<float>(dx) * (0.6f + 0.4f * std::abs(offset.x));
        if (const int dz = cz - (*big)[1]; dz != 0) offset.y = static_cast<float>(dz) * (0.6f + 0.4f * std::abs(offset.y));
    }
    if (!home && !giant) is.center += offset * jitter;

    is.village = is.cover != IslandCover::Barren && (people.chance(p.villageChance) || giant);
    if (home) is.village = p.homeVillage;
    if (is.radius < 60.0f) is.village = false;
    shapeCoast(is);
    if (is.village) planSettlement(is, p);
    if (terrain.crater > 0.0f) raiseVolcano(is);
    return is;
}

namespace {
constexpr float kNoLava = -1000.0f;
constexpr float kConeFoot = 0.68f; // of the radius of the island
float streamWobble(const Island& is, uint32_t stream, float d) {
    const float phase = static_cast<float>((is.seed >> (4u * stream)) & 63u);
    return 5.5f * std::sin(d * 0.041f + phase) + 2.2f * std::sin(d * 0.113f + 1.7f * phase);
}
float craterDepth(const Island& is) { return 0.42f * is.craterRadius; }
} // namespace

void WorldGenerator::raiseVolcano(Island& is) const {
    Rng rng(hashCombine(is.seed, 5));
    // Where there is the most land around it, away from the village: bays cut deep into some islands
    float room = -1e9f;
    for (int i = 0; i < 17; ++i) {
        const glm::vec2 p = is.center + (i ? direction(kTwoPi * static_cast<float>(i) / 8.0f) * (i > 8 ? 0.30f : 0.16f) * is.radius : glm::vec2(0.0f));
        const float r = std::min(coastDistance(is, p), is.village ? is.townDistance(p) - 35.0f : 1e9f);
        if (r > room) room = r, is.crater = p;
    }
    is.craterRadius = std::clamp(std::min(0.12f * is.radius, 0.36f * room), 6.0f, 46.0f);
    is.peak = std::min({is.peak, 0.66f * (kConeFoot * is.radius - is.craterRadius), 1.1f * std::max(room, 10.0f)}); // one can still climb it
    is.lavaLevel = kNoLava; // the slopes first, then the bowl in them
    float rim = 0.0f;
    for (int i = 0; i < 16; ++i) rim += islandHeight(is, is.crater + direction(kTwoPi * static_cast<float>(i) / 16.0f) * is.craterRadius) / 16.0f;
    is.lavaLevel = std::max(rim - 0.8f * craterDepth(is), 1.2f);
    // Streams run away from the village, and from each other
    const float away = is.village ? std::atan2(-is.villageDir.y, -is.villageDir.x) : rng.range(0.0f, kTwoPi);
    const float side = rng.chance(0.5f) ? 1.0f : -1.0f;
    is.streams = {away + side * rng.range(0.2f, 0.9f), away - side * rng.range(0.6f, 1.2f)};
    is.streamCount = is.radius > 110.0f ? static_cast<uint32_t>(rng.rangeInt(1, 2)) : 1u;
}

glm::vec2 WorldGenerator::lavaStream(const Island& is, uint32_t stream, float d) {
    return is.crater + direction(is.streams[stream] + streamWobble(is, stream, d) / std::max(d, 1.0f)) * d;
}

float WorldGenerator::lava(const Island& is, glm::vec2 p) const {
    if (is.craterRadius <= 0.0f) return -1000.0f;
    const glm::vec2 q = p - is.crater;
    const float d = glm::length(q), ragged = m_noise(p * 0.22f);
    float in = 0.60f * is.craterRadius - d + 1.2f * ragged;
    if (d < 0.5f * is.craterRadius || (is.village && is.townDistance(p) < 12.0f)) return in;
    for (uint32_t i = 0; i < is.streamCount; ++i) {
        const float angle = std::remainder(std::atan2(q.y, q.x) - is.streams[i], kTwoPi);
        if (std::abs(angle) > 1.2f) continue;
        const float half = 1.5f + 0.0045f * d + 0.8f * ragged;
        in = std::max(in, half - std::abs(d * angle - streamWobble(is, i, d)));
    }
    return in;
}

bool WorldGenerator::lava(glm::vec2 p) const {
    const auto cx = static_cast<int32_t>(std::floor(p.x / m_params.cellSize)), cz = static_cast<int32_t>(std::floor(p.y / m_params.cellSize));
    for (int32_t z = cz - 1; z <= cz + 1; ++z)
        for (int32_t x = cx - 1; x <= cx + 1; ++x) {
            const auto& is = cell(x, z);
            if (is && is->craterRadius > 0.0f && glm::length(p - is->crater) < 1.6f * is->radius && lava(*is, p) > 0.0f && height(*is, p) > 0.3f) return true;
        }
    return false;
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

void WorldGenerator::islandsInBox(glm::vec2 min, glm::vec2 max, std::vector<Island>& out) const {
    const float cs = m_params.cellSize;
    const int32_t x0 = static_cast<int32_t>(std::floor(min.x / cs)) - 1;
    const int32_t x1 = static_cast<int32_t>(std::floor(max.x / cs)) + 1;
    const int32_t z0 = static_cast<int32_t>(std::floor(min.y / cs)) - 1;
    const int32_t z1 = static_cast<int32_t>(std::floor(max.y / cs)) + 1;
    for (int32_t z = z0; z <= z1; ++z)
        for (int32_t x = x0; x <= x1; ++x) {
            const auto& is = cell(x, z);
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

std::optional<Island> WorldGenerator::nearestGiant(glm::vec2 p, int cells) const {
    const auto cx = static_cast<int32_t>(std::floor(p.x / m_params.cellSize)), cz = static_cast<int32_t>(std::floor(p.y / m_params.cellSize));
    std::optional<Island> best;
    for (int32_t z = cz - cells; z <= cz + cells; ++z)
        for (int32_t x = cx - cells; x <= cx + cells; ++x) {
            const auto at = giantNear(x, z);
            if (!at || (*at)[0] != x || (*at)[1] != z) continue;
            if (const auto is = makeIsland(x, z); is && (!best || glm::length(is->center - p) < glm::length(best->center - p))) best = is;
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
        s = smoothMax(s, is.beachWidth - is.townDistance(p), 14.0f);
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
        float h = (is.quayWall ? 2.9f : 1.7f) * b * (1.5f - 0.5f * b * b) + 0.012f * s;
        // (Behind a quay the land is as high as its top where the paving ends.)
        // The village stands on level ground, and hills start behind it.
        float wild = 1.0f;
        if (is.village) {
            const float away = is.townDistance(p);
            wild = smoothstep(-2.0f, 42.0f, away);
            if (is.largeHarbour()) wild *= smoothstep(26.0f, 62.0f, is.bayDistance(p)); // room for quays and warehouses all round the bay
            // It climbs gently from behind the square, with a hump here and there.
            const float inland = std::min(glm::dot(is.square - p, is.villageDir) - 15.0f, 2.0f * is.townHalf.y + 10.0f);
            if (inland > 0.0f && away < 70.0f)
                h += is.rise * (inland + 6.0f * (m_noise(p * 0.021f) + 0.4f) * std::min(inland / 20.0f, 1.0f)) * smoothstep(is.beachWidth, is.beachWidth + 30.0f, s) * (1.0f - smoothstep(0.0f, 70.0f, away));
        }
        if (wild <= 0.0f) return h + 0.12f * m_detailNoise(p * 0.2f);

        const float upThere = is.craterRadius > 0.0f ? smoothstep(0.45f, 0.8f, glm::length(p - is.crater) / R) : 1.0f; // cliffs belong to the coast there
        const float cliffs = upThere * smoothstep(1.0f - t.cliffs, 1.12f - t.cliffs, 0.5f + 0.9f * m_noise(p * 0.009f + 71.0f)) * wild;
        h += is.cliffHeight * cliffs * smoothstep(1.0f, 8.0f, s + 3.0f * m_detailNoise(p * 0.15f));

        const float hill = smoothstep(is.beachWidth * 0.7f, 0.62f * R, s) * wild;
        const float shapeScale = 2.4f / R;
        const float ridged = m_detailNoise.ridged((p - is.center) * shapeScale + 13.0f, 4);
        const float rolling = 0.55f + 1.1f * m_detailNoise.fbm((p - is.center) * shapeScale * 1.3f + 5.0f, 3);
        float rise = is.peak * hill * (0.3f + 0.85f * (rolling + (ridged - rolling) * t.ridges));
        if (is.craterRadius > 0.0f) {
            // A cone, steeper towards the top, with gullies down its sides and a bowl in the middle (below).
            const float r = glm::length(p - is.crater), rim = is.craterRadius, foot = kConeFoot * R;
            const float along = std::clamp((r - rim) / (foot - rim), 0.0f, 1.0f);
            const float side = std::pow(1.0f - along, 1.5f) * (1.0f - 0.22f * ridged * smoothstep(0.02f, 0.3f, along));
            rise = 0.16f * rise * smoothstep(rim, 2.0f * rim, r) + is.peak * side * smoothstep(0.0f, 0.18f * R, s) * wild;
            rise -= 0.8f * smoothstep(-1.5f, 1.0f, lava(is, p)) * smoothstep(0.62f, 1.1f, r / rim) * std::min(s / 12.0f, 1.0f); // the bed of a stream
        } else if (t.terraces > 0.0f) {
            const float level = rise / t.terraces, on = std::floor(level);
            rise = t.terraces * (on + 0.12f * (level - on) + 0.88f * smoothstep(0.42f, 1.0f, level - on));
        }
        h += rise;
        h += m_detailNoise.fbm(p * 0.07f, 4) * t.roughness * 2.4f * smoothstep(is.beachWidth * 0.6f, is.beachWidth * 2.5f, s) * wild;
        if (is.craterRadius > 0.0f && is.lavaLevel > kNoLava) {
            const float r = glm::length(p - is.crater) / is.craterRadius;
            if (r < 1.5f) h = glm::mix(is.lavaLevel + craterDepth(is) * smoothstep(0.62f, 1.0f, r), h, smoothstep(1.0f, 1.5f, r));
        }
        return h;
    }
    // Underwater: shallow sandy shelf (where waves shoal and break), then the drop-off.
    const float u = -s;
    const float shelf = smoothstep(0.0f, wp.shelfWidth, u);
    float h = -wp.shelfDepth * shelf * (0.85f + 0.3f * m_noise(p * 0.03f));
    h -= 0.012f * u;
    h += 0.15f * m_detailNoise(p * 0.35f) * (1.0f - shelf); // sand ripples
    const float dredged = is.largeHarbour() ? -7.7f : -5.9f;
    float inBay = 0.0f; // of a large harbour: an even bed for its piers, and deep water all along the wall if it has one
    if (is.largeHarbour()) {
        inBay = (1.0f - smoothstep(6.0f, 20.0f, is.bayDistance(p))) * (1.0f - smoothstep(45.0f, 110.0f, glm::dot(p - is.bay, is.villageDir)));
        if (is.quayWall) h += (std::min(h, dredged) - h) * inBay * smoothstep(0.0f, 11.0f, u);
    }
    if (is.village) { // a channel for ships, deep enough for a galleon, through the bay to the pier
        const float aside = segmentDistance(p, is.bay - is.villageDir * std::max(is.bayRadius * 0.35f, is.bayRadius - 31.0f), is.bay + is.villageDir * R);
        h += (std::min(h, dredged) - h) * (1.0f - smoothstep(is.channel, is.channel + 13.0f, aside)) * smoothstep(0.0f, 11.0f, u);
        for (const float quay : is.quays) { // and one along the outer side of every other pier
            if (quay == 0.0f) continue;
            const float lane = quay + std::copysign(8.0f, quay), inland = std::sqrt(std::max(is.bayRadius * is.bayRadius - lane * lane, 0.0f)) - 31.0f;
            const glm::vec2 from = is.bay + glm::vec2(-is.villageDir.y, is.villageDir.x) * lane;
            const float off = segmentDistance(p, from - is.villageDir * inland, from + is.villageDir * R);
            h += (std::min(h, dredged) - h) * (1.0f - smoothstep(15.0f, 28.0f, off)) * smoothstep(0.0f, 11.0f, u);
        }
    }
    const float floorMix = smoothstep(wp.shelfWidth, wp.shelfWidth + wp.slopeWidth, u) * (1.0f - inBay);
    return h + (seabed(p) - h) * floorMix;
}

float WorldGenerator::height(const Island& is, glm::vec2 p) const {
    const glm::vec2 d = p - is.center;
    const float r = is.influenceRadius(m_params);
    const float floor = seabed(p);
    return (glm::dot(d, d) < r * r ? std::max(floor, islandHeight(is, p)) : floor) + lift(p);
}

glm::vec3 WorldGenerator::normal(const Island& is, glm::vec2 p, float eps) const {
    const float dx = height(is, p + glm::vec2(eps, 0.0f)) - height(is, p - glm::vec2(eps, 0.0f));
    const float dz = height(is, p + glm::vec2(0.0f, eps)) - height(is, p - glm::vec2(0.0f, eps));
    return glm::normalize(glm::vec3(-dx, 2.0f * eps, -dz));
}

float WorldGenerator::forest(const Island& is, glm::vec2 p) const {
    const float usual = kIslandCovers[static_cast<size_t>(is.cover)].forest;
    if (usual <= 0.0f) return 0.0f;
    const float cover = usual + (1.0f - usual) * m_params.types[is.type].woods;
    const float n = 0.5f + 1.25f * m_forestNoise.fbm(p * 0.013f, 3);
    const float trees = smoothstep(1.0f - cover - 0.1f, 1.0f - cover + 0.1f, n);
    // People have cleared the land around their village.
    return is.village ? trees * smoothstep(-6.0f, 10.0f, is.townDistance(p)) : trees;
}

float WorldGenerator::groundCover(const Island& is, glm::vec2 p) const {
    if (is.craterRadius > 0.0f)
        if (const float in = lava(is, p); in > -0.4f) return -smoothstep(-0.4f, 0.5f, in);
    const float plants = kIslandCovers[static_cast<size_t>(is.cover)].plants;
    if (plants <= 0.0f) return 0.0f;
    const float patches = plants < 1.0f ? smoothstep(-0.25f, 0.05f, m_forestNoise.fbm(p * 0.03f + 9.0f, 2)) : 1.0f;
    float cover = patches * (1.0f + forest(is, p));
    if (is.craterRadius > 0.0f) { // only ash up there
        const float up = 1.0f - std::max(glm::length(p - is.crater) - is.craterRadius, 0.0f) / (kConeFoot * is.radius - is.craterRadius);
        cover *= 1.0f - smoothstep(0.30f, 0.52f, up + 0.16f * m_forestNoise.fbm(p * 0.022f, 3));
    }
    if (is.village) { // trodden earth on the square and the way down to the dock
        const float wobble = 1.5f * m_forestNoise(p * 0.3f);
        cover *= smoothstep(6.5f, 9.0f, glm::length(p - is.square) + wobble);
        cover *= smoothstep(1.3f, 2.6f, segmentDistance(p, is.square, is.bay) + wobble * 0.5f);
        if (is.streetCount > 0 && is.townDistance(p) < 6.0f) cover *= smoothstep(-0.7f, 0.7f, is.streetDistance(p) + wobble * 0.35f);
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
            const auto& is = cell(x, z);
            if (!is) continue;
            const glm::vec2 d = p - is->center;
            const float r = is->influenceRadius(m_params);
            if (glm::dot(d, d) < r * r) h = std::max(h, islandHeight(*is, p));
        }
    return h + lift(p);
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
            hf.heights[size_t{j} * hf.resolution + i] = h + lift(p);
        }
}

} // namespace ocean
