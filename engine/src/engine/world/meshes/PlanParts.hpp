#pragma once

#include "engine/boats/types/ShipPlan.hpp"
#include "engine/world/meshes/Decor.hpp"

#include <string_view>

// What the parts of a ship's floor plan look like (boats/types/ShipPlan.hpp).
namespace ocean::plan_parts {

using namespace decor;

struct WallLook {
    std::function<vec3(const ship_plan::Wall&, vec3 p, float face)> color; // face: which way that side looks, +1 or -1
    vec3 trim{1.0f};    // skirting, rail and door frames
    float dado = 0.9f;  // height of the rail above the floor; 0 = none
    float board = 0.2f; // width
};
void walls(Painter& b, const HullShape& hull, const ship_plan::Plan& plan, const WallLook& look, const std::function<bool(const ship_plan::Wall&)>& wanted = nullptr);
void stairs(Painter& b, const ship_plan::Plan& plan, vec3 riser, vec3 tread);

// The hull's skin at (z, y): position and outward normal.
std::pair<vec3, vec3> onSkin(const HullShape& hull, float z, float y, float side, float inset);

struct Porthole {
    float z, y, radius;
};
// Through both plating and lining. To be called on the bare shell, from index `shell` on.
void cutPortholes(Painter& b, const HullShape& hull, uint32_t shell, std::span<const Porthole> list);
// What goes into the holes. lattice: a pattern of wooden bars instead of a cross.
void portholes(Painter& b, const HullShape& hull, std::span<const Porthole> list, vec3 frame, vec3 reveal, bool lattice);

// Lines along both sides from z0 to z1, laid on a shell of so many rings (ShellStyle::rings).
// A heavy plank at the height that `y` gives:
void wale(Painter& b, const HullShape& hull, int rings, float z0, float z1, const std::function<float(float z)>& y, float radius, vec3 color, MeshMaterial mat = kStd);
std::function<float(float z)> underRail(const HullShape& hull, float below);
// A painted band on both sides between two depths under the rail.
void band(Painter& b, const HullShape& hull, int rings, float z0, float z1, float from, float to, float lift, vec3 color, MeshMaterial mat = kStd);
// The flat end of a hull at z, seen from outside (face: +1 at the bow) or from inside, between two heights.
// open: half the width of a window in it.
void endPanel(Painter& b, const HullShape& hull, float z, float face, float y0, float y1, float open, float inset, vec3 color, MeshMaterial mat = kStd);
// Timber in the corners between such an end, seen from inside at z, and the sides, from y0 up to y1
void cornerPosts(Painter& b, const HullShape& hull, float z, float y0, float y1, vec3 color);
void mast(Painter& b, vec3 foot, vec3 top, float radius, vec3 wood, vec3 hoops);
// Letters in strokes, on whatever surface `at` describes: u to the right, v up, as a reader sees them.
void lettering(Painter& b, std::string_view text, float size, const std::function<vec3(float u, float v)>& at, vec3 color);
// A gilded volute lying on a surface: a stalk that curls up.
void volute(Painter& b, const std::function<vec3(float u, float v)>& at, glm::vec2 c, float size, float way, float turn, float thick, vec3 color);
void ladderRungs(Painter& b, const BoatType& type, vec3 color);

} // namespace ocean::plan_parts
