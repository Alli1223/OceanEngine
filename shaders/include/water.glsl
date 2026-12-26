// Water surface shading shared by the simulated fluid and the open ocean.
// Requires scene.glsl.
#ifndef WATER_GLSL
#define WATER_GLSL

// Cartoon water: bands of colour by depth and by the slope of the waves, and hard glints.
vec3 shadeWaterToon(vec3 N, vec3 V, vec3 P, vec3 refracted, float thickness, float shadow, FrameData f) {
    vec3 L = f.lightDir.xyz;
    float depth = celSteps(1.0 + thickness, 1.6) - 1.0;
    vec3 sunIn = mainLight(f) * max(L.y, 0.0) * mix(0.35, 1.0, smoothstep(0.35, 0.65, shadow));
    vec3 lighting = sunIn * 0.38 + ambientLight(vec3(0, 1, 0), f) * 0.62 + celLamps(pointLightsDiffuse(P, vec3(0, 1, 0), f, 1.0), f) * 0.4;

    // Wave faces in three tones: turned to the light, level, turned away.
    vec2 towards = normalize(L.xz + vec2(1e-3));
    float slope = dot(N.xz, towards) + 0.35 * dot(N.xz, V.xz);
    float tone = 0.80 + 0.20 * smoothstep(-0.11, -0.09, slope) + 0.28 * smoothstep(0.10, 0.12, slope);
    vec3 body = f.waterScatter.rgb * vec3(0.9, 1.12, 1.18) * lighting * tone;
    vec3 color = refracted * exp(-f.waterAbsorption.rgb * depth) + body * (1.0 - exp(-depth * 0.8));

    // The sky on the water, in two steps, smooth again towards the horizon.
    float grazing = 1.0 - clamp(dot(N, V), 0.0, 1.0), fresnel = pow(grazing, 5.0);
    float mirrored = 0.03 + 0.13 * smoothstep(0.10, 0.13, fresnel) + 0.17 * smoothstep(0.30, 0.34, fresnel) + 0.35 * smoothstep(0.4, 1.0, fresnel);
    vec3 R = reflect(-V, normalize(N + vec3(0.0, 1.0, 0.0)));
    R.y = abs(R.y);
    color = mix(color, skyRadiance(R, f), mirrored);

    vec3 glint = reflect(-V, N);
    color += mainLight(f) * shadow * (0.9 * smoothstep(0.988, 0.990, dot(glint, L)) + 0.16 * smoothstep(0.955, 0.958, dot(glint, L)));
    vec3 lamps = pointLightsSpecular(P, N, V, f, 90.0) * f.moonDir.w;
    float m = max(lamps.r, max(lamps.g, lamps.b));
    if (m > 1e-4) color += lamps / m * (0.9 * smoothstep(0.5, 0.6, m) + 0.25 * smoothstep(0.10, 0.13, m));
    return color;
}

// N, V: world-space normal and direction to the eye; P: surface position.
// refracted: radiance seen through the surface; thickness: path length in water.
// shadow: main-light visibility at the surface.
vec3 shadeWater(vec3 N, vec3 V, vec3 P, vec3 refracted, float thickness, float shadow, FrameData f) {
    if (f.style.x >= 1.0) return shadeWaterToon(N, V, P, refracted, thickness, shadow, f);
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
    vec3 color = mix(transmitted, reflection, fresnel) + lampGlints;
    return f.style.x > 0.0 ? mix(color, shadeWaterToon(N, V, P, refracted, thickness, shadow, f), f.style.x) : color;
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
    wrap = mix(wrap, 0.72 + 0.28 * smoothstep(0.55, 0.6, wrap), f.style.x);
    vec3 light = mainLight(f) * wrap * 0.8 * shadow + ambientLight(N, f) + pointLightsDiffuse(P, N, f, 0.5);
    return vec3(0.92, 0.95, 0.97) * light;
}

#endif
