#include "engine/fishing/Fishing.hpp"

#include "engine/items/Fittings.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::vec2;
using glm::vec3;

namespace {
constexpr float kGravity = 9.81f;
constexpr float kLandingSeconds = 0.8f;
constexpr float kSlip = 0.42f;     // share of its strength at which the reel gives line, if one lets it
constexpr float kTowed = 1.1f;     // m/s through the water: only fish that chase things bite now
constexpr float kNotice = 13.0f;   // metres from which fish come to a bobber
constexpr float kPatience = 11.0f; // seconds before something comes up from the deep

vec2 flat(vec3 p) { return {p.x, p.z}; }
float bearing(vec2 d) { return std::atan2(d.x, d.y); }
vec2 heading(float bearing) { return {std::sin(bearing), std::cos(bearing)}; }

float worldYaw(const PlayerState& p, std::span<const BoatState> boats) { return worldPose(p, boats).yaw; }

// Does the line pass through a ship? She has to be crossed below the rail.
const BoatState* crossed(vec3 a, vec3 b, std::span<const BoatState> boats) {
    for (const BoatState& boat : boats) {
        const HullShape& hull = boat.spec().hull;
        const vec3 p = boat.toLocal(a), q = boat.toLocal(b);
        if (std::min(p.z, q.z) > hull.zMax() || std::max(p.z, q.z) < hull.zMin()) continue;
        int inside = 0;
        for (int i = 1; i < 28; ++i) {
            const vec3 at = glm::mix(p, q, static_cast<float>(i) / 28.0f);
            if (at.z <= hull.zMin() || at.z >= hull.zMax() || at.y > hull.at(at.z).rim - 0.25f) continue;
            if (std::abs(at.x) < hull.halfWidth(at.z, at.y) - 0.35f) ++inside;
        }
        if (inside >= 2) return &boat;
    }
    return nullptr;
}
// A bobber floats round a hull, not through it.
void besideHulls(vec3& p, std::span<const BoatState> boats) {
    for (const BoatState& boat : boats) {
        const HullShape& hull = boat.spec().hull;
        vec3 at = boat.toLocal(p);
        if (at.z <= hull.zMin() || at.z >= hull.zMax() || at.y > hull.at(at.z).rim) continue;
        const float room = std::max(hull.halfWidth(at.z, at.y), hull.halfWidth(at.z, 0.3f)) + 0.12f;
        if (std::abs(at.x) >= room) continue;
        at.x = at.x < 0.0f ? -room : room;
        p = boat.toWorld(at);
    }
}
} // namespace

TackleBox firstTackle() {
    TackleBox box;
    box.revision = 1;
    for (size_t i = 0; i < kRodCount; ++i) box.rods[i] = rodType(static_cast<RodKind>(i)).start;
    for (size_t i = 0; i < kBobberCount; ++i)
        if (bobberType(static_cast<BobberKind>(i)).start) box.bobbers = static_cast<uint16_t>(box.bobbers | 1u << i);
    return box;
}
size_t stowedIn(const TackleBox& box, uint16_t chest) { return static_cast<size_t>(std::ranges::count(box.larder, chest, &Stowed::chest)); }

std::array<uint8_t, kRodCount> rodsInRack(const TackleBox& box, std::span<const uint8_t> inHands) {
    std::array<uint8_t, kRodCount> left = box.rods;
    for (const uint8_t rod : inHands)
        if (rod > 0 && rod <= kRodCount && left[rod - 1u] > 0) --left[rod - 1u];
    return left;
}

vec3 rodTip(const PlayerState& p, std::span<const BoatState> boats) {
    const float length = rodType(static_cast<RodKind>(std::max<int>(p.rod, 1) - 1)).length;
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    const float out = 0.35f + 0.74f * length;
    const vec3 local = p.position + vec3(std::sin(p.yaw) * out, 1.15f + 0.67f * length, std::cos(p.yaw) * out);
    return boat ? boat->toWorld(local) : local;
}

void Fishing::cast(uint8_t player, PlayerState& p, float power, std::span<const BoatState> boats) {
    if (!p.rod || m_rigs.contains(player) || m_rigs.size() >= kMaxFishingLines) return;
    const RodType& rod = rodType(static_cast<RodKind>(p.rod - 1));
    Rig r;
    r.line.player = player;
    r.line.bobber = rodTip(p, boats);
    const float range = glm::mix(2.5f, rod.cast, std::clamp(power, 0.0f, 1.0f)), up = std::clamp(p.pitch + 0.62f, 0.45f, 1.0f);
    const float speed = std::sqrt(range * kGravity / std::sin(2.0f * up));
    const vec2 way = heading(worldYaw(p, boats));
    r.line.velocity = speed * vec3(way.x * std::cos(up), std::sin(up), way.y * std::cos(up));
    if (const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr) r.line.velocity += boat->velocityAt(r.line.bobber);
    r.line.length = 0.5f;
    m_rigs[player] = r;
    p.lineOut = true;
}

