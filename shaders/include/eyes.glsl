// Eyes, painted on the skin of the face: lids, lashes, iris and glints are lines on the bind
// pose, so nothing sticks out and nothing can poke through. The bones say what they do
// (look, close, frown); characters/Appearance.cpp names the shapes, one row here for each.
#ifndef EYES_GLSL
#define EYES_GLSL

struct EyeShape {
    float wide, up, low; // half the width; from the middle to the upper and the lower lid, metres
    float tilt;          // of the outer corner
    float apex;          // where the upper lid is highest: -1 the nose, 1 the temple
    float iris;          // radius
    float lash;          // thickness of the upper line
    float fold;          // crease above the lid: distance
    int more;            // 1 long lashes, 2 laughter lines, 3 a button: hardly any white
};
const EyeShape kEyeShapes[8] = EyeShape[8](
    EyeShape(0.0325, 0.0225, 0.0175,  0.0015, -0.05, 0.0190, 0.0030, 0.0065, 0),  // round
    EyeShape(0.0355, 0.0175, 0.0130,  0.0055, -0.15, 0.0170, 0.0032, 0.0060, 0),  // almond
    EyeShape(0.0345, 0.0125, 0.0155, -0.0025,  0.10, 0.0175, 0.0036, 0.0095, 0),  // sleepy
    EyeShape(0.0340, 0.0255, 0.0200,  0.0000,  0.00, 0.0232, 0.0028, 0.0060, 0),  // wide
    EyeShape(0.0345, 0.0215, 0.0155,  0.0040,  0.10, 0.0190, 0.0036, 0.0060, 1),  // long lashes
    EyeShape(0.0360, 0.0130, 0.0105,  0.0070,  0.25, 0.0150, 0.0040, 0.0050, 0),  // keen
    EyeShape(0.0335, 0.0180, 0.0085, -0.0030,  0.00, 0.0175, 0.0030, 0.0065, 2),  // kindly
    EyeShape(0.0215, 0.0225, 0.0205,  0.0000,  0.00, 0.0215, 0.0026, 0.0060, 3)); // button

float lidArc(float t, float apex, float roundness) {
    t = clamp((t - apex) / (t < apex ? 1.0 + apex : 1.0 - apex), -1.0, 1.0);
    return pow(1.0 - t * t, roundness);
}
// Height of the two lids at t, from the inner corner (-1) to the outer one (1); face: closed (z), brows up or angry (w)
vec2 lidsAt(EyeShape e, float t, vec4 face) {
    float corner = e.tilt * t, low = corner - e.low * lidArc(t, 0.10, 0.75);
    float up = corner + e.up * (1.0 + 0.14 * max(face.w, 0.0)) * lidArc(t, e.apex, 0.62);
    up -= max(-face.w, 0.0) * 0.55 * e.up * smoothstep(0.7, -0.7, t) * lidArc(t, 0.0, 0.4);
    low += max(-face.w, 0.0) * 0.22 * e.low * lidArc(t, 0.0, 0.7);
    return vec2(mix(max(up, low), low + 0.0004, clamp(face.z, 0.0, 1.0)), low);
}
float strokeTo(vec2 q, vec2 a, vec2 b, float thick) { // tapering off towards b
    vec2 ab = b - a;
    float h = clamp(dot(q - a, ab) / dot(ab, ab), 0.0, 1.0);
    return distance(q, a + h * ab) - thick * (1.0 - 0.85 * h);
}

