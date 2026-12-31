#include "engine/world/IslandFeatures.hpp"
#include "engine/world/IslandType.hpp"

namespace ocean {

// A smoking mountain over black sand, green at its foot.
IslandType volcanicIsland() {
    using K = PropKind;
    using G = FloraGroup;
    using H = Habitat;
    IslandType t;
    t.id = "volcanic";
    t.name = "Volcanic";
    t.weight = 0.55f;
    t.warmth = 0.8f;
    t.air = Air::Ash;
    t.names = {"Cinder", "Ember", "Ashen", "Smoking", "Furnace", "Black Sand", "Sulphur", "Dragon's", "Grumbling", "Obsidian"};

    t.terrain.peak = {66.0f, 105.0f};
    t.terrain.beachWidth = {11.0f, 19.0f};
    t.terrain.ridges = 0.8f;
    t.terrain.roughness = 0.9f;
    t.terrain.coastWarp = 0.24f;
    t.terrain.cliffs = 0.30f;
    t.terrain.cliffHeight = {4.0f, 9.0f};
    t.terrain.bays = {1, 2};
    t.terrain.coves = {0, 1};
    t.terrain.peninsulas = {0, 2};
    t.terrain.islets = {1, 4};
    t.terrain.crater = 1.0f;

    t.ground.sand = {0.055f, 0.053f, 0.058f};
    t.ground.grassDark = {0.060f, 0.115f, 0.030f};
    t.ground.grassLight = {0.135f, 0.185f, 0.050f};
    t.ground.forestFloor = {0.075f, 0.062f, 0.045f};
    t.ground.bare = {0.062f, 0.052f, 0.052f};
    t.ground.rock = {0.078f, 0.066f, 0.066f};
    t.ground.seabed = {0.11f, 0.115f, 0.115f};

    constexpr float kGreen = 15.0f; // above this height hardly anything grows
    t.flora = {
        {.name = "black beach palms", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::Palm0, 1}, {K::Palm1, 1}}, .spacing = 7.0f, .density = 0.5f,
         .height = {1.0f, 4.5f}, .scale = {0.75f, 1.1f}, .patchiness = 0.75f, .patchSize = 45.0f, .leansSeaward = true},
        {.name = "volcano jungle", .group = G::Tree, .habitat = H::Forest, .variants = {{K::JungleTree, 2}, {K::Palm2, 0.6f}, {K::Kapok, 0.3f}}, .spacing = 5.6f, .density = 0.72f,
         .height = {2.2f, kGreen}, .minFlatness = 0.70f, .scale = {0.65f, 1.05f}, .sink = 0.15f},
        {.name = "scorched trees", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::DeadTree}}, .spacing = 9.0f, .density = 0.28f, .height = {11.0f, 34.0f}, .scale = {0.6f, 1.2f}, .patchiness = 0.5f},
        {.name = "lava bushes", .habitat = H::Anywhere, .variants = {{K::Bush0, 1}, {K::Bush1, 0.8f}, {K::FlowerBush, 0.5f}}, .spacing = 3.6f, .density = 0.36f,
         .height = {1.7f, kGreen + 3.0f}, .scale = {0.6f, 1.2f}, .patchiness = 0.7f, .sink = 0.15f},
        {.name = "volcano ferns", .habitat = H::Anywhere, .variants = {{K::Fern}}, .spacing = 2.0f, .density = 0.45f, .height = {1.8f, kGreen + 6.0f}, .scale = {0.8f, 1.6f}, .patchiness = 0.7f, .sink = 0.0f},
        {.name = "lava agaves", .habitat = H::Open, .variants = {{K::Agave}}, .spacing = 4.4f, .density = 0.32f, .height = {1.6f, 30.0f}, .patchiness = 0.7f},
        {.name = "volcano grass", .habitat = H::Anywhere, .variants = {{K::Grass, 10}, {K::TallGrass, 1.5f}, {K::Flowers, 0.5f}}, .spacing = 1.15f, .density = 0.75f,
         .height = {1.35f, kGreen}, .minFlatness = 0.72f, .scale = {0.7f, 1.3f}, .sink = 0.03f, .slopeAlign = 0.6f},
        {.name = "high tufts", .habitat = H::Anywhere, .variants = {{K::TallGrass, 1}, {K::Grass, 1}}, .spacing = 2.4f, .density = 0.35f, .height = {kGreen, 30.0f}, .minFlatness = 0.68f, .scale = {0.6f, 1.0f}, .patchiness = 0.9f, .slopeAlign = 0.7f},
        {.name = "basalt", .group = G::Rock, .habitat = H::Anywhere, .variants = {{K::Basalt}}, .spacing = 13.0f, .density = 0.30f, .height = {-1.5f, 1000.0f}, .minFlatness = 0.6f, .scale = {0.7f, 1.7f}, .patchiness = 0.85f, .patchSize = 40.0f, .sink = 0.1f},
        {.name = "volcanic rocks", .group = G::Rock, .habitat = H::Steep, .variants = {{K::Rock0, 1.2f}, {K::Rock1, 1}, {K::Boulder, 0.7f}}, .spacing = 5.2f, .density = 1.0f, .height = {-4.0f, 1000.0f},
         .minFlatness = 0.0f, .scale = {0.4f, 1.5f}, .sink = 0.2f, .slopeAlign = 0.8f},
        {.name = "black beach wood", .group = G::Rock, .variants = {{K::Driftwood}}, .spacing = 13.0f, .density = 0.3f, .height = {0.5f, 1.3f}, .slopeAlign = 1.0f},
        {.name = "lava reef", .group = G::Marine, .variants = {{K::Coral0, 1}, {K::Coral1, 1}}, .spacing = 2.6f, .density = 0.5f, .height = {-7.0f, -1.6f}, .scale = {0.7f, 1.3f}, .patchiness = 0.85f, .patchSize = 26.0f},
        {.name = "volcano weed", .group = G::Marine, .variants = {{K::Seagrass, 2}, {K::Kelp, 0.5f}}, .spacing = 1.9f, .density = 0.5f, .height = {-6.0f, -1.6f}, .patchiness = 0.9f, .patchSize = 30.0f},
    };

    t.wildlife = {
        {.name = "seagulls", .kind = K::Seagull, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {1, 3}, .groupSize = {4, 9}, .height = {0.5f, 9.0f}, .range = 24.0f, .speed = 8.0f,
         .altitude = {14.0f, 26.0f}, .wingRate = 9.0f, .needsPlants = false, .viewDistance = 600.0f},
        {.name = "parrots", .kind = K::Parrot, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {1, 3}, .groupSize = {3, 6}, .height = {2.0f, 12.0f}, .habitat = Habitat::Forest, .range = 18.0f, .speed = 7.0f,
         .altitude = {13.0f, 19.0f}, .wingRate = 17.0f, .viewDistance = 450.0f},
        {.name = "butterflies", .kind = K::Butterfly, .behaviour = Behaviour::Hover, .active = ActiveTime::Day, .groups = {6, 12}, .groupSize = {2, 5}, .height = {1.6f, 14.0f}, .habitat = Habitat::Open, .range = 3.5f,
         .altitude = {0.4f, 1.5f}, .wingRate = 16.0f, .viewDistance = 90.0f},
        {.name = "fireflies", .kind = K::Firefly, .behaviour = Behaviour::Hover, .active = ActiveTime::Night, .groups = {8, 16}, .groupSize = {4, 9}, .height = {1.6f, 14.0f}, .range = 5.0f, .altitude = {0.4f, 2.2f}, .viewDistance = 130.0f},
        {.name = "reef fish", .kind = K::Fish, .behaviour = Behaviour::School, .groups = {6, 11}, .groupSize = {10, 22}, .height = {-7.0f, -1.8f}, .range = 4.0f, .speed = 1.6f, .altitude = {0.7f, 1.3f},
         .scale = {0.7f, 1.4f}, .needsPlants = false, .viewDistance = 140.0f},
        {.name = "sea turtles", .kind = K::Turtle, .behaviour = Behaviour::Breathe, .groups = {1, 3}, .groupSize = {1, 2}, .height = {-9.0f, -2.4f}, .range = 8.0f, .speed = 0.7f, .altitude = {0.9f, 1.8f},
         .scale = {0.9f, 1.4f}, .wingRate = 2.2f, .needsPlants = false, .viewDistance = 140.0f},
        {.name = "crabs", .kind = K::Crab, .behaviour = Behaviour::Walk, .groups = {10, 16}, .groupSize = {2, 6}, .height = {0.4f, 1.15f}, .range = 3.0f, .speed = 0.35f, .scale = {0.9f, 1.7f}, .sideways = true,
         .needsPlants = false, .viewDistance = 70.0f},
    };

    t.village.landmarks = {K::BeachBar, K::Smithy, K::TradingPost, K::BarberHut, K::NetLoft};
    t.village.houses = {{K::BasaltHouse, 2.2f}, {K::TallHut, 0.7f}, {K::Longhouse, 0.5f}, {K::WhiteHouse, 0.5f}, {K::BoatShed, 0.2f}};
    t.village.market = {K::MarketStall, K::FishStall};
    t.village.gardens = {K::FlowerBed, K::Vegetables};
    t.village.centrepiece = K::Campfire;
    t.village.campfire = false;
    t.village.clutter = {K::Barrels, K::Torch, K::WoodPile, K::FishRack};

    t.features = {
        {.name = "volcano", .chance = 1.0f, .build = buildVolcano},
        {.name = "hot springs", .chance = 1.0f, .build = buildHotSprings},
        {.name = "stone heads", .chance = 0.35f, .build = buildStatues},
        {.name = "castaway camp", .chance = 0.35f, .build = buildCamp, .wild = true},
    };
    return t;
}

} // namespace ocean
