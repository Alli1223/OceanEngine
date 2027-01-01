#include "engine/homestead/Showcase.hpp"

#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <optional>
#include <array>
#include <cmath>

namespace ocean {

std::optional<Landing> findLanding(const WorldGenerator& world, const Island& island) {
    std::optional<Landing> best;
    float least = 1e9f;
    for (int i = 0; i < 64; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 64.0f;
        const glm::vec2 sea{std::sin(a), std::cos(a)}, along{sea.y, -sea.x};
        float r = 1.5f * island.radius + 30.0f; // in from the sea, to the top of the beach
        while (r > 0.2f * island.radius && world.height(island.center + sea * r) < 0.9f) r -= 1.0f;
        const glm::vec2 root = island.center + sea * r;
        if (r <= 0.2f * island.radius || world.height(root) > 1.4f) continue;
        const auto deep = [&](float s) {
            for (const float side : {-11.3f, -6.3f, -2.8f, 2.8f, 6.3f, 11.3f})
                if (world.height(root + sea * s + along * side) > -5.0f) return false;
            return true;
        };
        int shore = 1;
        while (shore < 16 && !(deep(4.0f * static_cast<float>(shore)) && deep(4.0f * static_cast<float>(shore) + 12.0f) && deep(4.0f * static_cast<float>(shore) + 24.0f))) ++shore;
        if (shore == 16 || world.height(root + sea * (4.0f * static_cast<float>(shore + 7))) < -15.0f) continue;
        for (float in = 16.0f; in < 46.0f; in += 5.0f)
            for (const float side : {-14.0f, 0.0f, 12.0f}) {
                const glm::vec2 office = root - sea * in + along * side;
                if (roomToSettle(world, island, office, a) != Obstacle::None) continue;
                const float slope = 1.0f - world.normal(office, 4.0f).y;
                const float cost = static_cast<float>(shore) * 4.0f + in + 260.0f * slope + 12.0f * std::max(2.2f - world.height(office), 0.0f);
                if (cost < least) least = cost, best = Landing{office, a, root, sea, shore + 7};
            }
    }
    return best;
}

std::optional<std::pair<Island, Landing>> nearestLanding(const WorldGenerator& world, glm::vec2 from, float reach) {
    std::vector<Island> islands;
    world.islandsInBox(from - reach, from + reach, islands);
    std::ranges::sort(islands, {}, [&](const Island& i) { return glm::length(i.center - from) - i.radius; });
    for (const Island& island : islands)
        if (claimable(world, island))
            if (const auto landing = findLanding(world, island)) return std::pair{island, *landing};
    return std::nullopt;
}

int showPaths(Homesteads& lands, const Island& island, glm::vec2 from, float yaw) {
    int count = 0;
    float side = -9.0f;
    for (const char* what : {"stepping-stones", "flagstones", "gravel-trail", "gravel-path", "plank-trail", "boardwalk"}) {
        const float half = buildables()[buildableIndex(what)].half.y;
        float way = yaw;
        glm::vec2 end = from + side * glm::vec2(std::cos(yaw), -std::sin(yaw));
        for (int i = 0; i < 9; ++i) {
            way = yaw + 0.75f * std::sin(0.8f * static_cast<float>(i));
            const glm::vec2 step = half * glm::vec2(std::sin(way), std::cos(way));
            count += lands.put(island.cellX, island.cellZ, what, end + step, way) != 0;
            end += 2.0f * step;
        }
        side += 3.4f;
    }
    return count;
}

int showQuay(Homesteads& lands, const Island& island, const Landing& at) {
    const glm::vec2 along{at.sea.y, -at.sea.x};
    int count = 0;
    for (const float side : {1.0f, -1.0f})
        for (int out = 0; out < 2; ++out)
            for (int i = 0; i < 5; ++i) {
                const bool steps = i == 3 && out == 1;
                const glm::vec2 p = at.root + at.sea * (4.0f * static_cast<float>(out) + 5.0f) + along * (side * (kPierHalf + 2.0f + 4.0f * static_cast<float>(i)));
                count += lands.put(island.cellX, island.cellZ, std::string(side > 0.0f ? "stone-quay" : "wooden-quay") + (steps ? "-steps" : ""), p, at.yaw) != 0;
            }
    return count;
}

bool showHomestead(Homesteads& lands, const WorldGenerator& world, const Island& island, const Landing& at, bool all) {
    if (!lands.settle(island, at.office, at.yaw)) return false;
    const auto put = [&](std::string_view what, glm::vec2 p, float yaw) { return lands.put(island.cellX, island.cellZ, what, p, yaw); };
    for (int i = 0; i < at.sections; ++i)
        if (!put("pier", at.root + at.sea * (4.0f * static_cast<float>(i) + 1.0f), at.yaw)) return false;
    if (!all) return true;
    const glm::vec2 along{at.sea.y, -at.sea.x};
    const auto on = [&](float right, float out) { return at.office + along * right + at.sea * out; }; // as seen from the office
    // Round about, wherever there is room
    const auto some = [&](std::string_view what, float right, float out, float turned) {
        for (const float more : {0.0f, 3.0f, -3.0f, 6.0f, -6.0f, 10.0f})
            for (const float back : {0.0f, -4.0f, 4.0f, -8.0f})
                if (put(what, on(right + more, out + back), at.yaw + turned)) return true;
        return false;
    };
    some("house:settler's cabin", -13.0f, 1.0f, 0.3f);
    some("house:cottage", -12.0f, -13.0f, 0.4f);
    some("house:smithy", 20.0f, -4.0f, -0.4f);
    some("house:bakery", 12.0f, -16.0f, 0.2f);
    some("house:windmill", -26.0f, -8.0f, 0.3f);
    some("nursery", 6.0f, -12.0f, 0.0f);
    some("saw-bench", 11.0f, 3.0f, -0.5f);
    some("bandstand", 4.0f, 19.0f, 0.0f);
    for (const auto& [what, right, out] : {std::tuple("vegetable-patch", -4.0f, -8.0f), {"beehive", 1.0f, -9.0f}, {"campfire", -4.5f, 9.0f}, {"bench", -4.5f, 12.0f}, {"cherry", -7.0f, 5.0f}, {"flower-bed", -2.9f, 4.8f}, {"well", -7.0f, -6.0f}, {"fish-rack", 14.0f, 9.0f}})
        some(what, right, out, what == std::string_view("bench") ? glm::pi<float>() : 0.0f);
    // Fields, side by side, with everything at another age
    const auto land = [&]() -> const Homestead& { return *homesteadAt(lands.lands(), island.cellX, island.cellZ); };
    const Buildable& field = buildables()[buildableIndex("field")];
    const auto corner = [&]() -> std::optional<glm::vec2> {
        for (float ring = 12.0f; ring < 46.0f; ring += 4.0f)
            for (float a = 0.0f; a < 6.28f; a += 0.3f) {
                const glm::vec2 p{ring * std::cos(a), ring * std::sin(a)};
                float low = 1e9f, high = -1e9f;
                bool fits = true;
                for (int i = 0; i < 8 && fits; ++i) {
                    const glm::vec2 q = on(p.x + 4.0f * static_cast<float>(i % 4), p.y - 3.0f * static_cast<float>(i / 4));
                    const float y = world.height(q);
                    low = std::min(low, y), high = std::max(high, y);
                    fits = roomFor(land(), world, island, field, {{q.x, y, q.y}, at.yaw}) == Obstacle::None;
                }
                if (fits && high - low < 1.6f) return p;
            }
        return std::nullopt;
    }();
    if (corner) {
        for (int i = 0; i < 8; ++i) {
            const glm::vec2 p = *corner + glm::vec2(4.0f * static_cast<float>(i % 4), -3.0f * static_cast<float>(i / 4));
            const uint16_t id = put("field", on(p.x, p.y), at.yaw);
            constexpr std::array<const char*, 8> kCrops{"wheat", "carrots", "cabbages", "sunflowers", "tomatoes", "peppers", "pumpkins", "tea"};
            if (id && i != 5) lands.plant(island.cellX, island.cellZ, id, kCrops[static_cast<size_t>(i)], i == 1 ? 0.10f : i == 2 ? 0.55f : 1.0f, i % 2 ? 0.0f : 1.0f);
        }
        for (const auto& [what, right, out] : {std::tuple("rain-barrel", -2.7f, -1.5f), {"scarecrow", 14.6f, -1.5f}, {"hand-cart", 6.0f, 3.2f}}) put(what, on(corner->x + right, corner->y + out), at.yaw);
    }
    const auto pen = [&](const char* what, float right, float out, std::initializer_list<std::tuple<const char*, float, float>> who) {
        bool there = false;
        for (const float in : {0.0f, -9.0f, -18.0f, -27.0f})
            for (const float aside : {0.0f, 9.0f, 18.0f, -9.0f, 27.0f}) there = there || some(what, right + std::copysign(aside, right * aside), out + in, 0.0f);
        if (!there) return;
        const uint16_t id = homesteadAt(lands.lands(), island.cellX, island.cellZ)->pieces.back().id;
        for (const auto& [kind, grown, fed] : who) lands.keep(island.cellX, island.cellZ, id, kind, grown, fed);
    };
    pen("hen-run", -21.0f, 8.0f, {{"hen", 1.0f, 0.8f}, {"hen", 1.0f, 0.8f}, {"hen", 0.4f, 0.8f}, {"hen", 0.1f, 0.8f}});
    pen("paddock", 24.0f, 9.0f, {{"goat", 1.0f, 0.6f}, {"sheep", 1.0f, 0.6f}, {"cow", 0.6f, 0.6f}, {"sheep", 0.1f, 0.6f}});
    const glm::vec2 door = on(-1.0f, 5.4f), way = at.root - door;
    const float far = glm::length(way);
    for (float s = 1.5f; s < far; s += 3.1f) put("stone-path", door + way * (s / far), std::atan2(way.x, way.y));
    for (int i = 1; i < at.sections; i += 3) put("lamp-post", at.root + at.sea * (4.0f * static_cast<float>(i)) + along * 1.05f, at.yaw + glm::half_pi<float>());
    for (const auto& [item, count] : {std::pair("timber", 42), {"stone", 26}, {"iron", 7}, {"fruit-crate", 5}, {"rum-keg", 3}, {"carrot-crate", 2}, {"cabbage-crate", 2}, {"wheat-sheaf", 3}, {"sunflower-pail", 2}, {"tomato-crate", 2}, {"pumpkin-crate", 3}}) lands.stock(island.cellX, island.cellZ, item, count);
    lands.stage(island.cellX, island.cellZ, TownStage::Village); // what stands there takes one
    return world.edits().built(island.id()) != nullptr;
}

} // namespace ocean
