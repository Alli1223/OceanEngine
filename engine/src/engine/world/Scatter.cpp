#include "engine/world/Scatter.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/IslandFeatures.hpp"
#include "engine/world/Noise.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace ocean {

namespace {

constexpr float kTwoPi = glm::two_pi<float>();

// Seeds from names: adding or reordering layers leaves the others where they are.
uint32_t hashName(std::string_view name) {
    uint32_t h = 2166136261u;
    for (const char c : name) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h;
}

// Jittered grid in world space: every point belongs to exactly one chunk, so
// placement is identical however the world is split into chunks.
template <typename F>
void jitteredGrid(glm::vec2 min, float size, float spacing, uint32_t seed, F&& fn) {
    const auto x0 = static_cast<int32_t>(std::floor(min.x / spacing));
    const auto x1 = static_cast<int32_t>(std::floor((min.x + size) / spacing));
    const auto z0 = static_cast<int32_t>(std::floor(min.y / spacing));
    const auto z1 = static_cast<int32_t>(std::floor((min.y + size) / spacing));
    for (int32_t z = z0; z <= z1; ++z)
        for (int32_t x = x0; x <= x1; ++x) {
            Rng rng(hash2i(x, z, seed));
            const glm::vec2 p = (glm::vec2(static_cast<float>(x), static_cast<float>(z)) +
                                 glm::vec2(rng.uniform(), rng.uniform())) * spacing;
            if (p.x < min.x || p.y < min.y || p.x >= min.x + size || p.y >= min.y + size) continue;
            fn(p, rng);
        }
}

} // namespace

glm::vec4 yawQuaternion(float yaw) { return {0.0f, std::sin(yaw * 0.5f), 0.0f, std::cos(yaw * 0.5f)}; }

