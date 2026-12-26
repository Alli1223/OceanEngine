#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "hull.glsl"

// Rain without simulation state: every drop falls through a box that wraps around the camera.
layout(push_constant) uniform Push { FrameRef frame; } pc;
layout(location = 0) out float outAcross;
layout(location = 1) out float outAlpha;
layout(location = 2) out float outLinearDepth;

const vec3 kBox = vec3(34.0, 22.0, 34.0);

void main() {
    FrameData f = pc.frame.f;
    uint id = uint(gl_InstanceIndex);
    vec3 rnd = vec3(hash12(vec2(id & 1023u, id >> 10u) + 0.5), hash12(vec2(id >> 10u, id & 1023u) + 71.3), hash12(vec2(id & 511u, id >> 9u) + 143.9));
    float heavy = f.weatherHere.z;
    vec3 velocity = vec3(f.wind.x * f.weatherSea.w * 0.55, -8.5 - 1.5 * rnd.z, f.wind.y * f.weatherSea.w * 0.55);
    // cameraPos.w wraps every hour; the jump is one frame of rain.
    vec3 p = rnd * kBox + vec3(f.rainDrift.x, velocity.y * f.cameraPos.w, f.rainDrift.y);
    p = f.cameraPos.xyz + (fract((p - f.cameraPos.xyz) / kBox) - 0.5) * kBox;
    if (heavy <= 0.0 || indoors(p, f) || houseRoom(p, f) != 0) p.y = -1e4;
    vec3 a = (f.view * vec4(p, 1.0)).xyz, b = (f.view * vec4(p - velocity * 0.028, 1.0)).xyz;
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
    outAcross = outAlpha = outLinearDepth = 0.0;
    if (a.z > -0.7 || b.z > -0.7) return;
    vec2 along = b.xy / -b.z - a.xy / -a.z;
    vec2 side = normalize(vec2(-along.y, along.x) + vec2(1e-6, 0.0));
    float pixel = 2.0 / (abs(f.projParams.z) * f.resolution.y);
    vec3 v = (gl_VertexIndex & 2) == 0 ? a : b;
    float s = (gl_VertexIndex & 1) == 0 ? -1.0 : 1.0;
    float width = max(0.0035, pixel * -v.z * 0.8);
    outAlpha = 0.30 * min(0.0035 / width * 1.6, 1.0) * smoothstep(0.7, 2.0, -v.z) * (1.0 - smoothstep(12.0, 17.0, -v.z)) * smoothstep(0.0, 0.2, heavy);
    v.xy += side * s * width;
    outAcross = s;
    outLinearDepth = -v.z;
    gl_Position = f.proj * vec4(v, 1.0);
}
