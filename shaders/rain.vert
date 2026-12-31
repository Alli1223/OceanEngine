#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "hull.glsl"

// Rain, and what else is in the air (snowflakes, petals, ash), without simulation state: every drop
// falls through a box that wraps around the camera.
layout(push_constant) uniform Push { FrameRef frame; } pc;
layout(location = 0) out vec2 outAcross; // of a drop only x
layout(location = 1) out float outAlpha;
layout(location = 2) out float outLinearDepth;
layout(location = 3) flat out vec4 outTint; // w = 1: glows by itself

const vec3 kBox = vec3(34.0, 22.0, 34.0);
const uint kDrifting = 1u << 20; // WorldRenderer.cpp

void main() {
    FrameData f = pc.frame.f;
    uint id = uint(gl_InstanceIndex);
    bool drifting = id >= kDrifting;
    if (drifting) id = id - kDrifting + 50021u;
    vec3 rnd = vec3(hash12(vec2(id & 1023u, id >> 10u) + 0.5), hash12(vec2(id >> 10u, id & 1023u) + 71.3), hash12(vec2(id & 511u, id >> 9u) + 143.9));
    float t = f.cameraPos.w, heavy = f.weatherHere.z;
    int kind = int(f.air.x + 0.5); // 1 = snow, 2 = petals, 3 = ash
    float fall = !drifting ? 8.5 + 1.5 * rnd.z : kind == 1 ? 1.0 + 0.7 * rnd.z : kind == 2 ? 0.55 + 0.35 * rnd.z : 0.32 + 0.3 * rnd.z;
    vec3 velocity = vec3(f.wind.x * f.weatherSea.w * 0.55, -fall, f.wind.y * f.weatherSea.w * 0.55);
    // cameraPos.w wraps every hour; the jump is one frame of rain.
    vec3 p = rnd * kBox + vec3(f.rainDrift.x, velocity.y * t, f.rainDrift.y);
    if (drifting) {
        float a = 40.0 * rnd.x, w = 0.7 + 0.9 * rnd.y;
        p += (kind == 2 ? 0.8 : 0.35) * vec3(sin(w * t + a), 0.35 * sin(1.7 * w * t + 2.0 * a), cos(0.8 * w * t + 1.3 * a));
    }
    p = f.cameraPos.xyz + (fract((p - f.cameraPos.xyz) / kBox) - 0.5) * kBox;
    if ((!drifting && heavy <= 0.0) || p.y < f.seaHere.x || indoors(p, f) || houseRoom(p, f) != 0) p.y = -1e4;
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
    outAcross = vec2(0.0);
    outAlpha = outLinearDepth = 0.0;
    outTint = vec4(1.0, 1.0, 1.0, 0.0);
    float pixel = 2.0 / (abs(f.projParams.z) * f.resolution.y);
    vec2 corner = vec2((gl_VertexIndex & 1) == 0 ? -1.0 : 1.0, (gl_VertexIndex & 2) == 0 ? -1.0 : 1.0);
    if (drifting) {
        vec3 v = (f.view * vec4(p, 1.0)).xyz;
        if (v.z > -0.5) return;
        float size = kind == 1 ? 0.011 + 0.014 * rnd.y : kind == 2 ? 0.030 + 0.016 * rnd.y : 0.008 + 0.009 * rnd.y;
        float shown = max(size, pixel * -v.z * 0.9), turn = 6.28 * rnd.y + (kind == 1 ? 0.0 : (rnd.x - 0.5) * 5.0 * t);
        vec2 s = corner * shown;
        if (kind == 2) s.y *= 0.25 + 0.45 * abs(sin(2.6 * t * (0.6 + rnd.z) + 30.0 * rnd.x)); // it tumbles
        v.xy += mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * s;
        bool ember = kind == 3 && rnd.z > 0.93;
        outTint = kind == 1 ? vec4(1.0, 1.0, 1.05, 0.0) : kind == 2 ? vec4(mix(vec3(0.95, 0.42, 0.58), vec3(1.0, 0.78, 0.86), rnd.z), 0.0) : ember ? vec4(3.2, 0.75, 0.10, 1.0) : vec4(vec3(0.16), 0.0);
        outAlpha = (kind == 3 && !ember ? 0.75 : 0.95) * min(size / shown * 1.5, 1.0) * smoothstep(0.5, 1.6, -v.z) * (1.0 - smoothstep(12.5, 17.0, -v.z));
        outAcross = corner;
        outLinearDepth = -v.z;
        gl_Position = f.proj * vec4(v, 1.0);
        return;
    }
    vec3 a = (f.view * vec4(p, 1.0)).xyz, b = (f.view * vec4(p - velocity * 0.028, 1.0)).xyz;
    if (a.z > -0.7 || b.z > -0.7) return;
    vec2 along = b.xy / -b.z - a.xy / -a.z;
    vec2 side = normalize(vec2(-along.y, along.x) + vec2(1e-6, 0.0));
    vec3 v = (gl_VertexIndex & 2) == 0 ? a : b;
    float width = max(0.0035, pixel * -v.z * 0.8);
    outAlpha = 0.30 * min(0.0035 / width * 1.6, 1.0) * smoothstep(0.7, 2.0, -v.z) * (1.0 - smoothstep(12.0, 17.0, -v.z)) * smoothstep(0.0, 0.2, heavy);
    v.xy += side * corner.x * width;
    outAcross = vec2(corner.x, 0.0);
    outLinearDepth = -v.z;
    gl_Position = f.proj * vec4(v, 1.0);
}
