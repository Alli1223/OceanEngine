#include "engine/world/IslandFeatures.hpp"
#include "engine/world/IslandType.hpp"

namespace ocean {

// The north: snowfields and dark spruces, ice on the water, and lights in the sky at night.
IslandType snowyIsland() {
    using K = PropKind;
    using G = FloraGroup;
    using H = Habitat;
    IslandType t;
    t.id = "snowy";
    t.name = "Snowy";
    t.weight = 0.7f;
    t.warmth = 0.0f;
    t.snow = true;
    t.air = Air::Snow;
    t.names = {"Frost", "Penguin", "Icicle", "Mitten", "Snowdrift", "Polar", "Shivering", "White", "Aurora", "Sleigh"};

    t.terrain.peak = {20.0f, 52.0f};
    t.terrain.beachWidth = {9.0f, 17.0f};
    t.terrain.ridges = 0.7f;
    t.terrain.roughness = 0.6f;
    t.terrain.coastWarp = 0.42f;
    t.terrain.cliffs = 0.38f;
    t.terrain.cliffHeight = {5.0f, 12.0f};
    t.terrain.bays = {1, 4};
    t.terrain.coves = {1, 2};
    t.terrain.peninsulas = {1, 3};
    t.terrain.islets = {1, 5};

    t.ground.sand = {0.46f, 0.50f, 0.56f};
    t.ground.grassDark = {0.60f, 0.67f, 0.79f}; // snow, in the shade and in the sun
    t.ground.grassLight = {0.80f, 0.84f, 0.90f};
    t.ground.forestFloor = {0.50f, 0.56f, 0.66f};
    t.ground.bare = {0.44f, 0.47f, 0.52f}; // trodden
    t.ground.rock = {0.165f, 0.185f, 0.215f};
    t.ground.seabed = {0.26f, 0.32f, 0.36f};

    t.flora = {
        {.name = "northern forest", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Spruce, 2.2f}, {K::Fir, 1.4f}, {K::Pine, 0.3f}}, .spacing = 5.2f, .density = 0.80f,
         .height = {2.2f, 1000.0f}, .minFlatness = 0.66f, .scale = {0.65f, 1.25f}, .patchiness = 0.3f, .patchSize = 60.0f, .sink = 0.15f},
        {.name = "northern edge", .group = G::Tree, .habitat = H::Edge, .variants = {{K::Fir, 2}, {K::Spruce, 0.7f}}, .spacing = 7.0f, .density = 0.5f, .height = {2.0f, 1000.0f}, .scale = {0.45f, 1.0f}},
        {.name = "northern saplings", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::Fir}}, .spacing = 6.5f, .density = 0.25f, .height = {2.0f, 1000.0f}, .scale = {0.18f, 0.45f}, .patchiness = 0.6f},
        {.name = "northern dead trees", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::DeadTree}}, .spacing = 16.0f, .density = 0.25f, .height = {2.0f, 1000.0f}, .scale = {0.7f, 1.2f}},
        {.name = "frozen bushes", .habitat = H::Edge, .variants = {{K::Bush1, 1}, {K::Bush0, 0.6f}}, .spacing = 5.0f, .density = 0.30f, .height = {1.9f, 1000.0f}, .scale = {0.5f, 0.9f}, .sink = 0.2f},
        {.name = "winter heather", .habitat = H::Open, .variants = {{K::Heather, 1}, {K::TallGrass, 0.5f}}, .spacing = 2.2f, .density = 0.32f, .height = {1.6f, 1000.0f}, .minFlatness = 0.7f, .scale = {0.6f, 1.0f}, .patchiness = 0.95f, .patchSize = 16.0f, .slopeAlign = 0.8f},
        {.name = "northern logs", .habitat = H::Forest, .variants = {{K::Log, 1}, {K::Stump, 1.4f}}, .spacing = 10.0f, .density = 0.3f, .height = {2.0f, 1000.0f}, .slopeAlign = 1.0f},
        {.name = "northern rocks", .group = G::Rock, .habitat = H::Steep, .variants = {{K::Rock0, 1.4f}, {K::Rock1, 1}, {K::Boulder, 0.6f}}, .spacing = 5.6f, .density = 1.0f, .height = {-4.0f, 1000.0f}, .minFlatness = 0.0f,
         .scale = {0.4f, 1.7f}, .sink = 0.2f, .slopeAlign = 0.8f},
        {.name = "northern driftwood", .group = G::Rock, .variants = {{K::Driftwood}}, .spacing = 14.0f, .density = 0.25f, .height = {0.5f, 1.3f}, .slopeAlign = 1.0f},
        {.name = "ice floes", .group = G::Marine, .variants = {{K::IceFloe}}, .spacing = 6.5f, .density = 0.55f, .height = {-3.0f, -0.75f}, .minFlatness = 0.0f, .scale = {0.55f, 1.45f}, .patchiness = 0.75f, .patchSize = 45.0f, .sink = 0.0f, .afloat = true},
        {.name = "northern kelp", .group = G::Marine, .variants = {{K::Kelp}}, .spacing = 1.9f, .density = 0.65f, .height = {-9.0f, -3.0f}, .scale = {0.7f, 1.2f}, .patchiness = 0.9f, .patchSize = 35.0f},
    };

    t.wildlife = {
        {.name = "penguins", .kind = K::Penguin, .behaviour = Behaviour::Walk, .groups = {4, 7}, .groupSize = {5, 12}, .height = {0.45f, 3.2f}, .range = 7.0f, .speed = 0.45f, .scale = {0.85f, 1.2f}, .bounce = 0.025f,
         .needsPlants = false, .viewDistance = 240.0f},
        {.name = "seals", .kind = K::Seal, .behaviour = Behaviour::Walk, .groups = {3, 5}, .groupSize = {2, 5}, .height = {0.35f, 1.5f}, .range = 5.0f, .speed = 0.16f, .scale = {0.85f, 1.25f}, .bounce = 0.05f,
         .needsPlants = false, .viewDistance = 280.0f},
        {.name = "seagulls", .kind = K::Seagull, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {2, 4}, .groupSize = {4, 10}, .range = 26.0f, .speed = 8.0f, .altitude = {16.0f, 30.0f}, .wingRate = 9.0f,
         .needsPlants = false, .viewDistance = 600.0f},
        {.name = "deer", .kind = K::Deer, .behaviour = Behaviour::Walk, .groups = {2, 4}, .groupSize = {2, 5}, .height = {2.0f, 1000.0f}, .habitat = Habitat::Edge, .range = 14.0f, .speed = 0.9f, .scale = {0.85f, 1.2f}, .viewDistance = 350.0f},
        {.name = "rabbits", .kind = K::Rabbit, .behaviour = Behaviour::Walk, .groups = {3, 7}, .groupSize = {2, 3}, .height = {1.8f, 1000.0f}, .habitat = Habitat::Open, .range = 6.0f, .speed = 1.7f, .bounce = 0.13f, .viewDistance = 110.0f},
        {.name = "herring", .kind = K::Fish, .behaviour = Behaviour::School, .groups = {5, 9}, .groupSize = {14, 28}, .height = {-9.0f, -2.0f}, .range = 4.0f, .speed = 1.7f, .altitude = {0.7f, 1.5f}, .needsPlants = false, .viewDistance = 140.0f},
        {.name = "dolphins", .kind = K::Dolphin, .behaviour = Behaviour::Leap, .active = ActiveTime::Day, .groups = {0, 1}, .groupSize = {3, 6}, .height = {-60.0f, -9.0f}, .range = 45.0f, .speed = 5.5f, .needsPlants = false, .viewDistance = 500.0f},
    };

    t.village.landmarks = {K::Tavern, K::GeneralStore, K::BarberShop, K::WeaversHouse, K::Smithy, K::NetLoft};
    t.village.houses = {{K::LogCabin, 2.4f}, {K::Farmhouse, 0.9f}, {K::Longhouse, 0.6f}, {K::Cottage, 0.6f}, {K::NetLoft, 0.3f}, {K::CaptainsHouse, 0.4f}, {K::BoatShed, 0.2f}};
    t.village.market = {K::MarketStall, K::Cart, K::FishStall};
    t.village.gardens = {K::WoodPile, K::Fence};
    t.village.centrepiece = K::Campfire;
    t.village.campfire = false;
    t.village.clutter = {K::Barrels, K::WoodPile, K::FishRack, K::WoodPile};

    t.features = {
        {.name = "snowmen", .chance = 0.95f, .build = buildSnowmen},
        {.name = "northern lighthouse", .chance = 0.4f, .build = buildLighthouse},
        {.name = "northern stones", .chance = 0.3f, .build = buildStoneCircle},
        {.name = "winter camp", .chance = 0.45f, .build = buildCamp, .wild = true},
    };
    return t;
}

} // namespace ocean
