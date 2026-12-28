#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"

void main() {
    FrameData f = pc.frame.f;
    MeshVertex vtx = pc.vertices.v[gl_VertexIndex];
    Instance inst = pc.instances.i[gl_InstanceIndex];
    vec3 normal;
    vec3 world = animatedWorldPosition(vtx, inst, f, normal);
    gl_Position = pc.frame.f.shadowMatrices[pc.cascade] * vec4(world, 1.0); // indexed in the buffer: a copy indexed at run time would sit in slow local memory
}
