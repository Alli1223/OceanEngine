#include "engine/world/Undersea.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

glm::vec3 SunkenSite::toWorld(glm::vec3 p) const {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return position + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z);
}
glm::vec3 SunkenSite::chest() const { return toWorld(kind == Kind::Wreck ? glm::vec3(0.15f, 0.34f, -4.9f) : glm::vec3(1.3f, cave::kLedge, -6.6f)); }

std::vector<SunkenSite> sunkenSites(const WorldGenerator& today, const Island& island) {
    const WorldGenerator& world = today.asMade(); // where they are does not depend on what people have dug
    std::vector<SunkenSite> sites;
    const bool home = island.cellX == 0 && island.cellZ == 0; // there is always something to find near the start
    const auto clear = [&](glm::vec2 p, float room) { // of the way ships take to the village, and of the others
        if (island.village) {
            const glm::vec2 d = p - island.bay;
            const float out = glm::dot(d, island.villageDir), aside = std::abs(d.x * island.villageDir.y - d.y * island.villageDir.x);
            if (island.bayDistance(p) < 40.0f + room || (out > -20.0f && aside < island.channel + 55.0f + room)) return false;
            if (island.largeHarbour() && out > -60.0f && aside < 230.0f) return false;
        }
        return std::ranges::none_of(sites, [&](const SunkenSite& s) { return glm::length(glm::vec2(s.position.x, s.position.z) - p) < 45.0f; });
    };
    // Out from the middle of the island to where the sea floor is that deep
    const auto seek = [&](Rng& rng, float depth, glm::vec2& at, glm::vec2& out) {
        const float a = rng.range(0.0f, glm::two_pi<float>());
        out = {std::cos(a), std::sin(a)};
        float r = 1.6f * island.radius + 120.0f;
        for (; r > 0.4f * island.radius; r -= 1.5f)
            if (world.height(island.center + out * r) > -depth) break;
        at = island.center + out * r;
        const float e = 4.0f; // downhill
        const glm::vec2 slope{world.height(at + glm::vec2(e, 0)) - world.height(at - glm::vec2(e, 0)), world.height(at + glm::vec2(0, e)) - world.height(at - glm::vec2(0, e))};
        if (glm::length(slope) > 1e-3f) out = -glm::normalize(slope);
        return std::abs(world.height(at) + depth) < 0.8f && glm::length(slope) / (2.0f * e) < 0.42f;
    };

    Rng rng(hashCombine(island.seed, 0x5eacu));
    const bool wreck = rng.chance(0.6f) || home, hollow = rng.chance(0.45f) || home;
    Rng cavern(rng.next()), sunk(rng.next());
    for (int attempt = 0; hollow && attempt < 60; ++attempt) {
        glm::vec2 p, out;
        if (!seek(cavern, cavern.range(5.2f, 6.2f), p, out) || !clear(p, kCaveReach)) continue;
        // The way in must be deep enough, and the step inside not buried
        if (world.height(p + out * 11.0f) > -5.0f || world.height(p + out * 11.0f) < -11.5f || world.height(p + out * 17.0f) > -5.4f || world.height(p) > -4.2f || world.height(p - out * 6.0f) > -1.8f) continue;
        bool within = true;
        for (int i = 0; i < 12; ++i) {
            const float a = glm::two_pi<float>() * static_cast<float>(i) / 12.0f;
            const float h = world.height(p + 11.0f * glm::vec2(std::cos(a), std::sin(a)));
            within = within && h < 0.4f && h > cave::kFoot + 0.8f;
        }
        if (!within) continue;
        sites.push_back({SunkenSite::Kind::Cave, {p.x, 0.0f, p.y}, std::atan2(out.x, out.y), std::max(hashCombine(island.seed, 0xca7eu), 1u), static_cast<uint8_t>(cavern.chance(0.3f) ? 1 : 0)});
        break;
    }
    for (int attempt = 0; wreck && attempt < 60; ++attempt) {
        glm::vec2 p, out;
        if (!seek(sunk, sunk.range(8.5f, 11.5f), p, out) || !clear(p, 9.0f)) continue;
        const glm::vec2 along = glm::vec2(-out.y, out.x) * (sunk.chance(0.5f) ? 1.0f : -1.0f); // she lies along the slope
        const float a = world.height(p + 6.5f * along), b = world.height(p - 6.5f * along), h = world.height(p);
        if (std::abs(a - h) > 0.7f || std::abs(b - h) > 0.7f) continue;
        sites.push_back({SunkenSite::Kind::Wreck, {p.x, std::min({a, b, h}), p.y}, std::atan2(along.x, along.y), std::max(hashCombine(island.seed, 0x3ec2u), 1u), static_cast<uint8_t>(sunk.chance(0.35f) ? 2 : 1)});
        break;
    }
    return sites;
}

