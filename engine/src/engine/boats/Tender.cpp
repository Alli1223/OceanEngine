#include "engine/boats/Tender.hpp"

#include "engine/boats/Mooring.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/player/Player.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kLift = 1.2f;                                  // clear of the rail before they swing
constexpr float kLiftSpeed = 0.8f, kSwingSpeed = 1.5f, kFallSpeed = 1.5f; // m/s
constexpr float kReel = 1.6f, kTurn = 0.9f;                    // m/s, rad/s: until she lies under the davits
constexpr float kHoistReach = 13.0f, kFalls = 5.0f;            // metres from there; the latter from the boat herself
constexpr float kReach = 1.6f;                                 // from the feet
constexpr float kUnderWay = 1.5f;                              // m/s
constexpr float kTorn = 15.0f;                                 // m; no rope stretches that far: one of them was put elsewhere

glm::vec2 flat(glm::vec3 v) { return {v.x, v.z}; }
float reachOf(const DavitSpec& d) { return std::abs(d.post - d.stowed.x); }
float sideOf(float x) { return x < 0.0f ? -1.0f : 1.0f; }
glm::vec3 ringOf(const BoatState& boat) { return boat.toWorld(boat.spec().ring); }
bool afloat(const BoatState& b) { return b.spec().tender && !b.hang.ship; }
glm::quat hungRotation(const BoatState& boat, const BoatState& ship) {
    return ship.rotation * glm::angleAxis(boat.hang.turned ? glm::pi<float>() : 0.0f, glm::vec3(0, 1, 0));
}

// Seen from above: from a point to the nearest plank
float beside(const BoatState& boat, glm::vec3 at) {
    const glm::vec3 local = boat.toLocal(at);
    const HullShape& hull = boat.spec().hull;
    const float z = std::clamp(local.z, hull.zMin(), hull.zMax());
    return glm::length(glm::vec2(std::max(std::abs(local.x) - hull.at(z).halfBeam, 0.0f), local.z - z));
}
bool canTie(const BoatState& ship) { return !ship.spec().tender && !isTrader(ship.id) && !ship.awash(); }

} // namespace

const std::vector<TiePoint>& tiePoints(uint16_t type) {
    static const std::vector<std::vector<TiePoint>> all = [] {
        std::vector<std::vector<TiePoint>> v;
        for (const BoatType& t : boatTypes()) {
            const HullSection stern = t.hull.at(t.hull.zMin());
            auto& points = v.emplace_back();
            points.push_back({.at = {0.45f * stern.halfBeam, stern.rim + 0.03f, t.hull.zMin() + 0.05f}});
            for (size_t i = 0; i < t.ladders.size(); ++i) {
                const LadderSpec& l = t.ladders[i];
                if (l.rigging) continue;
                const float z = l.foot.z + 1.7f; // so that she lies below the ladder
                const HullSection s = t.hull.at(z);
                points.push_back({.at = {sideOf(l.foot.x) * (s.halfBeam - 0.04f), s.rim + 0.03f, z}, .ladder = static_cast<int>(i)});
            }
            for (size_t i = 0; i < t.davits.size(); ++i) {
                const float z = t.davits[i].stowed.z + 1.2f;
                const HullSection s = t.hull.at(z);
                points.push_back({.at = {sideOf(t.davits[i].post) * (s.halfBeam - 0.04f), s.rim + 0.03f, z}, .davit = static_cast<int>(i)});
            }
        }
        return v;
    }();
    return all[type];
}

// --- Davits: each of a pair is bent inwards at the top and turns about its foot

HangPose hangPose(const DavitSpec& d, float out) {
    const float reach = reachOf(d), swinging = glm::pi<float>() * reach;
    const float lift = std::clamp(out, 0.0f, kLift), swing = std::clamp(out - kLift, 0.0f, swinging) / reach, fall = std::max(out - kLift - swinging, 0.0f);
    return {{d.post - sideOf(d.post) * reach * std::cos(swing), d.stowed.y + lift - fall, d.stowed.z - reach * std::sin(swing)}, swing};
}
float lengthOfWay(const DavitSpec& d) { return kLift + glm::pi<float>() * reachOf(d) + d.stowed.y + kLift + 5.0f; } // she may roll away from the water

