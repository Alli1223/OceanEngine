// The rendered water surface: open-ocean waves plus surf near the shore.
// Requires scene.glsl. A pure function of position and time, so nothing pops or
// swims when the camera moves, and spray can be evaluated without simulation state.
//
// Surf: the region map stores the travel time T(x) of a wave to the nearest shore
// (ShoreMap.cpp). A wave train with period P has its crests where (t + T) / P is an
// integer, so crests refract around the sea floor and arrive parallel to the beach.
// Each wave grows in the shallows, breaks where its height reaches ~0.78 x depth,
// continues as a foaming bore, and runs up the sand as swash.
#ifndef SURF_GLSL
#define SURF_GLSL

const float kSurfMinDepth = 0.35; // must match kMinDepth in ShoreMap.cpp
const float kSurfMaxDepth = 14.0; // no surf in deeper water

// x = terrain height above mean sea level, y = travel time to the shore, z = openness to the sea.
// B-spline filtered: bilinear samples would put creases into the wave fronts.
vec3 shoreMap(vec2 xz, FrameData f) {
    vec2 uv = (xz - f.regionInfo.xy) / f.regionInfo.z;
    if (f.regionInfo.w < 0.5 || any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return vec3(-30.0, 1000.0, 1.0);
    vec2 size = vec2(textureSize(regionMap, 0));
    vec2 p = uv * (size - 1.0); // sample i sits at uv = i / (size - 1)
    vec2 i = floor(p), t = p - i;
    vec2 t2 = t * t, t3 = t2 * t;
    vec2 w0 = (1.0 - 3.0 * t + 3.0 * t2 - t3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * t2 + 3.0 * t3) / 6.0;
    vec2 w3 = t3 / 6.0;
    vec2 g0 = w0 + w1, g1 = 1.0 - g0;
    vec2 a = (i - 1.0 + w1 / g0 + 0.5) / size;
    vec2 b = (i + 1.0 + w3 / g1 + 0.5) / size;
    vec3 r = (textureLod(regionMap, vec2(a.x, a.y), 0.0).rgb * g0.x + textureLod(regionMap, vec2(b.x, a.y), 0.0).rgb * g1.x) * g0.y +
             (textureLod(regionMap, vec2(a.x, b.y), 0.0).rgb * g0.x + textureLod(regionMap, vec2(b.x, b.y), 0.0).rgb * g1.x) * g1.y;
    return r;
}

struct SurfContext { // varies slowly: shared by the finite differences around a point
    vec2 dir;        // direction of travel (towards the shore)
    float height;    // offshore wave height here; 0 = no surf
};

SurfContext surfContext(vec2 x, FrameData f) {
    SurfContext c;
    c.dir = vec2(1.0, 0.0);
    c.height = 0.0;
    float bed = regionTerrainHeight(x, f);
    if (bed < -kSurfMaxDepth - 2.0 || bed > 3.0 || f.surfParams.y <= 0.0) return c;
    const float e = 3.0;
    vec2 grad = vec2(shoreMap(x + vec2(e, 0), f).y - shoreMap(x - vec2(e, 0), f).y,
                     shoreMap(x + vec2(0, e), f).y - shoreMap(x - vec2(0, e), f).y);
    float len = length(grad);
    c.dir = len > 1e-4 ? -grad / len : f.wind.xy;
    // Beaches facing the wind get the full surf, sheltered ones what wraps around the island.
    float exposure = mix(0.35, 1.0, smoothstep(-0.6, 0.6, dot(c.dir, f.wind.xy)));
    // Coves and harbours are calm: hardly any swell finds its way in.
    exposure *= mix(0.12, 1.0, smoothstep(0.04, 0.42, shoreMap(x, f).z));
    // Where fronts from different shores meet, the direction is undefined and the waves cancel.
    c.height = f.surfParams.y * (1.0 + 1.3 * weatherAt(x, f).x) * exposure * smoothstep(0.05, 0.4, len);
    return c;
}

// Uneven arrival along the shore, in periods.
float surfWobble(vec2 x) { return (valueNoise(x * 0.021) - 0.5) * 0.55 + (valueNoise(x * 0.09 + 31.0) - 0.5) * 0.07; }

// Relative height of wave number n: sets of large and small waves, uneven along the crest.
float surfWaveScale(float n, vec2 x) {
    float set = 0.78 + 0.22 * sin(n * 1.05) + 0.3 * (hash12(vec2(n, 3.7)) - 0.5);
    return set * (0.65 + 0.7 * valueNoise(x * 0.045 + vec2(n * 7.31, -n * 3.77)));
}

struct SurfSample {
    vec3 displacement;
    float bed;         // smoothed terrain height
    float height;      // crest-to-trough height of the wave here
    float breaking;    // 0 = unbroken swell .. 1 = bore
    float age;         // seconds since the last crest passed; negative while one approaches
    float swash;       // height of the run-up on the beach at this moment
    float swashAge;    // seconds since the last wave hit the beach
    float weight;
};

// resolution: smallest horizontal feature (m) the caller can represent.
SurfSample sampleSurf(vec2 x, float resolution, SurfContext c, FrameData f) {
    SurfSample s;
    s.displacement = vec3(0.0);
    s.bed = -30.0;
    s.height = s.breaking = s.age = s.swashAge = s.weight = 0.0;
    s.swash = -1.0;
    if (c.height <= 0.0) return s;

    vec3 m = shoreMap(x, f);
    s.bed = m.x;
    float depth = max(-m.x, 0.0);
    s.weight = 1.0 - smoothstep(4.0, kSurfMaxDepth, depth);
    if (s.weight <= 0.0) return s;

    float period = f.surfParams.x;
    float shoreU = f.surfParams.w + surfWobble(x);
    float u = shoreU + m.y / period;
    float n = floor(u + 0.5);
    float fr = u - n; // < 0 ahead of the crest, > 0 behind it, in periods
    s.age = fr * period;

    // Shoaling (Green's law), limited by depth-induced breaking.
    float offshore = c.height * s.weight * surfWaveScale(n, x);
    float shoaled = offshore * clamp(pow(4.0 / max(depth, 0.3), 0.25), 0.8, 1.5);
    float limit = 0.78 * depth;
    s.breaking = smoothstep(0.8, 1.2, shoaled / max(limit, 0.01));
    s.height = min(shoaled, limit + 0.12) * (1.0 - smoothstep(0.0, 0.7, m.x));

    // Asymmetric solitary-wave profile: the front steepens into a wall as it breaks.
    float wavelength = sqrt(9.81 * max(depth, kSurfMinDepth)) * period;
    float back = max(mix(0.10, 0.15, s.breaking), 1.5 * resolution / wavelength);
    float frontMetres = mix(0.10 * wavelength, 0.5 * s.height + 0.12, smoothstep(0.0, 0.7, s.breaking));
    float front = max(frontMetres, 1.5 * resolution) / wavelength;
    float sech = 1.0 / cosh(min(abs(fr) / (fr < 0.0 ? front : back), 20.0));
    // Waves differ in height, so each one must have died out where the next begins (fr = +-0.5).
    float profile = sech * sech * (1.0 - smoothstep(0.35, 0.5, abs(fr)));
    float trough = 0.15 * min(c.height * s.weight, limit + 0.12) * (1.0 - smoothstep(-0.4, 0.3, m.x));
    float eta = s.height * profile - trough;

    // The lip is thrown forward as the wave starts to break, then collapses into the bore.
    float plunge = 4.0 * s.breaking * (1.0 - s.breaking);
    float lean = s.height * profile * profile * (0.35 * s.breaking + 0.6 * plunge) / (1.0 + 2.0 * resolution);
    s.displacement.xz = c.dir * lean;

    // Swash: every wave that reaches the shore surges up the sand and drains back.
    float n0 = floor(shoreU);
    float g = shoreU - n0;
    s.swashAge = g * period;
    float surge = pow(g, 0.62);
    s.swash = (0.12 + 0.62 * c.height * surfWaveScale(n0, x)) * 4.0 * surge * (1.0 - surge) - 0.06;
    float sheet = 0.5 * (m.x + s.swash); // thins out linearly towards its edge
    float k = 0.12;                      // smooth maximum of the wave and the sheet
    float h = clamp(0.5 + 0.5 * (sheet - eta) / k, 0.0, 1.0);
    if (m.x > -3.0) eta = mix(eta, sheet, h) + k * h * (1.0 - h);
    s.displacement.y = eta;
    return s;
}

// Lacy foam texture: bright ridges between cells that open up as the foam thins out.
float foamPattern(vec2 p) {
    p += 0.7 * vec2(valueNoise(p * 0.6), valueNoise(p * 0.6 + 17.0));
    float a = 1.0 - abs(2.0 * valueNoise(p * 1.3) - 1.0);
    float b = 1.0 - abs(2.0 * valueNoise(p * 3.1 + 5.0) - 1.0);
    float c = valueNoise(p * 9.0);
    return a * 0.5 + b * 0.32 + c * 0.18;
}

float surfFoam(SurfSample s, vec2 x, float footprint, float period) {
    if (s.weight <= 0.0) return 0.0;
    float power = s.breaking * smoothstep(0.12, 0.45, s.height);
    // Tumbling front, then a trail of foam that thins out behind the wave.
    float cover = s.age >= 0.0 ? power * (0.25 + 0.75 * exp(-s.age / 1.3)) * exp(-s.age / 3.5) * (1.0 - smoothstep(0.3, 0.5, s.age / period))
                               : power * smoothstep(-0.32, -0.05, s.age);
    // Swash: a bright leading edge and streaks left on the sheet as it drains.
    float sheet = s.displacement.y - s.bed;
    float shore = smoothstep(-0.7, -0.05, s.bed) * step(0.0, sheet);
    cover = max(cover, shore * 0.8 * exp(-s.swashAge / 2.2));
    cover = max(cover, shore * (1.0 - smoothstep(0.03, 0.10, sheet)) * 0.75 * exp(-s.swashAge / 5.0));
    float pattern = mix(foamPattern(x), 0.55, smoothstep(0.15, 0.8, footprint));
    float edge = 1.0 - cover;
    float solid = smoothstep(edge, edge + 0.35, pattern + 0.12 * cover) * smoothstep(0.02, 0.15, cover);
    return solid * mix(0.55, 1.0, smoothstep(0.3, 0.75, pattern));
}

// Rings from things thrown into the water.
float splashHeight(vec2 x, FrameData f) {
    float h = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec4 s = f.splashes[i];
        if (s.z < 0.0) continue;
        float r = length(x - s.xy);
        float front = r - 2.6 * s.z;
        if (abs(front) > 6.0) continue;
        float envelope = exp(-front * front * 0.5) * exp(-s.z * 0.5) * smoothstep(0.0, 0.25, s.z);
        h += s.w * 0.45 * envelope * cos(front * 2.6) / sqrt(1.0 + r * 0.6);
    }
    return h;
}

