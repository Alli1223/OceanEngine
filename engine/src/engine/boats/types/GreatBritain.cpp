#include "engine/boats/types/GreatBritainLayout.hpp"

#include <cmath>

#include <algorithm>
#include <string>

namespace ocean {

// Brunel's great iron steamship, with the four masts she carried on the run to Australia: three
// square-rigged, and a gaff sail on the aftermost. Three times as long as the galleon and with four
// decks from end to end. See GreatBritainLayout.hpp for her rooms, GreatBritainRooms.cpp for what is in them.
BoatType greatBritain() {
    using namespace great_britain_layout;
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = b.id = "great-britain";
    b.name = "SS Great Britain";
    b.about = "An iron giant, 98 metres long: staterooms, dining saloon, engine room and holds.";
    b.hull.fullness = 0.22f;
    // width: half the beam at the height of the weather deck
    const auto section = [&](float z, float width, float keel, float rim) { b.hull.sections.push_back({z, width * std::pow((rim - keel) / (kMain - keel), b.hull.fullness), keel, rim}); };
    section(-48.0f, 3.30f, 0.70f, 5.75f);
    section(-46.0f, 4.65f, 0.20f, 5.68f);
    section(-43.0f, 5.75f, -0.70f, 5.60f);
    section(-41.0f, 6.25f, -1.60f, 5.55f); // the counter hangs over propeller and rudder
    section(-40.0f, 6.40f, -3.30f, 5.53f);
    section(-33.0f, 7.15f, -3.85f, 5.42f);
    section(-24.0f, 7.55f, -4.00f, 5.32f);
    section(-8.0f, 7.70f, -4.00f, 5.27f);
    section(10.0f, 7.70f, -4.00f, 5.27f);
    section(20.0f, 7.40f, -4.00f, 5.32f);
    section(28.0f, 6.60f, -3.95f, 5.45f);
    section(35.0f, 5.35f, -3.85f, 5.74f);
    section(40.0f, 4.40f, -3.50f, 6.05f);
    section(44.0f, 3.25f, -2.30f, 6.55f);
    section(47.0f, 1.95f, -0.30f, 7.05f);
    section(49.0f, 0.80f, 1.90f, 7.40f);
    section(50.0f, 0.08f, 3.40f, 7.60f);
    addPlan(b, plan());

    b.centreOfMass = -1.3f;
    b.rollDamping = 1.3f;
    b.pitchDamping = 0.9f; // so that she lifts her long bow to a sea in time
    b.topSpeed = 11.0f;
    b.acceleration = 0.56f;
    b.turnRate = 0.21f;
    b.wheelSpeed = 0.5f;
    b.heel = 0.06f;
    b.toughness = 2.4f;

    // --- Masts, funnel, engine, and what stands on deck
    addPost(b, {0.0f, kSaloon, kJigger}, 30.0f, {0.22f, 0.22f});
    addPost(b, {0.0f, kHold, kMizzen}, 38.0f, {0.27f, 0.27f});
    addPost(b, {0.0f, kHold, kMainMast}, 24.9f, {0.32f, 0.32f}); // up to the crow's nest
    addPost(b, {0.0f, kHold, kForeMast}, 40.0f, {0.29f, 0.29f});
    constexpr float kUptake = 0.5f * (kUptakeAft + kUptakeFore);
    addPost(b, {0.0f, kSaloon, kUptake}, kMain - kSaloon, {kUptakeHalf, 0.5f * (kUptakeFore - kUptakeAft)});
    addPost(b, {0.0f, kMain, kFunnel}, 11.0f, {1.0f, 1.0f});
    addPost(b, {0.0f, kHold, 0.5f * (kBoilerAft + kBoilerFore)}, kSaloon - kHold - 0.1f, {kBoilerHalf, 0.5f * (kBoilerFore - kBoilerAft)});
    addPost(b, {0.0f, kHold, 0.5f * (kEngineAft + kEngineFore)}, kCrankY - kHold, {kEngineHalf, 0.5f * (kEngineFore - kEngineAft)});
    addPost(b, {0.0f, kCrankY - kWheelRadius, kWheelMid}, 2.0f * kWheelRadius, {kWheelRadius, 0.45f});
    for (const auto& [from, to] : {std::pair(kHoldAft, kSpirits), std::pair(kSpirits, kMidAft), std::pair(kMidAft, kEngineAft)}) addPost(b, {0.0f, kHold, 0.5f * (from + to)}, kTunnelHigh, {kTunnelHalf, 0.5f * (to - from)});
    for (const float z : kColumns)
        for (const float side : {1.0f, -1.0f}) addPost(b, {side * kColumnX, kSaloon, z}, 2.3f, {0.09f, 0.09f});
    const auto onDeck = [&](const DeckBox& d) { addPost(b, {0.0f, kMain, d.z}, d.high, {d.half, d.along}); };
    for (const DeckBox& d : kSkylights) onDeck(d);
    onDeck(kHatch), onDeck(kCowHouse);
    for (const float z : kBoats)
        for (const float side : {1.0f, -1.0f})
            if (!working(z)) addPost(b, {side * kBoatX, kMain, z}, 0.95f, {0.62f * kBoatScale, 1.7f * kBoatScale});
    for (const float z : kWorkingBoats)
        for (const float side : {1.0f, -1.0f}) b.davits.push_back({{side * kBoatX, kMain + kChocks, z}, side * (b.hull.halfWidth(z, kMain) - 0.30f)});
    addPost(b, {0.0f, kMain, kWheelZ}, 1.2f, {0.35f, 0.15f});
    addPost(b, {0.0f, kMain, kCapstanZ}, 1.0f, {0.42f, 0.42f});
    addPost(b, {0.0f, kMain, kPumpZ}, 0.9f, {0.2f, 0.24f});
    addPost(b, {0.0f, kMain, 47.6f}, 2.4f, {0.3f, 2.5f}); // the bowsprit's heel
    addPost(b, {0.0f, kMain, 49.2f}, 2.4f, {1.2f, 0.9f}); // where she gets too narrow to stand
    b.furnishings = furnishings();

    for (const auto& [side, z] : {std::pair(1.0f, -27.6f), std::pair(1.0f, -17.4f), std::pair(1.0f, 8.4f), std::pair(1.0f, 27.0f), std::pair(-1.0f, -27.6f), std::pair(-1.0f, -17.4f), std::pair(-1.0f, 17.4f), std::pair(-1.0f, 27.0f)})
        b.leakSites.push_back(leakInSide(b.hull, z, kHold + 0.85f, side));
    b.flood = {.zMin = kHoldAft + 0.05f, .zMax = kHoldFore - 0.05f, .floor = kHold, .depth = 1.3f, .seconds = 380.0f, .buckets = 36.0f, .pumpSeconds = 100.0f, .settle = 1.1f};

    // --- Rig: course, topsail and topgallant on each square-rigged mast move together
    const auto atRail = [&](float z) { return glm::vec3(b.hull.at(z).halfBeam - 0.05f, b.hull.at(z).rim, z); };
    struct Rig {
        float z, size, course; // course: scale of the lowest yard, 3.5 m a side at 1
        float brace, share;
    };
    constexpr std::array<Rig, 3> kRigs{{{kMainMast, 1.0f, 2.45f, -4.0f, 0.34f}, {kForeMast, 0.92f, 2.10f, 15.0f, 0.27f}, {kMizzen, 0.92f, 2.25f, -33.5f, 0.24f}}};
    for (const Rig& r : kRigs) b.sails.push_back({.mast = {0.0f, kMain + 14.9f * r.size, r.z + 0.42f}, .share = r.share, .hoistSpeed = 0.2f, .turnSpeed = 0.45f, .yardHalf = 3.5f * r.course, .brace = atRail(r.brace)});
    b.sails.push_back({.mast = {0.0f, kMain + 3.0f, kJigger}, .share = 0.15f, .hoistSpeed = 0.25f, .turnSpeed = 0.55f, .boom = 9.2f, .sheet = {0.0f, kMain + 0.2f, -47.3f}});
    b.hawse = {-3.80f, 3.2f, 42.6f};
    b.raiseSpeed = 1.8f;
    for (const float z : {-28.0f, 2.0f}) // the after two stay within reach of a pier when she is longer than it is
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.05f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {{StationKind::Helm, {0.0f, kMain, kWheelZ - 0.75f}, 0.0f, 0}};
    for (uint32_t i = 0; i < 4; ++i)
        for (const float side : {1.0f, -1.0f}) b.stations.push_back({StationKind::Sail, {side * 1.45f, kMain, (i < 3 ? kRigs[i].z : kJigger) - 0.4f}, 0.0f, i});
    b.stations.push_back({StationKind::Anchor, {0.0f, kMain, kCapstanZ - 0.85f}, 0.0f, 0});
    b.stations.push_back({StationKind::Anchor, {0.0f, kMain, kCapstanZ + 0.85f}, 3.14159f, 0});
    b.stations.push_back({StationKind::Anchor, {0.88f, kMain, kCapstanZ}, -1.5708f, 0});
    b.stations.push_back({StationKind::Anchor, {-0.88f, kMain, kCapstanZ}, 1.5708f, 0});
    b.stations.push_back({StationKind::Pump, {0.0f, kMain, kPumpZ - 0.72f}, 0.0f, 0});
    addBoardingLadders(b, kLadderZ, kMain);
    addCrowsNest(b, {.floor = {0.0f, 21.6f, kMainMast}, .radius = 1.15f, .rail = 0.85f, .mast = 0.22f, .shrouds = {-0.9f, -0.1f, 0.7f}});
    b.trade = 0.0f; // there is only the one of her
    b.spawns = {{2.9f, kMain, -12.4f}, {-2.9f, kMain, -12.4f}, {3.2f, kMain, -6.0f}, {-3.2f, kMain, -6.0f}, {3.2f, kMain, -3.4f}, {-3.2f, kMain, -3.4f}, {2.6f, kMain, -16.6f}, {-2.6f, kMain, -16.6f}};

    b.parts = {
        {K::GreatBritainHull},
        {K::GreatBritainInterior},
        {K::ShipWheel, M::Wheel, {0.0f, kMain + 1.05f, kWheelZ}, 0, 0.0f, 1.35f},
        {K::GreatBritainRudder, M::Rudder, {0.0f, 0.0f, -43.1f}},
        {K::Capstan, M::Capstan, {0.0f, kMain, kCapstanZ}, 0, 0.0f, 1.25f},
        {K::BilgePump, M::Fixed, {0.0f, kMain, kPumpZ}},
        {K::PumpHandle, M::Pump, {0.0f, kMain + 0.98f, kPumpZ + 0.10f}},
        {K::Anchor, M::Anchor, b.hawse, 0, 0.0f, 2.0f},
        {K::ShipFlag, M::Flag, {0.0f, 42.4f, kMainMast}, 0, 0.0f, 2.1f},
        {K::ShipFlag, M::Flag, {0.0f, 39.2f, kForeMast}, 0, 0.0f, 1.5f},
        {K::ShipFlag, M::Flag, {0.0f, 38.6f, kMizzen}, 0, 0.0f, 1.5f},
        {K::GreatBritainBoom, M::Boom, b.sails[3].mast, 3},
        {K::GreatBritainFurled, M::BoomFurled, b.sails[3].mast, 3},
        {K::GreatBritainSpanker, M::BoomSail, b.sails[3].mast, 3},
        {K::ChimneySmoke, M::Fixed, {0.0f, kMain + 11.0f, kFunnel}, 0, 0.0f, 1.7f},
    };
    for (uint32_t i = 0; i < 3; ++i) {
        const Rig& r = kRigs[i];
        glm::vec3 at = b.sails[i].mast;
        for (const auto& [tier, scale, above] : {std::tuple(0, 1.0f, 0.0f), std::tuple(1, 0.80f, 10.0f), std::tuple(2, 0.60f, 7.9f)}) {
            at += glm::vec3(0.0f, above * r.size, tier > 0 ? -0.05f : 0.0f);
            b.parts.push_back({K::Yard, M::Yard, at, i, 0.0f, r.course * scale});
            b.parts.push_back({tier == 0 ? K::GreatBritainCourse : K::GreatBritainTopsail, M::SailCloth, at, i, 0.0f, r.course * scale});
        }
    }
    for (const float z : kBoats)
        for (const float side : {1.0f, -1.0f})
            if (!working(z)) b.parts.push_back({K::RowboatHull, M::Fixed, {side * kBoatX, kMain + kChocks, z}});
    for (uint32_t i = 0; i < b.davits.size(); ++i)
        for (const float dz : {-kDavitZ, kDavitZ}) b.parts.push_back({K::Davit, M::Davit, {b.davits[i].post, kMain, b.davits[i].stowed.z + dz}, i});
    addCompass(b, kMain, kWheelZ);
    addCrewBoard(b, {0.0f, kMain, -10.95f}, 3.14159f); // abaft the engine skylight, where people come aboard
    addManifest(b, {1.32f, kMain, -10.95f}, 3.14159f);
    b.stockpile = {.food = 160, .wood = 60};
    addBell(b, {1.7f, kMain, -39.6f});

    b.lanterns = {{0.0f, 7.6f, -48.0f}, {2.7f, 7.1f, -47.9f}, {-2.7f, 7.1f, -47.9f}, {0.0f, 6.9f, kMizzen + 0.5f}, {0.0f, 6.9f, kMainMast + 0.6f}, {0.0f, 6.9f, kForeMast + 0.5f}, {0.0f, 6.9f, kJigger + 0.45f}};
    const auto light = [&](float x, float deck, float z, float intensity, float radius) { b.cabinLights.push_back({{x, deck + 1.98f, z}, intensity, radius}); };
    const auto lights = [&](float x, float deck, float z, float intensity, float radius) { light(x, deck, z, intensity, radius), light(-x, deck, z, intensity, radius); };
    lights(1.9f, kProm, -42.0f, 1.5f, 7.0f);
    for (const float z : {-36.6f, -30.0f, -23.0f, -17.0f}) light(0.0f, kProm, z, 1.7f, 7.5f);
    for (size_t i = 0; i + 1 < kStaterooms.size(); ++i) lights(4.7f, kProm, kStaterooms[i] + 2.7f, 1.1f, 4.5f);
    for (const float deck : {kProm, kSaloon})
        for (size_t i = 0; i + 1 < kMidRooms.size(); ++i) lights(5.0f, deck, 0.5f * (kMidRooms[i] + kMidRooms[i + 1]), 1.2f, 5.0f);
    light(0.0f, kProm, -13.2f, 1.0f, 5.0f), light(0.0f, kProm, 4.7f, 1.1f, 5.0f);
    for (const float deck : {kProm, kSaloon})
        for (const float z : {-11.0f, -6.0f, -0.6f}) lights(3.25f, deck, z, 1.3f, 6.0f);
    lights(3.6f, kProm, 9.9f, 1.6f, 7.0f);
    light(0.0f, kProm, 20.4f, 1.6f, 7.5f), light(0.0f, kProm, 26.4f, 1.4f, 6.5f);
    for (size_t i = 0; i + 1 < kSecondCabins.size(); ++i) lights(4.6f, kProm, kSecondCabins[i] + 2.4f, 1.0f, 4.5f);
    lights(2.4f, kProm, 30.2f, 1.4f, 7.0f), light(0.0f, kProm, 38.6f, 1.3f, 6.0f);
    light(1.4f, kSaloon, -35.8f, 1.5f, 7.0f);
    for (const float z : {-29.6f, -24.6f, -19.6f}) lights(3.0f, kSaloon, z, 1.7f, 7.0f);
    light(0.0f, kSaloon, -18.2f, 1.2f, 6.0f), light(0.0f, kSaloon, 4.7f, 1.1f, 5.0f);
    lights(3.4f, kSaloon, 9.6f, 1.3f, 6.5f);
    lights(2.4f, kSaloon, 16.4f, 1.4f, 7.0f), lights(2.2f, kSaloon, 23.0f, 1.2f, 6.5f), light(0.0f, kSaloon, 28.2f, 1.3f, 6.5f);
    light(0.0f, kSaloon, 34.8f, 1.4f, 7.0f);
    light(0.0f, kHold, -28.0f, 1.9f, 8.5f), light(0.0f, kHold, -18.0f, 1.8f, 8.0f);
    lights(2.9f, kHold, -8.4f, 1.6f, 7.5f), lights(3.2f, kHold, 2.4f, 1.1f, 5.0f);
    light(0.0f, kHold, 8.6f, 1.6f, 7.5f), light(0.0f, kHold, 17.0f, 1.9f, 8.5f), light(0.0f, kHold, 26.6f, 1.8f, 8.0f);
    for (const float x : {-1.2f, 1.2f}) b.cabinLights.push_back({{x, kHold + 0.75f, kBoilerAft - 0.55f}, 2.0f, 5.0f, 0.8f}); // the furnaces
    b.rooms = {{-48.0f, 42.0f, kProm - 0.05f, kMain - 0.08f}, {-48.0f, 42.0f, kSaloon - 0.05f, kProm - 0.05f}, {-48.0f, 42.0f, -4.05f, kSaloon - 0.05f}};
    // Two officers' cabins and ten staterooms: a room for everybody who works aboard
    const auto cabin = [&](std::string name, float side, float wall, float aft, float fore) {
        const float x0 = side * wall, x1 = side * 7.5f;
        b.cabins.push_back({std::move(name), {std::min(x0, x1), kProm - 0.3f, aft}, {std::max(x0, x1), kProm + 2.3f, fore}});
    };
    cabin("the first officer's cabin", -1.0f, kSides, kMidRooms[1], kMidRooms[2]);
    cabin("the engineer's cabin", -1.0f, kSides, kMidRooms[2], kMidRooms[3]);
    int number = 0;
    for (size_t i = kStaterooms.size() - 1; i-- > 0;) // the nearest first
        for (const float side : {1.0f, -1.0f}) cabin("stateroom " + std::to_string(++number), side, kCabins, kStaterooms[i], kStaterooms[i + 1]);
    return b;
}

} // namespace ocean
