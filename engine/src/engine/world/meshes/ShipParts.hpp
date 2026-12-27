#pragma once

#include "engine/boats/BoatType.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"

// Pieces every ship is built from.
namespace ocean::ship {

inline constexpr MeshMaterial kStd = MeshMaterial::Standard;
inline const vec3 kOak{0.30f, 0.185f, 0.095f}, kDark{0.13f, 0.075f, 0.04f}, kPlank{0.44f, 0.31f, 0.18f}, kIron{0.045f, 0.047f, 0.05f}, kRope{0.42f, 0.33f, 0.20f},
    kCanvas{0.76f, 0.70f, 0.58f}, kBrass{0.55f, 0.36f, 0.10f}, kBottom{0.16f, 0.055f, 0.04f};

struct ShellStyle {
    int rings = 44;
    std::vector<float> levels; // tops of the strakes above the waterline, metres; empty = six even ones. The last always ends at the rim.
    std::function<vec3(int strake, float y, float z)> side;   // colour of a strake, counted from the waterline up
    std::function<vec3(float y, float z)> lining;             // inside of the hull
    std::function<vec3(const DeckLevel&, float x, float z, vec3 plank)> deck;
    std::function<vec3(const DeckLevel&, float z)> ceiling;
    vec3 bottom = kBottom, rail = kDark * 1.4f;
    bool transom = true;
    std::vector<HullGate> clear; // no frames against the bulwark here: gun ports
    bool stem = true; // false for a flat bow
    bool seams = false; // dark lines between the strakes
    MeshMaterial skin = kStd; // of the outside; Metal = an iron hull
    vec3 beams = kDark * 1.7f, frames = kDark * 1.6f, keel = kDark;
};

void rod(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, vec3 color, int segments = 6);
// Planked skin from the hull's shape, its lining, bulwarks with a cap rail, decks and their undersides.
void hullShell(MeshBuilder& b, const HullShape& hull, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates, const ShellStyle& style);
// Shrouds with their ratlines, the nest's floor and its rail.
void crowsNest(MeshBuilder& b, const HullShape& hull, const CrowsNest& nest, vec3 wood, vec3 rail, vec3 rope);
void shipLantern(MeshBuilder& b, vec3 at, float scale = 1.0f, vec3 metal = kIron);

} // namespace ocean::ship