bool davitFree(std::span<const BoatState> boats, const BoatState& ship, size_t davit) {
    return std::ranges::none_of(boats, [&](const BoatState& b) { return b.hang.ship == ship.id && b.hang.davit == davit; });
}

void stow(BoatState& boat, const BoatState& ship, uint8_t davit) {
    boat.tow = {}, boat.lines = {};
    boat.hang = {.ship = ship.id, .davit = davit};
    boat.position = ship.toWorld(hangPose(ship.spec().davits[davit], 0.0f).position);
    boat.rotation = hungRotation(boat, ship);
    boat.velocity = ship.velocityAt(boat.toWorld(boatModel(boat.type).centreOfMass));
    boat.spin = ship.spin;
}

bool stepHanging(BoatState& boat, const BoatState& ship, const SeaSurface& sea, float dt) {
    Hanging& h = boat.hang;
    if (h.davit >= ship.spec().davits.size() || ship.awash()) { // she floats free
        h = {};
        return true;
    }
    const DavitSpec& davit = ship.spec().davits[h.davit];
    const glm::vec3 com = boatModel(boat.type).centreOfMass, before = boat.toWorld(com);
    const float swinging = glm::pi<float>() * reachOf(davit);

    // Not there yet: she is drawn in along the side, and turned
    const float off = glm::length(h.slip), angle = 2.0f * std::acos(std::clamp(std::abs(h.askew.w), 0.0f, 1.0f));
    if (off > 0.0f) h.slip *= std::max(1.0f - kReel * dt / std::max(off, 1e-3f), 0.0f);
    if (angle > 0.0f) h.askew = glm::slerp(h.askew, glm::quat(h.askew.w < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f, 0.0f), std::min(kTurn * dt / std::max(angle, 1e-3f), 1.0f));
    const bool drawnIn = off < 0.4f && angle < 0.25f;
    if (h.lowering) h.out = std::min(h.out + (h.out < kLift ? kLiftSpeed : h.out < kLift + swinging ? kSwingSpeed : kFallSpeed) * dt, lengthOfWay(davit));
    else if (drawnIn) h.out = std::max(h.out - (h.out < kLift ? kLiftSpeed : h.out < kLift + swinging ? kSwingSpeed : kFallSpeed) * dt, 0.0f);

    boat.rotation = glm::normalize(hungRotation(boat, ship) * h.askew);
    boat.position = ship.toWorld(hangPose(davit, h.out).position + h.slip);
    if (!drawnIn && !h.lowering) { // still in the water
        const float up = sea.height({boat.position.x, boat.position.z}) - boat.position.y;
        boat.position.y += up * (1.0f - std::exp(-6.0f * dt));
        h.out = std::max(h.out - up * (1.0f - std::exp(-6.0f * dt)), kLift + swinging);
    }
    boat.velocity = (boat.toWorld(com) - before) / dt;
    boat.spin = ship.spin;
    if (!h.lowering || h.out < kLift + swinging || (boat.position.y > sea.height({boat.position.x, boat.position.z}) + 0.03f && h.out < lengthOfWay(davit))) return false;
    const uint8_t which = h.davit;
    h = {};
    const auto& ties = tiePoints(ship.type);
    for (size_t i = 0; i < ties.size(); ++i)
        if (ties[i].davit == which) tieTo(boat, ship, static_cast<uint8_t>(i));
    return true;
}

// --- The rope

bool holds(const BoatState& ship, const BoatState& boat) { return boat.tow.ship == ship.id || boat.hang.ship == ship.id; }

void tieTo(BoatState& boat, const BoatState& ship, uint8_t point) {
    boat.tow = {.ship = ship.id, .point = point, .length = glm::length(ship.toWorld(tiePoints(ship.type)[point].at) - ringOf(boat)) + 0.5f};
    boat.lines = {};
}

namespace {
float astern(const TiePoint& tie, int rank) { return 8.0f + 0.4f * tie.at.y + 6.5f * static_cast<float>(rank); }
}

void streamAstern(BoatState& boat, const BoatState& ship, int rank) {
    boat.hang = {}, boat.lines = {};
    const TiePoint& tie = tiePoints(ship.type).front();
    const float length = astern(tie, rank);
    boat.position = ship.toWorld({tie.at.x, 0.0f, tie.at.z - std::sqrt(std::max(length * length - tie.at.y * tie.at.y, 1.0f)) - boat.spec().ring.z + 0.3f});
    boat.rotation = glm::angleAxis(ship.heading(), glm::vec3(0, 1, 0));
    boat.velocity = ship.velocity, boat.spin = glm::vec3(0.0f);
    boat.aground = 0.0f;
    boat.tow = {.ship = ship.id, .point = 0, .length = length};
}

