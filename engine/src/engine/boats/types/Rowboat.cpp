#include "engine/boats/BoatType.hpp"

namespace ocean {

// An open boat for two at the oars and a few more: ashore, and back again. A ship tows her on a
// rope or carries her in davits (boats/Tender.hpp).
BoatType rowboat() {
    using K = PropKind;
    using M = PartMotion;
    BoatType b;
    b.family = b.id = "rowboat";
    b.name = "Rowing boat";
    b.about = "For going ashore.";
    b.tender = true;
    b.trade = 0.0f;
    b.hull.sections = {
        {-2.55f, 0.52f, -0.12f, 0.66f}, {-1.90f, 0.78f, -0.26f, 0.58f}, {-0.90f, 0.93f, -0.32f, 0.53f}, {0.20f, 0.95f, -0.33f, 0.52f},
        {1.20f, 0.84f, -0.31f, 0.56f},  {2.00f, 0.55f, -0.24f, 0.64f},  {2.50f, 0.22f, -0.10f, 0.72f},  {2.70f, 0.05f, 0.10f, 0.76f},
    };
    b.hull.fullness = 0.42f;
    constexpr float kFloor = -0.10f;
    addHullSolids(b, {{-2.4f, 2.2f, kFloor, 0.2f}}, {});

    b.centreOfMass = -0.10f;
    b.rollDamping = 2.2f;
    b.pitchDamping = 2.5f;
    b.heaveDamping = 1.0f;
    b.topSpeed = 3.9f; // of one rower
    b.acceleration = 1.5f;
    b.turnRate = 0.95f;
    b.ring = {0.0f, 0.62f, 2.66f};
    b.hawse = b.ring;

    for (const float side : {1.0f, -1.0f}) b.cleats.push_back({side * 0.40f, b.hull.at(2.2f).rim + 0.02f, 2.2f});
    b.stations = {{StationKind::Oars, {0.0f, kFloor, -0.95f}, 0.0f, 0}, {StationKind::Oars, {0.0f, kFloor, 0.15f}, 0.0f, 1}};
    for (const float side : {1.0f, -1.0f}) // over the side, out of the water
        for (const float z : {-1.2f, 1.0f}) b.ladders.push_back({{side * (b.hull.at(z).halfBeam + 0.42f), -1.5f, z}, b.hull.at(z).rim, {-side, 0.0f}});
    b.spawns = {{0.0f, kFloor, -1.6f}, {0.0f, kFloor, 1.2f}, {0.0f, kFloor, -0.4f}};

    b.parts = {{K::RowboatHull}};
    for (uint32_t i = 0; i < 4; ++i) b.parts.push_back({K::Oar, M::Oar, {}, i});
    return b;
}

} // namespace ocean
