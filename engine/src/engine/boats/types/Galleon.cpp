#include "engine/boats/types/GalleonLayout.hpp"

#include <cmath>

namespace ocean {

// A big, round, three-masted ship to live on: see GalleonLayout.hpp for her rooms.
// She sails with one person at the ropes, but is quicker to handle with a crew.
BoatType galleon(ShipStyle style) {
    using namespace galleon_layout;
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    const bool cute = style == ShipStyle::Cute80s;
    b.family = "galleon";
    b.id = cute ? "galleon-80s" : "galleon";
    b.name = cute ? "Galleon (Cute 80s)" : "Galleon";
    b.about = cute ? "The same great ship in bright paint, with tiles and hearts." : "Three masts, a cabin, a galley and bunks below. Room for a whole crew.";
    b.hull.fullness = 0.3f;
    // width: half the beam at the height of the main deck
    auto section = [&](float z, float width, float keel, float rim) {
        b.hull.sections.push_back({z, width * std::pow((rim - keel) / (kMain - keel), b.hull.fullness), keel, rim});
    };
    section(-14.0f, 3.20f, -1.2f, 6.10f);
    section(-12.0f, 3.75f, -2.4f, 6.00f);
    section(-9.0f, 4.30f, -3.0f, 5.95f);
    section(-4.85f, 4.46f, -3.2f, 5.95f);
    section(-4.25f, 4.50f, -3.2f, 3.55f);
    section(0.0f, 4.60f, -3.3f, 3.45f);
    section(5.0f, 4.45f, -3.2f, 3.55f);
    section(8.25f, 4.05f, -3.0f, 3.70f);
    section(8.85f, 3.92f, -2.95f, 6.00f);
    section(12.0f, 2.85f, -2.3f, 6.15f);
    section(14.5f, 1.45f, -0.9f, 6.40f);
    // The stem leans forward
    b.hull.sections.push_back({15.5f, 1.05f, 0.7f, 6.50f});
    b.hull.sections.push_back({16.2f, 0.55f, 2.5f, 6.62f});
    b.hull.sections.push_back({16.8f, 0.08f, 4.5f, 6.75f});
    addHullSolids(b, decks(), gates());

    b.centreOfMass = -1.1f;
    b.rollDamping = 1.2f;
    b.topSpeed = 10.0f;
    b.acceleration = 0.5f;
    b.turnRate = 0.24f;
    b.wheelSpeed = 0.55f;
    b.heel = 0.08f;

    // --- Walls, stairs, rails, masts, furniture
    for (const Bulkhead& w : bulkheads()) {
        const float half = b.hull.halfWidth(w.z, w.top - 0.3f);
        std::vector<float> doors = w.doors;
        std::sort(doors.begin(), doors.end());
        float x = -half;
        auto wall = [&](float to) {
            b.solids.push_back({{0.5f * (x + to), 0.5f * (w.bottom + w.top), w.z}, {0.5f * (to - x), 0.5f * (w.top - w.bottom) - 0.01f, 0.07f}});
        };
        for (const float d : doors) {
            wall(d - kDoor);
            x = d + kDoor;
        }
        wall(half);
    }
    b.solids.push_back({{0.0f, 0.5f * (kMain + kUpper), 0.5f * (kFore + kForeEnd)}, {0.05f, 0.5f * (kUpper - kMain) - 0.01f, 0.5f * (kForeEnd - kFore)}}); // between head and washroom
    for (const Stairs& s : kStairs)
        for (int i = 1; i < s.risers; ++i) {
            const glm::vec3 p = s.step(i);
            b.solids.push_back({{p.x, 0.5f * (p.y + s.bottom), p.z}, {s.halfWidth, 0.5f * (p.y - s.bottom), 0.5f * s.run + 0.01f}});
        }
    for (const Rail& r : kRails)
        b.solids.push_back({0.5f * (r.from + r.to) + glm::vec3(0, 0.5f * kRailHeight, 0), {0.5f * std::abs(r.to.x - r.from.x) + 0.04f, 0.5f * kRailHeight, 0.5f * std::abs(r.to.z - r.from.z) + 0.04f}});
    b.solids.push_back({{0.0f, 7.0f, kMainMast}, {0.26f, 9.0f, 0.26f}});
    b.solids.push_back({{0.0f, 8.0f, kForeMast}, {0.23f, 5.6f, 0.23f}});
    b.solids.push_back({{0.0f, 6.0f, kMizzen}, {0.20f, 6.0f, 0.20f}});
    b.solids.push_back({{0.0f, kUpper + 0.6f, kWheelZ}, {0.35f, 0.6f, 0.15f}});
    b.solids.push_back({{0.0f, kMain + 0.5f, 6.5f}, {0.38f, 0.5f, 0.38f}}); // capstan
    b.furnishings = furnishings();
    b.solids.push_back({{0.0f, kMain + 0.45f, kPumpZ}, {0.2f, 0.45f, 0.24f}});
    for (const auto& [side, z] : {std::pair(1.0f, -8.3f), std::pair(1.0f, -1.5f), std::pair(1.0f, 0.3f), std::pair(1.0f, 4.0f), std::pair(-1.0f, -7.9f), std::pair(-1.0f, -0.6f), std::pair(-1.0f, 2.4f), std::pair(-1.0f, 4.6f)})
        b.leakSites.push_back(leakInSide(b.hull, z, kHold + 0.85f, side));
    b.flood = {.zMin = kHoldAft + 0.05f, .zMax = kHoldFore - 0.05f, .floor = kHold, .depth = 1.3f, .seconds = 260.0f, .buckets = 26.0f, .pumpSeconds = 55.0f, .settle = 1.7f};

    const auto atRail = [&](float z) { return glm::vec3(b.hull.at(z).halfBeam - 0.05f, b.hull.at(z).rim, z); };
    // Three masts, each with a course and a topsail that move together
    b.sails = {{.mast = {0.0f, 13.0f, kMainMast + 0.36f}, .share = 0.45f, .hoistSpeed = 0.22f, .turnSpeed = 0.5f, .yardHalf = 3.5f * 1.32f, .brace = atRail(-5.3f)},
               {.mast = {0.0f, 12.7f, kForeMast + 0.32f}, .share = 0.33f, .hoistSpeed = 0.25f, .turnSpeed = 0.55f, .yardHalf = 3.5f * 1.12f, .brace = atRail(4.6f)},
               {.mast = {0.0f, 12.3f, kMizzen + 0.30f}, .share = 0.22f, .hoistSpeed = 0.3f, .turnSpeed = 0.6f, .yardHalf = 3.5f * 0.84f, .brace = atRail(-13.4f)}};
    b.hawse = {-2.75f, 2.0f, 12.2f};
    b.raiseSpeed = 2.0f;

    for (const float z : {-11.4f, 10.9f}) // quarterdeck and foredeck
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.05f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {
        {StationKind::Helm, {0.0f, kUpper, kWheelZ - 0.75f}, 0.0f, 0},
        {StationKind::Sail, {1.35f, kMain, -0.4f}, 0.0f, 0},
        {StationKind::Sail, {-1.35f, kMain, -0.4f}, 0.0f, 0},
        {StationKind::Sail, {1.2f, kUpper, 10.1f}, 0.0f, 1},
        {StationKind::Sail, {-1.2f, kUpper, 10.1f}, 0.0f, 1},
        {StationKind::Sail, {1.3f, kUpper, -10.0f}, 0.0f, 2},
        {StationKind::Sail, {-1.3f, kUpper, -10.0f}, 0.0f, 2},
        {StationKind::Anchor, {0.0f, kMain, 5.75f}, 0.0f, 0},
        {StationKind::Anchor, {0.0f, kMain, 7.25f}, 3.14159f, 0},
        {StationKind::Anchor, {0.78f, kMain, 6.5f}, -1.5708f, 0},
        {StationKind::Anchor, {-0.78f, kMain, 6.5f}, 1.5708f, 0},
        {StationKind::Pump, {0.0f, kMain, kPumpZ - 0.72f}, 0.0f, 0},
    };
    for (const float side : {1.0f, -1.0f})
        b.ladders.push_back({{side * (b.hull.halfWidth(-1.25f, kMain) + 0.42f), -1.6f, -1.25f}, kMain, {-side, 0.0f}});
    addCrowsNest(b, {.floor = {0.0f, 19.1f, kMainMast}, .radius = 1.0f, .rail = 0.85f, .mast = 0.13f, .shrouds = {-0.45f, 0.05f, 0.55f}});
    b.trade = cute ? 0.1f : 0.5f;
    for (const float y : {0.0f, 0.45f})
        for (const float side : {1.0f, -1.0f})
            for (const float z : {2.2f, 2.95f, 3.7f}) b.cargo.push_back({side * 1.25f, kMain + y, z});
    b.spawns = {{1.6f, kMain, -2.6f}, {-1.6f, kMain, -2.6f}, {2.0f, kMain, 1.2f}, {-2.0f, kMain, 1.2f},
                {1.9f, kMain, 3.4f},  {-1.9f, kMain, 3.4f},  {1.8f, kMain, 5.6f}, {-1.8f, kMain, 5.6f}};

    b.parts = {
        {cute ? K::GalleonHull80s : K::GalleonHull},
        {cute ? K::GalleonInterior80s : K::GalleonInterior},
        {K::ShipWheel, M::Wheel, {0.0f, kUpper + 1.05f, kWheelZ}, 0, 0.0f, 1.25f},
        {K::Rudder, M::Rudder, {0.0f, 0.2f, -14.1f}, 0, 0.0f, 1.8f},
        {K::Capstan, M::Capstan, {0.0f, kMain, 6.5f}, 0, 0.0f, 1.15f},
        {K::BilgePump, M::Fixed, {0.0f, kMain, kPumpZ}},
        {K::PumpHandle, M::Pump, {0.0f, kMain + 0.98f, kPumpZ + 0.10f}},
        {K::Anchor, M::Anchor, b.hawse, 0, 0.0f, 1.3f},
        {K::ShipFlag, M::Flag, {0.0f, 23.4f, kMainMast}, 0, 0.0f, 1.5f},
        {K::ShipFlag, M::Flag, {0.0f, 19.0f, kForeMast}, 0, 0.0f, 1.1f},
        {K::ShipFlag, M::Flag, {0.0f, 16.6f, kMizzen}, 0, 0.0f, 1.1f},
    };
    addCompass(b, kUpper, kWheelZ);
    addCrewBoard(b, {0.0f, kMain, kFore - 0.20f}, 3.14159f); // between the doors under the foredeck
    addManifest(b, {0.0f, kMain, 4.72f}, 0.0f); // across from it, at the rail of the hatch: there is no room between the doors
    b.stockpile = {.food = 80, .wood = 30};
    addBell(b, {1.5f, kUpper, kCabin - 0.32f}); // at the break of the quarterdeck
    auto rig = [&](uint32_t i, float course, float topsail, float above) {
        const glm::vec3 low = b.sails[i].mast, high = low + glm::vec3(0.0f, above, -0.05f);
        b.parts.push_back({K::Yard, M::Yard, low, i, 0.0f, course});
        b.parts.push_back({cute ? K::GalleonSail80s : K::GalleonSail, M::SailCloth, low, i, 0.0f, course});
        b.parts.push_back({K::Yard, M::Yard, high, i, 0.0f, topsail});
        b.parts.push_back({cute ? K::GalleonTopsail80s : K::GalleonTopsail, M::SailCloth, high, i, 0.0f, topsail});
    };
    rig(0, 1.32f, 1.0f, 5.5f);
    rig(1, 1.12f, 0.86f, 4.7f);
    rig(2, 0.84f, 0.62f, 3.4f);

    b.lanterns = {{0.0f, 7.45f, -14.1f}, {2.9f, 6.75f, -13.95f}, {-2.9f, 6.75f, -13.95f}, {0.0f, 4.9f, 0.38f}, {1.15f, 4.62f, 8.72f}, {-1.15f, 4.62f, 8.72f}, {0.0f, 4.62f, -4.72f}};
    b.cabinLights = {
        {{1.0f, 4.30f, -7.4f}, 1.5f}, {{-1.0f, 4.30f, -11.2f}, 1.5f},                   // cabin
        {{1.35f, 4.30f, 11.3f}, 1.1f, 5.0f}, {{-1.35f, 4.30f, 11.3f}, 1.1f, 5.0f},      // head, washroom
        {{1.75f, 2.02f, 3.2f}, 1.2f}, {{-1.75f, 2.02f, 3.2f}, 1.2f}, {{0.0f, 2.02f, 7.0f}, 1.4f}, // crew
        {{-1.9f, 2.02f, -2.1f}, 1.5f}, {{1.6f, 2.02f, -3.2f}, 1.3f}, // galley
        {{-1.2f, 2.02f, -8.8f}, 1.2f}, {{0.6f, -0.35f, -3.6f}, 1.9f, 8.0f}, {{0.0f, -0.35f, 3.0f}, 2.2f, 8.0f},       // pantry, hold
    };
    b.rooms = {{kBerthAft, kBerthFore, -3.2f, kMain - 0.08f}, {kAft - 0.05f, kCabin, kMain - 0.05f, kUpper - 0.08f}, {kFore, kForeEnd, kMain - 0.05f, kUpper - 0.08f}};
    return b;
}

} // namespace ocean
