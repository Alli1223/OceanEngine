#include "engine/world/IslandFeatures.hpp"
#include "engine/world/IslandType.hpp"

namespace ocean {

IslandType tropicalIsland() {
    using K = PropKind;
    using G = FloraGroup;
    using H = Habitat;
    IslandType t;
    t.id = "tropical";
    t.name = "Tropical";
    t.warmth = 1.0f;
    t.names = {"Parrot", "Coconut", "Turtle", "Mango", "Sunburnt", "Palm", "Rum", "Coral", "Monkey's", "Golden"};

    t.terrain.peak = {16.0f, 48.0f};
    t.terrain.beachWidth = {13.0f, 24.0f};
    t.terrain.ridges = 0.65f;
    t.terrain.cliffs = 0.15f;

    t.flora = {
        // Trees
        {.name = "coast palms", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::Palm0, 1}, {K::Palm1, 1.2f}, {K::Palm2, 0.6f}},
         .spacing = 5.5f, .density = 0.6f, .height = {1.0f, 4.0f}, .patchiness = 0.6f, .patchSize = 40.0f, .leansSeaward = true},
        {.name = "canopy", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Kapok, 0.8f}, {K::JungleTree, 2.0f}, {K::Palm2, 0.5f}},
         .spacing = 5.2f, .density = 0.8f, .height = {2.2f, 1000.0f}, .minFlatness = 0.68f, .scale = {0.75f, 1.3f}, .sink = 0.15f},
        {.name = "understorey", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Banana, 1.4f}, {K::Palm1, 0.3f}},
         .spacing = 4.4f, .density = 0.35f, .height = {2.0f, 40.0f}, .patchiness = 0.5f},
        {.name = "bamboo", .group = G::Tree, .habitat = H::Edge, .variants = {{K::Bamboo}},
         .spacing = 3.2f, .density = 0.75f, .height = {2.5f, 30.0f}, .patchiness = 1.0f, .patchSize = 38.0f},
        {.name = "mangroves", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::Mangrove}},
         .spacing = 4.0f, .density = 0.8f, .height = {-0.7f, 0.5f}, .patchiness = 1.0f, .patchSize = 70.0f, .sink = 0.0f},
        {.name = "lone trees", .group = G::Tree, .habitat = H::Open, .variants = {{K::Palm0, 1}, {K::JungleTree, 0.7f}},
         .spacing = 14.0f, .density = 0.35f, .height = {2.5f, 1000.0f}},
        // Undergrowth
        {.name = "bushes", .habitat = H::Anywhere, .variants = {{K::Bush0, 1}, {K::Bush1, 1}, {K::FlowerBush, 0.6f}},
         .spacing = 3.4f, .density = 0.4f, .height = {1.6f, 1000.0f}, .scale = {0.7f, 1.4f}, .patchiness = 0.7f, .sink = 0.15f},
        {.name = "ferns", .habitat = H::Forest, .variants = {{K::Fern}}, .spacing = 1.9f, .density = 0.5f, .height = {1.8f, 1000.0f},
         .scale = {0.8f, 1.6f}, .patchiness = 0.4f, .sink = 0.0f},
        {.name = "agaves", .habitat = H::Open, .variants = {{K::Agave}}, .spacing = 5.0f, .density = 0.25f, .height = {1.4f, 20.0f},
         .patchiness = 0.8f},
        {.name = "grass", .habitat = H::Anywhere, .variants = {{K::Grass, 10}, {K::TallGrass, 0.8f}, {K::Flowers, 0.7f}},
         .spacing = 1.1f, .density = 0.8f, .height = {1.25f, 1000.0f}, .minFlatness = 0.72f, .scale = {0.75f, 1.35f}, .sink = 0.03f,
         .slopeAlign = 0.6f},
        {.name = "fallen logs", .habitat = H::Forest, .variants = {{K::Log}}, .spacing = 12.0f, .density = 0.3f, .slopeAlign = 1.0f},
        // Rocks and driftwood
        {.name = "rocks", .group = G::Rock, .habitat = H::Steep, .variants = {{K::Rock0, 1.4f}, {K::Rock1, 1}, {K::Boulder, 0.25f}},
         .spacing = 6.0f, .density = 0.8f, .height = {-3.5f, 1000.0f}, .minFlatness = 0.0f, .scale = {0.4f, 1.6f}, .sink = 0.2f, .slopeAlign = 0.8f},
        {.name = "driftwood", .group = G::Rock, .variants = {{K::Driftwood}}, .spacing = 14.0f, .density = 0.25f, .height = {0.5f, 1.3f},
         .slopeAlign = 1.0f},
        // Sea floor
        {.name = "coral reef", .group = G::Marine, .variants = {{K::Coral0, 1.2f}, {K::Coral1, 1}}, .spacing = 1.9f, .density = 0.75f,
         .height = {-7.0f, -1.6f}, .scale = {0.7f, 1.7f}, .patchiness = 0.9f, .patchSize = 28.0f},
        {.name = "sea grass", .group = G::Marine, .variants = {{K::Seagrass}}, .spacing = 1.5f, .density = 0.6f, .height = {-6.0f, -1.2f},
         .scale = {0.8f, 1.5f}, .patchiness = 0.9f, .patchSize = 40.0f},
    };

    t.wildlife = {
        {.name = "seagulls", .kind = K::Seagull, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {1, 3},
         .groupSize = {5, 12}, .range = 26.0f, .speed = 8.0f, .altitude = {18.0f, 34.0f}, .wingRate = 9.0f, .needsPlants = false,
         .viewDistance = 600.0f},
        {.name = "parrots", .kind = K::Parrot, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {2, 4},
         .groupSize = {3, 7}, .habitat = Habitat::Forest, .range = 20.0f, .speed = 7.0f, .altitude = {15.0f, 21.0f}, .wingRate = 17.0f,
         .viewDistance = 450.0f},
        {.name = "butterflies", .kind = K::Butterfly, .behaviour = Behaviour::Hover, .active = ActiveTime::Day, .groups = {14, 24},
         .groupSize = {2, 5}, .habitat = Habitat::Open, .range = 3.5f, .altitude = {0.4f, 1.6f}, .scale = {0.9f, 1.5f}, .wingRate = 16.0f,
         .viewDistance = 90.0f},
        {.name = "fireflies", .kind = K::Firefly, .behaviour = Behaviour::Hover, .active = ActiveTime::Night, .groups = {24, 40},
         .groupSize = {4, 9}, .range = 5.0f, .altitude = {0.4f, 2.4f}, .viewDistance = 130.0f},
        {.name = "reef fish", .kind = K::Fish, .behaviour = Behaviour::School, .groups = {8, 14}, .groupSize = {10, 24},
         .height = {-7.0f, -1.8f}, .range = 4.0f, .speed = 1.6f, .altitude = {0.7f, 1.3f}, .scale = {0.7f, 1.4f}, .needsPlants = false,
         .viewDistance = 140.0f},
        {.name = "sea turtles", .kind = K::Turtle, .behaviour = Behaviour::Breathe, .groups = {4, 7}, .groupSize = {1, 3},
         .height = {-9.0f, -2.4f}, .range = 8.0f, .speed = 0.7f, .altitude = {0.9f, 1.8f}, .scale = {0.9f, 1.4f}, .wingRate = 2.2f,
         .needsPlants = false, .viewDistance = 140.0f},
        {.name = "dolphins", .kind = K::Dolphin, .behaviour = Behaviour::Leap, .active = ActiveTime::Day, .groups = {1, 2},
         .groupSize = {3, 6}, .height = {-60.0f, -9.0f}, .range = 45.0f, .speed = 5.5f, .needsPlants = false, .viewDistance = 500.0f},
        {.name = "manta rays", .kind = K::Manta, .behaviour = Behaviour::School, .groups = {1, 3}, .groupSize = {1, 3},
         .height = {-16.0f, -5.0f}, .range = 15.0f, .speed = 1.5f, .altitude = {1.6f, 3.2f}, .scale = {0.8f, 1.25f}, .wingRate = 1.5f,
         .needsPlants = false, .viewDistance = 200.0f},
        {.name = "nesting turtles", .kind = K::Turtle, .behaviour = Behaviour::Walk, .active = ActiveTime::Night, .groups = {1, 3}, .groupSize = {1, 3},
         .height = {0.35f, 1.5f}, .range = 7.0f, .speed = 0.16f, .scale = {0.95f, 1.35f}, .wingRate = 2.4f, .lift = 0.12f,
         .needsPlants = false, .viewDistance = 120.0f},
        {.name = "crabs", .kind = K::Crab, .behaviour = Behaviour::Walk, .groups = {8, 14}, .groupSize = {2, 5}, .height = {0.4f, 1.15f},
         .range = 3.0f, .speed = 0.35f, .scale = {0.8f, 1.5f}, .sideways = true, .needsPlants = false, .viewDistance = 70.0f},
    };

    t.village.landmarks = {K::BeachBar, K::TradingPost, K::BarberHut, K::NetLoft, K::BoatShed};
    t.village.houses = {{K::Hut, 1.1f}, {K::StiltHouse, 1.2f}, {K::Longhouse, 0.8f}, {K::WhiteHouse, 1.2f}, {K::BeachHouse, 1.1f}, {K::TallHut, 1.1f}, {K::BoatShed, 0.2f}, {K::NetLoft, 0.3f}, {K::BeachBar, 0.1f}};
    t.village.market = {K::FishStall, K::MarketStall};
    t.village.gardens = {K::FlowerBed, K::FlowerBed, K::Vegetables};
    t.village.centrepiece = K::Campfire;
    t.village.campfire = false; // it is the centrepiece
    t.village.clutter = {K::Barrels, K::FishRack, K::Torch, K::Laundry};

    t.features = {
        {.name = "stone heads", .chance = 0.3f, .build = buildStatues},
        {.name = "castaway camp", .chance = 0.35f, .build = buildCamp, .wild = true},
        {.name = "lighthouse", .chance = 0.15f, .build = buildLighthouse},
    };
    return t;
}

} // namespace ocean
