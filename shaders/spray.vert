#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "surf.glsl"
#include "hull.glsl"

// Spray without simulation state: droplet candidates sit on a world-anchored
// scatter around the camera. When a breaking crest passes one, it follows a
// ballistic arc from there; every droplet's position is a function of time only.
layout(push_constant) uniform Push { FrameRef frame; } pc;

layout(location = 0) out vec2 outCorner;
layout(location = 1) out float outAlpha;
layout(location = 2) out float outLinearDepth;
layout(location = 3) out float outMist; // > 0: soft wisp, value = noise seed

const vec2 kCorners[4] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(1, 1));
const float kTile = 70.0;
const int kSlamDroplets = 3000; // per crash of a bow into a wave, taken after the splashes
const int kSpindrift = 70000;
const int kSplashDroplets = 700; // per splash and spout, taken from the front of the range
const int kSpouts = 8;
const int kFront = (4 + kSpouts) * kSplashDroplets;

void emit(vec3 P, vec3 velocity, float age, float life, float radius, float alpha, FrameData f) {
    if (indoors(P, f)) return;
    vec3 centre = (f.view * vec4(P, 1.0)).xyz;
    vec3 v = (f.view * vec4(velocity, 0.0)).xyz;
    // Droplets never shrink below a pixel (they fade instead) and stretch along their motion.
    float pixel = max(-centre.z, 0.1) * 2.0 / (abs(f.projParams.z) * f.resolution.y);
    float r = max(radius, pixel * 0.8);
    alpha *= min(radius * radius / (r * r), 1.0);
    vec2 along = length(v.xy) > 0.1 ? normalize(v.xy) : vec2(0.0, 1.0);
    vec2 corner = kCorners[gl_VertexIndex];
    vec2 offset = along * corner.y * r * (1.0 + 0.12 * length(v.xy)) + vec2(-along.y, along.x) * corner.x * r;
    gl_Position = f.proj * vec4(centre + vec3(offset, 0.0), 1.0);
    outCorner = corner;
    outAlpha = alpha * smoothstep(0.0, 0.08, age) * (1.0 - smoothstep(0.5 * life, life, age)) * smoothstep(0.3, 1.2, -centre.z);
    outLinearDepth = -centre.z;
}