struct WaterSurface {
    vec3 displacement;
    vec3 normal;
    float jacobian;
    SurfSample surf;
    vec4 weather;
};

// Counterparts of seaGains() (Weather.cpp) and OceanWaves::chop().
vec2 seaGains(vec4 w) { return vec2((1.0 + 0.5 * w.x) * (1.0 - 0.5 * w.y), w.x); }
float waveChop(vec2 gains, FrameData f) {
    float sigma = sqrt(gains.x * gains.x * f.weatherSea.x + gains.y * gains.y * f.weatherSea.y);
    return f.weatherSea.z * min(1.4, 1.0 / (4.5 * 1.4 * max(sigma, 1e-3)));
}

// Patches of rougher and calmer sea drifting with the wind.
float seaState(vec2 x, FrameData f) { return 0.6 + 0.8 * valueNoise(x * 0.006 - f.simRegionMax.yw); }

// Calm in the lee of the land, and higher the further out. Must match offing() in SeaSurface.cpp.
float offing(float travel, float storm) { return mix(0.45, 1.3 - 0.3 * storm, smoothstep(3.0, 30.0, travel)); }

// x0: rest position; footprint: size of a pixel (or texel, or mesh cell) in metres.
WaterSurface sampleWater(vec2 x0, float footprint, FrameData f) {
    float depth = f.fogParams.z - regionTerrainHeight(x0, f);
    vec4 weather = weatherAt(x0, f);
    vec3 shore = shoreMap(x0, f);
    vec2 gains = seaGains(weather) * vec2(offing(shore.y, weather.x), 1.0);
    WaveSample ws = sampleWaves(f.waves, uint(f.oceanParams.y), x0, f.oceanParams.x, footprint, depth,
                                gains * seaState(x0, f) * mix(0.25, 1.0, smoothstep(0.03, 0.45, shore.z)), waveChop(gains, f));
    SurfContext c = surfContext(x0, f);
    float e = max(0.08, footprint);
    WaterSurface w;
    w.weather = weather;
    w.surf = sampleSurf(x0, footprint, c, f);
    w.displacement = ws.displacement + w.surf.displacement;
    w.jacobian = ws.jacobian;
    vec3 tx = ws.tx, tz = ws.tz;
    if (w.surf.weight > 0.0) {
        tx += (sampleSurf(x0 + vec2(e, 0), footprint, c, f).displacement - w.surf.displacement) / e;
        tz += (sampleSurf(x0 + vec2(0, e), footprint, c, f).displacement - w.surf.displacement) / e;
    }
    float ring = splashHeight(x0, f);
    w.displacement.y += ring;
    tx.y += (splashHeight(x0 + vec2(e, 0), f) - ring) / e;
    tz.y += (splashHeight(x0 + vec2(0, e), f) - ring) / e;
    w.normal = normalize(cross(tz, tx));
    return w;
}

// 0 = dry sand, 1 = just washed over. The sand stays dark for a while after the swash drains.
float sandWetness(vec3 P, FrameData f) {
    if (P.y > 1.6 || P.y < -1.0) return P.y < 0.0 ? 1.0 : 0.0;
    SurfContext c = surfContext(P.xz, f);
    if (c.height <= 0.0) return 1.0 - smoothstep(0.0, 0.25, P.y);
    float u = f.surfParams.w + surfWobble(P.xz);
    float wet = 0.0;
    for (int i = 0; i < 3; ++i) {
        float n = floor(u) - float(i);
        float top = 0.06 + 0.62 * c.height * surfWaveScale(n, P.xz);
        float surge = pow(min(u - n, 0.327), 0.62); // the run-up peaks at surge = 0.5
        float reached = top * 4.0 * surge * (1.0 - surge);
        float dry = max(u - n - 0.327, 0.0) * f.surfParams.x / 22.0; // seconds to dry out
        wet = max(wet, (1.0 - smoothstep(reached - 0.05, reached + 0.03, P.y)) * (1.0 - dry));
    }
    return clamp(wet, 0.0, 1.0);
}

#endif
