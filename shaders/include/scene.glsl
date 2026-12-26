// Textures shared by every lit pass (bound with push descriptors at set 0,
// bindings 0-3), plus lighting helpers that use them. Include after frame.glsl.
#ifndef SCENE_GLSL
#define SCENE_GLSL

#include "frame.glsl"

layout(set = 0, binding = 0) uniform sampler2DArrayShadow shadowMap;
layout(set = 0, binding = 1) uniform sampler2D skyLut;
layout(set = 0, binding = 2) uniform sampler2D regionMap;   // terrain height around the camera
layout(set = 0, binding = 3) uniform sampler2D causticsMap; // caustic intensity on the seabed

#include "lighting.glsl"

#endif
