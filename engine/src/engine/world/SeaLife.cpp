#include "engine/world/SeaLife.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {
constexpr float kTau = 6.28318530718f;
constexpr float kCell = 1000.0f, kDeep = -14.0f;

struct Style {
    const char *one, *many;
    float length, beat;
    IntRange members;
    float speed, stroke;   // m/s; radians per second of the tail
    Range radius;          // of their rounds
    float apart;           // metres between them
    // Whales: breathe a few times in a row, then stay down
    float period;          // seconds from one row to the next
    int breaths;
    float between;         // seconds
    float back, cruise, dive; // height of the middle of the body: breathing, in between, and far down
    bool flukes;           // shows its tail when it goes down
    float breaches;        // chance to leap, each time it is down
    float leap;            // how high the middle of its body gets
};
constexpr std::array<Style, static_cast<size_t>(SeaCreature::Count)> kStyles{{
    {"a humpback whale", "humpback whales", 13.0f, 0.55f, {1, 3}, 2.6f, 1.3f, {120.0f, 260.0f}, 17.0f, 72.0f, 3, 11.0f, -0.62f, -3.4f, -13.0f, true, 0.35f, 3.4f},
    {"an orca", "orcas", 7.0f, 0.38f, {3, 6}, 4.0f, 2.6f, {110.0f, 220.0f}, 9.0f, 52.0f, 4, 6.5f, -0.42f, -2.2f, -8.0f, false, 0.25f, 2.6f},
    {"a dolphin", "dolphins", 2.8f, 0.16f, {5, 11}, 5.5f, 8.0f, {70.0f, 170.0f}, 3.4f, 5.0f, 0, 0.0f, 0.0f, -0.9f, -1.6f, false, 0.0f, 0.0f},
}};
const Style& styleOf(SeaCreature kind) { return kStyles[static_cast<size_t>(kind)]; }

float bump(float x, float width) { return std::exp(-(x * x) / (width * width)); }
float step(float a, float b, float x) { return glm::smoothstep(a, b, x); }

struct Dive {
    float height = 0.0f, pitch = 0.0f, roll = 0.0f, arch = 0.0f, blow = -1.0f, splash = -1.0f;
};

// c: seconds into the round, 0..period
Dive whale(const Style& s, uint32_t chance, float c) {
    Dive d;
    constexpr float kFirst = 7.0f; // nothing of a breath may be left over where one round meets the next
    const float last = kFirst + s.between * static_cast<float>(s.breaths - 1);
    float shown = 0.0f;
    for (int i = 0; i < s.breaths; ++i) {
        const float at = kFirst + s.between * static_cast<float>(i), here = bump(c - at, 2.1f);
        shown = std::max(shown, here);
        // The back rolls over: nose up on the way to the surface, down on the way back
        d.pitch += 0.16f * (bump(c - at + 1.9f, 1.4f) - bump(c - at - 1.9f, 1.4f));
        if (const float since = c - at + 0.7f; since >= 0.0f && since < 6.0f) d.blow = since; // as soon as its head is out
    }
    const float gone = last + 2.2f;
    const float down = step(gone + (s.flukes ? 3.2f : 0.0f), gone + 13.0f, c) * (1.0f - step(s.period - 9.0f, s.period, c));
    d.height = glm::mix(glm::mix(s.cruise, s.back, shown), s.dive, down);
    d.arch = 0.013f * (13.0f / s.length) * shown;
    if (s.flukes) { // stands on its head for a moment, with its tail in the air
        const float over = step(gone - 0.4f, gone + 2.4f, c) * (1.0f - step(gone + 5.0f, gone + 11.0f, c));
        d.pitch = glm::mix(d.pitch, -1.08f, over);
        d.height = glm::mix(d.height, std::min(d.height, -2.35f), over * (1.0f - down));
    }
    if (static_cast<float>(chance % 1000u) < 1000.0f * s.breaches) { // straight up out of the deep, and down on its side
        const float top = 0.5f * (gone + 13.0f + s.period - 9.0f) + 1.0f, x = c - top;
        constexpr float kFall = 3.6f; // half of what pulls it down: a little less than there is, for something so big
        const float launch = std::sqrt((s.leap + 6.0f) / kFall), fallen = std::sqrt((s.leap + 1.0f) / kFall);
        const float side = chance & 1024u ? 1.0f : -1.0f;
        float height = d.height, much = 0.0f;
        if (x > -launch - 4.0f && x <= -launch) {
            const float u = (x + launch + 4.0f) / 4.0f;
            height = glm::mix(s.dive, -6.0f, std::pow(u, 2.0f * kFall * launch * 4.0f / (-6.0f - s.dive))), much = step(0.0f, 0.5f, u);
        } else if (x > -launch && x <= fallen) height = s.leap - kFall * x * x, much = 1.0f;
        else if (x > fallen && x < fallen + 7.0f) {
            const float u = x - fallen; // goes under with what is left of its fall, slower and slower
            height = -1.0f - 3.4f * (1.0f - std::exp(-1.6f * u)), much = 1.0f - step(3.0f, 7.0f, u);
        }
        d.height = glm::mix(d.height, height, much);
        d.pitch = glm::mix(d.pitch, glm::mix(1.22f, -0.10f, step(-0.35f, fallen + 0.1f, x)), much);
        d.roll = side * 1.9f * step(-0.6f, fallen, x) * (1.0f - step(fallen + 1.0f, fallen + 6.0f, x));
        if (x >= fallen - 0.3f) d.splash = x - fallen + 0.3f; // as its side touches the water
    }
    return d;
}
} // namespace

