// Per-frame constants. Must match FrameDataGPU in engine/render/WorldRenderer.cpp.
#ifndef FRAME_GLSL
#define FRAME_GLSL

#include "buffers.glsl"
#include "waves.glsl"

struct PointLight {
    vec3 position;
    float radius;
    vec3 color;
    float intensity;
    float flicker;   // 0 = steady lamp, 1 = open flame
    float seed;
    float dayFactor; // brightness during the day (lamps switch on at dusk)
    float indoor;    // the room it is in: 0 = outdoors, 1 = a ship's cabin, from 2 up = room of a house (house.glsl)
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer LightBuffer { PointLight l[]; };

// Which lamps and rooms are near a place: a grid on the ground around the camera with a bit for each
// of them (WorldRenderer.cpp, fillNearGrid). Outside it there is neither.
const uint kNearCells = 100u, kNearWords = 9u; // eight words of lamps, one of rooms
const float kNearCell = 8.0;
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer NearBuffer { uint w[]; };

// Sky irradiance, integrated from the sky-view LUT every frame (sky_ambient.comp).
struct AmbientData {
    vec4 skyUp;      // irradiance on an upward-facing surface
    vec4 skyHorizon; // average horizon radiance (fog colour)
    vec4 ground;     // bounce light from below
    vec4 sunHaze;    // horizon radiance towards the main light (forward-scattering fog colour)
};
layout(buffer_reference, std430, buffer_reference_align = 16) buffer AmbientRef { AmbientData a; };

// A boat in the water (HullWater.hpp; see hull.glsl).
struct Hull {
    vec4 position;     // w = speed
    vec4 rotation;     // quaternion
    vec4 extent;       // x = z of the stern, y = z of the bow, z = fullness, w = wake points
    vec4 bounds;       // min xz, max xz
    vec4 sections[32]; // x = half beam, y = keel, z = rim, w = height of the piled-up water
    vec4 wake[40];     // xy = position, z = age, w = strength
    vec4 slams[4];     // xyz = bow when it crashed into a wave, w = age
    vec4 slamMotion[4]; // xz = heading, y = strength, w = speed
    vec4 rooms[4];     // enclosed spaces: z min, z max, y min, y max
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer HullBuffer { Hull h[]; };

// A storm, shower or fog bank (Weather.hpp). amounts: x = storm, y = fog, z = rain, w = cloud.
struct WeatherSystem {
    vec2 center;
    float radius, pad;
    vec4 amounts;
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer WeatherBuffer { WeatherSystem s[]; };

// An enclosed space in a house (HouseType.hpp; see house.glsl).
struct Room {
    vec4 origin;  // of the house; w = radius around it
    vec4 frame;   // cos and sin of its yaw, half size
    vec4 heights; // floor, top of the walls, rise of the roof (0 = flat ceiling), roof shape: ridge along x, along z, hipped
    vec4 count;   // x = openings, y = nearest it comes to the camera (they are sorted by this)
    vec4 openings[10]; // position along the wall, half width + 10 x side (+z, -z, -x, +x), bottom, top
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer RoomBuffer { Room r[]; };

struct FrameData {
    mat4 view;
    mat4 proj;
    mat4 viewProj;
    mat4 invView;
    mat4 invProj;
    mat4 invViewProj;
    mat4 shadowMatrices[4]; // world -> light clip space per cascade
    vec4 cascadeSplits;     // far view depth of each cascade
    vec4 cascadeTexel;      // world size of one shadow texel per cascade
    vec4 shadowParams;      // x = 1 / shadow map size, y = shadow strength, z = shadow distance, w = 1: soft (3x3 taps), 0: one tap
    vec4 cameraPos;         // xyz, w = animation time (seconds)
    vec4 lightDir;          // main directional light (towards it), w = 1 for the sun, 0 for the moon
    vec4 lightColor;        // rgb radiance, w = night factor (0 day .. 1 night)
    vec4 sunDir;            // w = star visibility
    vec4 sunColor;          // rgb = sun radiance, w = moon phase
    vec4 moonDir;           // w = lamp factor (lanterns on)
    vec4 moonColor;         // rgb, w = mist factor
    vec4 resolution;        // xy = size in pixels, zw = 1 / size
    vec4 projParams;        // x = near plane, y = proj[0][0], z = proj[1][1], w = exposure
    vec4 fogParams;         // x = haze density, y = haze height falloff, z = sea level, w = fog bank density
    vec4 fogParams2;        // xy = fog advection offset, z = fog bank height, w = fog bank noise scale
    vec4 wind;              // xy = direction, z = strength, w = gust phase
    vec4 waterAbsorption;   // rgb = absorption per metre, w = thickness scale
    vec4 waterScatter;      // rgb = in-scattering colour, w = refraction strength
    vec4 fluidParams;       // x = particle render radius, y = foam intensity, z = spray density, w = debug view
    vec4 simRegionMin;      // xz = particle domain min (inset), y = 1 if the particle sim is active, w = blend band
    vec4 simRegionMax;      // xz = particle domain max (inset), yw = drift of the rough and calm patches of sea
    vec4 oceanParams;       // x = wave time offset, y = wave count, z = whitecap amount, w = sky intensity
    vec4 regionInfo;        // terrain height map: xy = origin XZ, z = size, w = 1 if valid
    vec4 causticsInfo;      // xy = origin XZ, z = size, w = intensity
    vec4 surfParams;        // x = wave period (s), y = offshore breaker height, z = spray amount, w = time in periods
    vec4 splashes[4];       // xy = position, z = age (s, < 0 = unused), w = strength
    vec4 spouts[8];         // what whales breathe out and throw up: xy = position, z = age (s, < 0 = unused), w = size, 1 = a humpback; < 0: water it falls into
    vec4 seaHere;           // the surface at the camera: x = height, yz = slope. Whoever is below it sees the world through water
    vec4 weatherEverywhere; // amounts common to the whole sea
    vec4 weatherHere;       // amounts at the camera
    vec4 weatherSea;        // xy = mean squared compression of ordinary and storm waves, z = choppiness, w = wind speed here
    vec4 lightning;         // xy = where it struck, z = brightness, w = seed; z = 0: none
    vec4 style;             // cartoon look: x = amount, y = outlines, z = saturation; w = fog march steps
    vec4 air;               // x = what drifts through it (Air in IslandType.hpp), y = how much, z = northern lights, w = snow instead of rain
    uvec4 counts;           // x = point lights, y = frame number, z = boats, w = weather systems
    LightBuffer lights;
    WaveBuffer waves;
    AmbientRef ambient;
    HullBuffer hulls;
    WeatherBuffer weather;
    vec2 rainDrift; // how far the wind has carried the rain
    RoomBuffer rooms;
    uint roomCount, roomPad;
    NearBuffer near;
    vec2 nearOrigin;
    vec4 cut;      // the house that is open from above: xz of its middle, height from which nothing is drawn
    vec4 cutFrame; // cos and sin of its yaw, half size; 0 = there is none
};

layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer FrameRef { FrameData f; };

// Where the words of a place begin in FrameData::near; -1: too far away.
int nearCell(vec2 p, FrameData f) {
    vec2 c = floor((p - f.nearOrigin) / kNearCell);
    if (any(lessThan(c, vec2(0.0))) || any(greaterThanEqual(c, vec2(float(kNearCells))))) return -1;
    return int((uint(c.y) * kNearCells + uint(c.x)) * kNearWords);
}

// Counterpart of WeatherField::at().
vec4 weatherAt(vec2 p, FrameData f) {
    vec4 free = 1.0 - f.weatherEverywhere;
    for (uint i = 0u; i < f.counts.w; ++i) {
        WeatherSystem s = f.weather.s[i];
        float inside = 1.0 - length(p - s.center) / s.radius;
        if (inside <= 0.0) continue;
        free *= 1.0 - s.amounts * vec4(vec3(smoothstep(0.0, 0.55, inside)), smoothstep(0.0, 0.25, inside));
    }
    return 1.0 - free;
}

// Reverse-Z infinite projection: hardware depth d = near / viewDistance.
float linearizeDepth(float d, float near) { return d > 0.0 ? near / d : 1e9; }

// View-space position from screen UV and positive linear depth.
vec3 viewPositionFromDepth(vec2 uv, float linearDepth, vec4 projParams) {
    vec2 ndc = uv * 2.0 - 1.0;
    return vec3(ndc.x * linearDepth / projParams.y, ndc.y * linearDepth / projParams.z, -linearDepth);
}

vec3 srgbToLinear(vec3 c) { return pow(c, vec3(2.2)); }

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float hash13(vec3 p3) {
    p3 = fract(p3 * 0.1031);
    p3 += dot(p3, p3.zyx + 31.32);
    return fract((p3.x + p3.y) * p3.z);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 fr = fract(p);
    vec2 u = fr * fr * (3.0 - 2.0 * fr);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

float valueNoise3(vec3 p) {
    vec3 i = floor(p);
    vec3 fr = fract(p);
    vec3 u = fr * fr * (3.0 - 2.0 * fr);
    float a = mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), u.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), u.x), u.y);
    float b = mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), u.x),
                  mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), u.x), u.y);
    return mix(a, b, u.z);
}

