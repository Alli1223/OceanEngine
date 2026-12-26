#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"

void main() {
    FrameData f = pc.frame.f;
    MeshVertex vtx = pc.vertices.v[gl_VertexIndex];
    Instance inst = pc.instances.i[gl_InstanceIndex];
    vec3 normal;
    vec3 world = animatedWorldPosition(vtx, inst, f, normal);
    gl_Position = f.shadowMatrices[pc.cascade] * vec4(world, 1.0);
}
