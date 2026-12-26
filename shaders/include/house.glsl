// The rooms of the houses round about. Room must match HouseRoom in engine/world/HouseType.hpp.
#ifndef HOUSE_GLSL
#define HOUSE_GLSL

#include "frame.glsl"

vec3 roomLocal(Room r, vec3 P) {
    vec3 d = P - r.origin.xyz;
    return vec3(r.frame.x * d.x - r.frame.y * d.z, d.y, r.frame.y * d.x + r.frame.x * d.z);
}

bool insideRoom(Room r, vec3 l) {
    vec2 q = abs(l.xz) / r.frame.zw;
    if (max(q.x, q.y) > 1.0 || l.y < r.heights.x) return false;
    float t = r.heights.w < 0.5 ? q.y : r.heights.w < 1.5 ? q.x : max(q.x, q.y);
    return l.y < r.heights.y + r.heights.z * (1.0 - t);
}

// Which room a point is in: 0 = none, otherwise its number + 2 (1 is a ship's cabin).
int houseRoom(vec3 P, FrameData f) {
    float away = length(P - f.cameraPos.xyz);
    for (uint i = 0u; i < f.roomCount; ++i) {
        vec4 origin = f.rooms.r[i].origin;
        if (f.rooms.r[i].count.y > away) break; // the nearest to the camera come first
        vec2 d = P.xz - origin.xz;
        if (dot(d, d) > origin.w * origin.w) continue;
        if (insideRoom(f.rooms.r[i], roomLocal(f.rooms.r[i], P))) return int(i) + 2;
    }
    return 0;
}

// How much of the light between a point in a room and one outside gets through its windows and
// doorways: 0 behind a wall, 1 in a patch of light, with soft edges further away.
float throughOpenings(Room r, vec3 inside, vec3 outside) {
    vec3 a = roomLocal(r, inside), b = roomLocal(r, outside), d = b - a;
    // The wall it leaves through
    vec2 t2 = vec2(abs(d.x) > 1e-4 ? (sign(d.x) * r.frame.z - a.x) / d.x : 1e9, abs(d.z) > 1e-4 ? (sign(d.z) * r.frame.w - a.z) / d.z : 1e9);
    float t = min(t2.x, t2.y);
    if (t > 1.0 || t < 0.0) return 0.0;
    vec3 q = a + d * t;
    float side = t2.y <= t2.x ? (d.z > 0.0 ? 0.0 : 1.0) : (d.x < 0.0 ? 2.0 : 3.0);
    float along = side < 1.5 ? q.x : q.z;
    float soft = 0.02 + 0.045 * length(d) * (1.0 - t), sum = 0.0;
    int count = int(r.count.x);
    for (int i = 0; i < count; ++i) {
        vec4 o = r.openings[i];
        float s = floor(o.y * 0.1);
        if (s != side) continue;
        float across = o.y - 10.0 * s - abs(along - o.x);
        float open = smoothstep(-soft, soft, across) * smoothstep(-soft, soft, q.y - o.z) * smoothstep(-soft, soft, o.w - q.y);
        if (o.z - r.heights.x > 0.4) { // glazing bars
            float bars = max(1.0 - smoothstep(0.014, 0.014 + soft, abs(along - o.x)), 1.0 - smoothstep(0.014, 0.014 + soft, abs(q.y - mix(o.z, o.w, 0.55))));
            open *= 1.0 - bars * min(0.03 / soft, 1.0);
        }
        sum += open;
    }
    return min(sum, 1.0);
}

// The share of a lamp's light that reaches a point (more than all of it from a window: it should show); `room` is where the point is.
float lampReaches(PointLight light, vec3 P, int room, FrameData f) {
    int home = int(light.indoor + 0.5);
    if (home == room) return 1.0;
    if (home >= 2) return room == 0 ? 3.0 * throughOpenings(f.rooms.r[home - 2], light.position, P) : 0.0;
    if (home == 1) return 0.0;
    return room >= 2 ? throughOpenings(f.rooms.r[room - 2], P, light.position) : 1.0;
}

#endif