// Where a view ray meets the cloud deck, as seen through a sky that curves down to the horizon.
const float kCloudDeck = 900.0;
vec2 cloudDeckPoint(vec3 dir, FrameData f) { return f.cameraPos.xz + dir.xz * min(kCloudDeck / max(dir.y + 0.09, 0.03), 6000.0); }
// The weather seen in that direction. In the middle of a storm there is no bright horizon.
vec4 weatherOverhead(vec3 dir, FrameData f) {
    vec4 here = f.weatherHere * vec4(0.9, 1.0, 0.9, 0.92);
    vec2 p = cloudDeckPoint(dir, f);
    p += 650.0 * (vec2(valueNoise(p * 0.0021), valueNoise(p * 0.0021 + 40.0)) - 0.5) + 220.0 * (vec2(valueNoise(p * 0.0075 + 9.0), valueNoise(p * 0.0075 + 70.0)) - 0.5); // ragged edges
    return 1.0 - (1.0 - weatherAt(p, f)) * (1.0 - here * smoothstep(0.2, 0.9, here.w));
}

// Interleaved gradient noise (Jimenez 2014), for dithering ray-march start points.
float interleavedGradientNoise(vec2 pixel, uint frame) {
    pixel += 5.588238 * float(frame % 64u);
    return fract(52.9829189 * fract(0.06711056 * pixel.x + 0.00583715 * pixel.y));
}

#endif
