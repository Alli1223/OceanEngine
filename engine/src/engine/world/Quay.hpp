#pragma once

// Measures of the stone quay round a large harbour, shared by its layout (Village.cpp), its meshes
// (meshes/Harbour.cpp) and its collision (WorldColliders.cpp).
namespace ocean {

// The decks of all piers: above the waves of a calm day, of which the highest run up to two metres. Storms break over them.
inline constexpr float kPierDeck = 1.9f;
inline constexpr float kQuayTop = kPierDeck - 0.06f; // just below them, as they start on it
inline constexpr float kQuayFace = 3.0f;   // metres from the water's edge out to the face of the wall
inline constexpr float kQuayDepth = 11.0f; // from the face back to the land
inline constexpr float kQuayPiece = 4.0f;  // of the shore to one piece of wall

// Steps down along the face, for whoever swims: along +X, kQuayStairs out from the wall
inline constexpr int kQuaySteps = 14;
inline constexpr float kQuayRise = 0.24f, kQuayRun = 0.34f, kQuayStairs = 1.4f;
constexpr float quayStep(int i) { return kQuayRun * (static_cast<float>(i) - 0.5f * static_cast<float>(kQuaySteps - 1)); }

// Blocks of a quay on an island of one's own, 4 by 4 m: as high as the piers, so that they join on to them. From
// kQuayBlock down there is a foot below each, as often as it takes
inline constexpr float kQuayBlock = 5.0f; // metres from the top of one to its lower edge
inline constexpr int kQuayBlockSteps = 13; // of its stairs, down along +Z
constexpr float quayBlockStep(int i) { return -0.22f * static_cast<float>(i + 1); } // the top of one

// Steps from the beach up to the landward end of a pier, down along -Z
inline constexpr int kPierSteps = 7;
inline constexpr float kPierStepRise = 0.21f, kPierStepRun = 0.34f;

} // namespace ocean