void tendRope(BoatState& boat, const BoatState& ship, int rank, float dt) {
    TowRope& rope = boat.tow;
    const auto& ties = tiePoints(ship.type);
    if (rope.point >= ties.size() || ship.awash()) return void(rope = {});
    const glm::vec3 ring = ringOf(boat);
    float away = glm::length(ship.toWorld(ties[rope.point].at) - ring);
    if (away > rope.length + kTorn) return streamAstern(boat, ship, rank);
    const float speed = glm::length(flat(ship.velocity));
    if (!ties[rope.point].stern() && speed > kUnderWay) { // she can't be dragged along the side
        rope.point = 0;
        away = glm::length(ship.toWorld(ties[0].at) - ring);
        rope.length = away + 0.3f;
    }
    const TiePoint& tie = ties[rope.point];
    const float stretch = away - rope.length;
    const float right = tie.stern() ? astern(tie, rank) : std::hypot(tie.at.y, 1.9f);
    if (rope.length > right) { // the slack is taken up, and at the side she is hauled in
        rope.length = std::max(right, std::min(rope.length, away + 0.4f));
        if (!tie.stern() && stretch < 0.2f) rope.length = std::max(right, rope.length - 1.2f * dt);
    } else if (speed > 0.7f || !tie.stern()) rope.length = std::min(right, rope.length + 0.8f * dt);
}

TowLine towLine(const BoatState& boat, const BoatState& ship) {
    const TiePoint& tie = tiePoints(ship.type)[boat.tow.point];
    TowLine line{.post = ship.toWorld(tie.at), .velocity = {}, .length = boat.tow.length};
    line.velocity = ship.velocityAt(line.post);
    if (tie.stern()) return line;
    // From astern to the ladder: round the quarter and along the side
    const glm::vec3 ring = ship.toLocal(ringOf(boat));
    const float side = sideOf(tie.at.x), clear = boatModel(ship.type).halfBeam + 2.2f, stern = ship.spec().hull.zMin();
    if (std::abs(ring.z - tie.at.z) < 5.0f && ring.x * side > ship.spec().hull.at(ring.z).halfBeam) return line;
    glm::vec3 way{side * clear, ring.y, tie.at.z};
    if (ring.x * side < clear - 1.0f && ring.z < stern + 1.0f) way.z = stern - 2.0f;
    line.haul = ship.toWorld(way);
    return line;
}

// --- Oars

OarPose oarPose(const BoatType& type, const Stroke& stroke, size_t rower, size_t side, float out) {
    const float s = side == 0 ? 1.0f : -1.0f, pull = side == 0 ? stroke.port : stroke.starboard, hard = std::min(std::abs(pull), 1.0f);
    float z = 0.0f;
    size_t n = 0;
    for (const StationSpec& station : type.stations)
        if (station.kind == StationKind::Oars && n++ == rower) z = station.stand.z + 0.42f;
    const HullSection hull = type.hull.at(z);
    const float sweep = 0.52f * std::cos(stroke.phase) * pull, dip = -0.24f - 0.17f * std::sin(stroke.phase) * hard;
    const OarPose rowing{{s * hull.halfBeam, hull.rim + 0.07f, z}, {s * std::cos(sweep) * std::cos(dip), std::sin(dip), std::sin(sweep) * std::cos(dip)}};
    const OarPose laid{{s * (rower == 0 ? 0.50f : 0.38f), hull.rim - 0.17f, -0.55f}, glm::normalize(glm::vec3(-0.10f * s, 0.0f, 1.0f))};
    const float t = glm::smoothstep(0.0f, 1.0f, out);
    return {glm::mix(laid.lock, rowing.lock, t) + glm::vec3(0.0f, 0.25f * std::sin(glm::pi<float>() * t), 0.0f), glm::normalize(glm::mix(laid.along, rowing.along, t))};
}

// --- What "use" does

const BoatState* tenderBeside(std::span<const BoatState> boats, glm::vec3 at, float reach) {
    const BoatState* best = nullptr;
    for (const BoatState& b : boats) {
        if (!afloat(b)) continue;
        if (const float d = beside(b, at); d < reach) reach = d, best = &b;
    }
    return best;
}

