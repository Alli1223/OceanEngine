#include "engine/boats/BoatType.hpp"

namespace ocean {

// A small single-masted ship that one person can handle and a few can share.
BoatType sloop() {
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = "sloop";
    b.id = "sloop";
    b.name = "Sloop";
    b.about = "Small, nimble and easy to sail alone or with a friend.";
    b.hull.sections = {
        {-7.2f, 1.70f, -0.45f, 2.80f}, {-5.0f, 2.20f, -1.10f, 2.75f}, {-2.5f, 2.45f, -1.35f, 2.40f}, {0.0f, 2.50f, -1.40f, 2.20f},
        {2.5f, 2.30f, -1.35f, 2.25f},  {5.0f, 1.55f, -1.05f, 2.50f},  {6.8f, 0.65f, -0.45f, 2.85f},  {7.9f, 0.06f, 0.60f, 3.10f},
    };
    b.hull.fullness = 0.42f;

    constexpr float kDeck = 1.25f, kQuarter = 1.85f, kBreak = -3.2f;
    addHullSolids(b, {{-7.2f, kBreak, kQuarter}, {kBreak, 7.4f, kDeck}}, {{-2.0f, -0.9f}});
    b.solids.push_back({{0.0f, kDeck + 0.15f, kBreak + 0.2f}, {0.95f, 0.15f, 0.22f}}); // step up to the quarterdeck
    b.solids.push_back({{0.0f, 4.0f, 1.0f}, {0.17f, 3.0f, 0.17f}});                   // mast
    b.solids.push_back({{0.0f, kQuarter + 0.5f, -4.75f}, {0.3f, 0.5f, 0.12f}});       // wheel
    b.solids.push_back({{0.0f, kDeck + 0.45f, 4.1f}, {0.32f, 0.45f, 0.32f}});         // capstan

    b.sails = {{.mast = {0.0f, 8.6f, 1.25f}, .yardHalf = 3.5f, .brace = {b.hull.at(-4.6f).halfBeam - 0.05f, b.hull.at(-4.6f).rim, -4.6f}}};
    b.hawse = {-0.75f, 1.0f, 6.2f};

    for (const float z : {-3.9f, 2.4f})
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.04f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {
        {StationKind::Helm, {0.0f, kQuarter, -5.4f}, 0.0f, 0},
        {StationKind::Sail, {1.4f, kDeck, 0.3f}, 0.0f, 0}, // ropes on both sides
        {StationKind::Anchor, {0.0f, kDeck, 3.4f}, 0.0f, 0}, // two people can push the capstan
        {StationKind::Anchor, {0.0f, kDeck, 4.8f}, 3.14159f, 0},
        {StationKind::Sail, {-1.4f, kDeck, 0.3f}, 0.0f, 0},
    };
    for (const float side : {1.0f, -1.0f})
        b.ladders.push_back({{side * (b.hull.halfWidth(-1.45f, kDeck) + 0.42f), -1.6f, -1.45f}, kDeck, {-side, 0.0f}});
    addCrowsNest(b, {.floor = {0.0f, 9.5f, 1.0f}, .radius = 0.78f, .rail = 0.8f, .mast = 0.1f, .shrouds = {-0.9f, -0.15f, 0.6f}});
    // No room below: the water wells up through the deck
    for (const glm::vec2 p : {glm::vec2(1.0f, -2.6f), {1.0f, 0.9f}, {1.0f, 2.9f}, {1.0f, 4.7f}, {-1.0f, -2.6f}, {-1.0f, 1.2f}, {-1.0f, 4.5f}})
        b.leakSites.push_back({{p.x * (b.hull.halfWidth(p.y, kDeck) - 0.62f), kDeck + 0.005f, p.y}, {0.0f, 1.0f, 0.0f}});
    b.flood = {.zMin = kBreak, .zMax = 7.2f, .floor = kDeck, .depth = 0.36f, .seconds = 170.0f, .buckets = 14.0f, .settle = 0.75f};
    b.spawns = {{0.9f, kDeck, -1.4f}, {-0.9f, kDeck, -1.4f}, {1.1f, kDeck, -0.2f}, {-1.1f, kDeck, -0.2f},
                {1.2f, kDeck, 1.6f}, {-1.2f, kDeck, 1.6f}, {1.1f, kQuarter, -4.2f}, {-1.1f, kQuarter, -4.2f}};

    b.parts = {
        {K::SloopHull, M::Fixed},
        {K::ShipWheel, M::Wheel, {0.0f, kQuarter + 0.95f, -4.75f}},
        {K::Rudder, M::Rudder, {0.0f, 0.0f, -7.25f}},
        {K::Yard, M::Yard, b.sails[0].mast, 0},
        {K::SailCloth, M::SailCloth, b.sails[0].mast, 0},
        {K::Capstan, M::Capstan, {0.0f, kDeck, 4.1f}},
        {K::Anchor, M::Anchor, b.hawse},
        {K::ShipFlag, M::Flag, {0.0f, 13.3f, 1.0f}},
    };
    for (const float y : {0.0f, 0.45f})
        for (const float z : {1.95f, 2.70f})
            for (const float x : {0.55f, 1.30f}) b.cargo.push_back({x, kDeck + y, z});
    b.furnishings = {{Furniture::ChartStand, {1.45f, kQuarter, -5.95f}, -1.5707963f}, // to port of the helm, with one's back to the wheel
                     {Furniture::RodRack, {-1.50f, kQuarter, -5.75f}, 1.5707963f},
                     {Furniture::FishChest, {-1.40f, kDeck, 0.95f}, 1.5707963f},
                     {Furniture::StoreLocker, {-1.48f, kDeck, 2.75f}, 1.5707963f}};
    addCompass(b, kQuarter, -4.75f);
    addCrewBoard(b, {0.0f, kDeck, 0.50f}, 3.14159f); // at the mast, clear of its lantern
    addManifest(b, {0.0f, kDeck, 1.32f}, 0.0f); // on the other side of it
    b.stockpile = {.food = 40, .wood = 16};
    addBell(b, {-1.55f, kQuarter, -3.35f});
    b.lanterns = {{0.0f, 3.55f, -7.35f}, {0.0f, 3.1f, 0.72f}};
    return b;
}

} // namespace ocean