const char* creatureName(SeaCreature kind, bool many) { return many ? styleOf(kind).many : styleOf(kind).one; }
float creatureLength(SeaCreature kind) { return styleOf(kind).length; }
float creatureBeat(SeaCreature kind) { return styleOf(kind).beat; }

static std::optional<Pod> makePod(const WorldGenerator& world, int32_t cx, int32_t cz) {
    Rng rng(hash2i(cx, cz, world.params().seed), 0x5ea11feu);
    // Near the start there is always one of each: those who have just set out meet them.
    const bool whales = cx == 0 && cz == 1, dolphins = cx == -1 && cz == 0;
    if (!rng.chance(0.55f) && !whales && !dolphins) return std::nullopt;
    const float which = rng.uniform();
    for (int attempt = 0; attempt < 14; ++attempt) {
        Pod pod;
        pod.seed = rng.next();
        pod.centre = (glm::vec2(static_cast<float>(cx), static_cast<float>(cz)) + glm::vec2(rng.uniform(), rng.uniform())) * kCell;
        const auto land = world.nearestIsland(pod.centre, 1100.0f);
        const bool cold = land && world.type(*land).id == "snowy";
        pod.kind = dolphins ? SeaCreature::Dolphin : whales || which < 0.52f ? (cold ? SeaCreature::Orca : SeaCreature::Humpback) : SeaCreature::Dolphin;
        const Style& s = styleOf(pod.kind);
        pod.radius = rng.range(s.radius.min, s.radius.max) * (1.0f - 0.04f * static_cast<float>(attempt));
        pod.members = rng.rangeInt(s.members.min, s.members.max);
        pod.way = rng.chance(0.5f) ? 1.0f : -1.0f;
        bool deep = true;
        for (int i = 0; i < 24 && deep; ++i) // with room on either side for those who do not swim in line
            for (const float r : {pod.radius - 30.0f, pod.radius, pod.radius + 30.0f}) {
                const float a = kTau * static_cast<float>(i) / 24.0f;
                deep = deep && world.height(pod.centre + r * glm::vec2(std::cos(a), std::sin(a))) < kDeep;
            }
        if (deep) return pod;
    }
    return std::nullopt;
}

std::optional<Pod> podInCell(const WorldGenerator& world, int32_t cx, int32_t cz) {
    struct Known {
        uint64_t world = 0;
        int32_t x = 0, z = 0;
        std::optional<Pod> pod;
    };
    thread_local std::vector<Known> known(256);
    Known& k = known[static_cast<size_t>((cx & 15) | ((cz & 15) << 4))];
    if (k.world != world.id() || k.x != cx || k.z != cz) k = {world.id(), cx, cz, makePod(world, cx, cz)};
    return k.pod;
}

void podsNear(const WorldGenerator& world, glm::vec2 p, float reach, std::vector<Pod>& out) {
    const float all = reach + 260.0f;
    const glm::ivec2 lo{glm::floor((p - all) / kCell)}, hi{glm::floor((p + all) / kCell)};
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const auto pod = podInCell(world, x, z); pod && std::abs(glm::length(pod->centre - p) - pod->radius) < reach) out.push_back(*pod);
}

namespace {
double leaderAngle(const Pod& pod, double time) { return static_cast<double>(pod.seed % 6283u) * 0.001 + time * static_cast<double>(styleOf(pod.kind).speed / pod.radius); }
} // namespace

glm::vec2 podPosition(const Pod& pod, double time) {
    const auto a = static_cast<float>(std::fmod(leaderAngle(pod, time), static_cast<double>(kTau))) * pod.way;
    return pod.centre + pod.radius * glm::vec2(std::cos(a), std::sin(a));
}

