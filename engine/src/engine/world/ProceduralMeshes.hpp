#pragma once

#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace ocean {

// Per-vertex material, packed into the colour's alpha. Must match mesh.glsl.
enum class MeshMaterial : uint8_t {
    Standard = 0,
    Foliage = 1, // two-sided, translucent, bends in the wind
    Lamp = 2,    // emissive at night (glass, windows)
    Flame = 3,   // always emissive, flickers
    Wing = 4,    // flaps (sway = signed span position)
    FishBody = 5, // swims (sway = distance from the head)
    Glow = 6,    // fireflies
    Leg = 7,     // walks (sway = distance below the hip, sign = which diagonal pair)
    Sail = 8,    // hangs from local y = 0: params.y = how far it is lowered, params.z = how full of wind
    Smoke = 11,  // puffs climbing from a chimney (sway = where in the climb)
    Bilge = 12,  // water inside a ship: a unit sheet that mesh.vert fits into her hull
    Metal = 9,   // painted iron: a hard highlight
    Wood = 10,   // grain runs along one axis (sway = 0 x, 1 y, 2 z, plus a fraction that varies it)
    HouseWall = 13, // limewash or paint, another one for every house (PropInstance::params.y)
    HouseTrim = 14, // doors and shutters, likewise
    Creature = 16,  // swims as hard as params.y says (sway = distance from the head), params.w = phase
    Fluke = 23,     // the tail goes up and down by params.y metres (sway = 1), params.w = phase; params.z = how much the back is bent
    Bending = 17,   // a rod: the tip (sway = 1) is params.y metres lower than the butt
    Strand = 18,    // params.z times as long as it is made
    PoolBed = 19,   // rock of a pool: light plays on what is under water, and it is wet at the edge
    Tender = 20,    // sways as in water (sway = how far from where it is fixed), and glows at night
    Paper = 21,     // sliding screens: glow from within by night, and let the day into the room
    Lantern = 22,   // paper round a candle: like Lamp, but softer, and in its own colour
    Turning = 15,   // sails of a mill: turns about the Z axis (sway = height of the axle)
};

// GPU layout: shaders/include/mesh.glsl (MeshVertex). 32 bytes.
struct MeshVertex {
    glm::vec3 position;
    float sway; // animation weight (wind bend, wing span, ...)
    glm::vec3 normal;
    uint32_t color; // sRGB rgb + material in alpha
};
static_assert(sizeof(MeshVertex) == 32);

struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
    float boundingRadius = 1.0f; // around the local origin, at scale 1
};

// Builds the low-poly procedural mesh for a prop kind (deterministic).
// lod: 0 .. kPropLodCount - 1, most detailed first.
MeshData buildPropMesh(PropKind kind, int lod);

} // namespace ocean