void Fishing::bringIn(uint8_t player) { m_rigs.erase(player); }

void Fishing::lose(Rig& rig, float rest) {
    if (rig.line.key) m_strays.push_back({rig.line.key, m_now + 30.0});
    rig.waiting = -rest;
    rig.line.stamina = 1.0f, rig.line.strain = rig.line.tension = 0.0f;
    enter(rig, LinePhase::Adrift);
}

void Fishing::step(std::span<const Angler> anglers, std::span<const BoatState> boats, const SimulationWorld& sim, float dt) {
    landed.clear();
    news.clear();
    m_now = sim.sea->time();
    std::erase_if(m_strays, [&](const Stray& s) { return s.until < m_now; });
    if (m_strays.size() > kMaxStrays) m_strays.erase(m_strays.begin(), m_strays.end() - static_cast<std::ptrdiff_t>(kMaxStrays));
    for (auto it = m_rigs.begin(); it != m_rigs.end();) {
        Rig& rig = it->second;
        const auto who = std::ranges::find(anglers, it->first, &Angler::id);
        const PlayerState* p = who != anglers.end() ? who->state : nullptr;
        bool out = p && p->rod && p->tool == Tool::Rod && !p->use && !p->carrying && p->station < 0 && p->mode == PlayerMode::Walk;
        if (out) {
            const vec3 tip = rodTip(*p, boats);
            const bool pressed = p->acting && !rig.held;
            rig.held = p->acting;
            rig.clock += dt;
            switch (rig.line.phase) {
            case LinePhase::Flight: out = fly(rig, *p, tip, boats, sim, dt); break;
            case LinePhase::Fight: out = fight(rig, *p, tip, boats, sim, dt); break;
            case LinePhase::Landing: {
                const vec3 to = worldPose(*p, boats).position + vec3(0.0f, 1.1f, 0.0f);
                const float t = std::min(rig.clock / kLandingSeconds, 1.0f), rise = 1.2f + 0.25f * std::max(to.y - rig.from.y, 0.0f);
                rig.line.fish = glm::mix(rig.from, to, t) + vec3(0.0f, 4.0f * rise * t * (1.0f - t), 0.0f);
                rig.line.bobber = glm::mix(rig.line.fish, tip, 0.35f);
                rig.line.length = glm::length(tip - rig.line.fish);
                if (t >= 1.0f) {
                    landed.push_back({it->first, rig.line.kind, fishWeight(rig.line.weight), rig.line.fish});
                    if (rig.line.key) m_strays.push_back({rig.line.key, m_now + 300.0});
                    out = false;
                }
                break;
            }
            default: out = drift(rig, *p, tip, pressed, boats, sim, dt); break;
            }
        }
        if (!out && who != anglers.end()) who->state->lineOut = false;
        it = out ? std::next(it) : m_rigs.erase(it);
    }
    m_lines.clear();
    for (const auto& [id, rig] : m_rigs) m_lines.push_back(rig.line);
    m_keys.clear();
    for (const Stray& s : m_strays) m_keys.push_back(s.key);
}

// --- In the air

