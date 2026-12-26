#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outColor;
layout(location = 3) flat out uint outMaterial;
layout(location = 4) flat out vec4 outParams;
layout(location = 5) out vec3 outLocalPos;
layout(location = 6) flat out float outGrain;

void main() {
    FrameData f = pc.frame.f;
    MeshVertex vtx = pc.vertices.v[gl_VertexIndex];
    Instance inst = pc.instances.i[gl_InstanceIndex];
    vec3 normal;
    vec3 world = animatedWorldPosition(vtx, inst, f, normal);
    outWorldPos = world;
    outNormal = normal;
    outColor = srgbToLinear(unpackUnorm4x8(vtx.color).rgb);
    outMaterial = vtx.color >> 24u;
    outParams = inst.params;
    outLocalPos = vtx.position;
    outGrain = vtx.sway;
    gl_Position = f.viewProj * vec4(world, 1.0);
}
