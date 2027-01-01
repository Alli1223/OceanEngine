#version 460
#extension GL_GOOGLE_include_directive : require
// mesh.frag without what is above FrameData::cut: a house that is being furnished has no roof (PropRenderer.cpp).
// A shader of its own, as anything that may be discarded costs the early depth test.
#define CUT
#include "mesh_shading.glsl"
