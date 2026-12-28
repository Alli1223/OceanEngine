#version 460
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"

// Exposure, bloom, filmic tone mapping, vignette and dithering to the swapchain.
layout(set = 0, binding = 0) uniform sampler2D hdr;
layout(set = 0, binding = 1) uniform sampler2D bloom;
layout(push_constant) uniform Push {
    FrameRef frame;
    float bloomStrength;
    float vignette;
    float sharpen; // > 0 when the world was drawn smaller than the window
    float pad;
} pc;
layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

vec3 tonemapACES(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    FrameData f = pc.frame.f;
    int debugView = int(f.fluidParams.w);
    vec3 c = textureLod(hdr, inUV, 0.0).rgb;
    if (pc.sharpen > 0.0) {
        // Scaled up from a smaller picture: an unsharp mask, kept within the neighbours'
        // range so that bright edges (the sun on the water) do not ring.
        vec2 t = 1.0 / vec2(textureSize(hdr, 0));
        vec3 n = textureLod(hdr, inUV + vec2(0.0, -t.y), 0.0).rgb, s = textureLod(hdr, inUV + vec2(0.0, t.y), 0.0).rgb;
        vec3 e = textureLod(hdr, inUV + vec2(t.x, 0.0), 0.0).rgb, w = textureLod(hdr, inUV + vec2(-t.x, 0.0), 0.0).rgb;
        vec3 lo = min(min(min(n, s), min(e, w)), c), hi = max(max(max(n, s), max(e, w)), c);
        c = clamp(c + pc.sharpen * (4.0 * c - n - s - e - w), lo, hi);
    }
    if (debugView >= 2) {
        outColor = vec4(c, 1.0);
        return;
    }
    c += textureLod(bloom, inUV, 0.0).rgb * pc.bloomStrength;
    vec3 mapped = tonemapACES(c * f.projParams.w);
    float grey = dot(mapped, vec3(0.2126, 0.7152, 0.0722));
    mapped = max(mix(vec3(grey), mapped, mix(1.0, f.style.z, f.style.x * (1.0 - 0.85 * f.lightColor.w))), 0.0);
    vec2 q = inUV - 0.5;
    mapped *= 1.0 - pc.vignette * dot(q, q) * 1.6;
    // Dither in display (sRGB) space, where the 8-bit quantisation happens:
    // triangular noise of +-1 level hides banding in the sky gradients.
    vec3 display = pow(max(mapped, vec3(0.0)), vec3(1.0 / 2.2));
    float n = hash12(gl_FragCoord.xy) + hash12(gl_FragCoord.xy + vec2(17.31, 9.73)) - 1.0;
    display += n / 255.0;
    mapped = pow(max(display, vec3(0.0)), vec3(2.2));
    outColor = vec4(mapped, 1.0);
}