std::optional<TenderAction> reachableTender(const PlayerState& p, std::span<const BoatState> boats, bool chosen) {
    using Kind = TenderAction::Kind;
    if (p.mode != PlayerMode::Walk || p.station >= 0 || p.use || p.lineOut || p.carrying || !p.boat) return std::nullopt;
    const BoatState* on = findBoat(boats, p.boat);
    if (!on || isTrader(on->id) || on->awash()) return std::nullopt;

    if (on->spec().tender) {
        if (on->hang.ship) return TenderAction{on->hang.lowering ? Kind::Raise : Kind::Lower, on->id, on->hang.ship, on->hang.davit};
        if (p.position.z < 0.75f && !chosen) return std::nullopt; // the rope is in the bow: amidships the oars come first
        TenderAction tie{Kind::Tie, on->id};
        float nearest = kFalls;
        for (const BoatState& ship : boats) { // right under the falls
            if (!canTie(ship)) continue;
            for (size_t i = 0; i < ship.spec().davits.size(); ++i) {
                const glm::vec3 spot = ship.toWorld(hangPose(ship.spec().davits[i], lengthOfWay(ship.spec().davits[i])).position);
                const float d = glm::length(flat(on->position - spot));
                if (d < nearest && davitFree(boats, ship, i)) nearest = d, tie = {Kind::Hoist, on->id, ship.id, static_cast<uint8_t>(i)};
            }
        }
        if (tie.kind == Kind::Hoist) return tie;
        if (on->tow.ship) return TenderAction{Kind::CastOff, on->id, on->tow.ship, on->tow.point};
        if (linesTied(*on)) return std::nullopt; // she lies at a pier: that line first
        nearest = kThrow;
        for (const BoatState& ship : boats) {
            if (!canTie(ship)) continue;
            const auto& ties = tiePoints(ship.type);
            for (size_t i = 0; i < ties.size(); ++i)
                if (const float d = glm::length(flat(ship.toWorld(ties[i].at) - ringOf(*on))); d < nearest && ties[i].davit < 0) nearest = d, tie.ship = ship.id, tie.point = static_cast<uint8_t>(i);
        }
        return tie.ship ? std::optional(tie) : std::nullopt;
    }

    const BoatType& type = on->spec();
    for (size_t i = 0; i < type.davits.size(); ++i) { // inboard of them
        const DavitSpec& d = type.davits[i];
        const float side = sideOf(d.post), in = side * (d.stowed.x - p.position.x);
        if (in < 0.0f || in > 2.4f || std::abs(p.position.z - d.stowed.z) > 2.2f || std::abs(p.position.y - (d.stowed.y - 0.55f)) > 0.7f) continue;
        for (const BoatState& b : boats)
            if (b.hang.ship == on->id && b.hang.davit == i) return TenderAction{b.hang.lowering ? Kind::Raise : Kind::Lower, b.id, on->id, static_cast<uint8_t>(i)};
        const glm::vec3 spot = hangPose(d, lengthOfWay(d)).position;
        const BoatState* best = nullptr;
        float nearest = kHoistReach;
        for (const BoatState& b : boats) {
            if (!afloat(b) || on->toLocal(b.position).x * side < 0.0f) continue;
            if (const float away = glm::length(flat(on->toLocal(b.position) - spot)); away < nearest) nearest = away, best = &b;
        }
        if (best) return TenderAction{Kind::Hoist, best->id, on->id, static_cast<uint8_t>(i)};
        return std::nullopt;
    }

    const auto& ties = tiePoints(on->type);
    const int station = reachableStation(p, *on);
    const float gear = station >= 0 && !chosen ? glm::length(flat(type.stations[static_cast<size_t>(station)].stand - p.position)) : 1e9f;
    const auto loose = [&](size_t point) -> const BoatState* { // one that lies within a throw
        const BoatState* best = nullptr;
        float nearest = kThrow;
        for (const BoatState& b : boats) {
            if (!afloat(b) || b.tow.ship || linesTied(b)) continue;
            if (const float d = glm::length(flat(on->toWorld(ties[point].at) - ringOf(b))); d < nearest) nearest = d, best = &b;
        }
        return best;
    };
    for (size_t i = 0; i < ties.size(); ++i) {
        const TiePoint& tie = ties[i];
        const auto point = static_cast<uint8_t>(i);
        if (tie.stern()) {
            const float above = tie.at.y - p.position.y, away = glm::length(flat(tie.at - p.position));
            if (above < -0.3f || above > 2.2f || away > kReach || gear < away) continue;
            for (const BoatState& b : boats)
                if (b.tow.ship == on->id && b.tow.point == point) return TenderAction{Kind::CastOff, b.id, on->id, point};
            if (const BoatState* b = loose(i)) return TenderAction{Kind::Tie, b->id, on->id, point};
        } else if (tie.ladder >= 0) {
            const LadderSpec& l = type.ladders[static_cast<size_t>(tie.ladder)];
            const glm::vec3 top{l.foot.x + 0.9f * l.inward.x, l.top, l.foot.z + 0.9f * l.inward.y};
            const float away = glm::length(flat(top - p.position));
            if (std::abs(p.position.y - l.top) > 0.6f || away > 1.3f || gear < away) continue;
            if (const BoatState* b = tenderBeside(boats, on->toWorld({l.foot.x, 0.0f, l.foot.z}), 2.0f)) return TenderAction{Kind::ClimbDown, b->id, on->id, static_cast<uint8_t>(tie.ladder)};
            for (const BoatState& b : boats)
                if (b.tow.ship == on->id && b.tow.point != point && glm::length(flat(on->velocity)) < kUnderWay) return TenderAction{Kind::Bring, b.id, on->id, point};
            if (const BoatState* b = loose(i)) return TenderAction{Kind::Tie, b->id, on->id, point};
        }
    }
    return std::nullopt;
}