// color: the skin there, painted over. Returns the light of the glints, 0 to 1.
float paintEyes(inout vec3 color, vec3 iris, int shape, vec4 face, vec3 p) {
    if (p.z < 0.05 || abs(p.y - 1.455) > 0.060 || abs(p.x) > 0.13) return 0.0;
    float side = p.x > 0.0 ? 1.0 : -1.0;
    EyeShape e = kEyeShapes[clamp(shape, 0, 7)];
    vec2 q = vec2(atan(abs(p.x), p.z) * 0.165 - 0.0635, p.y - 1.452); // unrolled: to the temple, up
    float px = max(0.7 * length(fwidth(p)), 0.00012);
    float t = q.x / e.wide;
    vec2 lids = lidsAt(e, t, face), ahead = lidsAt(e, t + 0.04, face);
    vec2 slope = (ahead - lids) / (0.04 * e.wide), steep = 1.0 / sqrt(1.0 + min(slope * slope, 9.0));
    float below = (lids.x - q.y) * steep.x, above = (q.y - lids.y) * steep.y;
    float within = smoothstep(1.03, 0.97, abs(t)), open = 1.0 - clamp(face.z, 0.0, 1.0);

    // The skin round it: a little deeper, a crease over the lid, a soft line beneath
    vec3 shaded = color * vec3(0.66, 0.52, 0.48);
    color = mix(color, shaded, 0.30 * exp(-dot(q / vec2(e.wide * 1.25, 0.030), q / vec2(e.wide * 1.25, 0.030)) * 1.6));
    float crease = abs(below + e.fold * (0.55 + 0.45 * open)) - 0.0007;
    color = mix(color, shaded, 0.70 * (1.0 - smoothstep(-px, px, crease)) * smoothstep(0.95, 0.55, abs(t)));
    color = mix(color, shaded, 0.75 * (1.0 - smoothstep(-px, px, abs(above + 0.0004) - 0.0008)) * smoothstep(1.0, 0.6, abs(t)));
    if (e.more == 2) // laughter lines
        for (int i = -1; i <= 1; ++i) {
            vec2 a = vec2(e.wide * 1.16, e.tilt + 0.0055 * float(i)), b = a + vec2(0.0095, 0.0048 * float(i));
            color = mix(color, shaded, 0.7 * (1.0 - smoothstep(-px, px, strokeTo(q, a, b, 0.0009))));
        }

    // The eye itself
    float inside = smoothstep(-px, px, min(below, above)) * within * smoothstep(0.02, 0.12, open);
    vec2 middle = vec2(0.0, 0.10 * (e.up - e.low) + 0.0008);
    vec2 at = middle + vec2(side * face.x * 0.030, face.y * 0.022);
    vec2 d = (q - at) / e.iris;
    float r = length(d * vec2(1.0, 0.94)), edge = px / e.iris;
    vec3 white = vec3(0.82, 0.78, 0.71);
    vec3 deep = iris * 0.42, bright = min(iris * 2.3 + 0.03, vec3(0.85));
    vec3 ball = mix(white, deep, 1.0 - smoothstep(0.98 - edge, 0.98 + edge, r));
    vec3 colour = mix(iris * 0.95, bright, smoothstep(0.25, -0.75, d.y)); // lit from below, as light falls through
    ball = mix(ball, colour, 1.0 - smoothstep(0.84 - edge, 0.84 + edge, r));
    ball = mix(ball, vec3(0.010, 0.007, 0.008), 1.0 - smoothstep(0.50 - edge, 0.50 + edge, r));
    if (e.more == 3) ball = mix(ball, mix(iris * 0.16, iris * 1.5 + 0.01, smoothstep(0.35, -0.95, d.y)), 1.0 - smoothstep(0.98 - edge, 0.98 + edge, r));
    ball *= mix(0.62, 1.0, smoothstep(0.0, 0.0075, below)); // in the shade of the lid
    color = mix(color, ball, inside);

    // Lashes: a line that grows towards the temple and runs out in a point
    vec3 ink = mix(vec3(0.020, 0.012, 0.010), color * 0.1, 0.2);
    float beyond = max(t - 1.0, 0.0) * e.wide;
    float thick = e.lash * mix(0.35, 1.0, smoothstep(-1.0, 0.45, t)) * smoothstep(-1.04, -0.9, t);
    float line = t > 1.0 ? strokeTo(q, vec2(e.wide * 0.99, e.tilt + 0.0002), vec2(e.wide * 1.0 + 0.0065, e.tilt + 0.0045 * open + 0.0004), 0.42 * e.lash) : max(-below - thick, below - 0.0006);
    color = mix(color, ink, (1.0 - smoothstep(-px, px, line)) * smoothstep(0.009, 0.006, beyond) * smoothstep(-1.01, -0.96, t));
    if (e.more == 1)
        for (int i = 0; i < 3; ++i) {
            float along = 0.50 + 0.22 * float(i);
            vec2 a = vec2(along * e.wide, lidsAt(e, along, face).x + 0.001);
            vec2 b = a + vec2(0.0055 + 0.0022 * float(i), mix(-0.0060, 0.0095 - 0.0016 * float(i), open));
            color = mix(color, ink, 1.0 - smoothstep(-px, px, strokeTo(q, a, b, 0.0016)));
        }

    // Glints: a large one up on the side of the light, a small one across from it
    vec2 g = vec2(d.x * side, d.y);
    float glint = 1.0 - smoothstep(0.25 - edge, 0.25 + edge, length((g - vec2(0.36, 0.40)) * vec2(1.0, 0.85)));
    glint = max(glint, 0.55 * (1.0 - smoothstep(0.11 - edge, 0.11 + edge, distance(g, vec2(-0.38, -0.42)))));
    return glint * inside;
}

#endif