glm::vec4 multiplyQuaternions(glm::vec4 a, glm::vec4 b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

glm::vec4 quaternionFromTo(glm::vec3 from, glm::vec3 to) {
    from = glm::normalize(from);
    to = glm::normalize(to);
    const float d = glm::dot(from, to);
    if (d > 0.99999f) return {0, 0, 0, 1};
    if (d < -0.99999f) return {1, 0, 0, 0};
    const glm::vec3 axis = glm::cross(from, to);
    const glm::vec4 q{axis, 1.0f + d};
    return q / glm::length(q);
}

float habitatDensity(Habitat habitat, float forest, float flatness) {
    switch (habitat) {
    case Habitat::Forest: return forest;
    case Habitat::Edge: return std::min(4.0f * forest * (1.0f - forest) + 0.06f, 1.0f);
    case Habitat::Open: return 1.0f - forest;
    case Habitat::Anywhere: return 1.0f;
    case Habitat::Steep: return std::min(0.06f + 1.3f * std::max(1.0f - flatness - 0.04f, 0.0f), 1.0f);
    }
    return 1.0f;
}

const Island* islandAt(const std::vector<Island>& islands, glm::vec2 p) {
    const Island* best = nullptr;
    float bestD = 1e9f;
    for (const Island& is : islands) {
        const float d = glm::length(p - is.center) / is.radius;
        if (d < bestD) {
            bestD = d;
            best = &is;
        }
    }
    return best;
}

Raw rawOf(PropKind kind) {
    using K = PropKind;
    switch (kind) {
    case K::Palm0: case K::Palm1: case K::Palm2: case K::Kapok: case K::JungleTree: case K::Mangrove: case K::Bamboo: case K::TallBamboo:
    case K::Oak: case K::Beech: case K::Birch: case K::Maple: case K::Pine: case K::Spruce: case K::Fir: case K::DeadTree:
    case K::CherryTree: case K::WeepingCherry: case K::RedMaple: case K::Cedar: case K::Log: return Raw::Timber;
    case K::Rock0: case K::Rock1: case K::Boulder: case K::Basalt: return Raw::Stone;
    default: return Raw::None;
    }
}

std::shared_ptr<const IslandLayout> withBuilt(std::shared_ptr<const IslandLayout> made, const std::shared_ptr<const IslandLayout>& built) {
    if (!built) return made;
    auto both = std::make_shared<IslandLayout>(*made);
    const auto add = [](auto& to, const auto& from) { to.insert(to.end(), from.begin(), from.end()); };
    if (!both->berth) both->berth = built->berth;
    if (built->jobBoard) both->jobBoard = built->jobBoard;
    add(both->berths, built->berths), add(both->piers, built->piers), add(both->boats, built->boats), add(both->people, built->people), add(both->hives, built->hives);
    add(both->props, built->props), add(both->lights, built->lights), add(both->clearings, built->clearings), add(both->furniture, built->furniture);
    return both;
}

IslandLayout layoutIsland(const WorldGenerator& today, const Island& island) {
    const WorldGenerator& world = today.asMade();
    IslandLayout layout;
    const WorldParams& params = world.params();
    const IslandType& type = world.type(island);
    if (island.village) {
        Rng rng(hashCombine(island.seed, 0x1a7u));
        LayoutContext ctx{world, island, layout, rng};
        buildVillage(ctx, type.village);
    }
    for (const IslandFeature& feature : type.features) {
        for (uint32_t again = 0; again < (island.giant() ? 3u : 1u); ++again) { // there is room for more
            Rng rng(hashCombine(island.seed, hashName(feature.name) + again));
            if (!rng.chance(feature.chance * params.featureChance) || (feature.wild && island.village && !island.giant()) || !feature.build) continue;
            LayoutContext ctx{world, island, layout, rng};
            feature.build(ctx);
        }
    }
    if (type.snow) // on roofs, benches and piers; not on what stands in the houses, or on smoke
        for (PlacedProp& prop : layout.props)
            if (prop.kind != PropKind::ChimneySmoke && prop.kind != PropKind::Campfire && prop.kind != PropKind::HotSpring && prop.kind != PropKind::Steam && !houseType(static_cast<PropKind>(static_cast<uint16_t>(prop.kind) - 1))) prop.instance.params.x += kSnowed;
    layout.sunken = sunkenSites(world, island);
    for (const SunkenSite& site : layout.sunken) {
        const bool cave = site.kind == SunkenSite::Kind::Cave;
        layout.props.push_back({cave ? PropKind::SeaCave : PropKind::Wreck, {glm::vec4(site.position, 1.0f), yawQuaternion(site.yaw), glm::vec4(0.5f, 0.0f, 0.0f, 0.0f)}});
        layout.clearings.push_back({site.position.x, site.position.z, cave ? kCaveReach : 5.5f});
        if (!cave) continue;
        for (const glm::vec3 p : {glm::vec3(-4.0f, 1.9f, -5.1f), glm::vec3(4.4f, 1.9f, -4.6f), glm::vec3(5.4f, -2.6f, 2.1f), glm::vec3(-5.2f, -3.0f, 2.8f)}) // its crystals (meshSeaCave)
            layout.lights.push_back({.position = site.toWorld(p), .radius = 13.0f, .color = {0.25f, 0.80f, 1.0f}, .intensity = 2.6f, .seed = 0.3f * p.x, .dayFactor = 4.2f});
        layout.lights.push_back({.position = site.toWorld({0.0f, 4.2f, -0.8f}), .radius = 13.0f, .color = {0.80f, 0.95f, 1.0f}, .intensity = 0.6f, .dayFactor = 15.0f}); // daylight from the hole above
    }
    return layout;
}

void scatterChunk(const WorldGenerator& world, const Heightfield& heights, glm::vec2 chunkMin, float chunkSize,
                  const std::vector<Island>& islands, const std::vector<std::shared_ptr<const IslandLayout>>& layouts,
                  ChunkScatter& out) {
    const WorldParams& params = world.params();
    const glm::vec2 chunkMax = chunkMin + chunkSize;
    auto add = [&](PropKind kind, const PropInstance& inst) { out.instances[static_cast<size_t>(kind)].push_back(inst); };
    auto inChunk = [&](float x, float z) { return x >= chunkMin.x && z >= chunkMin.y && x < chunkMax.x && z < chunkMax.y; };

    // Only the clearings that reach into this chunk.
    std::vector<glm::vec3> clearings;
    for (const auto& layout : layouts)
        for (const glm::vec3& c : layout->clearings)
            if (const float r = c.z + 4.0f; c.x + r > chunkMin.x && c.y + r > chunkMin.y && c.x - r < chunkMax.x && c.y - r < chunkMax.y)
                clearings.push_back(c);
    auto inClearing = [&](glm::vec2 p, float margin) {
        return std::any_of(clearings.begin(), clearings.end(), [&](const glm::vec3& c) { return glm::length(p - glm::vec2(c)) < c.z + margin; });
    };

    const auto felled = world.edits().felled();

    float lowest = 1e9f, highest = -1e9f;
    for (const float h : heights.heights) {
        lowest = std::min(lowest, h);
        highest = std::max(highest, h);
    }

    for (const Island& home : islands) {
        const IslandType& type = world.type(home);
        const IslandCoverInfo& cover = kIslandCovers[static_cast<size_t>(home.cover)];
        for (const FloraLayer& layer : type.flora) {
            if (layer.variants.empty() || layer.height.min > highest || layer.height.max < lowest) continue;
            float density = layer.density;
            switch (layer.group) {
            case FloraGroup::Tree:
                density *= params.treeDensity * (cover.forest <= 0.0f ? 0.0f : layer.habitat == Habitat::Forest ? 1.0f : 0.35f + 0.65f * cover.forest);
                break;
            case FloraGroup::Plant: density *= params.plantDensity * cover.plants; break;
            case FloraGroup::Rock: density *= params.rockDensity; break;
            case FloraGroup::Marine: density *= params.marineDensity; break;
            }
            if (density <= 0.0f) continue;
            const float margin = layer.group == FloraGroup::Rock ? 4.0f : layer.group == FloraGroup::Tree ? 1.5f : 0.0f; // big things keep clear
            const uint32_t seed = hashCombine(params.seed, hashName(layer.name));
            // Where its patches are, 0 to 1
            struct Patches {
                Noise2D noise;
                float size, rarity;
                float at(glm::vec2 p) const { return smoothstep(-0.05f + rarity, 0.2f + rarity, noise.fbm(p / size, 2)); }
            };
            auto patchesOf = [&](const FloraLayer& l) { return Patches{Noise2D(hashCombine(hashCombine(params.seed, hashName(l.name)), 77)), l.patchSize, l.rarity}; };
            auto named = [&](const std::string& name) { return std::ranges::find(type.flora, name, &FloraLayer::name); };
            const auto host = layer.within.empty() ? type.flora.end() : named(layer.within);
            const Patches patches = patchesOf(host == type.flora.end() ? layer : *host);
            std::vector<Patches> elsewhere;
            for (const std::string& name : layer.outside)
                if (const auto other = named(name); other != type.flora.end()) elsewhere.push_back(patchesOf(*other));
            float totalWeight = 0.0f;
            for (const FloraVariant& v : layer.variants) totalWeight += v.weight;

            jitteredGrid(chunkMin, chunkSize, layer.spacing, seed, [&](glm::vec2 p, Rng& rng) {
                // Cheap rejections first; most candidates never get to the noise.
                const float roll = rng.uniform();
                if (roll >= density) return;
                const float h = heights.sample(p);
                if (h < layer.height.min || h > layer.height.max) return;
                const glm::vec3 n = heights.normal(p);
                if (n.y < layer.minFlatness || islandAt(islands, p) != &home) return;
                if (home.craterRadius > 0.0f && layer.group != FloraGroup::Marine && world.lava(home, p) > -1.6f) return;
                float probability = density;
                if (layer.patchiness > 0.0f) {
                    probability *= 1.0f - layer.patchiness * (1.0f - patches.at(p));
                }
                for (const Patches& other : elsewhere) probability *= 1.0f - other.at(p);
                if (roll >= probability) return;
                if (layer.habitat != Habitat::Anywhere)
                    probability *= habitatDensity(layer.habitat, layer.habitat == Habitat::Steep ? 0.0f : world.forest(home, p), n.y);
                if (layer.group == FloraGroup::Plant && h > 1.0f) probability *= std::min(world.groundCover(home, p), 1.0f);
                if (roll >= probability || (layer.group != FloraGroup::Marine && inClearing(p, margin))) return;

                float x = rng.uniform() * totalWeight;
                PropKind kind = layer.variants.back().kind;
                for (const FloraVariant& v : layer.variants)
                    if ((x -= v.weight) < 0.0f) {
                        kind = v.kind;
                        break;
                    }
                float yaw = rng.range(0.0f, kTwoPi);
                if (layer.leansSeaward) {
                    const glm::vec2 away = glm::normalize(p - home.center + glm::vec2(n.x, n.z) * home.radius * 2.0f + glm::vec2(1e-4f, 0.0f));
                    yaw = std::atan2(-away.y, away.x) + rng.range(-0.6f, 0.6f);
                }
                if (layer.afloat && home.village) {
                    const glm::vec2 q = p - home.square;
                    if (glm::dot(q, home.villageDir) > 0.0f && std::abs(q.x * home.villageDir.y - q.y * home.villageDir.x) < home.bayRadius + 45.0f) return;
                }
                PropInstance inst;
                const float scale = rng.range(layer.scale.min, layer.scale.max);
                inst.positionScale = {p.x, (layer.afloat ? world.seaLevel() : h) - layer.sink * scale, p.y, scale};
                inst.rotation = yawQuaternion(yaw);
                if (layer.slopeAlign > 0.0f)
                    inst.rotation = multiplyQuaternions(quaternionFromTo({0, 1, 0}, glm::mix(glm::vec3(0, 1, 0), n, layer.slopeAlign)), inst.rotation);
                inst.params = {rng.uniform(), 0.0f, 0.0f, rng.range(0.0f, kTwoPi)};
                if (type.snow && layer.group != FloraGroup::Marine) inst.params.x += kSnowed;
                if (!felled->empty() && rawOf(kind) != Raw::None && felled->contains(Felled::keyAt(p))) {
                    if (rawOf(kind) != Raw::Timber || h < 0.4f || kind == PropKind::Bamboo || kind == PropKind::TallBamboo || kind == PropKind::Log) return;
                    kind = PropKind::Stump;
                    inst.positionScale.y = h, inst.positionScale.w = std::clamp(0.8f * scale, 0.5f, 1.3f);
                }
                if (type.terrain.crater > 0.0f && layer.group == FloraGroup::Rock && kind != PropKind::Basalt) inst.params.x += kScorched;
                add(kind, inst);
            });
        }
    }

    // Villages and landmarks that fall inside this chunk.
    for (const auto& layout : layouts) {
        for (const PlacedProp& prop : layout->props)
            if (inChunk(prop.instance.positionScale.x, prop.instance.positionScale.z)) {
                if (!felled->empty() && rawOf(prop.kind) != Raw::None && felled->contains(Felled::keyAt({prop.instance.positionScale.x, prop.instance.positionScale.z}))) continue;
                add(prop.kind, prop.instance);
            }
        for (const PointLight& light : layout->lights)
            if (inChunk(light.position.x, light.position.z)) out.lights.push_back(light);
    }
}

} // namespace ocean
