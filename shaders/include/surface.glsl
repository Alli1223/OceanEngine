// How a solid surface takes the light of sun, sky and lamps, in the open, indoors and under
// water. Include after scene.glsl, underwater.glsl and hull.glsl.
#ifndef SURFACE_GLSL
#define SURFACE_GLSL

// thin: light shines through (leaves, sails). outdoors: cannot be in a house. gloss, sharp: of the highlight.
// soft: 0 = light in flat tones with crisp borders (toon.glsl), 1 = in gradients, as on a face
// frame: where f was copied from (see shadowFactor).
vec3 litSurface(FrameRef frame, FrameData f, vec3 P, vec3 N, vec3 V, vec3 albedo, bool thin, bool outdoors, float gloss, float sharp, float soft) {
    float viewDepth = -(f.view * vec4(P, 1.0)).z;
    vec3 L = f.lightDir.xyz;
    float shadow = shadowFactor(frame, f, P, N, viewDepth);
    float wrap = thin ? 0.35 : 0.30 * soft;
    float NoL = clamp((dot(N, L) + wrap) / (1.0 + wrap), 0.0, 1.0);
    float direct = NoL * shadow;
    if (thin) {
        // Light through thin leaves.
        float trans = pow(clamp(dot(-V, L), 0.0, 1.0), 3.0) * 0.6 + 0.15;
        direct += shadow * trans * max(-dot(N, L), 0.0) * 1.2;
    }
    vec3 sun = mainLight(f) * mix(celLight(direct, f), 0.92 * smoothstep(0.02, 0.85, direct), soft * f.style.x);
    vec3 ambient = ambientLight(N, f) * mix(0.8, 1.0, shadow);
    float depth = waterDepth(P, f);
    vec3 through = vec3(1.0); // what the water leaves of the sun
    if (depth > 0.0) {
        through = underwaterLight(P, depth, f);
        sun *= through;
        ambient = ambient * underwaterAmbient(depth, f) + underwaterGlow(depth, f);
    }
    gRoom = indoors(P, f) ? 1 : outdoors ? 0 : houseRoom(P, f);
    vec3 lamps = celLamps(pointLightsDiffuse(P, N, f, wrap), f);
    ambient += mainLight(f) * (depth > 0.0 ? 0.0 : 0.05 + 0.02 * N.y); // sunlight scattered back by the surroundings
    // Light bounces between leaves instead of leaving their undersides black.
    if (thin) ambient = max(ambient, 0.55 * ambientLight(vec3(0.0, 1.0, 0.0), f) * (depth > 0.0 ? 0.0 : 1.0));
    if (gRoom == 1) ambient *= 0.30;
    if (gRoom >= 2) ambient *= 0.42; // daylight from the windows
    vec3 color = albedo * (sun + ambient + lamps);

    // Simple specular for non-thin (wet rocks, glossy feathers).
    if (!thin) {
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), sharp);
        color += mainLight(f) * through * shadow * mix(spec, 0.7 * smoothstep(0.5, 0.6, spec), f.style.x * (1.0 - soft)) * gloss;
        // A bright rim on the lit side lifts shapes off the background.
        float rim = smoothstep(0.62, 0.70, (1.0 - max(dot(N, V), 0.0)) * (0.5 + 0.5 * dot(N, L)));
        color += albedo * mainLight(f) * shadow * rim * 0.30 * f.style.x * (depth > 0.0 ? 0.0 : 1.0);
    }
    return color;
}

#endif
