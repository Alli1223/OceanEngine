// Open-ocean wave field shared by the renderer and the particle simulation.
// Must match WaveComponentGPU in engine/physics/ocean/OceanWaves.hpp.
#ifndef WAVES_GLSL
#define WAVES_GLSL

#include "buffers.glsl"

struct WaveComponent {
    vec4 a; // xy = direction, z = wavenumber k, w = amplitude
    vec4 b; // x = angular frequency, y = phase at the buffer's base time, z = Gerstner steepness of a fair sea, w = height of the storm sea this wave belongs to, 0 for ordinary waves
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer WaveBuffer { WaveComponent w[]; };

struct WaveSample {
    vec3 displacement; // Gerstner displacement of the rest point x0
    vec3 normal;
    vec3 tx, tz;       // surface tangents d(position)/d(x0.x), d(position)/d(x0.z)
    float jacobian;    // < 1 where the surface is compressed (crests), < 0 where it would fold: whitecaps
};

// Shallow water damps the waves (and land removes them), so the far-field
// ocean doesn't wave straight through islands.
float depthAttenuation(float k, float depth) {
    return (1.0 - exp(-k * max(depth, 0.0) * 1.2)) * smoothstep(0.1, 3.5, depth);
}

// Storm waves run on into the shallows until they break; the surf takes over from there.
// height: significant height in deep water. No wave stands higher than about half the depth.
float stormAttenuation(float depth, float height) {
    float x = max(depth, 0.0) / (1.8 * height), x2 = x * x;
    return x / sqrt(sqrt(1.0 + x2 * x2)) * smoothstep(0.1, 3.5, depth);
}

// footprint: world size of a pixel; waves much shorter than it fade out (no aliasing).
// depth: water depth below sea level at x0. gains: of the ordinary and the storm waves
// (1 = average). Q: horizontal displacement.
WaveSample sampleWaves(WaveBuffer waves, uint count, vec2 x0, float timeOffset, float footprint, float depth, vec2 gains, float Q) {
    vec3 disp = vec3(0.0);
    float dHdx = 0.0, dHdz = 0.0, dXdx = 0.0, dZdz = 0.0, dXdz = 0.0;
    for (uint i = 0u; i < count; ++i) {
        WaveComponent c = waves.w[i];
        float k = c.a.z;
        float wavelength = 6.2831853 / k;
        // The cheap factors first: in calm weather the storm waves are out, and far away the short ones.
        float A = (c.b.w > 0.0 ? gains.y : gains.x) * c.a.w * clamp(wavelength / (footprint * 6.0) - 1.0, 0.0, 1.0);
        if (A <= 0.0) continue;
        A *= c.b.w > 0.0 ? stormAttenuation(depth, c.b.w) : depthAttenuation(k, depth);
        if (A <= 0.0) continue;
        vec2 dir = c.a.xy;
        float theta = k * dot(dir, x0) - (c.b.y + c.b.x * timeOffset);
        float s = sin(theta), co = cos(theta);
        disp.xz -= Q * A * dir * s;
        disp.y += A * co;
        float kA = k * A;
        dHdx -= kA * dir.x * s;
        dHdz -= kA * dir.y * s;
        dXdx -= Q * kA * dir.x * dir.x * co;
        dZdz -= Q * kA * dir.y * dir.y * co;
        dXdz -= Q * kA * dir.x * dir.y * co;
    }
    WaveSample ws;
    ws.displacement = disp;
    vec3 tx = vec3(1.0 + dXdx, dHdx, dXdz);
    vec3 tz = vec3(dXdz, dHdz, 1.0 + dZdz);
    ws.tx = tx;
    ws.tz = tz;
    ws.normal = normalize(cross(tz, tx));
    ws.jacobian = (1.0 + dXdx) * (1.0 + dZdz) - dXdz * dXdz;
    return ws;
}

// Linear (Airy) theory, used to drive the particle simulation at its boundaries.
float waveElevation(WaveBuffer waves, uint count, vec2 x, float timeOffset) {
    float eta = 0.0;
    for (uint i = 0u; i < count; ++i) {
        WaveComponent c = waves.w[i];
        eta += c.a.w * cos(c.a.z * dot(c.a.xy, x) - (c.b.y + c.b.x * timeOffset));
    }
    return eta;
}

vec3 waveVelocity(WaveBuffer waves, uint count, vec3 p, float timeOffset) {
    vec3 v = vec3(0.0);
    for (uint i = 0u; i < count; ++i) {
        WaveComponent c = waves.w[i];
        float theta = c.a.z * dot(c.a.xy, p.xz) - (c.b.y + c.b.x * timeOffset);
        float speed = c.b.x * c.a.w * exp(c.a.z * min(p.y, 0.0));
        float co = cos(theta);
        v += vec3(c.a.x * co, sin(theta), c.a.y * co) * speed;
    }
    return v;
}

#endif