std::optional<TenderAction> reachableRope(const PlayerState& p, std::span<const BoatState> boats) {
    const auto other = reachableTender(p, boats, true);
    if (!other || other->kind != TenderAction::Kind::Hoist) return std::nullopt;
    const BoatState* boat = findBoat(boats, other->boat);
    return boat && boat->tow.ship ? std::optional(TenderAction{TenderAction::Kind::CastOff, boat->id, boat->tow.ship, boat->tow.point}) : std::nullopt;
}

bool yieldsToMooring(const TenderAction& a, const PlayerState& p) {
    using Kind = TenderAction::Kind;
    return p.boat == a.ship && (a.kind == Kind::Tie || a.kind == Kind::CastOff || a.kind == Kind::Bring);
}

void applyTender(std::span<BoatState> boats, const TenderAction& a) {
    using Kind = TenderAction::Kind;
    const auto boat = std::ranges::find(boats, a.boat, &BoatState::id), ship = std::ranges::find(boats, a.ship, &BoatState::id);
    if (boat == boats.end() || !boat->spec().tender) return;
    if (a.kind == Kind::CastOff) return void(boat->tow = {});
    if (ship == boats.end() || !canTie(*ship)) return;
    switch (a.kind) {
    case Kind::Tie:
    case Kind::Bring:
        if (boat->hang.ship || a.point >= tiePoints(ship->type).size() || (a.kind == Kind::Tie && boat->tow.ship)) return; // somebody else was quicker
        tieTo(*boat, *ship, a.point);
        break;
    case Kind::Lower:
    case Kind::Raise:
        if (boat->hang.ship == ship->id) boat->hang.lowering = a.kind == Kind::Lower;
        break;
    case Kind::Hoist: {
        if (boat->hang.ship || a.point >= ship->spec().davits.size() || !davitFree(boats, *ship, a.point)) return;
        const DavitSpec& davit = ship->spec().davits[a.point];
        boat->tow = {}, boat->lines = {};
        boat->hang = {.ship = ship->id, .davit = a.point};
        boat->hang.turned = std::abs(std::remainder(boat->heading() - ship->heading(), glm::two_pi<float>())) > glm::half_pi<float>(); // either end will do
        const glm::vec3 local = ship->toLocal(boat->position), low = hangPose(davit, kLift + glm::pi<float>() * reachOf(davit)).position;
        boat->hang.out = kLift + glm::pi<float>() * reachOf(davit) + std::max(low.y - local.y, 0.0f);
        boat->hang.slip = local - hangPose(davit, boat->hang.out).position;
        boat->hang.askew = glm::conjugate(hungRotation(*boat, *ship)) * boat->rotation;
        break;
    }
    default: break;
    }
}

} // namespace ocean
