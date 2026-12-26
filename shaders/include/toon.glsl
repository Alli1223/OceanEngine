// The cartoon look: light in flat tones, simplified water, drawn lines. Everything is
// scaled by FrameData.style.x, and 0 gives the natural look.
#ifndef TOON_GLSL
#define TOON_GLSL

// Direct light in three tones with crisp borders.
float celLight(float x, FrameData f) {
    float tones = 0.50 * smoothstep(0.07, 0.12, x) + 0.42 * smoothstep(0.42, 0.47, x);
    return mix(x, tones, f.style.x);
}

// Rounds a positive quantity to steps of a constant ratio, with narrow transitions.
float celSteps(float x, float stepsPerDoubling) {
    float e = log2(max(x, 1e-5)) * stepsPerDoubling;
    return exp2((floor(e) + smoothstep(0.38, 0.62, fract(e))) / stepsPerDoubling);
}

// Pools of lamp light with visible rings.
vec3 celLamps(vec3 light, FrameData f) {
    float m = max(light.r, max(light.g, light.b));
    return m < 1e-4 ? light : light * mix(1.0, celSteps(m, 0.9) / m, f.style.x);
}

// Noise as flat patches instead of a gradient.
float celNoise(float n, FrameData f) { return mix(n, 0.3 + 0.4 * smoothstep(0.47, 0.53, n), f.style.x); }

// Wandering lines between drifting cells, like light playing on water. footprint: size of a pixel.
float cellLines(vec2 p, float time, float width, float footprint) {
    vec2 q = p;
    p += 0.75 * vec2(valueNoise(p * 0.9 + time * 0.15), valueNoise(p * 0.9 + 31.0 - time * 0.15)) + 0.22 * vec2(valueNoise(p * 3.1), valueNoise(p * 3.1 + 11.0));
    vec2 cell = floor(p);
    float first = 8.0, second = 8.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 c = cell + vec2(x, y);
            vec2 centre = c + 0.5 + 0.36 * sin(time * 0.6 + 6.2831853 * vec2(hash12(c), hash12(c + 57.0)));
            float d = length(p - centre);
            if (d < first) {
                second = first;
                first = d;
            } else second = min(second, d);
        }
    // Strokes swell, taper and break off instead of closing into a net.
    float stroke = smoothstep(0.42, 0.70, valueNoise(q * 0.8 + vec2(time * 0.10, 5.0)));
    width *= stroke;
    float soft = max(footprint * 1.2, 0.012);
    return smoothstep(0.05, 0.3, stroke) * (1.0 - smoothstep(width - soft, width + soft, second - first));
}

#endif
