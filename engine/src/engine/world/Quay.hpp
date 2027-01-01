#pragma once

// Measures of the stone quay round a large harbour, shared by its layout (Village.cpp), its meshes
// (meshes/Harbour.cpp) and its collision (WorldColliders.cpp).
namespace ocean {

inline constexpr float kQuayTop = 1.09f;   // just below the decks of the piers, which start on it
inline constexpr float kQuayFace = 3.0f;   // metres from the water's edge out to the face of the wall
inline constexpr float kQuayDepth = 11.0f; // from the face back to the land
inline constexpr float kQuayPiece = 4.0f;  // of the shore to one piece of wall

// Steps down along the face, for whoever swims: along +X, kQuayStairs out from the wall
inline constexpr int kQuaySteps = 12;
inline constexpr float kQuayRise = 0.21f, kQuayRun = 0.34f, kQuayStairs = 1.4f;
constexpr float quayStep(int i) { return kQuayRun * (static_cast<float>(i) - 0.5f * static_cast<float>(kQuaySteps - 1)); }

// Blocks of a quay on an island of one's own, 4 by 4 m: as high as the piers, so that they join on to them. From
// kQuayBlock down there is a foot below each, as often as it takes
inline constexpr float kQuayBlock = 5.0f; // metres from the top of one to its lower edge
inline constexpr int kQuayBlockSteps = 11; // of its stairs, down along +Z
constexpr float quayBlockStep(int i) { return -0.19f * static_cast<float>(i + 1); } // the top of one

} // namespace ocean