bool podShows(const Pod& pod, double time) {
    if (pod.kind == SeaCreature::Dolphin) return true;
    for (int i = 0; i < pod.members; ++i) {
        const SwimPose p = swim(pod, i, time);
        if (p.position.y > -4.5f || (p.splash >= 0.0f && p.splash < 6.0f)) return true;
    }
    return false;
}

SwimPose porpoise(uint32_t seed, double time, float speed) {
    Rng rng(seed);
    const float period = rng.range(4.2f, 6.0f), phase = rng.range(0.0f, period), high = rng.range(1.0f, 1.9f);
    const double turn = (time + static_cast<double>(phase)) / static_cast<double>(period);
    const uint32_t chance = hashCombine(seed, static_cast<uint32_t>(static_cast<int64_t>(std::floor(turn))));
    constexpr float kAir = 1.15f; // seconds from leaving the deep to being back in it
    const float leap = (chance & 3u) == 0u ? 0.35f : 1.0f; // every now and then it only comes up to breathe
    auto height = [&](float c) {
        c -= period * std::floor(c / period);
        return c < kAir ? -0.7f + (0.7f + high * leap) * std::sin(0.5f * kTau * c / kAir) : -0.7f - 1.1f * std::sin(0.5f * kTau * (c - kAir) / (period - kAir));
    };
    const auto c = static_cast<float>(turn - std::floor(turn)) * period;
    SwimPose p;
    p.position.y = height(c);
    p.forward = glm::normalize(glm::vec3(0.0f, (height(c + 0.16f) - height(c - 0.16f)) / 0.32f / speed, 1.0f));
    p.stroke = static_cast<float>(std::fmod(time * 8.0, static_cast<double>(kTau))) + phase;
    p.arch = c < kAir ? 0.10f * std::sin(0.5f * kTau * c / kAir) : 0.0f;
    if (leap > 0.5f && chance % 11u == 0u && c < kAir) p.roll = kTau * step(0.1f, 0.9f, c / kAir); // for fun
    const float in = c - 0.86f * kAir;
    if (in >= 0.0f && leap > 0.5f) p.splash = in;
    if (c >= 0.12f * kAir && c < 1.4f && leap < 0.5f) p.blow = c - 0.12f * kAir;
    return p;
}

SwimPose swim(const Pod& pod, int member, double time) {
    const Style& s = styleOf(pod.kind);
    Rng rng(hashCombine(pod.seed, static_cast<uint32_t>(member)));
    const auto row = static_cast<float>(member / 2), side = member % 2 ? 1.0f : -1.0f;
    const float aside = member == 0 ? 0.0f : side * s.apart * rng.range(0.35f, 0.9f) * (1.0f + 0.25f * row);
    const float behind = s.apart * (0.9f * static_cast<float>(member) * 0.5f + rng.range(0.0f, 0.5f)) + 1.5f * std::sin(static_cast<float>(std::fmod(time, 628.318530718)) * 0.1f + rng.range(0.0f, kTau));
    const float radius = pod.radius + aside;
    const auto a = static_cast<float>(std::fmod(leaderAngle(pod, time), static_cast<double>(kTau)) - static_cast<double>(behind / pod.radius));
    const float angle = a * pod.way;
    const glm::vec2 at = pod.centre + radius * glm::vec2(std::cos(angle), std::sin(angle)), way = pod.way * glm::vec2(-std::sin(angle), std::cos(angle));

    SwimPose p;
    if (pod.kind == SeaCreature::Dolphin) {
        p = porpoise(hashCombine(pod.seed, 77u + static_cast<uint32_t>(member)), time, s.speed);
        p.forward = {way.x * p.forward.z, p.forward.y, way.y * p.forward.z};
        p.position = {at.x, p.position.y, at.y};
        return p;
    }
    // They come up one after the other
    const double turn = (time + static_cast<double>(pod.seed % 997u) - static_cast<double>(static_cast<float>(member) * 2.3f)) / static_cast<double>(s.period);
    const uint32_t chance = hashCombine(hashCombine(pod.seed, 31u + static_cast<uint32_t>(member)), static_cast<uint32_t>(static_cast<int64_t>(std::floor(turn))));
    const Dive d = whale(s, chance, static_cast<float>(turn - std::floor(turn)) * s.period);
    p.position = {at.x, d.height, at.y};
    p.forward = {way.x * std::cos(d.pitch), std::sin(d.pitch), way.y * std::cos(d.pitch)};
    p.roll = d.roll, p.arch = d.arch, p.blow = d.blow, p.splash = d.splash;
    p.stroke = static_cast<float>(std::fmod(time * static_cast<double>(s.stroke), static_cast<double>(kTau))) + 1.7f * static_cast<float>(member);
    return p;
}

} // namespace ocean
