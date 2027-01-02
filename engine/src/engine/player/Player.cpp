#include "engine/player/Player.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/boats/Mooring.hpp"
#include "engine/boats/Tender.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/fishing/Fishing.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/items/Lantern.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Uses.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr BodyShape kBody{};
constexpr float kWalk = 3.2f, kRun = 5.6f, kSwim = 2.4f, kFastSwim = 3.8f, kJump = 5.2f, kGravity = 14.0f, kWellFed = 1.12f, kClimb = 1.9f, kRigging = 2.6f;
constexpr float kFloatDepth = 1.38f; // of the feet when swimming
constexpr float kReach = 1.5f;       // to a station

glm::vec3 lookForward(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
glm::vec3 lookRight(float yaw) { return {-std::cos(yaw), 0.0f, std::sin(yaw)}; }

bool insideDecks(const BoatType& type, glm::vec3 local) { // over the hull, above the waterline
    if (type.tender) return !overTheSide(type, local, 0.0f) && local.y > -0.25f && local.y < 1.3f;
    return !overTheSide(type, local, 0.0f) && local.y > 0.6f && local.y < 24.0f;
}

// Down the ladder into a rowing boat that lies there
bool stepInto(PlayerState& p, const BoatState& tender, std::span<const BoatState> boats) {
    changeFrame(p, tender.id, boats);
    p.position = {std::clamp(p.position.x, -0.3f, 0.3f), tender.spec().spawns.front().y + 0.02f, std::clamp(p.position.z, -1.6f, 1.3f)};
    p.velocity = glm::vec3(0.0f);
    p.mode = PlayerMode::Walk;
    p.grounded = true;
    return true;
}
// Up the side of a ship from there
bool takeLadder(PlayerState& p, const BoatState& tender, glm::vec3 wish, std::span<const BoatState> boats) {
    const glm::vec3 feet = tender.toWorld(p.position), way = tender.rotation * wish;
    for (const BoatState& ship : boats) {
        if (ship.spec().tender || ship.awash()) continue;
        const glm::vec3 local = ship.toLocal(feet);
        const auto& ladders = ship.spec().ladders;
        for (size_t i = 0; i < ladders.size(); ++i) {
            const LadderSpec& l = ladders[i];
            const glm::vec3 d = local - l.foot;
            if (l.rigging || std::abs(d.x) > 1.5f || std::abs(d.z) > 1.3f || local.y < l.foot.y || local.y > l.top - 0.4f) continue;
            if (glm::dot(way, ship.rotation * glm::vec3(l.inward.x, 0.0f, l.inward.y)) < 0.6f) continue;
            changeFrame(p, ship.id, boats);
            p.mode = PlayerMode::Climb;
            p.ladder = static_cast<uint8_t>(i);
            p.position = {l.foot.x, local.y, l.foot.z};
            p.velocity = glm::vec3(0.0f);
            return true;
        }
    }
    return false;
}
// A jump towards a pier: they pull themselves up onto it.
bool scramble(PlayerState& p, const BoatState& tender, glm::vec3 wish, const PlayerEnvironment& env, float highest = 2.6f) {
    if (glm::length(wish) < 0.3f) return false;
    const glm::vec3 feet = tender.toWorld(p.position), way = tender.rotation * glm::normalize(wish);
    glm::vec2 to{0.0f};
    float top = -1e9f;
    std::vector<Solid> solids;
    for (const float reach : {0.8f, 1.2f, 1.6f, 1.9f}) { // the nearest edge
        to = glm::vec2(feet.x, feet.z) + reach * glm::normalize(glm::vec2(way.x, way.z));
        solids.clear();
        env.colliders.gather(to, 0.4f, solids);
        top = -1e9f;
        for (const Solid& s : solids) {
            const glm::vec2 q = glm::abs(s.toLocal(to));
            if (q.x < s.half.x && q.y < s.half.z) top = std::max(top, s.top());
        }
        if (top > feet.y + 0.4f) break;
    }
    if (top < feet.y + 0.4f || top > feet.y + highest) return false;
    changeFrame(p, 0, env.boats);
    p.position = {to.x, top + 0.02f, to.y};
    p.velocity = glm::vec3(0.0f);
    p.grounded = true;
    return true;
}

// The decks of small ships lie lower than a pier: a long step up at the gap in the rail, also with something in the arms
bool stepAshore(PlayerState& p, const BoatState& ship, glm::vec3 wish, const PlayerEnvironment& env) {
    if (!p.grounded || glm::length(glm::vec2(ship.velocity.x, ship.velocity.z)) > 1.5f) return false;
    const bool gap = std::ranges::any_of(ship.spec().ladders, [&](const LadderSpec& l) {
        return !l.rigging && std::abs(p.position.y - l.top) < 0.3f && std::abs(p.position.z - l.foot.z) < 0.9f && std::abs(p.position.x - l.foot.x) < 1.4f && glm::dot(glm::vec2(wish.x, wish.z), l.inward) < -0.5f;
    });
    return gap && scramble(p, ship, wish, env, 1.05f);
}

void accelerate(PlayerState& p, glm::vec3 wish, float rate, float dt) {
    const glm::vec3 change = glm::vec3(wish.x - p.velocity.x, 0.0f, wish.z - p.velocity.z);
    p.velocity += change * (1.0f - std::exp(-rate * dt));
}

// Up the ladder on the side of a pier: taken hold of by swimming at it. As on a ship, one climbs unless told to go down.
bool climbPier(PlayerState& p, const PlayerInput& in, glm::vec3 wish, float depth, const PlayerEnvironment& env, float dt) {
    const bool holding = p.mode == PlayerMode::Climb;
    if (!holding && p.mode != PlayerMode::Swim && depth < 0.4f) return false;
    if (!holding && glm::length(wish) < 0.1f) return false;
    const auto ladder = env.colliders.ladder({p.position.x, p.position.z}, 1.3f);
    if (!ladder) return false;
    constexpr float kHold = 0.34f; // the body, from the edge of the deck
    const glm::vec3 out{ladder->out.x, 0.0f, ladder->out.y}, d = p.position - ladder->top;
    const float away = glm::dot(d, out), aside = std::abs(d.x * out.z - d.z * out.x);
    if (away < 0.0f || aside > 0.7f || d.y < -4.8f || d.y > 0.1f) return false; // in the trough of a wave the hands still reach it
    if (!holding && glm::dot(wish, -out) < 0.3f) return false;
    p.grounded = false;
    if (holding && (in.buttons & buttons::Jump)) { // lets go
        p.mode = PlayerMode::Swim;
        p.velocity = 1.5f * out;
        return false;
    }
    const float up = in.moveY < -0.1f && holding ? -kClimb : kClimb;
    p.mode = PlayerMode::Climb;
    p.velocity = {0.0f, up, 0.0f};
    const glm::vec3 to = ladder->top + out * kHold - p.position;
    const glm::vec3 sideways{to.x, 0.0f, to.z};
    p.position += sideways * std::min(1.0f, 4.5f * dt / std::max(glm::length(sideways), 1e-3f));
    p.position.y += up * dt;
    if (up < 0.0f && depth > kFloatDepth + 0.2f) p.mode = PlayerMode::Swim; // back in the water
    if (p.position.y >= ladder->top.y + 0.03f) {
        p.position = ladder->top - 0.45f * out + glm::vec3(0.0f, 0.01f, 0.0f);
        p.velocity = glm::vec3(0.0f);
        p.mode = PlayerMode::Walk;
        p.grounded = true;
    }
    return true;
}

} // namespace

