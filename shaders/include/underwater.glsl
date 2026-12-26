// Lighting of submerged surfaces: caustics from light refracted by the waves
// and absorption by the water above. Requires scene.glsl.
#ifndef UNDERWATER_GLSL
#define UNDERWATER_GLSL

// Fallback pattern beyond the caustics map (sharp bright ridges, mean ~1).
float proceduralCaustics(vec2 p, float time) {
    float c = 0.0;
    vec2 q = p * 0.9;
    for (int i = 0; i < 3; ++i) {
        float s = float(i) + 1.0;
        vec2 w = q * s + vec2(time * 0.35 * s, -time * 0.27 * s);
        w += vec2(valueNoise(w * 0.7 + time * 0.2), valueNoise(w * 0.7 - time * 0.2)) * 1.6;
        float n = valueNoise(w);
        c += pow(1.0 - abs(n * 2.0 - 1.0), 6.0) / s;
    }
    return 0.4 + c * 1.4;
}

// Caustic intensity (1 = no focusing) at a seabed point.
float causticIntensity(vec3 P, FrameData f) {
    vec2 uv = (P.xz - f.causticsInfo.xy) / f.causticsInfo.z;
    float edge = min(min(uv.x, uv.y), min(1.0 - uv.x, 1.0 - uv.y));
    float mapWeight = f.causticsInfo.w > 0.0 ? smoothstep(0.0, 0.1, edge) : 0.0;
    float fromMap = textureLod(causticsMap, clamp(uv, 0.0, 1.0), 0.0).r;
    return mix(proceduralCaustics(P.xz, f.cameraPos.w), fromMap, mapWeight);
}

// Multiplies sunlight reaching a point `depth` metres below the surface.
vec3 underwaterLight(vec3 P, float depth, FrameData f) {
    vec3 L = f.lightDir.xyz;
    float c = causticIntensity(P, f);
    float caustic = mix(1.0, c, smoothstep(0.0, 0.35, depth) * (1.0 - smoothstep(8.0, 18.0, depth)));
    return caustic * exp(-f.waterAbsorption.rgb * depth * (1.0 + 1.0 / max(L.y, 0.2)) * 0.5);
}

vec3 underwaterAmbient(float depth, FrameData f) { return exp(-f.waterAbsorption.rgb * depth * 1.5); }

#endif