void main() {
    FrameData f = pc.frame.f;
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0); // clipped
    outCorner = vec2(0.0);
    outAlpha = 0.0;
    outLinearDepth = 0.0;
    outMist = 0.0;
    int id = gl_InstanceIndex;
    vec3 rnd = vec3(hash12(vec2(id & 1023, id >> 10) + 0.5), hash12(vec2(id >> 10, id & 1023) + 71.3),
                    hash12(vec2(id & 511, id >> 9) + 143.9));

    int slot = id / kSplashDroplets;
    if (slot < 4) {
        vec4 s = slot == 0 ? f.splashes[0] : slot == 1 ? f.splashes[1] : slot == 2 ? f.splashes[2] : f.splashes[3]; // constant indices: a copy indexed at run time would sit in slow local memory (see shadowFactor)
        const float life = 1.4;
        if (s.z < 0.0 || s.z > life) return;
        // A crown thrown outwards around a taller, thinner central jet.
        float angle = rnd.x * 6.2831853;
        float fall = rnd.y * rnd.y; // most droplets are slow, a few fly far
        bool jet = (id % 5) == 0;
        float outward = jet ? 0.5 * rnd.z : 0.9 + 1.6 * fall + 0.5 * rnd.z;
        float up = jet ? 2.0 + 4.5 * fall : 1.2 + 2.6 * fall + 0.7 * sin(angle * 5.0) * rnd.z;
        vec3 v = vec3(cos(angle) * outward, up, sin(angle) * outward) * sqrt(s.w);
        vec3 p0 = vec3(s.x + cos(angle) * 0.25, 0.0, s.y + sin(angle) * 0.25);
        p0.y = f.fogParams.z + sampleWater(s.xy, 0.5, f).displacement.y;
        vec3 p = p0 + v * s.z;
        if ((id & 3) == 0) {
            p.y -= 1.6 * s.z * s.z; // mist falls slowly
            outMist = 1.0 + 50.0 * rnd.x;
            emit(p, vec3(0.0), s.z, life, 0.15 + 0.35 * s.z, 0.05, f);
            return;
        }
        p.y -= 4.905 * s.z * s.z;
        emit(p, v - vec3(0.0, 9.81 * s.z, 0.0), s.z, life, 0.004 + 0.011 * rnd.z * rnd.z, 0.7, f);
        return;
    }

    // Whales: a plume of breath that spreads as it climbs, hangs for a moment and drifts down; water thrown up where one falls.
    if (slot < 4 + kSpouts) {
        vec4 s = pc.frame.f.spouts[slot - 4];
        if (s.z < 0.0) return;
        // Drawn as jets, each with its own way to go: together they are ragged, never a ball.
        float size = abs(s.w), r = hash12(vec2(id & 1023, id >> 10) + 311.3);
        bool breath = s.w > 0.0;
        float jet = floor(rnd.x * (breath ? 11.0 : 17.0)), own = hash12(vec2(jet, 7.0 + floor(s.x))), own2 = hash12(vec2(jet, 31.0 + floor(s.y)));
        float angle = 6.2831853 * (jet + 0.9 * own) / (breath ? 11.0 : 17.0) + 0.35 * (r - 0.5);
        vec3 around = vec3(cos(angle), 0.0, sin(angle));
        vec3 foot = vec3(s.x, f.fogParams.z + sampleWater(s.xy, 0.5, f).displacement.y, s.y);
        bool mist = (id & 1) != 0;
        if (breath) {
            float along = rnd.y, age = s.z - 0.55 * (1.0 - along), life = 0.9 + 1.5 * rnd.z, high = 5.4 * size; // the first of it goes highest
            if (age < 0.0 || age > life) return;
            float slowed = exp(-3.0 * age), risen = 1.0 - slowed;
            vec3 way = (vec3(0.0, 1.0, 0.0) + around * (0.10 + 0.34 * own2)) * (0.45 + 0.55 * own) * (0.25 + 0.75 * along);
            vec3 p = foot + vec3(0.0, 0.3 * size, 0.0) + way * (high * risen) - vec3(0.0, (mist ? 0.35 : 1.3) * age * age, 0.0);
            p += (vec3(rnd.z, r, hash12(vec2(id, 3.0))) - 0.5) * high * 0.13 * risen;
            if (mist) {
                outMist = 1.0 + 50.0 * rnd.x;
                emit(p, vec3(0.0), age, life, high * (0.020 + 0.065 * risen), 0.13, f);
            } else emit(p, way * (3.0 * high * slowed) - vec3(0.0, 2.6 * age, 0.0), age, life, (0.014 + 0.030 * r * r) * sqrt(size), 0.9, f);
        } else {
            float power = 1.15 * sqrt(size), age = s.z - 0.18 * r * power, life = 0.5 + 1.9 * power * (0.4 + 0.6 * rnd.z);
            if (age < 0.0 || age > life) return;
            bool crown = jet < 12.0; // thrown outwards; the rest goes nearly straight up
            float along = pow(rnd.y, 1.15); // from the water to the tip of the jet
            vec3 v = power * along * (around * (crown ? 3.0 + 3.6 * own2 : 1.5 * own2) + vec3(0.0, crown ? 4.0 + 4.5 * own : 7.5 + 4.5 * own, 0.0));
            vec3 p = foot + around * ((crown ? 2.6 : 0.9) * size) + v * age + (vec3(rnd.z, r, hash12(vec2(id, 3.0))) - 0.5) * power * (0.4 + 1.1 * age);
            p.y -= (mist ? 4.0 : 4.905) * age * age;
            if (p.y < foot.y - 0.5) return;
            if (mist) {
                outMist = 1.0 + 50.0 * rnd.x;
                emit(p, vec3(0.0), age, life, power * (0.24 + 0.55 * age) * (1.25 - 0.5 * along), 0.42, f);
            } else emit(p, v - vec3(0.0, 9.81 * age, 0.0), age, life, power * (0.018 + 0.055 * r * r), 0.95, f);
        }
        return;
    }

    // Sheets of water thrown up on both sides of a bow.
    int slam = (id - kFront) / kSlamDroplets;
    if (slam < int(f.counts.z) * 4) {
        vec4 s = f.hulls.h[slam / 4].slams[slam % 4], m = f.hulls.h[slam / 4].slamMotion[slam % 4];
        float delay = 0.35 * rnd.z * rnd.z, age = s.w - delay, power = m.y;
        const float life = 1.7;
        if (s.w < 0.0 || age < 0.0 || age > life || rnd.x > 0.3 + 0.7 * power) return;
        float r = hash12(vec2(id & 1023, id >> 10) + 211.7), side = (id & 1) == 0 ? 1.0 : -1.0;
        vec3 ahead = vec3(m.x, 0.0, m.z), beam = vec3(m.z, 0.0, -m.x) * side;
        float aft = 4.5 * rnd.y; // along the shoulder of the bow
        vec3 p = s.xyz + ahead * (m.w * delay - aft) + beam * (0.2 + max(hullHalfWidth(f.hulls, uint(slam / 4), f.hulls.h[slam / 4].extent.y - 0.8 - aft, 0.3), 0.15)) + vec3(0.0, 0.2, 0.0);
        float throwing = (0.45 + 0.55 * power) * (1.0 - 0.6 * rnd.y);
        vec3 v = ahead * m.w * 0.55 + beam * (1.2 + 3.4 * r) * throwing + vec3(0.0, (2.2 + 5.2 * rnd.z * (0.4 + 0.6 * r)) * throwing, 0.0);
        if (id % 5 == 0) {
            outMist = 1.0 + 50.0 * r;
            p += v * vec3(0.8, 0.7, 0.8) * age - vec3(0.0, 1.8 * age * age, 0.0);
            emit(p, vec3(0.0), age, life, 0.22 + 0.5 * age, 0.07, f);
        } else {
            p += v * age - vec3(0.0, 4.905 * age * age, 0.0);
            emit(p, v - vec3(0.0, 9.81 * age, 0.0), age, life, 0.008 + 0.02 * r * r * r, 0.8, f);
        }
        return;
    }

    // Spindrift: the wind tears the tops off storm waves.
    int torn = id - kFront - 4 * kSlamDroplets * int(f.counts.z);
    if (f.weatherHere.x > 0.12 && torn < kSpindrift) {
        const float tile = 110.0;
        vec2 x = rnd.xy * tile;
        x += tile * round((f.cameraPos.xz - x) / tile);
        float life = 0.9 + 0.8 * rnd.z, cycle = life + 0.5;
        float age = mod(f.cameraPos.w + rnd.x * 37.0, cycle);
        if (age > life) return;
        vec4 w = weatherAt(x, f);
        vec2 gains = seaGains(w) * seaState(x, f) * vec2(offing(shoreMap(x, f).y, w.x), 1.0);
        float depth = f.fogParams.z - regionTerrainHeight(x, f);
        WaveSample ws = sampleWaves(f.waves, uint(f.oceanParams.y), x, f.oceanParams.x - age, 0.6, depth, gains, waveChop(gains, f));
        if (ws.jacobian > 0.60 + 0.12 * rnd.y || ws.displacement.y < 0.3) return;
        float r = hash12(vec2(id & 511, id >> 9) + 17.7);
        float wind = f.weatherSea.w * (0.35 + 0.35 * r);
        vec3 v = vec3(f.wind.x * wind, 0.6 + 2.2 * r * rnd.z, f.wind.y * wind);
        vec3 p = vec3(x.x, f.fogParams.z, x.y) + ws.displacement;
        if ((id & 3) != 0) {
            outMist = 1.0 + 50.0 * r;
            p += v * age - vec3(0.0, 0.9 * age * age, 0.0);
            emit(p, v * 0.8, age, life, 0.16 + 0.55 * age, 0.055 * w.x, f);
        } else {
            p += v * age - vec3(0.0, 3.0 * age * age, 0.0);
            emit(p, v, age, life, 0.008 + 0.014 * r * r, 0.7, f);
        }
        return;
    }

    vec2 x = rnd.xy * kTile;
    x += kTile * round((f.cameraPos.xz - x) / kTile);
    if (length(x - f.cameraPos.xz) > 0.5 * kTile) return;
    float bed = regionTerrainHeight(x, f);
    if (bed > -0.15 || bed < -5.0) return;
    SurfContext c = surfContext(x, f);
    if (c.height <= 0.0) return;

    // The most recent crest over this point, and the time since it threw this droplet.
    float period = f.surfParams.x;
    float u = f.surfParams.w + surfWobble(x) + shoreMap(x, f).y / period;
    float n = floor(u);
    float life = 0.55 + 0.6 * rnd.z;
    float age = (u - n) * period - 0.25 * rnd.y;
    if (age < 0.0 || age > life) return;
    float r1 = hash12(vec2(id & 1023, n) + 11.1), r2 = hash12(vec2(id >> 7, n) + 57.7);

    // Same height and breaking criterion as sampleSurf().
    float depth = -bed;
    float shoaled = c.height * (1.0 - smoothstep(4.0, kSurfMaxDepth, depth)) * surfWaveScale(n, x) *
                    clamp(pow(4.0 / max(depth, 0.3), 0.25), 0.8, 1.5);
    float breaking = smoothstep(0.8, 1.2, shoaled / (0.78 * depth));
    float H = min(shoaled, 0.78 * depth + 0.12);
    // Strongest where the lip lands, a little all along the bore.
    float strength = (0.35 + 0.65 * 4.0 * breaking * (1.0 - breaking)) * smoothstep(0.0, 0.2, breaking) * smoothstep(0.2, 0.9, H);
    if (r1 > strength * f.surfParams.z) return;

    float speed = sqrt(9.81 * max(depth, kSurfMinDepth));
    vec3 v = vec3(c.dir.x, 0.0, c.dir.y) * speed * (0.75 + 0.5 * r2) +
             vec3(rnd.x - 0.5, 0.0, rnd.z - 0.5) * 1.2 + vec3(0.0, sqrt(H) * (0.6 + 2.4 * r1 / max(strength, 0.1) * rnd.y), 0.0);
    vec3 p = vec3(x.x, f.fogParams.z + H * (0.55 + 0.3 * r2), x.y) + v * age + vec3(0.0, -4.905 * age * age, 0.0);
    if ((id & 1) == 0) { // fine mist torn off the crest
        outMist = 1.0 + 50.0 * rnd.x;
        p = vec3(x.x, f.fogParams.z + H * (0.6 + 0.5 * r2), x.y) + v * vec3(0.7, 0.35, 0.7) * age;
        emit(p, vec3(0.0), age, life, 0.18 + 0.35 * r2, 0.028, f);
        return;
    }
    emit(p, v - vec3(0.0, 9.81 * age, 0.0), age, life, 0.008 + 0.016 * r2 * r2, 0.8, f);
}
