// Interface shared by the particle sprite passes (thickness, depth, debug).
#ifndef FLUID_SPRITE_GLSL
#define FLUID_SPRITE_GLSL

#include "frame.glsl"

layout(push_constant) uniform Push {
    FrameRef frame;
    Vec4Buffer positions;  // xyz, w = density
    Vec4Buffer velocities; // xyz, w = foam
    uint mode;             // 0 = thickness, 1 = depth (spray excluded), 2 = debug spheres
} pc;

#endif
