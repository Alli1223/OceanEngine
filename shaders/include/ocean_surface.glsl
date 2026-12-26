#ifndef OCEAN_SURFACE_GLSL
#define OCEAN_SURFACE_GLSL

#include "frame.glsl"

// Camera-centred polar grid: ring radii grow geometrically, so triangles keep a
// roughly constant size on screen from the camera's feet to the horizon.
layout(push_constant) uniform Push {
    FrameRef frame;
    uint rings;
    uint segments;
    float radiusScale; // r(i) = radiusScale * (growth^i - 1)
    float growth;
    vec2 center;       // grid centre (camera XZ, snapped)
} pc;

#endif