bool Fishing::fly(Rig& rig, const PlayerState& who, vec3 tip, std::span<const BoatState> boats, const SimulationWorld& sim, float dt) {
    FishingLine& l = rig.line;
    const RodType& rod = rodType(static_cast<RodKind>(who.rod - 1));
    const vec2 wind = sim.sea->windDirection() * sim.sea->windSpeed(flat(l.bobber));
    l.velocity.y -= kGravity * dt;
    l.velocity += vec3(0.02f * wind.x, 0.0f, 0.02f * wind.y) * dt;
    l.velocity *= std::exp(-0.05f * dt);
    l.bobber += l.velocity * dt;
    const vec3 d = l.bobber - tip;
    if (const float far = glm::length(d); far > rod.line) { // that was all the line there is
        l.bobber = tip + d * (rod.line / far);
        l.velocity -= std::max(glm::dot(l.velocity, d / far), 0.0f) * d / far;
    }
    l.length = std::max(l.length, glm::length(l.bobber - tip));
    if (l.velocity.y > 0.0f) return true;
    const auto lost = [&](LineNews what) { return news.push_back({l.player, what}), false; };
    for (const BoatState& boat : boats) {
        const vec3 at = boat.toLocal(l.bobber);
        if (overTheSide(boat.spec(), at, -0.1f) || at.y > boat.spec().hull.at(at.z).rim + 6.0f) continue;
        if (at.y < floorUnder(boat.solids(), at + vec3(0.0f, 0.3f, 0.0f)) + 0.12f) return lost(LineNews::OnDeck);
    }
    const float sea = sim.sea->height(flat(l.bobber)), ground = sim.world->height(flat(l.bobber));
    if (l.bobber.y < ground + 0.05f && ground > sea - 0.1f) return lost(LineNews::Ashore);
    if (l.bobber.y < sea + 4.0f) { // a pier, or somebody's roof
        std::vector<Solid> solids;
        sim.colliders->gather(flat(l.bobber), 0.2f, solids);
        for (const Solid& s : solids) {
            const vec2 q = glm::abs(s.toLocal(flat(l.bobber)));
            if (q.x < s.half.x && q.y < s.half.z && std::abs(l.bobber.y - s.center.y) < s.half.y) return lost(LineNews::Ashore);
        }
    }
    if (l.bobber.y > sea) return true;
    l.bobber.y = sea - 0.12f;
    l.velocity *= 0.15f;
    l.length = std::min(1.03f * glm::length(l.bobber - tip) + 0.7f, rod.line);
    rig.waiting = 0.0f;
    enter(rig, LinePhase::Adrift);
    return true;
}

// --- Afloat

float Fishing::appetite(const Rig& rig, const PlayerState& who, FishKind kind, float weight, float towed) const {
    (void)rig;
    const FishType& f = fishType(kind);
    if (towed > kTowed && !f.trolls) return 0.0f;
    const BobberType& bobber = bobberType(static_cast<BobberKind>(who.bobber));
    float liking = towed > kTowed ? 1.6f : 1.0f;
    switch (bobber.favours) {
    case Favours::All: break;
    case Favours::Deep: liking *= f.waters == Waters::Deep ? 3.0f : 1.0f; break;
    case Favours::Night: liking *= f.hours == Hours::Night ? 3.5f : 1.0f; break;
    case Favours::Silly: liking *= f.silly ? 6.0f : 1.0f; break;
    case Favours::Trolling: liking *= f.trolls ? 2.5f : 0.8f; break;
    case Favours::Big: liking *= weight > 18.0f ? 4.0f : weight < 4.0f ? 0.1f : 1.0f; break;
    }
    if (static_cast<RodKind>(who.rod - 1) == RodKind::Mop && f.silly) liking *= 2.5f;
    return liking;
}

void Fishing::lookForFish(Rig& rig, const PlayerState& who, float towed, const SimulationWorld& sim) {
    FishingLine& l = rig.line;
    const vec2 here = flat(l.bobber);
    const auto begin = [&](FishKind kind, float weight, uint32_t key, vec3 at) {
        l.kind = kind, l.weight = packFish(weight), l.key = key, l.fish = at;
        enter(rig, LinePhase::Stalk);
    };
    const auto fromBelow = [&](FishKind kind, float weight) {
        const vec2 way = heading(m_rng.range(0.0f, glm::two_pi<float>()));
        const vec2 at = here + (sim.world->height(here + 7.0f * way) < -1.2f ? 7.0f : 1.0f) * way;
        begin(kind, weight, 0, {at.x, std::max(sim.world->height(at) + 0.3f, sim.sea->height(at) - 5.0f), at.y});
    };
    if (m_tempted) {
        m_tempted = false;
        return fromBelow(m_next.kind, m_next.weight);
    }
    const float lure = bobberType(static_cast<BobberKind>(who.bobber)).lure * rodType(static_cast<RodKind>(who.rod - 1)).lure;
    if (rig.waiting > kPatience / lure) { // nobody about: something comes up from below
        std::array<float, kFishKindCount> taste{};
        float any = 0.0f;
        const FishWaters at = habitatAt(sim, here, m_now);
        for (size_t i = 0; i < kFishKindCount; ++i) {
            const auto kind = static_cast<FishKind>(i);
            any += (taste[i] = appetite(rig, who, kind, middlingWeight(kind), towed)) * presence(kind, at);
        }
        if (any <= 0.0f) return;
        const FishKind kind = rollFish(at, m_rng, taste);
        return fromBelow(kind, rollWeight(kind, m_rng));
    }
    if (!m_rng.chance(0.17f * lure)) return;
    std::vector<Swimmer> about;
    m_shoals.near(sim, here, towed > kTowed ? 1.6f * kNotice : kNotice, m_now, about);
    float all = 0.0f;
    std::vector<float> share;
    for (const Swimmer& s : about) {
        const bool taken = std::ranges::contains(m_strays, s.key, &Stray::key) || std::ranges::any_of(m_rigs, [&](const auto& r) { return r.second.line.hasFish() && r.second.line.key == s.key; });
        share.push_back(taken ? 0.0f : appetite(rig, who, s.kind, s.weight, towed) / (1.0f + 0.25f * glm::length(flat(s.position) - here)));
        all += share.back();
    }
    if (all <= 0.0f) return;
    float left = m_rng.uniform() * all;
    for (size_t i = 0; i < about.size(); ++i)
        if (share[i] > 0.0f && (left -= share[i]) <= 0.0f) {
            const Swimmer& s = about[i];
            return begin(s.kind, s.weight, s.key, {s.position.x, sim.sea->height(flat(s.position)) + s.position.y, s.position.z});
        }
}

