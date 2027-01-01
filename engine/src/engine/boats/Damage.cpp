#include "engine/boats/Damage.hpp"

#include "engine/items/Stores.hpp"

#include "engine/items/Fittings.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace ocean {

namespace {
size_t siteCount(const BoatState& boat) { return std::min(boat.spec().leakSites.size(), kMaxLeaks); }
bool isOpen(uint8_t leak) { return leak > 0 && leak < kPatched; }
bool under(const PlayerState& p, const BoatType& type) { // a roof or a deck
    return std::ranges::any_of(type.rooms, [&](const Room& r) { return p.position.z > r.zMin && p.position.z < r.zMax && p.position.y > r.yMin - 0.2f && p.position.y < r.yMax; });
}
} // namespace

int openLeaks(const BoatState& boat) { return static_cast<int>(std::count_if(boat.leaks.begin(), boat.leaks.end(), isOpen)); }

std::optional<float> waterInside(const BoatState& boat) {
    if (boat.water <= 0.001f) return std::nullopt;
    const Flood& f = boat.spec().flood;
    return f.floor + f.depth * std::pow(std::min(boat.water, 1.0f), 0.75f);
}

int leakInReach(const PlayerState& p, const BoatState& boat) {
    if (p.boat != boat.id || p.mode != PlayerMode::Walk || p.station >= 0) return -1;
    const Gaze gaze = gazeAboard(p, boat);
    int best = -1;
    float aim = 0.75f;
    for (size_t i = 0; i < siteCount(boat); ++i) {
        if (!isOpen(boat.leaks[i])) continue;
        const glm::vec3 to = boat.spec().leakSites[i].position - gaze.eye;
        const float distance = glm::length(to), straight = glm::dot(to, gaze.look) / std::max(distance, 1e-3f);
        if (distance < 2.7f && straight > aim) aim = straight, best = static_cast<int>(i);
    }
    return best;
}

bool canScoop(const PlayerState& p, const BoatState& boat) {
    const auto level = waterInside(boat);
    const Flood& f = boat.spec().flood;
    return level && p.boat == boat.id && p.mode == PlayerMode::Walk && p.station < 0 && p.position.z > f.zMin && p.position.z < f.zMax && p.position.y > f.floor - 0.3f && p.position.y < *level + 0.6f;
}

bool overboard(const PlayerState& p, const BoatState& boat) {
    if (p.boat != boat.id) return true;
    if (under(p, boat.spec())) return false;
    if (p.position.y > boat.spec().flood.floor + boat.spec().flood.depth + 1.0f) return true; // high on an open deck it runs out through the scuppers
    const glm::vec3 look = gazeAboard(p, boat).look;
    const float level = std::max(glm::length(glm::vec2(look.x, look.z)), 1e-3f);
    return overTheSide(boat.spec(), p.position + 2.2f * glm::vec3(look.x, 0.0f, look.z) / level, 0.0f);
}

void springLeak(BoatState& boat, glm::vec3 near, int size) {
    const auto& sites = boat.spec().leakSites;
    int best = -1;
    float nearest = 1e9f;
    for (size_t i = 0; i < siteCount(boat); ++i) {
        // Better a new hole than one that is as big as they get.
        const float d = glm::length(sites[i].position - near) + (isOpen(boat.leaks[i]) ? 2.0f * static_cast<float>(boat.leaks[i]) : 0.0f);
        if (boat.leaks[i] != 3 && d < nearest) nearest = d, best = static_cast<int>(i);
    }
    if (best < 0) return;
    uint8_t& leak = boat.leaks[static_cast<size_t>(best)];
    leak = static_cast<uint8_t>(std::clamp((isOpen(leak) ? leak : 0) + size, 1, 3));
}

DamageEvent stepDamage(BoatState& boat, float storm, bool manned, Rng& rng, float dt) {
    const Flood& flood = boat.spec().flood;
    const float tough = boat.spec().toughness;
    Blow blow = std::exchange(boat.blow, {});
    blow.speed /= tough;
    if (boat.water >= 1.0f) { // past saving
        boat.water = std::min(boat.water + dt / kFounderSeconds, 2.0f);
        return boat.water >= 2.0f ? DamageEvent::Lost : DamageEvent::None;
    }
    if (siteCount(boat) == 0) return DamageEvent::None;
    DamageEvent event = DamageEvent::None;
    boat.sore = std::max(boat.sore - dt, 0.0f);
    if (blow.speed > kHarmlessBlow && boat.sore <= 0.0f) {
        boat.sore = 2.5f; // she bounces: that is still the same accident
        springLeak(boat, blow.at, blow.speed > 6.5f ? 3 : blow.speed > 4.2f ? 2 : 1);
        event = DamageEvent::Holed;
    }
    if (manned && storm > 0.6f && openLeaks(boat) < 2 && rng.chance(dt * (storm - 0.5f) / (55.0f * tough))) { // a seam opens
        const auto site = static_cast<size_t>(rng.rangeInt(0, static_cast<int>(siteCount(boat)) - 1));
        springLeak(boat, boat.spec().leakSites[site].position, 1);
        event = DamageEvent::Holed;
    }
    float in = 0.0f;
    for (const uint8_t leak : boat.leaks)
        if (isOpen(leak)) in += static_cast<float>(leak);
    boat.water += in * dt / flood.seconds;
    if (boat.water >= 1.0f) return DamageEvent::Foundering;

    // Alongside a pier there is time to replace the patches with sound planks.
    const bool moored = std::ranges::any_of(boat.lines, &MooringLine::tied);
    boat.mend = moored && in == 0.0f ? boat.mend + dt : 0.0f;
    if (boat.mend > 10.0f) {
        boat.mend = 0.0f;
        if (const auto patch = std::ranges::find(boat.leaks, kPatched); patch != boat.leaks.end()) *patch = 0;
    }
    return event;
}

void workOnHull(HullWork& work, PlayerState& p, const PlayerInput& in, BoatState* boat, float dt, uint16_t* planks) {
    const bool act = (in.buttons & buttons::Act) != 0, pressed = act && !work.held;
    work.held = act;

    const float bucket = boat ? 1.0f / boat->spec().flood.buckets : 0.0f;
    auto spill = [&] {
        p.bucketFull = false;
        if (boat && boat->water < 1.0f && !overboard(p, *boat)) boat->water = std::min(boat->water + bucket, 0.99f);
    };
    if (p.bucketFull && (p.tool != Tool::Bucket || p.mode != PlayerMode::Walk)) spill();
    else if (p.tool == Tool::Bucket && pressed && p.station < 0 && p.mode == PlayerMode::Walk) {
        if (p.bucketFull) spill();
        else if (boat && canScoop(p, *boat)) {
            p.bucketFull = true;
            if (boat->water < 1.0f) boat->water = boat->water - bucket > 0.002f ? boat->water - bucket : 0.0f;
        }
    }

    const int leak = boat && p.tool == Tool::Hammer && p.acting ? leakInReach(p, *boat) : -1;
    if (leak != work.leak) work.nails = 0, work.stroke = 0.0f;
    work.leak = leak;
    if (leak < 0) return;
    work.stroke += dt;
    if (work.stroke < kNailSeconds) return;
    work.stroke = 0.0f;
    if (++work.nails < (planks && *planks == 0 ? static_cast<int>(kScrapsTake) : 1) * kNailsPerSize) return;
    work.nails = 0;
    if (planks && *planks > 0) --*planks;
    uint8_t& hole = boat->leaks[static_cast<size_t>(leak)];
    hole = hole > 1 ? static_cast<uint8_t>(hole - 1) : kPatched;
}

} // namespace ocean
