#include "engine/boats/types/BargeLayout.hpp"

#include <cmath>

namespace ocean {

// A Dutch sailing barge, as long as the galleon: an iron hull that shrugs off knocks, a wide hold,
// a home for the crew aft, and a single sail, so that one to three people manage her.
// See BargeLayout.hpp for her rooms.
BoatType barge() {
    using namespace barge_layout;
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = "barge";
    b.id = "barge";
    b.name = "Dutch barge";
    b.about = "Broad, flat and homely, with a cosy cabin. In no hurry.";
    b.hull.fullness = 0.16f; // flat-bottomed
    // width: half the beam at the height of the main deck
    const auto section = [&](float z, float width, float keel, float rim) { b.hull.sections.push_back({z, width * std::pow((rim - keel) / (kMain - keel), b.hull.fullness), keel, rim}); };
    section(-15.0f, 2.05f, -0.2f, 3.45f);
    section(-14.5f, 2.65f, -0.7f, 3.42f);
    section(-13.4f, 3.20f, -1.3f, 3.36f);
    section(-11.5f, 3.65f, -1.7f, 3.28f);
    section(-8.0f, 3.90f, -1.8f, 3.18f);
    section(-3.10f, 4.00f, -1.8f, 3.12f);
    section(-2.60f, 4.00f, -1.8f, 2.06f);
    section(2.0f, 4.05f, -1.8f, 2.00f);
    section(8.0f, 3.95f, -1.8f, 2.12f);
    section(11.3f, 3.60f, -1.7f, 2.36f);
    section(13.4f, 2.85f, -1.3f, 2.62f);
    section(14.9f, 1.85f, -0.6f, 2.88f);
    b.hull.sections.push_back({15.8f, 0.95f, 0.5f, 3.08f});
    b.hull.sections.push_back({16.2f, 0.10f, 1.3f, 3.18f});
    addPlan(b, plan());

    b.centreOfMass = -0.75f;
    b.rollDamping = 1.3f;
    b.topSpeed = 8.6f;
    b.acceleration = 0.62f;
    b.turnRate = 0.25f;
    b.wheelSpeed = 0.6f;
    b.heel = 0.06f;
    b.toughness = 2.2f;

    // --- The wheelhouse, with a door on either side
    constexpr float kMiddle = 0.5f * (kHouseAft + kHouseFore), kLong = 0.5f * (kHouseFore - kHouseAft), kDoorFore = kHouseDoor + 0.45f;
    for (const float z : {kHouseAft, kHouseFore}) addPost(b, {0.0f, kAftDeck, z}, kHouseHigh, {kHouseHalf, 0.06f});
    for (const float side : {1.0f, -1.0f}) addPost(b, {side * kHouseHalf, kAftDeck, 0.5f * (kDoorFore + kHouseFore)}, kHouseHigh, {0.06f, 0.5f * (kHouseFore - kDoorFore)});
    b.solids.push_back({{0.0f, kAftDeck + kHouseHigh + 0.08f, kMiddle}, {kHouseHalf + 0.2f, 0.08f, kLong + 0.2f}}); // roof
    b.solids.push_back({{0.0f, kMain + 0.5f * kHatchHigh, 0.5f * (kHatchAft + kHatchFore)}, {kHatchHalf, 0.5f * kHatchHigh, 0.5f * (kHatchFore - kHatchAft)}});
    addPost(b, {0.0f, kHold, kMast}, 18.0f, {0.27f, 0.27f});
    addPost(b, {0.0f, kAftDeck, kWheelZ}, 1.2f, {0.32f, 0.14f});
    addPost(b, {0.0f, kMain, kWindlassZ}, 1.0f, {0.38f, 0.38f});
    addPost(b, {0.0f, kMain, kPumpZ}, 0.9f, {0.2f, 0.24f});
    addPost(b, {1.9f, kAftDeck, -5.4f}, 0.42f, {0.65f, 0.95f}); // skylights
    addPost(b, {-1.9f, kAftDeck, -5.4f}, 0.42f, {0.65f, 0.95f});
    addPost(b, {kStove.x, kAftDeck, kStove.y}, 1.4f, {0.12f, 0.12f}); // stovepipe
    b.furnishings = furnishings();

    for (const auto& [side, z] : {std::pair(1.0f, 0.4f), std::pair(1.0f, 3.2f), std::pair(1.0f, 5.9f), std::pair(-1.0f, 0.2f), std::pair(-1.0f, 2.8f), std::pair(-1.0f, 5.2f)})
        b.leakSites.push_back(leakInSide(b.hull, z, kHold + 0.85f, side));
    b.flood = {.zMin = kBreak + 0.05f, .zMax = kCrew - 0.05f, .floor = kHold, .depth = 1.15f, .seconds = 380.0f, .buckets = 26.0f, .pumpSeconds = 45.0f, .settle = 0.85f};

    // One big gaff sail
    b.sails = {{.mast = {0.0f, 4.5f, kMast}, .hoistSpeed = 0.2f, .turnSpeed = 0.55f, .boom = 9.6f, .sheet = {0.0f, kAftDeck + 0.9f, kBreak - 0.45f}}};
    b.hawse = {-1.45f, 1.55f, 15.0f};
    b.raiseSpeed = 2.4f;
    for (const float z : {-11.5f, 10.4f})
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.05f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {
        {StationKind::Helm, {0.0f, kAftDeck, kWheelZ - 0.75f}, 0.0f, 0},
        {StationKind::Sail, {1.25f, kMain, kMast - 0.35f}, 0.0f, 0},
        {StationKind::Sail, {-1.25f, kMain, kMast - 0.35f}, 0.0f, 0},
        {StationKind::Anchor, {0.0f, kMain, kWindlassZ - 0.75f}, 0.0f, 0},
        {StationKind::Anchor, {0.0f, kMain, kWindlassZ + 0.75f}, 3.14159f, 0},
        {StationKind::Pump, {0.0f, kMain, kPumpZ - 0.72f}, 0.0f, 0},
    };
    addBoardingLadders(b, -0.95f, kMain);
    addCrowsNest(b, {.floor = {0.0f, 15.6f, kMast}, .radius = 0.85f, .rail = 0.85f, .mast = 0.12f, .shrouds = {-0.55f, 0.0f, 0.55f}});
    b.trade = 0.8f; // what she is made for
    for (const float y : {0.0f, 0.45f}) // goods on the hatch boards
        for (const float z : {2.0f, 2.75f, 3.5f})
            for (const float x : {-1.65f, -0.90f, -0.15f, 0.60f})
                if (y == 0.0f || z == 2.75f) b.cargo.push_back({x, kMain + kHatchHigh + y, z});
    b.spawns = {{1.5f, kMain, -1.9f}, {-1.5f, kMain, -1.9f}, {2.9f, kMain, 0.9f}, {-2.9f, kMain, 0.9f}, {2.9f, kMain, 3.0f}, {-2.9f, kMain, 3.0f}, {1.8f, kMain, 6.4f}, {-1.8f, kMain, 6.4f}};

    b.parts = {
        {K::BargeHull},
        {K::BargeInterior},
        {K::ShipWheel, M::Wheel, {0.0f, kAftDeck + 1.05f, kWheelZ}, 0, 0.0f, 1.15f},
        {K::BargeRudder, M::Rudder, {0.0f, 0.0f, -15.12f}},
        {K::Capstan, M::Capstan, {0.0f, kMain, kWindlassZ}, 0, 0.0f, 1.05f},
        {K::BilgePump, M::Fixed, {0.0f, kMain, kPumpZ}},
        {K::PumpHandle, M::Pump, {0.0f, kMain + 0.98f, kPumpZ + 0.10f}},
        {K::Anchor, M::Anchor, b.hawse, 0, 0.0f, 1.2f},
        {K::BargePennant, M::Flag, {0.0f, 19.4f, kMast}},
        {K::BargeBoom, M::Boom, b.sails[0].mast},
        {K::BargeFurled, M::BoomFurled, b.sails[0].mast},
        {K::BargeSail, M::BoomSail, b.sails[0].mast},
        {K::ChimneySmoke, M::Fixed, {kStove.x, kAftDeck + 1.65f, kStove.y}, 0, 0.0f, 0.32f},
    };
    addCompass(b, kAftDeck, kWheelZ);
    addCrewBoard(b, {0.0f, kMain, kMast - 0.34f}, 3.14159f);
    addManifest(b, {0.0f, kMain, kMast + 0.36f}, 0.0f); // on the other side of the mast: beside it they trim the sail
    b.stockpile = {.food = 64, .wood = 24};
    addBell(b, {0.0f, kAftDeck, kBreak - 0.32f});

    b.lanterns = {{0.0f, 4.55f, -14.95f}, {1.98f, 4.05f, -7.0f}, {-1.98f, 4.05f, -7.0f}, {0.0f, 3.9f, kMast + 0.45f}};
    b.cabinLights = {
        {{0.0f, 1.86f, -12.9f}, 1.5f}, {{-1.7f, 1.86f, -9.9f}, 1.1f, 5.0f}, {{2.55f, 1.86f, -9.8f}, 1.0f, 4.5f}, // stateroom, bathroom, study
        {{1.9f, 1.80f, -6.4f}, 1.7f, 7.0f}, {{-1.9f, 1.80f, -6.3f}, 1.5f}, {{0.0f, 1.86f, -4.0f}, 0.9f},      // living room, galley
        {{0.0f, 0.62f, -1.7f}, 2.2f, 6.5f}, {{0.0f, 0.62f, 2.6f}, 2.2f, 8.0f}, {{0.0f, 0.62f, 7.2f}, 1.8f, 7.0f},   // hold
        {{0.0f, 0.62f, 10.4f}, 1.5f}, // crew
    };
    b.rooms = {{kStern - 0.2f, kBreak, kSaloon - 0.1f, kAftDeck - 0.08f}, {kPit - 0.1f, kCrewEnd, -1.75f, kMain - 0.08f}};
    return b;
}

} // namespace ocean