bool Fishing::drift(Rig& rig, const PlayerState& who, vec3 tip, bool pressed, std::span<const BoatState> boats, const SimulationWorld& sim, float dt) {
    FishingLine& l = rig.line;
    const RodType& rod = rodType(static_cast<RodKind>(who.rod - 1));
    const BobberType& bobber = bobberType(static_cast<BobberKind>(who.bobber));
    const bool holding = who.acting;
    if (holding && l.phase != LinePhase::Bite) l.length -= 0.75f * rod.reel * dt;

    // The water carries it, the line holds it
    const vec3 before = l.bobber;
    const SeaSample sea = sim.sea->sample(flat(l.bobber), 0.8f);
    const vec2 wind = sim.sea->windDirection() * sim.sea->windSpeed(flat(l.bobber));
    const vec2 current = flat(sea.velocity) + 0.012f * wind;
    rig.dip *= std::exp(-7.0f * dt);
    const float surface = sea.height - (l.phase == LinePhase::Bite ? 0.55f + 0.12f * std::sin(17.0f * rig.clock) : rig.dip);
    const float wet = glm::smoothstep(0.12f, -0.05f, l.bobber.y - surface);
    const float hold = 1.0f - std::exp(-bobber.grip * wet * dt);
    l.velocity.x += (current.x - l.velocity.x) * hold;
    l.velocity.z += (current.y - l.velocity.z) * hold;
    l.velocity.y += (wet * (70.0f * (surface - l.bobber.y) - 11.0f * (l.velocity.y - sea.velocity.y)) - (1.0f - wet) * kGravity) * dt;
    l.bobber += l.velocity * dt;
    l.tension = 0.0f;
    if (const float bed = sim.world->height(flat(l.bobber)); bed > sea.height - 0.05f) return news.push_back({l.player, LineNews::Ashore}), false;
    if (const vec3 d = l.bobber - tip; glm::length(d) > l.length) {
        l.bobber = tip + d * (std::max(l.length, 0.3f) / glm::length(d));
        l.bobber.y = std::max(l.bobber.y, surface - 0.5f);
    }
    besideHulls(l.bobber, boats);
    l.velocity = (l.bobber - before) / dt;
    if (const float speed = glm::length(l.velocity); speed > 25.0f) l.velocity *= 25.0f / speed;
    const float towed = glm::length(flat(l.velocity) - current);
    if (glm::length(l.bobber - tip) > l.length - 0.05f) l.tension = std::min(0.05f * towed, 0.4f);
    rig.tip += (towed - rig.tip) * (1.0f - std::exp(-2.0f * dt)); // on average: waves don't count

    const float height = std::max(tip.y - sea.height, 0.0f);
    if (l.length < height + 0.9f) return false; // wound in
    if (rig.tip > kTowed) { // she is under way
        rig.foul = crossed(tip, l.bobber, boats) ? rig.foul + dt : 0.0f;
        if (rig.foul > 1.3f) return news.push_back({l.player, LineNews::Fouled}), false;
    } else rig.foul = 0.0f;

    switch (l.phase) {
    case LinePhase::Adrift:
        rig.waiting += dt;
        rig.timer -= dt;
        if (rig.timer <= 0.0f && rig.waiting > 0.8f) rig.timer = 0.5f, lookForFish(rig, who, rig.tip, sim);
        break;
    case LinePhase::Stalk: {
        const FishType& f = fishType(l.kind);
        const vec3 to = l.bobber - vec3(0.0f, 0.35f + 0.2f * fishLength(l.kind, fishWeight(l.weight)), 0.0f) - l.fish;
        const float away = glm::length(to), speed = std::min(0.45f * f.speed + 0.9f + 0.25f * away, 4.0f) + glm::length(flat(l.velocity));
        l.fish += to * std::min(speed * dt / std::max(away, 1e-3f), 1.0f);
        const float shy = 2.2f + 0.8f * std::log1p(fishWeight(l.weight)) / 4.0f;
        if (away < 0.25f) {
            enter(rig, LinePhase::Nibble);
            rig.nibbles = m_rng.rangeInt(0, 3);
            rig.timer = m_rng.range(0.4f, 1.0f);
        } else if (rig.clock > 15.0f) lose(rig, 1.0f);
        else if (pressed && away < shy && rig.tip < kTowed) news.push_back({l.player, LineNews::Spooked}), lose(rig, 2.5f);
        break;
    }
    case LinePhase::Nibble:
        l.fish = l.bobber - vec3(0.0f, 0.30f, 0.0f);
        rig.timer -= dt;
        if (pressed && rig.tip < kTowed) news.push_back({l.player, LineNews::Spooked}), lose(rig, 2.5f);
        else if (rig.timer <= 0.0f) {
            if (rig.nibbles-- > 0) rig.dip = 0.13f, rig.timer = m_rng.range(0.45f, 1.2f);
            else enter(rig, LinePhase::Bite);
        }
        break;
    case LinePhase::Bite: {
        l.fish = l.bobber - vec3(0.0f, 0.25f, 0.0f);
        l.tension = 0.25f;
        const float window = bobber.window * (rig.tip > kTowed ? 1.5f : 1.0f);
        if (pressed || (holding && rig.tip > kTowed && rig.clock > 0.25f)) { // towed along they hook themselves, if one is winding in
            enter(rig, LinePhase::Fight);
            l.stamina = 1.0f, l.strain = 0.0f;
            l.length = std::max(l.length, glm::length(l.fish - tip));
            rig.running = true, rig.timer = 1.2f, rig.side = m_rng.range(-0.9f, 0.9f), rig.slack = rig.foul = 0.0f;
        } else if (rig.clock > window) news.push_back({l.player, LineNews::GotAway}), lose(rig, 2.0f);
        break;
    }
    default: break;
    }
    return true;
}

