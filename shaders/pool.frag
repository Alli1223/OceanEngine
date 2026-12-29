#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"
#include "scene.glsl"

// The water of a rock pool, for the composite pass: its normal and depth. Foam < 0 marks it as such.
layout(set = 0, binding = 4) uniform sampler2D sceneDepth;
layout(location = 0) in vec3 inWorldPos;
layout(location = 0) out vec4 outNormalFoam;
layout(location = 1) out float outLinearDepth;

// A ring that spreads from somewhere now and then: something has come up to look, or it rains.
vec2 ringSlope(vec2 p, float t, float every, float seed) {
    float n = floor(t / every + seed), age = (t / every + seed - n) * every;
    vec2 cell = floor(p / 1.6);
    vec2 at = (cell + 0.2 + 0.6 * vec2(hash12(cell + 13.0 * n + seed), hash12(cell + 7.0 * n + 3.0 + seed))) * 1.6;
    vec2 d = p - at;
    float r = length(d), reach = 0.30 * age;
    float ring = sin(46.0 * (r - reach)) * exp(-90.0 * (r - reach) * (r - reach)) * exp(-1.7 * age);
    return r > 1e-3 ? 0.42 * ring * d / r : vec2(0.0);
}

void main() {
    FrameData f = pc.frame.f;
    if (texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r > gl_FragCoord.z) discard;
    vec2 p = inWorldPos.xz;
    float t = f.cameraPos.w, footprint = length(fwidth(p));
    float calm = 1.0 - smoothstep(0.02, 0.10, footprint), breeze = 0.5 + 0.8 * clamp(f.wind.z, 0.0, 1.5);
    vec2 slope = 0.022 * breeze * (vec2(cos(5.1 * p.x + 2.2 * p.y + 1.7 * t), cos(4.3 * p.y - 2.9 * p.x + 1.4 * t)) + 0.8 * vec2(cos(11.0 * p.x - 6.0 * p.y - 2.6 * t), sin(12.0 * p.y + 5.0 * p.x + 2.3 * t)));
    slope += ringSlope(p, t, 5.3, 0.31) + ringSlope(p + 0.8, t, 7.1, 0.77);
    float rain = f.weatherHere.z;
    if (rain > 0.05) slope += rain * (ringSlope(p * 1.7, t, 0.9, 0.1) + ringSlope(p * 1.9 + 0.5, t, 0.7, 0.6) + ringSlope(p * 2.3 + 1.1, t, 0.8, 0.3));
    outNormalFoam = vec4(normalize(vec3(-calm * slope.x, 1.0, -calm * slope.y)), -1.0);
    outLinearDepth = -(f.view * vec4(inWorldPos, 1.0)).z;
}
