#pragma once

#include "engine/core/Hash.hpp"
#include "engine/world/Scatter.hpp"

#include <functional>
#include <optional>

// Things people put on islands: villages, docks and landmarks. A landmark is a
// function that places props through a LayoutContext; IslandType::features lists
// which ones an island type can have, and how often.
namespace ocean {

struct HouseType;

struct LightStyle {
    glm::vec3 color{1.0f, 0.62f, 0.3f};
    float radius = 13.0f, intensity = 4.5f, flicker = 0.12f, dayFactor = 0.0f;
};

struct LayoutContext {
    const WorldGenerator& world;
    const Island& island;
    IslandLayout& layout;
    Rng rng;

    float height(glm::vec2 p) const { return world.height(island, p); }
    float slope(glm::vec2 p) const { return 1.0f - world.normal(island, p, 1.0f).y; }

    // Local +Z faces along (sin yaw, cos yaw); yawFacing() converts a direction.
    void place(PropKind kind, glm::vec3 position, float yaw, float scale = 1.0f, float tint = 0.0f);
    void placeOnGround(PropKind kind, glm::vec2 p, float yaw, float scale = 1.0f, float sink = 0.05f);
    void lay(PropKind kind, glm::vec2 p, float yaw, glm::vec2 half, float lift); // flat on the ground, however that slopes; half: of what it covers
    void light(glm::vec3 position, const LightStyle& style = {});
    void lantern(glm::vec3 position, float yaw); // lamp post with its light
    void campfire(glm::vec2 p);
    // Walls, furniture, lamps and smoke of a house. Returns where people come out of its door.
    glm::vec2 house(const HouseType& type, glm::vec3 position, float yaw);
    // Something 8 m long along its +Z, strung between two points.
    void strung(PropKind kind, glm::vec3 from, glm::vec3 to);
    void clear(glm::vec2 p, float radius) { layout.clearings.emplace_back(p, radius); }
    bool isClear(glm::vec2 p, float radius) const;

    // Best of `tries` random points on the island; score returns a cost (lower is better), or nothing to reject.
    std::optional<glm::vec2> findSpot(int tries, const std::function<std::optional<float>(glm::vec2 p, float ground)>& score);
};

float yawFacing(glm::vec2 direction);

void buildVillage(LayoutContext& ctx, const VillageStyle& style); // Village.cpp

void buildLighthouse(LayoutContext& ctx);
void buildStoneCircle(LayoutContext& ctx);
void buildStatues(LayoutContext& ctx);
void buildCamp(LayoutContext& ctx);
void buildBeehives(LayoutContext& ctx);

// FarFeatures.cpp
void buildVolcano(LayoutContext& ctx); // the light, smoke and steam of one; the mountain is part of the terrain
void buildHotSprings(LayoutContext& ctx);
void buildSnowmen(LayoutContext& ctx);
void buildKoiPond(LayoutContext& ctx);
void buildRockPools(LayoutContext& ctx);
void buildTorii(LayoutContext& ctx);
void buildPagoda(LayoutContext& ctx);
void buildRicePaddies(LayoutContext& ctx); // RicePaddies.cpp

} // namespace ocean