std::span<const glm::vec3> wayIn(SunkenSite::Kind kind) {
    static constexpr std::array<glm::vec3, 4> kWreck{{{6.5f, 5.0f, 0.3f}, {3.4f, 1.3f, 0.3f}, {0.9f, 0.55f, -0.6f}, {0.25f, 0.5f, -3.4f}}};
    static constexpr std::array<glm::vec3, 5> kCave{{{0.0f, -3.9f, 16.0f}, {0.0f, -3.9f, 11.5f}, {0.0f, -3.8f, 5.5f}, {0.0f, -1.38f, 1.6f}, {1.0f, cave::kLedge, -5.3f}}};
    if (kind == SunkenSite::Kind::Wreck) return kWreck;
    return kCave;
}

cave::Step cave::step(int i) {
    return {-0.2f - 0.62f * static_cast<float>(i), kLedge - 0.42f * static_cast<float>(kSteps - 1 - i)};
}

std::span<const Solid> caveSolids() {
    static const std::vector<Solid> kAll = [] {
        std::vector<Solid> all;
        constexpr int kSides = 28;
        const float middle = cave::kInside + 0.5f * cave::kWall, half = middle * std::tan(glm::pi<float>() / kSides) + 0.25f;
        for (int i = 0; i < kSides; ++i) {
            const float a = glm::two_pi<float>() * (static_cast<float>(i) + 0.5f) / kSides, off = std::abs(std::remainder(a, glm::two_pi<float>()));
            const bool door = off < cave::kDoor;
            const float bottom = door ? cave::kDoorTop : cave::kFoot, top = 7.5f;
            all.push_back({{middle * std::sin(a), 0.5f * (bottom + top), middle * std::cos(a)}, {half, 0.5f * (top - bottom), 0.5f * cave::kWall}, a});
        }
        // The vault, but for the hole in it
        for (const float s : {-1.0f, 1.0f}) {
            all.push_back({{s * 5.0f, 7.4f, 0.0f}, {3.8f, 0.9f, 7.0f}});
            all.push_back({{0.0f, 7.4f, s * 4.5f}, {1.4f, 0.9f, 3.2f}});
        }
        for (int i = 0; i < cave::kSteps; ++i) {
            const cave::Step s = cave::step(i);
            all.push_back({{0.0f, 0.5f * (s.top + cave::kFoot), 0.5f * (s.z - cave::kInside)}, {i + 1 == cave::kSteps ? 6.6f : 3.2f, 0.5f * (s.top - cave::kFoot), 0.5f * (s.z + cave::kInside)}});
        }
        return all;
    }();
    return kAll;
}

std::span<const Solid> wreckSolids() { // meshWreck
    static const std::vector<Solid> kAll = [] {
        std::vector<Solid> all{{{0.0f, -0.4f, 0.0f}, {1.5f, 0.70f, 7.0f}}}; // her bottom
        const auto side = [&](float s, float z0, float z1, float x0, float x1, float top) {
            const float turn = std::atan2(x1 - x0, z1 - z0);
            all.push_back({{s * 0.5f * (x0 + x1), 0.5f * top - 0.5f, 0.5f * (z0 + z1)}, {0.13f, 0.5f * top + 0.5f, 0.5f * std::hypot(z1 - z0, x1 - x0)}, s * turn});
        };
        for (const float s : {-1.0f, 1.0f}) {
            side(s, -7.2f, -4.0f, 1.55f, 2.10f, 2.9f);
            if (s < 0.0f) side(s, -4.0f, 1.2f, 2.10f, 2.25f, 1.9f); // broken open on the other side
            else side(s, -4.0f, -1.6f, 2.10f, 2.25f, 1.9f);
            side(s, 2.2f, 4.6f, 2.20f, 1.55f, 2.0f), side(s, 4.6f, 7.0f, 1.55f, 0.25f, 2.3f);
        }
        all.push_back({{0.0f, 1.0f, -7.25f}, {1.55f, 1.9f, 0.13f}});  // stern
        all.push_back({{0.0f, 2.72f, -5.7f}, {1.75f, 0.09f, 1.55f}}); // what is left of the deck over the cabin
        all.push_back({{0.0f, 1.2f, 1.4f}, {0.20f, 1.6f, 0.20f}});    // the foot of the mast
        return all;
    }();
    return kAll;
}

} // namespace ocean
