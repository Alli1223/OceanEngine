#include "engine/world/IslandFeatures.hpp"
#include "engine/world/IslandType.hpp"

namespace ocean {

IslandType temperateIsland() {
    using K = PropKind;
    using G = FloraGroup;
    using H = Habitat;
    IslandType t;
    t.id = "temperate";
    t.name = "Temperate";
    t.warmth = 0.0f;
    t.names = {"Heather", "Raven", "Oak", "Foxglove", "Bramble", "Mossy", "Thistle", "Owl's", "Birch", "Grey"};

    t.terrain.peak = {14.0f, 42.0f};
    t.terrain.beachWidth = {9.0f, 16.0f};
    t.terrain.ridges = 0.35f;
    t.terrain.roughness = 0.8f;
    t.terrain.coastWarp = 0.4f;
    t.terrain.cliffs = 0.42f;
    t.terrain.cliffHeight = {6.0f, 13.0f};
    t.terrain.bays = {1, 4};
    t.terrain.coves = {1, 3};
    t.terrain.peninsulas = {1, 3};
    t.terrain.islets = {1, 4};

    t.ground.sand = {0.42f, 0.38f, 0.31f};
    t.ground.grassDark = {0.075f, 0.13f, 0.04f};
    t.ground.grassLight = {0.16f, 0.20f, 0.075f};
    t.ground.forestFloor = {0.12f, 0.09f, 0.05f};
    t.ground.bare = {0.25f, 0.21f, 0.15f};
    t.ground.rock = {0.24f, 0.24f, 0.24f};
    t.ground.seabed = {0.31f, 0.31f, 0.26f};

    t.flora = {
        // Trees: broadleaved woods low down, conifers on the heights, with stands of their own
        {.name = "broadleaved woods", .group = G::Tree, .habitat = H::Forest,
         .variants = {{K::Oak, 1.6f}, {K::Beech, 1.3f}, {K::Birch, 0.7f}, {K::Maple, 0.35f}}, .spacing = 6.0f, .density = 0.72f,
         .height = {2.2f, 17.0f}, .minFlatness = 0.7f, .scale = {0.75f, 1.25f}, .patchiness = 0.45f, .patchSize = 70.0f, .sink = 0.15f},
        {.name = "conifers", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Spruce, 1.6f}, {K::Fir, 1.1f}, {K::Pine, 0.6f}},
         .spacing = 4.8f, .density = 0.85f, .height = {5.0f, 1000.0f}, .minFlatness = 0.65f, .scale = {0.7f, 1.3f}, .patchiness = 0.55f,
         .patchSize = 60.0f, .sink = 0.15f},
        {.name = "coast pines", .group = G::Tree, .habitat = H::Edge, .variants = {{K::Pine, 2}, {K::Fir, 0.5f}}, .spacing = 7.0f,
         .density = 0.5f, .height = {2.0f, 1000.0f}, .scale = {0.65f, 1.1f}},
        {.name = "birch stands", .group = G::Tree, .habitat = H::Edge, .variants = {{K::Birch, 3}, {K::Maple, 0.5f}}, .spacing = 4.6f,
         .density = 0.7f, .height = {2.0f, 25.0f}, .scale = {0.7f, 1.15f}, .patchiness = 0.9f, .patchSize = 35.0f},
        {.name = "saplings", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Fir, 1}, {K::Birch, 0.5f}}, .spacing = 5.0f,
         .density = 0.3f, .height = {2.2f, 1000.0f}, .scale = {0.2f, 0.5f}},
        {.name = "dead trees", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::DeadTree}}, .spacing = 17.0f, .density = 0.2f,
         .height = {2.0f, 1000.0f}, .scale = {0.8f, 1.4f}},
        {.name = "lone trees", .group = G::Tree, .habitat = H::Open, .variants = {{K::Oak, 1}, {K::Pine, 0.7f}, {K::Maple, 0.4f}},
         .spacing = 18.0f, .density = 0.35f, .height = {2.5f, 1000.0f}, .scale = {0.8f, 1.2f}},
        // Undergrowth
        {.name = "bushes", .habitat = H::Edge, .variants = {{K::Bush0, 1}, {K::Bush1, 1}, {K::FlowerBush, 0.35f}}, .spacing = 3.2f,
         .density = 0.55f, .height = {1.8f, 1000.0f}, .scale = {0.6f, 1.3f}, .patchiness = 0.3f, .sink = 0.15f},
        {.name = "ferns", .habitat = H::Forest, .variants = {{K::Fern}}, .spacing = 2.0f, .density = 0.42f, .height = {2.0f, 1000.0f},
         .scale = {0.7f, 1.3f}, .patchiness = 0.6f, .sink = 0.0f},
        {.name = "heather", .habitat = H::Open, .variants = {{K::Heather}}, .spacing = 1.0f, .density = 0.7f, .height = {5.0f, 1000.0f},
         .minFlatness = 0.65f, .scale = {0.8f, 1.5f}, .patchiness = 0.9f, .patchSize = 30.0f, .slopeAlign = 0.8f},
        {.name = "meadow", .habitat = H::Anywhere, .variants = {{K::Grass, 9}, {K::TallGrass, 1.4f}, {K::Flowers, 1.0f}}, .spacing = 1.1f,
         .density = 0.8f, .height = {1.35f, 1000.0f}, .minFlatness = 0.7f, .scale = {0.7f, 1.3f}, .sink = 0.03f, .slopeAlign = 0.6f},
        {.name = "reeds", .habitat = H::Anywhere, .variants = {{K::Reeds}}, .spacing = 1.4f, .density = 0.85f, .height = {-0.35f, 0.7f},
         .patchiness = 1.0f, .patchSize = 45.0f, .sink = 0.0f},
        {.name = "mushrooms", .habitat = H::Forest, .variants = {{K::Mushrooms}}, .spacing = 5.0f, .density = 0.3f,
         .height = {2.0f, 1000.0f}, .scale = {0.8f, 1.7f}},
        {.name = "logs and stumps", .habitat = H::Forest, .variants = {{K::Log, 1}, {K::Stump, 1}}, .spacing = 9.0f, .density = 0.3f,
         .height = {2.0f, 1000.0f}, .slopeAlign = 1.0f},
        // Rocks and driftwood
        {.name = "rocks", .group = G::Rock, .habitat = H::Steep, .variants = {{K::Rock0, 1.5f}, {K::Rock1, 1}, {K::Boulder, 0.45f}},
         .spacing = 5.5f, .density = 1.0f, .height = {-4.5f, 1000.0f}, .minFlatness = 0.0f, .scale = {0.4f, 1.7f}, .sink = 0.2f, .slopeAlign = 0.8f},
        {.name = "driftwood", .group = G::Rock, .variants = {{K::Driftwood}}, .spacing = 12.0f, .density = 0.3f, .height = {0.5f, 1.3f},
         .slopeAlign = 1.0f},
        // Sea floor
        {.name = "kelp", .group = G::Marine, .variants = {{K::Kelp}}, .spacing = 1.7f, .density = 0.75f, .height = {-9.0f, -2.6f},
         .scale = {0.7f, 1.25f}, .patchiness = 0.9f, .patchSize = 35.0f},
        {.name = "sea grass", .group = G::Marine, .variants = {{K::Seagrass}}, .spacing = 1.5f, .density = 0.6f, .height = {-5.0f, -1.2f},
         .scale = {0.8f, 1.4f}, .patchiness = 0.9f, .patchSize = 30.0f},
    };

    t.wildlife = {
        {.name = "seagulls", .kind = K::Seagull, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {2, 4},
         .groupSize = {5, 12}, .range = 26.0f, .speed = 8.0f, .altitude = {16.0f, 32.0f}, .wingRate = 9.0f, .needsPlants = false,
         .viewDistance = 600.0f},
        {.name = "songbirds", .kind = K::Songbird, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {3, 6},
         .groupSize = {6, 14}, .habitat = Habitat::Edge, .range = 13.0f, .speed = 7.0f, .altitude = {11.0f, 18.0f}, .wingRate = 24.0f,
         .viewDistance = 220.0f},
        {.name = "butterflies", .kind = K::Butterfly, .behaviour = Behaviour::Hover, .active = ActiveTime::Day, .groups = {10, 20},
         .groupSize = {2, 5}, .habitat = Habitat::Open, .range = 3.5f, .altitude = {0.4f, 1.4f}, .scale = {0.7f, 1.2f}, .wingRate = 16.0f,
         .viewDistance = 90.0f},
        {.name = "fireflies", .kind = K::Firefly, .behaviour = Behaviour::Hover, .active = ActiveTime::Night, .groups = {12, 24},
         .groupSize = {4, 9}, .habitat = Habitat::Edge, .range = 5.0f, .altitude = {0.4f, 2.2f}, .viewDistance = 130.0f},
        {.name = "deer", .kind = K::Deer, .behaviour = Behaviour::Walk, .groups = {3, 6}, .groupSize = {2, 5}, .height = {2.0f, 1000.0f},
         .habitat = Habitat::Edge, .range = 14.0f, .speed = 0.9f, .scale = {0.8f, 1.15f}, .viewDistance = 350.0f},
        {.name = "sheep", .kind = K::Sheep, .behaviour = Behaviour::Walk, .groups = {1, 3}, .groupSize = {5, 11}, .height = {2.0f, 1000.0f},
         .habitat = Habitat::Open, .range = 12.0f, .speed = 0.5f, .viewDistance = 350.0f},
        {.name = "rabbits", .kind = K::Rabbit, .behaviour = Behaviour::Walk, .groups = {6, 12}, .groupSize = {2, 4}, .height = {1.8f, 1000.0f},
         .habitat = Habitat::Open, .range = 6.0f, .speed = 1.7f, .bounce = 0.13f, .viewDistance = 110.0f},
        {.name = "herring", .kind = K::Fish, .behaviour = Behaviour::School, .groups = {5, 9}, .groupSize = {14, 28},
         .height = {-9.0f, -2.0f}, .range = 4.0f, .speed = 1.7f, .altitude = {0.7f, 1.5f}, .needsPlants = false, .viewDistance = 140.0f},
        {.name = "dolphins", .kind = K::Dolphin, .behaviour = Behaviour::Leap, .active = ActiveTime::Day, .groups = {0, 1},
         .groupSize = {3, 6}, .height = {-60.0f, -9.0f}, .range = 45.0f, .speed = 5.5f, .needsPlants = false, .viewDistance = 500.0f},
    };

    t.village.landmarks = {K::Tavern, K::GeneralStore, K::BarberShop, K::StoneCottage, K::Windmill, K::Smithy, K::Bookshop, K::WeaversHouse};
    t.village.houses = {{K::Cottage, 1.3f}, {K::House, 1.2f}, {K::LogCabin, 1.0f}, {K::Farmhouse, 0.9f}, {K::CaptainsHouse, 0.7f}, {K::NetLoft, 0.5f}, {K::WeaversHouse, 0.3f}, {K::Bookshop, 0.2f}, {K::Smithy, 0.15f}, {K::StoneCottage, 0.2f}, {K::Tavern, 0.12f}, {K::BoatShed, 0.2f}};
    t.village.market = {K::MarketStall, K::Cart, K::FishStall};
    t.village.gardens = {K::FlowerBed, K::FlowerBed, K::Vegetables};
    t.village.centrepiece = K::Well;
    t.village.campfire = false;
    t.village.clutter = {K::Barrels, K::WoodPile, K::Laundry, K::Fence, K::FishRack};

    t.features = {
        {.name = "lighthouse", .chance = 0.4f, .build = buildLighthouse},
        {.name = "stone circle", .chance = 0.35f, .build = buildStoneCircle},
        {.name = "camp", .chance = 0.35f, .build = buildCamp, .wild = true},
        {.name = "beehives", .chance = 0.9f, .build = buildBeehives},
        {.name = "rock pools", .chance = 0.85f, .build = buildRockPools},
    };
    return t;
}

} // namespace ocean