// --- With a fish on it

bool Fishing::fight(Rig& rig, const PlayerState& who, vec3 tip, std::span<const BoatState> boats, const SimulationWorld& sim, float dt) {
    FishingLine& l = rig.line;
    const RodType& rod = rodType(static_cast<RodKind>(who.rod - 1));
    const FishType& f = fishType(l.kind);
    const float kg = fishWeight(l.weight), strength = fishStrength(l.kind, kg), mass = 0.8f + 1.2f * kg;
    const bool winding = who.acting;
    const vec3 toTip = tip - l.fish;
    const float away = std::max(glm::length(toTip), 1e-3f);
    const vec3 pull = toTip / away;
    const SeaSample sea = sim.sea->sample(flat(l.fish), 2.0f);

    // It bolts, and rests, and bolts another way
    rig.timer -= dt;
    if (rig.timer <= 0.0f) {
        rig.running = !rig.running;
        rig.timer = rig.running ? m_rng.range(1.5f, 3.2f) * (0.6f + 0.4f * l.stamina) : m_rng.range(1.2f, 2.4f) + 1.2f * (1.0f - l.stamina);
        if (rig.running) {
            rig.side = m_rng.range(0.35f, 1.35f) * (m_rng.chance(0.75f) == (rig.side < 0.0f) ? 1.0f : -1.0f); // mostly the other way
            if (f.leaps && l.stamina > 0.25f && m_rng.chance(0.55f)) l.velocity.y = 4.2f + 0.5f * f.length, l.fish.y = std::max(l.fish.y, sea.height - 0.2f), rig.airborne = true;
        }
    }
    const float out = bearing(flat(-pull));
    vec2 way = heading(out + rig.side);
    if (sim.world->height(flat(l.fish) + 5.0f * way) > -1.4f) { // not up the beach
        float best = 1e9f;
        for (const float turn : {0.0f, -1.2f, 1.2f, 2.2f, -2.2f, 3.1f})
            if (const float bed = sim.world->height(flat(l.fish) + 5.0f * heading(out + turn)) + 0.3f * std::abs(turn); bed < best) best = bed, way = heading(out + turn);
    }

    // The rod is a spring: how far it is bent says how hard it pulls
    const float stiffness = rod.strength / 1.3f, stretch = away - l.length;
    const float force = std::clamp(stiffness * stretch, 0.0f, 1.7f * rod.strength);
    l.tension = force / rod.strength;
    vec3 push = pull * force;
    const bool wet = l.fish.y < sea.height + 0.05f;
    if (wet) {
        rig.airborne = rig.airborne && l.velocity.y > 0.5f;
        const float vigour = 0.3f + 0.7f * l.stamina, effort = strength * vigour * (rig.running ? 1.0f : 0.2f);
        push += effort * vec3(way.x, 0.0f, way.y);
        push -= (strength / f.speed) * (l.velocity - vec3(sea.velocity.x, 0.0f, sea.velocity.z)) * vec3(1.0f, 0.3f, 1.0f);
        const float bed = sim.world->height(flat(l.fish)), deep = std::clamp(rig.running ? 0.5f + 0.35f * std::min(f.depth, 3.0f) : 0.5f, 0.4f, std::max(sea.height - bed - 0.3f, 0.4f));
        if (!rig.airborne) push.y += mass * (9.0f * std::clamp(sea.height - deep - l.fish.y, -1.0f, 1.0f) - 4.0f * l.velocity.y);
    } else push.y -= mass * kGravity;
    l.velocity += push / mass * dt;
    if (const float speed = glm::length(l.velocity); speed > 16.0f) l.velocity *= 16.0f / speed;
    l.fish += l.velocity * dt;
    l.fish.y = std::max(l.fish.y, sim.world->height(flat(l.fish)) + 0.15f);
    besideHulls(l.fish, boats);

    // Winding in, or giving line
    const float hearty = who.fed > 0.0f ? 1.2f : 1.0f; // a good breakfast helps
    if (winding) l.length -= rod.reel * hearty * std::clamp(1.1f - l.tension, 0.0f, 1.0f) * dt;
    else if (l.tension > kSlip) l.length += std::min((l.tension - kSlip) * 11.0f, 8.0f) * dt;
    l.length = std::min(l.length, rod.line);

    // Leaning the rod against the way it runs wears it out
    const float lean = std::remainder(worldYaw(who, boats) - out, glm::two_pi<float>());
    const float against = rig.running && lean * rig.side < 0.0f ? std::min(std::abs(lean) / 0.45f, 1.0f) : 0.0f;
    const float tires = (3.0f + 1.7f * std::pow(kg, 0.52f)) * f.fight / hearty;
    l.stamina = std::clamp(l.stamina - dt * std::min(force / strength, 1.2f) * (0.75f + 0.9f * against) / tires + (l.tension < 0.05f ? 0.02f * dt : 0.0f), 0.0f, 1.0f);

    if (l.tension > 1.0f) l.strain += 1.6f * (l.tension - 0.9f) * dt;
    else if (l.tension > 0.88f && winding) l.strain += 0.25f * dt;
    else l.strain = std::max(l.strain - 0.45f * dt, 0.0f);
    if (l.tension > 0.3f && crossed(tip, l.fish, boats)) l.strain += 0.55f * dt; // chafing on the hull
    rig.slack = l.tension < 0.02f && !winding ? rig.slack + dt : 0.0f;
    const auto lost = [&](LineNews what) {
        if (l.key) m_strays.push_back({l.key, m_now + 40.0});
        return news.push_back({l.player, what}), false;
    };
    if (l.strain >= 1.0f) return lost(LineNews::Snapped);
    if (rig.slack > 3.5f) return lost(LineNews::ShookOff);

    l.bobber = l.fish + pull * std::min(0.9f, 0.4f * away);
    if (wet) l.bobber.y = std::min(l.bobber.y, sea.height + 0.05f);

    const float home = std::max(tip.y - sea.height, 0.0f) + 1.5f;
    if (l.length < home) {
        if (l.stamina < 0.35f || kg < 1.5f) {
            rig.from = l.fish;
            l.tension = 0.35f;
            enter(rig, LinePhase::Landing);
        } else { // it has seen the ship, and is off again
            rig.running = true, rig.timer = 1.8f, rig.side = m_rng.range(-1.0f, 1.0f);
            l.length = home + 0.3f;
            l.stamina -= 0.06f;
        }
    }
    return true;
}

} // namespace ocean
