// Water surface shading shared by the simulated fluid and the open ocean.
// Requires scene.glsl.
#ifndef WATER_GLSL
#define WATER_GLSL

// N, V: world-space normal and direction to the eye; P: surface position.
// refracted: radiance seen through the surface; thickness: path length in water.
// shadow: main-light visibility at the surface.
vec3 shadeWater(vec3 N, vec3 V, vec3 P, vec3 refracted, float thickness, float shadow, FrameData f) {
    vec3 L = f.lightDir.xyz;
    float NoV = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);

    vec3 R = reflect(-V, N);
    R.y = abs(R.y); // nothing below the horizon to reflect: mirror into the sky
    vec3 reflection = skyRadiance(R, f) + skyBodies(R, f, true) * 0.6;
    float RoL = max(dot(R, L), 0.0);
    // Sun/moon glint (sharp core + broad sheen), blocked by shadows.
    reflection += mainLight(f) * shadow * (pow(RoL, 1500.0) * 160.0 + pow(RoL, 160.0) * 2.5);
    // Lanterns, torches and campfires shimmering on the waves.
    vec3 lampGlints = pointLightsSpecular(P, N, V, f, 220.0) * 1.5 * f.moonDir.w; // only once the lamps are lit

    // Beer-Lambert absorption plus single scattering in the water column.
    vec3 transmittance = exp(-f.waterAbsorption.rgb * thickness);
    vec3 sunIn = mainLight(f) * max(L.y, 0.0) * shadow;
    vec3 lighting = sunIn * 0.35 + ambientLight(vec3(0, 1, 0), f) * 0.6 + pointLightsDiffuse(P, vec3(0, 1, 0), f, 1.0) * 0.4;
    vec3 inScatter = f.waterScatter.rgb * lighting * (1.0 - exp(-thickness * 0.8));
    // Light shining through thin wave crests from behind.
    float backLit = pow(clamp(dot(-V, L) * 0.5 + 0.5, 0.0, 1.0), 4.0) * exp(-thickness * 1.5);
    inScatter += f.waterScatter.rgb * mainLight(f) * shadow * backLit * 0.6;

    vec3 transmitted = refracted * transmittance + inScatter;
    return mix(transmitted, reflection, fresnel) + lampGlints;
}

// Procedural capillary/short-wave ripples below the simulation's resolution:
// a sum of travelling waves obeying the deep-water dispersion relation. Returns
// the surface slope (dh/dx, dh/dz). `footprint` is the world size of one pixel;
// octaves finer than a few pixels fade out to avoid aliasing.
vec2 rippleSlope(vec2 p, float t, float footprint, float amplitude) {
    const float kAngles[8] = float[](0.3, 1.9, -0.8, 2.6, 0.9, -1.7, 2.2, -0.2);
    vec2 g = vec2(0.0);
    float amp = amplitude, freq = 1.1;
    for (int i = 0; i < 8; ++i) {
        vec2 dir = vec2(cos(kAngles[i]), sin(kAngles[i]));
        float wavelength = 6.2831853 / freq;
        float lod = clamp(wavelength / (footprint * 8.0) - 1.0, 0.0, 1.0);
        float phase = dot(dir, p) * freq + t * sqrt(9.81 * freq) + float(i) * 1.7;
        g += dir * cos(phase) * amp * freq * lod;
        amp *= 0.72;
        freq *= 1.53;
    }
    return g;
}

vec3 shadeFoam(vec3 N, vec3 P, float shadow, FrameData f) {
    N = normalize(N + vec3(0.0, 0.6, 0.0)); // light scattered between the bubbles reaches overhangs too
    vec3 L = f.lightDir.xyz;
    float wrap = clamp((dot(N, L) + 0.4) / 1.4, 0.0, 1.0);
    vec3 light = mainLight(f) * wrap * 0.8 * shadow + ambientLight(N, f) + pointLightsDiffuse(P, N, f, 0.5);
    return vec3(0.92, 0.95, 0.97) * light;
}

#endif
