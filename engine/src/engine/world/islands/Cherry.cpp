#include "engine/world/IslandFeatures.hpp"
#include "engine/world/IslandType.hpp"

namespace ocean {

// Terraced hills of cedar, bamboo and cherry trees in blossom, with houses of paper, rice and koi.
IslandType cherryIsland() {
    using K = PropKind;
    using G = FloraGroup;
    using H = Habitat;
    IslandType t;
    t.id = "cherry";
    t.name = "Cherry blossom";
    t.weight = 0.7f;
    t.warmth = 0.45f;
    t.air = Air::Petals;
    t.names = {"Blossom", "Lotus", "Bamboo", "Crane", "Koi", "Paper Lantern", "Jade", "Petal", "Teacup", "Silk"};

    t.terrain.peak = {18.0f, 42.0f};
    t.terrain.beachWidth = {10.0f, 18.0f};
    t.terrain.ridges = 0.1f;
    t.terrain.roughness = 0.18f;
    t.terrain.coastWarp = 0.36f;
    t.terrain.cliffs = 0.22f;
    t.terrain.bays = {1, 3};
    t.terrain.coves = {1, 3};
    t.terrain.peninsulas = {0, 2};
    t.terrain.islets = {1, 5};
    t.terrain.terraces = 3.4f;

    t.ground.sand = {0.56f, 0.49f, 0.39f};
    t.ground.grassDark = {0.070f, 0.165f, 0.042f};
    t.ground.grassLight = {0.170f, 0.285f, 0.072f};
    t.ground.forestFloor = {0.105f, 0.150f, 0.052f}; // moss
    t.ground.bare = {0.34f, 0.29f, 0.21f};
    t.ground.rock = {0.27f, 0.265f, 0.25f};
    t.ground.seabed = {0.37f, 0.36f, 0.29f};

    t.woods = 0.40f;
    t.flora = {
        // Bamboo, cedars and cherries each have their own part of the woods
        {.name = "bamboo groves", .group = G::Tree, .habitat = H::Forest, .variants = {{K::TallBamboo}}, .spacing = 2.3f, .density = 0.92f, .height = {2.3f, 1000.0f}, .minFlatness = 0.62f, .scale = {0.75f, 1.15f}, .patchiness = 1.0f, .patchSize = 46.0f, .rarity = 0.06f, .sink = 0.1f},
        {.name = "cedar woods", .group = G::Tree, .habitat = H::Forest, .variants = {{K::Cedar, 3}, {K::Pine, 0.8f}, {K::RedMaple, 0.5f}}, .spacing = 5.4f, .density = 0.92f, .height = {2.4f, 1000.0f}, .minFlatness = 0.62f, .scale = {0.62f, 1.15f}, .patchiness = 1.0f, .patchSize = 58.0f,
         .outside = {"bamboo groves"}, .sink = 0.2f},
        {.name = "cherry groves", .group = G::Tree, .habitat = H::Forest, .variants = {{K::CherryTree, 5}, {K::WeepingCherry, 1.0f}, {K::RedMaple, 0.6f}, {K::Pine, 0.3f}}, .spacing = 7.0f, .density = 0.85f, .height = {2.0f, 1000.0f}, .minFlatness = 0.70f, .scale = {0.75f, 1.25f},
         .outside = {"bamboo groves", "cedar woods"}, .sink = 0.2f},
        {.name = "lone cherry trees", .group = G::Tree, .habitat = H::Open, .variants = {{K::CherryTree, 3}, {K::WeepingCherry, 0.8f}, {K::Pine, 0.8f}, {K::RedMaple, 0.9f}}, .spacing = 13.0f, .density = 0.45f, .height = {2.2f, 1000.0f}, .scale = {0.8f, 1.25f}, .sink = 0.2f},
        {.name = "shore pines", .group = G::Tree, .habitat = H::Anywhere, .variants = {{K::Pine}}, .spacing = 12.0f, .density = 0.35f, .height = {1.6f, 4.0f}, .scale = {0.5f, 0.85f}, .patchiness = 0.6f, .leansSeaward = true},
        {.name = "azaleas", .habitat = H::Anywhere, .variants = {{K::FlowerBush, 1.0f}, {K::Hydrangea, 1.2f}, {K::Bush1, 0.8f}}, .spacing = 4.4f, .density = 0.42f, .height = {1.8f, 1000.0f}, .scale = {0.5f, 0.95f}, .patchiness = 0.6f, .sink = 0.15f},
        {.name = "cedar ferns", .habitat = H::Forest, .variants = {{K::Fern, 4}, {K::Bush0, 0.5f}, {K::Hydrangea, 0.25f}, {K::Mushrooms, 0.2f}}, .spacing = 1.7f, .density = 0.62f, .height = {2.0f, 1000.0f}, .scale = {0.7f, 1.35f}, .patchiness = 0.9f, .within = "cedar woods", .sink = 0.0f},
        {.name = "blossom ferns", .habitat = H::Forest, .variants = {{K::Fern}}, .spacing = 2.4f, .density = 0.34f, .height = {2.0f, 1000.0f}, .scale = {0.6f, 1.1f}, .patchiness = 0.5f, .sink = 0.0f},
        {.name = "blossom meadow", .habitat = H::Anywhere, .variants = {{K::Grass, 10}, {K::Flowers, 1.3f}, {K::TallGrass, 0.5f}}, .spacing = 1.1f, .density = 0.72f, .height = {1.35f, 1000.0f}, .minFlatness = 0.7f, .scale = {0.6f, 1.1f},
         .sink = 0.03f, .slopeAlign = 0.6f},
        {.name = "blossom reeds", .habitat = H::Anywhere, .variants = {{K::Reeds}}, .spacing = 1.5f, .density = 0.8f, .height = {-0.35f, 0.7f}, .patchiness = 1.0f, .patchSize = 45.0f, .sink = 0.0f},
        {.name = "blossom rocks", .group = G::Rock, .habitat = H::Steep, .variants = {{K::Rock0, 1.4f}, {K::Rock1, 1}, {K::Boulder, 0.4f}}, .spacing = 6.0f, .density = 0.9f, .height = {-4.0f, 1000.0f}, .minFlatness = 0.0f, .scale = {0.4f, 1.4f},
         .sink = 0.2f, .slopeAlign = 0.8f},
        {.name = "blossom sea grass", .group = G::Marine, .variants = {{K::Seagrass, 2}, {K::Kelp, 0.7f}}, .spacing = 1.6f, .density = 0.6f, .height = {-7.0f, -1.4f}, .patchiness = 0.9f, .patchSize = 30.0f},
    };

    t.wildlife = {
        {.name = "seagulls", .kind = K::Seagull, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {1, 3}, .groupSize = {4, 9}, .range = 24.0f, .speed = 8.0f, .altitude = {16.0f, 28.0f}, .wingRate = 9.0f, .needsPlants = false,
         .viewDistance = 600.0f},
        {.name = "songbirds", .kind = K::Songbird, .behaviour = Behaviour::Circle, .active = ActiveTime::Day, .groups = {4, 7}, .groupSize = {5, 12}, .habitat = Habitat::Edge, .range = 13.0f, .speed = 7.0f, .altitude = {9.0f, 15.0f}, .wingRate = 24.0f,
         .viewDistance = 220.0f},
        {.name = "butterflies", .kind = K::Butterfly, .behaviour = Behaviour::Hover, .active = ActiveTime::Day, .groups = {14, 24}, .groupSize = {2, 5}, .habitat = Habitat::Open, .range = 3.5f, .altitude = {0.4f, 1.5f}, .scale = {0.8f, 1.3f}, .wingRate = 16.0f,
         .viewDistance = 90.0f},
        {.name = "fireflies", .kind = K::Firefly, .behaviour = Behaviour::Hover, .active = ActiveTime::Night, .groups = {24, 40}, .groupSize = {4, 9}, .habitat = Habitat::Edge, .range = 5.0f, .altitude = {0.4f, 2.4f}, .viewDistance = 130.0f},
        {.name = "cranes", .kind = K::Crane, .behaviour = Behaviour::Walk, .active = ActiveTime::Day, .groups = {2, 4}, .groupSize = {2, 3}, .height = {1.4f, 1000.0f}, .habitat = Habitat::Open, .range = 9.0f, .speed = 0.5f, .scale = {0.85f, 1.05f}, .viewDistance = 300.0f},
        {.name = "deer", .kind = K::Deer, .behaviour = Behaviour::Walk, .groups = {3, 5}, .groupSize = {2, 4}, .height = {2.0f, 1000.0f}, .habitat = Habitat::Edge, .range = 11.0f, .speed = 0.8f, .scale = {0.7f, 0.95f}, .viewDistance = 350.0f},
        {.name = "rabbits", .kind = K::Rabbit, .behaviour = Behaviour::Walk, .groups = {4, 8}, .groupSize = {2, 4}, .height = {1.8f, 1000.0f}, .habitat = Habitat::Open, .range = 6.0f, .speed = 1.7f, .bounce = 0.13f, .viewDistance = 110.0f},
        {.name = "sea bream", .kind = K::Fish, .behaviour = Behaviour::School, .groups = {5, 9}, .groupSize = {10, 22}, .height = {-8.0f, -1.9f}, .range = 4.0f, .speed = 1.6f, .altitude = {0.7f, 1.4f}, .needsPlants = false, .viewDistance = 140.0f},
        {.name = "sea turtles", .kind = K::Turtle, .behaviour = Behaviour::Breathe, .groups = {0, 2}, .groupSize = {1, 2}, .height = {-9.0f, -2.4f}, .range = 8.0f, .speed = 0.7f, .altitude = {0.9f, 1.8f}, .scale = {0.9f, 1.3f}, .wingRate = 2.2f,
         .needsPlants = false, .viewDistance = 140.0f},
    };

    t.village.landmarks = {K::Ryokan, K::MerchantHouse, K::HairHouse, K::ScrollShop, K::SilkHouse, K::TeaHouse};
    t.village.houses = {{K::PaperHouse, 1.8f}, {K::Machiya, 1.5f}, {K::Minka, 1.0f}, {K::TeaHouse, 0.5f}, {K::SilkHouse, 0.3f}};
    t.village.market = {K::WoodenStall, K::WoodenFishStall};
    t.village.gardens = {K::FlowerBed, K::ZenGarden, K::Vegetables};
    t.village.centrepiece = K::RoofedWell;
    t.village.campfire = false;
    t.village.streetLight = K::StoneLantern;
    t.village.clutter = {K::Barrels, K::WoodPile, K::Laundry};
    t.village.pole = K::BambooPole;
    t.village.strings = {K::LanternLine, K::LanternLine};
    t.village.gate = K::Torii;

    t.features = {
        {.name = "rice paddies", .chance = 0.65f, .build = buildRicePaddies}, // first: they need the most room
        {.name = "pagoda", .chance = 0.8f, .build = buildPagoda},
        {.name = "koi pond", .chance = 1.0f, .build = buildKoiPond},
        {.name = "gate by the sea", .chance = 0.85f, .build = buildTorii},
    };
    return t;
}

} // namespace ocean
