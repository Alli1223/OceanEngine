#pragma once

#include <cstdint>
#include <vector>

namespace ocean {

struct Heightfield;

// Per height-map sample: x = terrain height, y = travel time in seconds of a
// shallow-water wave from that point to the nearest shore (negative on land:
// time for the swash to get there from the waterline).
//
// The travel time solves the eikonal equation |grad T| = 1 / sqrt(g * depth), so
// lines of equal T are wave crests that have refracted around the sea floor:
// waves slow down in the shallows, bend, and arrive parallel to every beach.
//
// z = openness to the sea: the fraction of directions with open water. About 0.5
// on a straight coast, near 0 inside a sheltered cove, where the sea is calm.
//
// Packed as four half floats per sample (VK_FORMAT_R16G16B16A16_SFLOAT).
std::vector<uint64_t> buildShoreMap(const Heightfield& heights, float seaLevel);

} // namespace ocean
