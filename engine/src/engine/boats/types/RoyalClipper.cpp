#include "engine/boats/types/RoyalClipperLayout.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace ocean {

// After the five-masted ship of that name: square-rigged on every mast, white with a dark band, and
// fitted out for pleasure. As long as the SS Great Britain, slimmer and faster. See RoyalClipperLayout.hpp
// for her rooms, RoyalClipperRooms.cpp for what is in them. She can also be had without any of it,
// for a crew that wants to furnish her to their own taste (boats/ShipDesign.hpp).
BoatType royalClipper(bool furnished) {
    using namespace royal_clipper_layout;
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = b.id = furnished ? "royal-clipper" : "royal-clipper-bare"; // each keeps her own furniture
    b.name = furnished ? "Royal Clipper" : "Royal Clipper, unfurnished";
    b.about = furnished ? "Five masts of white sails, three pools on deck, an atrium, and a cabin for everybody."
                        : "The same great ship with empty rooms, to furnish from stem to stern as you like.";
    b.bare = !furnished;
    b.hull.fullness = 0.22f;
    // width: half the beam at the height of the sun deck
    const auto section = [&](float z, float width, float keel, float rim) { b.hull.sections.push_back({z, width * std::pow((rim - keel) / (kSunDeck - keel), b.hull.fullness), keel, rim}); };
    section(-48.0f, 3.10f, 0.90f, 5.72f);
    section(-46.0f, 4.45f, 0.30f, 5.64f);
    section(-43.0f, 5.60f, -0.70f, 5.56f);
    section(-41.0f, 6.10f, -1.60f, 5.51f);
    section(-40.0f, 6.25f, -3.30f, 5.49f);
    section(-33.0f, 7.00f, -3.85f, 5.40f);
    section(-24.0f, 7.40f, -4.00f, 5.32f);
    section(-8.0f, 7.55f, -4.00f, 5.27f);
    section(10.0f, 7.55f, -4.00f, 5.27f);
    section(20.0f, 7.25f, -4.00f, 5.33f);
    section(28.0f, 6.45f, -3.95f, 5.47f);
    section(35.0f, 5.15f, -3.85f, 5.78f);
    section(40.0f, 4.10f, -3.50f, 6.12f);
    section(44.0f, 2.95f, -2.25f, 6.66f);
    section(47.0f, 1.72f, -0.20f, 7.20f);
    section(49.0f, 0.70f, 2.05f, 7.56f);
    section(50.0f, 0.08f, 3.60f, 7.76f);
    addPlan(b, plan());

    b.centreOfMass = -1.35f;
    b.rollDamping = 1.3f;
    b.pitchDamping = 0.9f;
    b.topSpeed = 11.2f;
    b.acceleration = 0.58f;
    b.turnRate = 0.20f;
    b.wheelSpeed = 0.5f;
    b.heel = 0.06f;
    b.toughness = 2.2f;

    // --- Masts, pools, and what else stands on deck
    constexpr std::array<float, 5> kThick{0.28f, 0.31f, 0.32f, 0.30f, 0.26f};
    for (size_t i = 0; i < kMasts.size(); ++i) { // the middle one only up to the crow's nest
        const float foot = i == 4 ? kCabin : kLower;
        addPost(b, {0.0f, foot, kMasts[i]}, (i == 2 ? 19.6f : 38.0f) - foot, {kThick[i], kThick[i]});
    }
    for (const Pool& p : kPools) {
        for (const float side : {1.0f, -1.0f}) {
            addPost(b, {side * p.half, kSunDeck, p.z}, kPoolRim, {kPoolWall, p.along + kPoolWall});
            addPost(b, {0.0f, kSunDeck, p.z + side * p.along}, kPoolRim, {p.half, kPoolWall});
        }
    }
    addPost(b, {0.0f, kSunDeck, kHatch.z}, kHatch.high, {kHatch.half, kHatch.along});
    for (const float x : {1.0f, -1.0f})
        for (const float z : {1.0f, -1.0f}) addPost(b, {x * (kBar.half - 0.08f), kSunDeck, kBar.z + z * (kBar.along - 0.08f)}, kBar.high, {0.06f, 0.06f});
    addPost(b, {0.0f, kSunDeck + kBar.high, kBar.z}, 0.10f, {kBar.half + 0.2f, kBar.along + 0.2f});
    for (const float z : kBoats)
        for (const float side : {1.0f, -1.0f})
            if (!working(z)) addPost(b, {side * kBoatX, kSunDeck, z}, 0.95f, {0.62f * kBoatScale, 1.7f * kBoatScale});
    for (const float z : kWorkingBoats)
        for (const float side : {1.0f, -1.0f}) b.davits.push_back({{side * kBoatX, kSunDeck + kChocks, z}, side * (b.hull.halfWidth(z, kSunDeck) - 0.30f)});
    addPost(b, {0.0f, kSunDeck, kWheelZ}, 1.2f, {0.35f, 0.15f});
    addPost(b, {0.0f, kSunDeck, kCapstanZ}, 1.0f, {0.42f, 0.42f});
    addPost(b, {0.0f, kSunDeck, kPumpZ}, 0.9f, {0.2f, 0.24f});
    addPost(b, {0.0f, kSunDeck, 47.6f}, 2.4f, {0.3f, 2.5f}); // the bowsprit's heel
    addPost(b, {0.0f, kSunDeck, 49.2f}, 2.4f, {1.2f, 0.9f}); // where she gets too narrow to stand
    if (furnished) b.furnishings = furnishings(b.hull);

    for (const float z : {-29.6f, -7.6f, 8.0f, 25.4f})
        for (const float side : {1.0f, -1.0f}) b.leakSites.push_back(leakInSide(b.hull, z, kLower + 0.85f, side));
    b.flood = {.zMin = kLowerAft + 0.05f, .zMax = kLowerFore - 0.05f, .floor = kLower, .depth = 1.3f, .seconds = 370.0f, .buckets = 36.0f, .pumpSeconds = 100.0f, .settle = 1.1f};

    // --- Rig: course, topsail, topgallant and royal on every mast move together
    const auto atRail = [&](float z) { return glm::vec3(b.hull.at(z).halfBeam - 0.05f, b.hull.at(z).rim, z); };
    struct Rig {
        float size, course; // course: scale of the lowest yard, 3.5 m a side at 1
        float brace, share;
    };
    constexpr std::array<Rig, 5> kRigs{{{0.94f, 2.02f, 17.6f, 0.17f}, {0.98f, 2.20f, 0.0f, 0.22f}, {1.0f, 2.28f, -16.4f, 0.24f}, {0.97f, 2.20f, -34.6f, 0.21f}, {0.90f, 1.95f, -47.0f, 0.16f}}};
    static_assert(kRigs.size() <= kMaxSails);
    for (size_t i = 0; i < kRigs.size(); ++i) b.sails.push_back({.mast = {0.0f, kSunDeck + 13.4f * kRigs[i].size, kMasts[i] + 0.42f}, .share = kRigs[i].share, .hoistSpeed = 0.2f, .turnSpeed = 0.45f, .yardHalf = 3.5f * kRigs[i].course, .brace = atRail(kRigs[i].brace)});
    b.hawse = {-3.60f, 3.2f, 42.6f};
    b.raiseSpeed = 1.8f;
    for (const float z : {-27.4f, 2.0f})
        for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * (b.hull.at(z).halfBeam - 0.05f), b.hull.at(z).rim + 0.03f, z});

    b.stations = {{StationKind::Helm, {0.0f, kSunDeck, kWheelZ - 0.75f}, 0.0f, 0}};
    for (uint32_t i = 0; i < kRigs.size(); ++i)
        for (const float side : {1.0f, -1.0f}) b.stations.push_back({StationKind::Sail, {side * 1.45f, kSunDeck, kMasts[i] - 0.4f}, 0.0f, i});
    b.stations.push_back({StationKind::Anchor, {0.0f, kSunDeck, kCapstanZ - 0.85f}, 0.0f, 0});
    b.stations.push_back({StationKind::Anchor, {0.0f, kSunDeck, kCapstanZ + 0.85f}, 3.14159f, 0});
    b.stations.push_back({StationKind::Anchor, {0.88f, kSunDeck, kCapstanZ}, -1.5708f, 0});
    b.stations.push_back({StationKind::Anchor, {-0.88f, kSunDeck, kCapstanZ}, 1.5708f, 0});
    b.stations.push_back({StationKind::Pump, {0.0f, kSunDeck, kPumpZ - 0.72f}, 0.0f, 0});
    addBoardingLadders(b, kLadderZ, kSunDeck);
    addCrowsNest(b, {.floor = {0.0f, 19.6f, kMasts[2]}, .radius = 1.15f, .rail = 0.85f, .mast = 0.22f, .shrouds = {-0.9f, -0.1f, 0.7f}});
    b.trade = 0.0f; // there is only the one of her
    b.spawns = {{3.2f, kSunDeck, -5.9f}, {-3.2f, kSunDeck, -5.9f}, {3.2f, kSunDeck, -2.6f}, {-3.2f, kSunDeck, -2.6f}, {3.0f, kSunDeck, 0.6f}, {-3.0f, kSunDeck, 0.6f}, {2.6f, kSunDeck, -16.6f}, {-2.6f, kSunDeck, -16.6f}};

    b.parts = {
        {K::RoyalClipperHull},
        {K::RoyalClipperInterior},
        {K::ShipWheel, M::Wheel, {0.0f, kSunDeck + 1.05f, kWheelZ}, 0, 0.0f, 1.35f},
        {K::RoyalClipperRudder, M::Rudder, {0.0f, 0.0f, -43.1f}},
        {K::Capstan, M::Capstan, {0.0f, kSunDeck, kCapstanZ}, 0, 0.0f, 1.25f},
        {K::BilgePump, M::Fixed, {0.0f, kSunDeck, kPumpZ}},
        {K::PumpHandle, M::Pump, {0.0f, kSunDeck + 0.98f, kPumpZ + 0.10f}},
        {K::Anchor, M::Anchor, b.hawse, 0, 0.0f, 2.0f},
    };
    for (uint32_t i = 0; i < kRigs.size(); ++i) {
        const Rig& r = kRigs[i];
        glm::vec3 at = b.sails[i].mast;
        for (const auto& [tier, scale, above] : {std::tuple(0, 1.0f, 0.0f), std::tuple(1, 0.86f, 10.0f), std::tuple(2, 0.69f, 8.0f), std::tuple(3, 0.52f, 6.1f)}) {
            at += glm::vec3(0.0f, above * r.course / 2.28f, tier > 0 ? -0.04f : 0.0f);
            b.parts.push_back({K::Yard, M::Yard, at, i, 0.0f, r.course * scale});
            b.parts.push_back({tier == 0 ? K::RoyalClipperCourse : K::RoyalClipperTopsail, M::SailCloth, at, i, 0.0f, r.course * scale});
        }
        b.parts.push_back({K::ShipFlag, M::Flag, {0.0f, at.y + 2.6f, kMasts[i]}, 0, 0.0f, i == 2 ? 2.1f : 1.5f}); // the truck: RoyalClipper.cpp of the meshes finds it here
    }
    for (const float z : kBoats)
        for (const float side : {1.0f, -1.0f})
            if (!working(z)) b.parts.push_back({K::RowboatHull, M::Fixed, {side * kBoatX, kSunDeck + kChocks, z}});
    for (uint32_t i = 0; i < b.davits.size(); ++i)
        for (const float dz : {-kDavitZ, kDavitZ}) b.parts.push_back({K::Davit, M::Davit, {b.davits[i].post, kSunDeck, b.davits[i].stowed.z + dz}, i});
    addCompass(b, kSunDeck, kWheelZ);
    addCrewBoard(b, {0.0f, kSunDeck, -6.7f}, 0.0f); // before the main pool, where people come aboard
    addManifest(b, {1.32f, kSunDeck, -6.7f}, 0.0f);
    b.stockpile = {.food = 160, .wood = 60};
    addBell(b, {1.7f, kSunDeck, -39.6f});

    b.lanterns = {{0.0f, 7.6f, -48.0f}, {2.5f, 7.1f, -47.9f}, {-2.5f, 7.1f, -47.9f}};
    for (const float z : kMasts) b.lanterns.push_back({0.0f, 6.9f, z + 0.55f});
    const auto light = [&](float x, float deck, float z, float intensity, float radius) { b.cabinLights.push_back({{x, deck + 1.98f, z}, intensity, radius}); };
    const auto lights = [&](float x, float deck, float z, float intensity, float radius) { light(x, deck, z, intensity, radius), light(-x, deck, z, intensity, radius); };
    lights(1.9f, kSalon, -42.0f, 1.5f, 7.0f);
    for (const float z : {-33.5f, -28.8f, -22.0f}) lights(3.2f, kSalon, z, 1.5f, 7.0f);
    for (const float deck : {kSalon, kCabin})
        for (const float z : {-14.2f, -8.0f}) lights(4.3f, deck, z, 1.3f, 6.5f);
    lights(5.0f, kSalon, -1.0f, 1.4f, 6.5f), light(0.0f, kSalon, 0.8f, 1.2f, 5.5f);
    for (const float z : {4.6f, 11.6f, 17.6f, 24.0f}) light(0.0f, kSalon, z, 1.1f, 5.5f);
    for (size_t i = 0; i + 1 < kDeluxeCabins.size(); ++i) lights(4.5f, kSalon, kDeluxeCabins[i] + 3.0f, 1.2f, 5.0f);
    lights(2.3f, kSalon, 30.2f, 1.4f, 7.0f), light(0.0f, kSalon, 36.4f, 1.4f, 7.0f);
    lights(2.4f, kCabin, -35.0f, 1.3f, 7.0f), light(0.0f, kCabin, -30.0f, 1.2f, 6.0f);
    for (const float z : {-25.2f, -18.2f, -3.6f, 3.4f, 9.9f, 15.4f, 21.0f}) light(0.0f, kCabin, z, 1.0f, 5.0f);
    for (size_t i = 0; i + 1 < kAftCabins.size(); ++i) lights(4.2f, kCabin, kAftCabins[i] + 2.8f, 1.1f, 5.0f);
    for (size_t i = 0; i + 1 < kForeCabins.size(); ++i) lights(4.2f, kCabin, kForeCabins[i] + 2.9f, 1.1f, 5.0f);
    light(0.0f, kCabin, 28.0f, 1.4f, 7.0f), light(0.0f, kCabin, 35.6f, 1.3f, 6.5f);
    lights(1.9f, kLower, -31.4f, 1.8f, 7.0f), lights(2.2f, kLower, -21.8f, 1.5f, 6.5f);
    lights(2.9f, kLower, -14.0f, 1.3f, 6.0f), lights(2.9f, kLower, -4.4f, 1.5f, 6.5f);
    lights(2.6f, kLower, 2.4f, 1.3f, 6.5f), lights(2.6f, kLower, 9.0f, 1.3f, 6.5f);
    light(0.0f, kLower, 20.6f, 1.6f, 7.5f), light(0.0f, kLower, 28.6f, 1.6f, 7.5f);
    b.rooms = {{-48.0f, 42.0f, kSalon - 0.05f, kSunDeck - 0.08f}, {-48.0f, 42.0f, kCabin - 0.05f, kSalon - 0.05f}, {-48.0f, 42.0f, -4.05f, kCabin - 0.05f}};
    // A room for everybody who works aboard, the nearest to the ladders first
    int number = 0;
    const auto cabins = [&](std::span<const float> at, float wall, float deck, size_t i) {
        for (const float side : {1.0f, -1.0f}) {
            const float x0 = side * wall, x1 = side * 7.4f;
            b.cabins.push_back({"cabin " + std::to_string(++number), {std::min(x0, x1), deck - 0.3f, at[i]}, {std::max(x0, x1), deck + 2.3f, at[i + 1]}});
        }
    };
    for (size_t i = 0; i + 1 < kDeluxeCabins.size(); ++i) cabins(kDeluxeCabins, kDeluxeWall, kSalon, i);
    for (size_t i = 0; i + 1 < kForeCabins.size(); ++i) cabins(kForeCabins, kCabinWall, kCabin, i);
    return b;
}

} // namespace ocean