const BoatState* findBoat(std::span<const BoatState> boats, uint16_t id) {
    for (const BoatState& b : boats)
        if (b.id == id) return &b;
    return nullptr;
}

int reachableStation(const PlayerState& player, const BoatState& boat) {
    if (player.boat != boat.id || player.mode != PlayerMode::Walk) return -1;
    const auto& stations = boat.spec().stations;
    int best = -1;
    float nearest = kReach;
    for (size_t i = 0; i < stations.size(); ++i) {
        const float d = glm::length(stations[i].stand - player.position);
        if (d < nearest) {
            nearest = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool reachableBell(const PlayerState& p, const BoatState& boat) {
    const auto& bell = boat.spec().bell;
    if (!bell || isTrader(boat.id) || p.boat != boat.id || p.mode != PlayerMode::Walk || p.station >= 0 || p.carrying) return false;
    const glm::vec3 to = *bell - p.position;
    const float d = glm::length(glm::vec2(to.x, to.z));
    return to.y > 0.7f && to.y < 2.3f && d < 1.5f && (d < 0.35f || glm::dot(glm::vec2(to.x, to.z) / d, glm::vec2(std::sin(p.yaw), std::cos(p.yaw))) > 0.7f);
}

int reachableRigging(const PlayerState& p, const BoatState& boat) {
    if (p.boat != boat.id || p.mode != PlayerMode::Walk || p.station >= 0 || p.carrying) return -1;
    const auto& ladders = boat.spec().ladders;
    int best = -1;
    float nearest = 1.5f;
    for (size_t i = 0; i < ladders.size(); ++i) {
        const LadderSpec& l = ladders[i];
        if (!l.rigging) continue;
        const bool aloft = std::abs(p.position.y - l.top) < 0.5f;
        if (!aloft && (p.position.y > l.foot.y + 0.3f || p.position.y < l.foot.y - 1.7f)) continue;
        const glm::vec3 to = (aloft ? l.at(l.top) : l.foot) - p.position;
        const float d = glm::length(glm::vec2(to.x, to.z)), facing = glm::dot(glm::vec2(to.x, to.z) / std::max(d, 1e-3f), glm::vec2(std::sin(p.yaw), std::cos(p.yaw)));
        const float score = d - (aloft ? 0.6f * facing : 0.0f);
        if (score > nearest || (!aloft && facing < 0.6f)) continue;
        nearest = score;
        best = static_cast<int>(i);
    }
    return best;
}

PlayerPose worldPose(const PlayerState& player, std::span<const BoatState> boats) {
    const BoatState* boat = player.boat ? findBoat(boats, player.boat) : nullptr;
    if (!boat) return {player.position, player.yaw};
    return {boat->toWorld(player.position), player.yaw + boat->heading()};
}

void changeFrame(PlayerState& p, uint16_t id, std::span<const BoatState> boats) {
    if (p.boat == id) return;
    if (const BoatState* from = p.boat ? findBoat(boats, p.boat) : nullptr) {
        p.position = from->toWorld(p.position);
        p.velocity = from->rotation * p.velocity + from->velocityAt(p.position);
        p.yaw += from->heading();
    }
    p.boat = 0;
    if (const BoatState* to = id ? findBoat(boats, id) : nullptr) {
        p.velocity = glm::conjugate(to->rotation) * (p.velocity - to->velocityAt(p.position));
        p.position = to->toLocal(p.position);
        p.yaw -= to->heading();
        p.boat = id;
    }
}

const BoatState* shipOf(const PlayerState& p, std::span<const BoatState> boats) {
    if (const BoatState* own = p.ship ? findBoat(boats, p.ship) : nullptr; own && !own->awash()) return own;
    return boats.empty() || boats.front().awash() ? nullptr : &boats.front();
}

void placeOnBoat(PlayerState& p, const BoatState& boat, size_t spawn) {
    const auto& spawns = boat.spec().spawns;
    p = {.pack = p.pack, .ship = p.ship};
    p.boat = boat.id;
    p.position = spawns[spawn % spawns.size()];
    p.grounded = true;
}

// A wagon stays where its wheels are when it is turned: whoever has the handle walks round it.
constexpr float kWagonTurn = 2.4f; // radians a second, at most
void swingWagon(PlayerState& p, float before, float dt) {
    if (!p.carrying || p.use || p.station >= 0 || p.mode == PlayerMode::Climb) return;
    const auto& wagon = itemTypes()[p.carrying - 1u].wagon;
    if (!wagon) return;
    const float most = kWagonTurn * dt;
    p.yaw = before + std::clamp(std::remainder(p.yaw - before, glm::two_pi<float>()), -most, most);
    p.position += wagon->pivot() * (lookForward(before) - lookForward(p.yaw));
}

void stepPlayer(PlayerState& p, const PlayerInput& in, const PlayerEnvironment& env, float dt) {
    const BoatState* aboardOf = p.boat ? findBoat(env.boats, p.boat) : nullptr;
    if (!aboardOf) p.boat = 0;
    if (p.boat || env.lungs < p.air) p.air = std::min(p.air + env.lungs / 3.0f * dt, env.lungs);
    const bool rescue = faints(p);
    const BoatState* own = shipOf(p, env.boats);
    if (rescue && !own) p.air = -kLastGasp + 1.0f; // there is nobody to do it
    if (((in.buttons & buttons::Return) || rescue) && own && (!p.boat || isTrader(p.boat) || (aboardOf && aboardOf->spec().tender))) {
        const PlayerState before = p;
        placeOnBoat(p, *own, in.sequence);
        p.rod = before.rod, p.bobber = before.bobber, p.fed = before.fed, p.air = rescue ? 1.0f : std::max(before.air, 1.0f);
        return;
    }
    p.pitch = std::clamp(in.pitch, -1.55f, 1.55f);
    const float turnedFrom = p.yaw;
    p.yaw = in.yaw;
    if (p.carrying > itemTypes().size()) p.carrying = 0;
    p.tool = p.carrying || in.tool >= static_cast<uint8_t>(Tool::Count) ? Tool::Hands : static_cast<Tool>(in.tool);
    if (!p.pack.anything && !p.lineOut) {
        const auto rod = p.pack.find(Tool::Rod);
        p.rod = rod ? static_cast<uint8_t>(p.pack.at(*rod)->kind + 1) : uint8_t{0};
    }
    if (p.tool == Tool::Rod && !p.rod) p.tool = Tool::Hands;
    uint8_t which = in.weapon; // the one they ask for, or another that they have
    if (p.tool != Tool::Hands && p.tool != Tool::Rod && !p.pack.anything) {
        auto slot = p.pack.find(p.tool, p.tool == Tool::Weapon || p.tool == Tool::Lantern || p.tool == Tool::Instrument ? which : kAnyKind);
        if (!slot) slot = p.pack.find(p.tool);
        if (!slot) p.tool = Tool::Hands;
        else which = p.pack.at(*slot)->kind;
    }
    p.held = p.tool == Tool::Lantern && which < lanterns().size() ? which : p.tool == Tool::Instrument && which < instruments().size() ? which : uint8_t{0};
    p.acting = (in.buttons & buttons::Act) && p.station < 0 && p.mode == PlayerMode::Walk && (p.grounded || (p.tool != Tool::Shovel && !chops(p.tool)));
    p.fed = std::max(p.fed - dt, 0.0f);
    if (!p.use) {
        if (p.tool != Tool::Rod || (!p.acting && !p.lineOut)) p.charge = 0.0f;
        else if (p.lineOut) p.charge = -1.0f;
        else if (p.charge >= 0.0f) p.charge = std::min(p.charge + dt / kChargeSeconds, 1.0f);
    }
    PlayerInput armed = in;
    armed.weapon = which;
    stepWeapon(p, armed, env.arsenal, dt);
    if (in.frame != p.boat) { // the view was turned while this side already had the person elsewhere
        if (const BoatState* b = findBoat(env.boats, in.frame)) p.yaw += b->heading();
        if (const BoatState* b = findBoat(env.boats, p.boat)) p.yaw -= b->heading();
    }
    if (in.frame == p.boat) swingWagon(p, turnedFrom, dt); // otherwise they have only just been put there

    // She is going down: the sea takes everybody it reaches, whatever deck they are on.
    if (aboardOf && aboardOf->awash()) {
        const glm::vec3 feet = aboardOf->toWorld(p.position);
        if (const float sea = env.sea.height({feet.x, feet.z}); sea > feet.y + 0.3f) {
            changeFrame(p, 0, env.boats);
            p.station = -1;
            p.use = 0;
            p.mode = PlayerMode::Swim;
            p.grounded = false;
            p.position.y = std::max(p.position.y, sea - kFloatDepth);
            p.velocity = glm::vec3(0.0f);
            return;
        }
    }

    // --- Furniture ----------------------------------------------------------------------------
    if (p.use > uses().size()) p.use = 0;
    if (p.use) {
        const bool walksOff = !restful(uses()[p.use - 1u]) && std::abs(in.moveX) + std::abs(in.moveY) > 0.1f;
        if ((in.buttons & (buttons::Use | buttons::Jump)) || walksOff) p.use = 0, p.position = p.rise;
        p.tool = Tool::Hands;
        p.acting = false;
        p.velocity = glm::vec3(0.0f);
        p.grounded = true;
        return;
    }

    // --- Stations -----------------------------------------------------------------------------
    if (aboardOf) {
        const BoatState& boat = *aboardOf;
        const auto& stations = boat.spec().stations;
        if (p.station >= static_cast<int>(stations.size())) p.station = -1;
        if (p.station >= 0) {
            if (in.buttons & (buttons::Use | buttons::Jump)) {
                p.station = -1;
            } else {
                const glm::vec3 to = stations[static_cast<size_t>(p.station)].stand - p.position;
                p.position += to * std::min(1.0f, 4.0f * dt / std::max(glm::length(to), 1e-3f)); // steps up to it
                p.velocity = glm::vec3(0.0f);
                p.grounded = true;
                if (stations[static_cast<size_t>(p.station)].kind == StationKind::Cannon) { // loading, or about to fire
                    p.acting = (in.buttons & buttons::Act) != 0;
                    p.tool = Tool::Hands;
                }
            }
            return;
        }
        const bool chosen = in.target != static_cast<uint16_t>(Gear::Any); // of several things in reach
        const auto tender = usesGear(in, Gear::Tender) && !p.lineOut ? reachableTender(p, env.boats, chosen) : std::nullopt; // the server sees to all but the climbing
        if (tender && tender->kind == TenderAction::Kind::ClimbDown) {
            const LadderSpec& l = boat.spec().ladders[tender->point];
            p.mode = PlayerMode::Climb;
            p.ladder = tender->point;
            p.position = {l.foot.x, l.top - 0.1f, l.foot.z};
            p.velocity = {0.0f, -kClimb, 0.0f}; // goes on down by itself
            p.grounded = false;
            return;
        }
        if ((in.buttons & buttons::Use) && !p.lineOut && !tender && !(usesGear(in, Gear::Mooring) && reachableMooring(p, env.boats, env.colliders, chosen))) { // the server sees to the lines
            if (const int r = usesGear(in, Gear::Rigging) ? reachableRigging(p, boat) : -1; r >= 0) {
                p.mode = PlayerMode::Climb;
                p.ladder = static_cast<uint8_t>(r);
                p.velocity = glm::vec3(0.0f);
                p.grounded = false;
                return;
            }
            const int s = !usesGear(in, Gear::Station) || (!chosen && reachableBell(p, boat)) ? -1 : reachableStation(p, boat); // the server rings it
            if (s >= 0 && !(env.stationTaken && env.stationTaken(p.boat, s))) {
                p.station = static_cast<int8_t>(s);
                return;
            }
        }
        // --- Ladders ------------------------------------------------------------------------------
        if (p.mode == PlayerMode::Climb) {
            const auto& ladders = boat.spec().ladders;
            const LadderSpec& l = ladders[p.ladder % ladders.size()];
            const bool down = !l.rigging && (in.moveY < -0.1f || (p.velocity.y < -0.1f && in.moveY < 0.1f));
            p.velocity = glm::vec3(0.0f);
            if (l.rigging) {
                if (in.buttons & buttons::Jump) { // lets go
                    p.mode = PlayerMode::Walk;
                    p.velocity = 1.5f * glm::vec3(l.inward.x, 0.0f, l.inward.y);
                    return;
                }
                const float y = std::clamp(p.position.y, l.foot.y, l.top);
                const glm::vec3 to = l.at(y) - p.position;
                const float away = glm::length(to);
                p.position += to * std::min(1.0f, 4.5f * dt / std::max(away, 1e-3f)); // takes hold of it first
                if (away > 0.35f || std::abs(in.moveY) < 0.1f) return;
                p.velocity = glm::vec3(l.lean.x, 1.0f, l.lean.y) * (in.moveY > 0.0f ? kRigging : -kRigging);
                p.position += p.velocity * dt;
                const bool top = p.position.y >= l.top, bottom = in.moveY < 0.0f && p.position.y <= l.foot.y;
                if (!top && !bottom) return;
                p.position += glm::vec3(l.inward.x, 0.0f, l.inward.y) * (top ? l.step : 0.95f);
                p.position.y = top ? l.top + 0.02f : l.foot.y;
                p.velocity = glm::vec3(0.0f);
                p.mode = PlayerMode::Walk;
                return;
            }
            p.position.x = l.foot.x;
            p.position.z = l.foot.z;
            p.position.y += (down ? -kClimb : kClimb) * dt; // climbs unless told to go down
            if (down) { // onto a pier, or into a rowing boat?
                p.velocity.y = -kClimb;
                const glm::vec3 feet = boat.toWorld(p.position);
                if (const BoatState* below = tenderBeside(env.boats, feet, 2.4f); below && feet.y < below->position.y + 0.9f && feet.y > below->position.y - 1.2f && stepInto(p, *below, env.boats)) return;
                std::vector<Solid> below;
                env.colliders.gather({feet.x, feet.z}, 0.1f, below);
                for (const Solid& s : below) {
                    const glm::vec2 q = glm::abs(s.toLocal({feet.x, feet.z}));
                    if (q.x > s.half.x || q.y > s.half.z || s.top() < feet.y || s.top() > feet.y + 0.4f) continue;
                    p.mode = PlayerMode::Walk;
                    changeFrame(p, 0, env.boats);
                    p.position.y = s.top();
                    p.velocity = glm::vec3(0.0f);
                    p.grounded = true;
                    return;
                }
            }
            if (p.position.y >= l.top + 0.05f) {
                p.velocity = glm::vec3(0.0f);
                p.position += glm::vec3(l.inward.x, 0.0f, l.inward.y) * l.step;
                p.mode = PlayerMode::Walk;
            } else if (p.position.y < l.foot.y - 0.3f || (in.buttons & buttons::Jump)) {
                p.mode = PlayerMode::Swim;
                p.position -= glm::vec3(l.inward.x, 0.0f, l.inward.y) * 0.9f;
                changeFrame(p, 0, env.boats);
            }
            return;
        }
    }

    glm::vec3 wish = lookForward(p.yaw) * std::clamp(in.moveY, -1.0f, 1.0f) + lookRight(p.yaw) * std::clamp(in.moveX, -1.0f, 1.0f);
    if (const float l = glm::length(wish); l > 1.0f) wish /= l;
    // Something heavy in the arms: no running, and slower the heavier it is. Diggers stand still.
    const bool run = (in.buttons & buttons::Run) && !p.carrying && !p.lineOut && walkingWith(p) == 1.0f;
    const float load = p.carrying ? itemTypes()[p.carrying - 1u].carrySpeed : 1.0f, jump = kJump * std::sqrt(load);
    wish *= p.acting && (p.tool == Tool::Shovel || chops(p.tool)) ? 0.0f : p.acting && p.tool == Tool::Spyglass ? 0.35f : p.acting && p.tool == Tool::WateringCan ? 0.4f : p.lineOut ? 0.7f : load * walkingWith(p); // small steps with a glass at the eye
    if (p.fed > 0.0f) wish *= kWellFed;

    // --- Aboard: everything happens in the boat's space -------------------------------------------
    if (aboardOf) {
        const BoatState& boat = *aboardOf;
        const auto level = waterInside(boat);
        const bool wading = level && p.position.z > boat.spec().flood.zMin && p.position.z < boat.spec().flood.zMax;
        const float wade = wading ? 1.0f - 0.5f * glm::smoothstep(0.2f, 1.2f, *level - p.position.y) : 1.0f;
        accelerate(p, wish * ((run ? kRun : kWalk) * wade), p.grounded ? 14.0f : 2.0f, dt);
        if (boat.spec().tender && !boat.hang.ship) {
            if (glm::length(wish) > 0.3f && takeLadder(p, boat, wish, env.boats)) return;
            if (p.grounded && (in.buttons & buttons::Jump) && scramble(p, boat, wish, env)) return;
        }
        if (!boat.spec().tender && stepAshore(p, boat, wish, env)) return;
        if (p.grounded && (in.buttons & buttons::Jump)) {
            p.velocity.y = jump;
            p.grounded = false;
        }
        p.velocity.y -= kGravity * dt;
        Body body{p.position + p.velocity * dt, p.velocity};
        float ground = resolveSolids(boat.solids(), kBody, body);
        uint16_t into = 0;
        for (const BoatState& hung : env.boats) { // in her davits: in the way, or to be jumped into
            if (hung.hang.ship != boat.id || hung.hang.ship == 0) continue;
            const HullShape& hull = hung.spec().hull;
            const HullSection s = hull.at(0.0f);
            const float half = 0.5f * (s.rim - s.keel);
            const Solid box{boat.toLocal(hung.toWorld({0.0f, s.keel + half, 0.0f})), {0.92f * s.halfBeam, half, 0.9f * hull.zMax()}, hung.heading() - boat.heading()};
            const float top = resolveSolids({&box, 1}, kBody, body);
            if (top > ground) ground = top, into = hung.id;
        }
        const float fall = p.grounded ? 0.3f : 0.0f; // stay on the deck down small steps
        p.grounded = body.velocity.y <= 0.0f && body.position.y <= ground + fall;
        if (p.grounded) {
            body.position.y = std::min(ground, p.position.y + 4.0f * dt + std::max(0.0f, ground - p.position.y) * 0.35f); // smooth steps
            body.velocity.y = 0.0f;
        }
        p.position = body.position;
        p.velocity = body.velocity;
        if (into && p.grounded) {
            if (const BoatState* hung = findBoat(env.boats, into)) stepInto(p, *hung, env.boats);
        } else if (overTheSide(boat.spec(), p.position, 0.15f) && !p.grounded) changeFrame(p, 0, env.boats);
        else if (p.position.y < std::min(-3.0f, boatModel(boat.type).lowest - 0.5f)) changeFrame(p, 0, env.boats);
        return;
    }

    // --- In the world: ground, water, buildings and the outside of boats --------------------------------
    const glm::vec2 xz{p.position.x, p.position.z};
    const SeaSample water = env.sea.sample(xz);
    const float depth = water.height - p.position.y; // of the feet
    if (depth > kEyeHeight + 0.05f) p.air = std::max(p.air - dt, -kLastGasp);
    else p.air = std::min(std::max(p.air, 0.0f) + env.lungs / 3.0f * dt, env.lungs);
    if (climbPier(p, in, wish, depth, env, dt)) return void(p.under = false);
    if (p.mode == PlayerMode::Climb) p.mode = PlayerMode::Walk;
    if (p.mode == PlayerMode::Swim ? depth < 1.0f : depth > kFloatDepth - 0.1f) p.mode = p.mode == PlayerMode::Swim ? PlayerMode::Walk : PlayerMode::Swim;

    const bool down = in.buttons & buttons::Dive, up = in.buttons & buttons::Jump;
    if (p.mode != PlayerMode::Swim) p.under = false;
    else if (down || (in.moveY > 0.3f && p.pitch < -0.7f)) p.under = true;
    if (p.under) { // where they look, and up or down besides
        const glm::vec3 look{std::cos(p.pitch) * std::sin(p.yaw), std::sin(p.pitch), std::cos(p.pitch) * std::cos(p.yaw)};
        glm::vec3 to = look * std::clamp(in.moveY, -1.0f, 1.0f) + lookRight(p.yaw) * std::clamp(in.moveX, -1.0f, 1.0f);
        to.y += (up ? 1.0f : 0.0f) - (down ? 1.0f : 0.0f);
        if (const float l = glm::length(to); l > 1.0f) to /= l;
        to *= load * (p.fed > 0.0f ? kWellFed : 1.0f);
        if (p.air <= 0.0f) to = {0.4f * to.x, 1.0f, 0.4f * to.z};
        const glm::vec3 drift = 0.4f * glm::exp(-0.25f * std::max(depth - kFloatDepth, 0.0f)) * glm::vec3(water.velocity.x, 0.0f, water.velocity.z); // waves are felt less further down
        p.velocity += (to * (run ? kFastSwim : kSwim) + drift - p.velocity) * (1.0f - std::exp(-3.5f * dt));
        p.grounded = false;
        if (depth < kFloatDepth + 0.05f && to.y > -0.05f) p.under = false;
    } else if (p.mode == PlayerMode::Swim) {
        const glm::vec3 drift = glm::vec3(water.velocity.x, 0.0f, water.velocity.z) * 0.4f;
        accelerate(p, wish * (run ? kFastSwim : kSwim) + drift, 3.0f, dt);
        // Buoyancy holds the head above the surface as it rises and falls.
        const float rise = (depth - kFloatDepth) * 5.0f + water.velocity.y;
        p.velocity.y += (std::clamp(rise, -6.0f, 6.0f) - p.velocity.y) * (1.0f - std::exp(-9.0f * dt));
        p.grounded = false;
    } else {
        const float wade = 1.0f - 0.55f * glm::smoothstep(0.3f, 1.2f, depth);
        accelerate(p, wish * ((run ? kRun : kWalk) * wade), p.grounded ? 12.0f : 1.5f, dt);
        if (p.grounded && (in.buttons & buttons::Jump)) {
            p.velocity.y = jump * std::sqrt(wade);
            p.grounded = false;
        }
        p.velocity.y -= kGravity * dt;
        if (depth > 0.0f) p.velocity.y *= std::exp(-2.0f * std::min(depth, 1.5f) * dt);
    }

    // Ladders: swim up to one to climb it, or walk into it on a pier.
    const bool walking = p.mode == PlayerMode::Walk && p.grounded && depth < 0.0f;
    for (const BoatState& boat : env.boats) {
        if (boat.awash()) continue;
        const auto& ladders = boat.spec().ladders;
        const glm::vec3 local = boat.toLocal(p.position);
        for (size_t i = 0; i < ladders.size() && (p.mode == PlayerMode::Swim || walking); ++i) {
            if (ladders[i].rigging) continue;
            const glm::vec3 d = local - ladders[i].foot;
            const glm::vec3 inward = boat.rotation * glm::vec3(ladders[i].inward.x, 0.0f, ladders[i].inward.y);
            if (std::abs(d.x) > 0.9f || std::abs(d.z) > 1.1f || glm::dot(wish, inward) < (walking ? 0.7f : 0.2f)) continue;
            if (walking ? local.y < ladders[i].foot.y || local.y > ladders[i].top - 0.6f : std::abs(d.y) > 1.8f) continue;
            changeFrame(p, boat.id, env.boats);
            p.mode = PlayerMode::Climb;
            p.under = false;
            p.ladder = static_cast<uint8_t>(i);
            p.position = {ladders[i].foot.x, std::clamp(local.y, ladders[i].foot.y, ladders[i].top), ladders[i].foot.z};
            return;
        }
    }

    Body body{p.position + p.velocity * dt, p.velocity};
    // Too steep to walk up: slide back.
    const float bed = env.world.height(glm::vec2(body.position.x, body.position.z));
    if (!p.under && bed > body.position.y + 0.02f && env.world.normal(glm::vec2(body.position.x, body.position.z)).y < 0.62f && bed > p.position.y + 0.02f) {
        body.position.x = p.position.x;
        body.position.z = p.position.z;
        body.velocity.x = body.velocity.z = 0.0f;
    }
    thread_local std::vector<Solid> solids;
    solids.clear();
    env.colliders.gather({body.position.x, body.position.z}, 1.0f, solids);
    float ground = resolveSolids(solids, kBody, body);
    ground = std::max(ground, env.world.height(glm::vec2(body.position.x, body.position.z)));

    uint16_t aboard = 0;
    for (const BoatState& boat : env.boats) {
        const BoatType& type = boat.spec();
        if (boat.awash() || glm::length(boat.position - body.position) > boatModel(boat.type).halfLength + 3.0f) continue;
        Body local{boat.toLocal(body.position), glm::conjugate(boat.rotation) * (body.velocity - boat.velocityAt(body.position))};
        const glm::vec3 before = local.position;
        const float deck = resolveSolids(boat.solids(), kBody, local);
        if (local.position != before) {
            body.position = boat.toWorld(local.position);
            body.velocity = boat.rotation * local.velocity + boat.velocityAt(body.position);
        }
        // Stepped or jumped over the side
        if (insideDecks(type, local.position) || (local.position.y <= deck && local.velocity.y <= 0.0f && deck > (type.tender ? -0.25f : 0.6f))) aboard = boat.id;
    }

    const float stick = p.grounded && p.mode == PlayerMode::Walk ? 0.35f : 0.0f; // follow the ground downhill
    const bool foothold = p.mode == PlayerMode::Swim && body.position.y < ground; // steps out of the water, on a rising wave as well
    p.grounded = (body.velocity.y <= 0.0f || foothold) && body.position.y <= ground + stick;
    if (p.grounded) {
        body.position.y = ground;
        body.velocity.y = 0.0f;
    }
    if (p.grounded && !aboard && env.world.lava(glm::vec2(body.position.x, body.position.z)) && body.position.y < env.world.height(glm::vec2(body.position.x, body.position.z)) + 0.1f) {
        p.grounded = false; // ouch! Up and away, over and over, until there is something cooler underfoot
        body.velocity.y = 6.2f;
    }
    p.position = body.position;
    p.velocity = body.velocity;
    if (aboard) {
        p.under = false;
        p.mode = PlayerMode::Walk;
        p.grounded = false;
        changeFrame(p, aboard, env.boats);
    }
}

} // namespace ocean
