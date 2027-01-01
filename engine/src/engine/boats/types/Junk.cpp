#include "engine/boats/types/JunkLayout.hpp"

#include <cmath>

namespace ocean {

// A Chinese junk: three masts with battened sails that swing about them, a high painted stern with
// the captain's cabin behind a round door, and a pavilion over the helm. See JunkLayout.hpp for her rooms.
BoatType junk() {
    using namespace junk_layout;
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = "junk";
    b.id = "junk";
    b.name = "Chinese junk";
    b.about = "Battened sails and a high stern, for long voyages.";
    b.hull.fullness = 0.22f;
    // width: half the beam at the height of the main deck
    const auto section = [&](float z, float width, float keel, float rim) { b.hull.sections.push_back({z, width * std::pow((rim - keel) / (kMain - keel), b.hull.fullness), keel, rim}); };
    b.hull.sections = {{-12.6f, 2.95f, 0.1f, 6.05f}, {-12.0f, 3.15f, -0.4f, 5.85f}};
    section(-10.5f, 2.85f, -1.2f, 5.50f);
    section(-8.0f, 3.20f, -1.8f, 5.10f);
    section(-4.90f, 3.42f, -2.0f, 4.85f);
    section(-4.40f, 3.45f, -2.0f, 2.80f);
    section(-1.0f, 3.52f, -2.1f, 2.42f);
    section(3.5f, 3.42f, -2.0f, 2.45f);
    section(7.5f, 3.05f, -1.7f, 2.78f);
    section(8.1f, 2.95f, -1.6f, 3.10f);
    section(10.4f, 2.30f, -0.8f, 3.62f);
    b.hull.sections.push_back({12.0f, 2.28f, 0.3f, 4.25f});
    b.hull.sections.push_back({12.9f, 1.95f, 1.3f, 4.75f}); // she has a flat bow
    addPlan(b, plan());
    b.solids.push_back({{0.0f, 3.0f, 12.9f}, {1.95f, 1.75f, 0.09f}});

    b.centreOfMass = -0.85f;
    b.rollDamping = 1.2f;
    b.topSpeed = 9.6f;
    b.acceleration = 0.6f;
    b.turnRate = 0.30f;
    b.heel = 0.09f;
    b.toughness = 1.2f; // her bulkheads

    for (const float z : {kPavilionAft, kPavilionFore})
        for (const float side : {1.0f, -1.0f}) addPost(b, {side * kPavilionHalf, kPoop, z}, kEaves, {0.09f, 0.09f});
    addPost(b, {0.0f, kLower, kMainMast}, 17.0f, {0.24f, 0.24f});
    addPost(b, {0.0f, kFore, kForeMast + 0.05f}, 9.0f, {0.18f, 0.20f});
    addPost(b, {0.0f, kPoop, kMizzen}, 8.0f, {0.15f, 0.15f});
    addPost(b, {0.0f, kPoop, kWheelZ}, 1.2f, {0.32f, 0.14f});
    addPost(b, {0.0f, kFore, kWindlassZ}, 1.0f, {0.36f, 0.36f});
    addPost(b, {0.0f, kMain, kPumpZ}, 0.9f, {0.2f, 0.24f});
    addPost(b, {0.0f, kMain, 5.15f}, 0.32f, {1.25f, 0.95f}); // hatch of the hold
    b.furnishings = furnishings();

    for (const auto& [side, z] : {std::pair(1.0f, 4.2f), std::pair(1.0f, 5.9f), std::pair(-1.0f, 2.7f), std::pair(-1.0f, 3.5f), std::pair(-1.0f, 6.5f), std::pair(1.0f, 6.7f)})
        b.leakSites.push_back(leakInSide(b.hull, z, kLower + 0.85f, side));
    b.flood = {.zMin = kHold + 0.05f, .zMax = kHoldEnd - 0.05f, .floor = kLower, .depth = 1.2f, .seconds = 240.0f, .buckets = 20.0f, .pumpSeconds = 45.0f, .settle = 1.0f};

    // The sails are the same shape in three sizes (meshJunkSail)
    constexpr float kForeScale = 0.68f, kMizzenScale = 0.50f, kTackle = 4.95f;
    b.sails = {{.mast = {0.0f, 5.0f, kMainMast}, .share = 0.5f, .hoistSpeed = 0.26f, .turnSpeed = 0.65f, .boom = kTackle, .sheet = {0.0f, kPoop + 0.9f, kCabin - 0.05f}},
               {.mast = {0.0f, 4.75f, kForeMast}, .share = 0.3f, .hoistSpeed = 0.32f, .turnSpeed = 0.75f, .boom = kTackle * kForeScale, .sheet = {0.0f, kMain + 0.35f, 4.4f}},
               {.mast = {0.0f, 6.75f, kMizzen}, .share = 0.2f, .hoistSpeed = 0.36f, .turnSpeed = 0.8f, .boom = kTackle * kMizzenScale, .sheet = {0.0f, 6.15f, -12.5f}}};
    b.hawse = {-1.75f, 2.0f, 11.6f};
    b.raiseSpeed = 2.3f;
    for (const float z : {-9.6f, 9.3f})
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.05f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {
        {StationKind::Helm, {0.0f, kPoop, kWheelZ - 0.75f}, 0.0f, 0},
        {StationKind::Sail, {1.15f, kMain, kMainMast - 0.2f}, 0.0f, 0},
        {StationKind::Sail, {-1.15f, kMain, kMainMast - 0.2f}, 0.0f, 0},
        {StationKind::Sail, {1.05f, kFore, kForeMast + 0.1f}, 0.0f, 1},
        {StationKind::Sail, {-1.05f, kFore, kForeMast + 0.1f}, 0.0f, 1},
        {StationKind::Sail, {1.05f, kPoop, kMizzen + 0.1f}, 0.0f, 2},
        {StationKind::Sail, {-1.05f, kPoop, kMizzen + 0.1f}, 0.0f, 2},
        {StationKind::Anchor, {0.0f, kFore, kWindlassZ - 0.75f}, 0.0f, 0},
        {StationKind::Anchor, {0.0f, kFore, kWindlassZ + 0.75f}, 3.14159f, 0},
        {StationKind::Pump, {0.0f, kMain, kPumpZ - 0.72f}, 0.0f, 0},
    };
    addBoardingLadders(b, -1.65f, kMain);
    addCrowsNest(b, {.floor = {0.0f, 15.7f, kMainMast}, .radius = 0.80f, .rail = 0.85f, .mast = 0.12f, .shrouds = {-0.45f, 0.0f, 0.45f}});
    b.trade = 0.5f;
    for (const float y : {0.0f, 0.45f}) // goods on either side of the pump
        for (const float x : {1.3f, -1.3f, 2.05f, -2.05f})
            for (const float z : {2.85f, 3.60f})
                if (y == 0.0f || std::abs(x) < 2.0f) b.cargo.push_back({x, kMain + y, z});
    b.spawns = {{1.5f, kMain, -0.9f}, {-1.5f, kMain, -0.9f}, {2.2f, kMain, 0.9f}, {-2.2f, kMain, 0.9f}, {1.9f, kMain, 2.4f}, {-1.9f, kMain, 2.4f}, {1.6f, kMain, 3.5f}, {-1.6f, kMain, 3.5f}};

    b.parts = {
        {K::JunkHull},
        {K::JunkInterior},
        {K::ShipWheel, M::Wheel, {0.0f, kPoop + 1.05f, kWheelZ}, 0, 0.0f, 1.15f},
        {K::JunkRudder, M::Rudder, {0.0f, 0.0f, -12.68f}},
        {K::Capstan, M::Capstan, {0.0f, kFore, kWindlassZ}},
        {K::BilgePump, M::Fixed, {0.0f, kMain, kPumpZ}},
        {K::PumpHandle, M::Pump, {0.0f, kMain + 0.98f, kPumpZ + 0.10f}},
        {K::Anchor, M::Anchor, b.hawse, 0, 0.0f, 1.15f},
        {K::JunkPennant, M::Flag, {0.0f, 18.7f, kMainMast}},
        {K::JunkPennant, M::Flag, {0.0f, 13.75f, kForeMast + 0.55f}, 0, 0.0f, 0.65f},
        {K::JunkPennant, M::Flag, {0.0f, 13.0f, kMizzen - 0.25f}, 0, 0.0f, 0.55f},
    };
    for (const auto& [i, scale] : {std::pair(0u, 1.0f), std::pair(1u, kForeScale), std::pair(2u, kMizzenScale)}) {
        b.parts.push_back({K::JunkBoom, M::Boom, b.sails[i].mast, i, 0.0f, scale});
        b.parts.push_back({K::JunkFurled, M::BoomFurled, b.sails[i].mast, i, 0.0f, scale});
        b.parts.push_back({K::JunkSail, M::BoomSail, b.sails[i].mast, i, 0.0f, scale});
    }
    addCompass(b, kPoop, kWheelZ);
    addCrewBoard(b, {0.0f, kMain, kMainMast + 0.38f}, 0.0f); // before the mast: the hatch is behind it
    addManifest(b, {0.0f, kMain, kMainMast - 0.38f}, 3.14159f); // on the other side of the mast: beside it they trim the sail
    b.stockpile = {.food = 64, .wood = 24};
    addBell(b, {0.0f, kPoop, kCabin - 0.32f});

    // Paper lanterns: under the eaves, at the stern and beside the round door
    for (const float side : {1.0f, -1.0f}) {
        b.lanterns.push_back({side * 2.35f, kPoop + 1.95f, kPavilionFore + 0.6f});
        b.lanterns.push_back({side * 2.35f, kPoop + 1.95f, kPavilionAft - 0.6f});
        b.lanterns.push_back({side * 1.45f, kMain + 1.75f, kCabin + 0.38f});
    }
    b.lanterns.push_back({0.0f, 6.9f, -12.75f});
    b.cabinLights = {
        {{0.25f, 3.05f, -7.4f}, 1.7f}, {{0.0f, 3.05f, -10.6f}, 1.5f},                                    // cabin
        {{-0.1f, 0.72f, -6.8f}, 1.2f, 5.0f},                                                              // washroom
        {{-1.2f, 0.72f, -3.6f}, 1.3f}, {{1.1f, 0.72f, -0.4f}, 1.5f}, {{-1.0f, 0.72f, 1.0f}, 1.0f, 5.0f}, // crew, galley
        {{0.0f, 0.72f, 4.3f}, 1.9f, 7.0f},                                                                // hold
    };
    b.rooms = {{kStern - 0.2f, kCabin, kMain - 0.05f, kPoop - 0.08f}, {kWash, kHoldEnd, -2.1f, kMain - 0.08f}};
    return b;
}

} // namespace ocean
