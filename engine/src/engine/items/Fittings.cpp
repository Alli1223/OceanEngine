#include "engine/items/Fittings.hpp"

#include "engine/items/Stores.hpp"

#include "engine/boats/Boat.hpp"
#include "engine/core/Assert.hpp"
#include "engine/player/Player.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace ocean {

namespace {

constexpr float kTurn = glm::two_pi<float>() / kTurnSteps;
constexpr float kGap = 0.02f; // things may touch, and a little more

bool within(const Solid& s, glm::vec2 p, float slack = 0.0f) {
    const glm::vec2 q = glm::abs(s.toLocal(p));
    return q.x <= s.half.x + slack && q.y <= s.half.z + slack;
}
// Highest top under p that is not above `from`.
} // namespace

float floorUnder(std::span<const Solid> solids, glm::vec3 p, float slack) {
    float best = -std::numeric_limits<float>::infinity();
    for (const Solid& s : solids)
        if (s.top() <= p.y + 0.03f && s.top() > best && within(s, {p.x, p.z}, slack)) best = s.top();
    return best;
}

// Shortest way to push box a out of box b sideways; nothing if they are clear of each other.
std::optional<glm::vec2> pushOut(const Solid& a, const Solid& b) {
    if (a.top() <= b.bottom() + kGap || a.bottom() >= b.top() - kGap) return std::nullopt;
    const glm::vec2 between{a.center.x - b.center.x, a.center.z - b.center.z};
    float least = std::numeric_limits<float>::max();
    glm::vec2 way{0.0f};
    for (const Solid* s : {&a, &b})
        for (const glm::vec2 side : {glm::vec2(1, 0), glm::vec2(0, 1)}) {
            const glm::vec2 axis = s->directionToWorld(side);
            auto radius = [&](const Solid& o) { return o.half.x * std::abs(glm::dot(o.directionToWorld({1, 0}), axis)) + o.half.z * std::abs(glm::dot(o.directionToWorld({0, 1}), axis)); };
            const float apart = glm::dot(between, axis), depth = radius(a) + radius(b) - std::abs(apart) - kGap;
            if (depth <= 0.0f) return std::nullopt;
            if (depth < least) least = depth, way = axis * (apart < 0.0f ? -depth : depth);
        }
    return way;
}

float snapped(float yaw) { return std::round(yaw / kTurn) * kTurn; }


Fitting rounded(Fitting f) {
    f.position = glm::round(glm::clamp(f.position, glm::vec3(-32.0f, -32.0f, -kFittingReach), glm::vec3(32.0f, 32.0f, kFittingReach)) * 1000.0f) / 1000.0f;
    const float turns = f.yaw / glm::two_pi<float>();
    f.yaw = std::round((turns - std::floor(turns)) * 65536.0f) / 65536.0f * glm::two_pi<float>();
    return f;
}

std::vector<Fitting> deliveredWith(const BoatType& type) {
    std::vector<Fitting> list;
    for (const Furnishing& f : type.furnishings) {
        const size_t piece = pieceIndex(f.kind, f.variant);
        OCEAN_ASSERT(piece < kPieceCount, "furniture on ships needs a row in kPieces");
        list.push_back(rounded({.type = itemType(kPieces[piece].id), .position = f.at, .yaw = f.yaw}));
    }
    return list;
}

void moveFishChest(const BoatType& type, std::vector<Fitting>& fittings, const std::function<uint16_t()>& newId) {
    struct Was {
        std::string_view family;
        glm::vec2 at; // x and z
    };
    static constexpr std::array<Was, 5> kWas{{{"barge", {-1.40f, -14.45f}}, {"galleon", {-1.8f, -13.1f}}, {"war-galleon", {-1.8f, -13.1f}}, {"junk", {-1.55f, -12.10f}}, {"great-britain", {-1.85f, -47.1f}}}};
    const auto was = std::ranges::find(kWas, type.family, &Was::family);
    const uint8_t chest = itemType("fish-chest"), ice = itemType("ice-box");
    const auto fish = was == kWas.end() ? fittings.end() : std::ranges::find_if(fittings, [&](const Fitting& f) { return f.type == chest && glm::length(glm::vec2(f.position.x, f.position.z) - was->at) < 0.01f; });
    if (fish == fittings.end()) return;
    const auto isFree = [&](const Fitting& to) {
        const Solid room = roomOf(to.spec(), to.position, to.yaw);
        return std::ranges::none_of(fittings, [&](const Fitting& f) { return f.spec().solid().y > 0.0f && pushOut(room, roomOf(f.spec(), f.position, f.yaw)); });
    };
    const std::vector<Fitting> now = deliveredWith(type);
    if (const auto to = std::ranges::find(now, chest, &Fitting::type); to != now.end() && isFree(*to)) fish->position = to->position, fish->yaw = to->yaw;
    if (std::ranges::contains(fittings, ice, &Fitting::type) || fittings.size() >= kMaxFittings) return;
    if (const auto to = std::ranges::find(now, ice, &Fitting::type); to != now.end() && isFree(*to)) fittings.push_back(*to), fittings.back().id = newId();
}

std::vector<uint8_t> addShelves(const BoatType& type, std::vector<Fitting>& fittings, const std::function<uint16_t()>& newId) {
    std::vector<uint8_t> away;
    for (const Fitting& shelf : deliveredWith(type)) {
        if (!shelf.spec().furniture() || !keepsStores(kPieces[static_cast<size_t>(shelf.spec().piece)].kind)) continue;
        const Solid room = roomOf(shelf.spec(), shelf.position, shelf.yaw);
        const auto inTheWay = [&](const Fitting& f) { return pushOut(room, roomOf(f.spec(), f.position, f.yaw)).has_value(); };
        const auto cask = [](const Fitting& f) {
            if (!f.spec().furniture()) return false;
            const Furniture kind = kPieces[static_cast<size_t>(f.spec().piece)].kind;
            return kind == Furniture::Barrel || kind == Furniture::Apples || kind == Furniture::Crate || kind == Furniture::Sacks;
        };
        if (std::ranges::any_of(fittings, [&](const Fitting& f) { return inTheWay(f) && !cask(f); })) {
            away.push_back(shelf.type);
            continue;
        }
        std::erase_if(fittings, [&](const Fitting& f) { return inTheWay(f) && (away.push_back(f.type), true); });
        if (fittings.size() >= kMaxFittings) away.push_back(shelf.type);
        else fittings.push_back(shelf), fittings.back().id = newId();
    }
    return away;
}

Solid roomOf(const ItemType& type, glm::vec3 p, float yaw) {
    const glm::vec3 e = type.extent();
    if (type.mount() == Mount::Wall) return {p + glm::vec3(std::sin(yaw), 0.0f, std::cos(yaw)) * 0.5f * e.z, {e.x, 0.5f * e.y, 0.5f * e.z}, yaw};
    return {p + glm::vec3(0.0f, type.mount() == Mount::Ceiling ? -0.5f * e.y : 0.5f * e.y, 0.0f), {e.x, 0.5f * e.y, e.z}, yaw};
}

std::shared_ptr<const std::vector<Solid>> solidsWith(const BoatType& type, std::span<const Fitting> fittings) {
    auto all = std::make_shared<std::vector<Solid>>(type.solids);
    for (const Fitting& f : fittings)
        if (const glm::vec3 size = f.spec().solid(); size.y > 0.0f) all->push_back({f.position + glm::vec3(0.0f, 0.5f * size.y, 0.0f), {size.x, 0.5f * size.y, size.z}, f.yaw});
    return all;
}

std::optional<RayHit> castRay(std::span<const Solid> solids, glm::vec3 from, glm::vec3 dir, float reach) {
    std::optional<RayHit> best;
    for (size_t i = 0; i < solids.size(); ++i) {
        const Solid& s = solids[i];
        const glm::vec2 a = s.toLocal({from.x, from.z}), b = s.toLocal({from.x + dir.x, from.z + dir.z}) - a;
        const std::array<float, 3> at{a.x, from.y - s.center.y, a.y}, d{b.x, dir.y, b.y}, half{s.half.x, s.half.y, s.half.z};
        float in = 0.0f, out = best ? best->distance : reach;
        int face = -1;
        for (int k = 0; k < 3 && in <= out; ++k) {
            const auto n = static_cast<size_t>(k);
            if (std::abs(d[n]) < 1e-6f) {
                if (std::abs(at[n]) > half[n]) in = out + 1.0f;
                continue;
            }
            const float t0 = (-half[n] - at[n]) / d[n], t1 = (half[n] - at[n]) / d[n];
            if (std::min(t0, t1) > in) in = std::min(t0, t1), face = k;
            out = std::min(out, std::max(t0, t1));
        }
        if (in > out || face < 0) continue; // face < 0: they stand in it
        const glm::vec2 n = face == 1 ? glm::vec2(0.0f) : s.directionToWorld(face == 0 ? glm::vec2(d[0] > 0 ? -1 : 1, 0) : glm::vec2(0, d[2] > 0 ? -1 : 1));
        best = RayHit{in, from + dir * in, face == 1 ? glm::vec3(0.0f, dir.y > 0 ? -1 : 1, 0.0f) : glm::vec3(n.x, 0.0f, n.y), i};
    }
    return best;
}

Gaze gazeAboard(const PlayerState& p, const BoatState& boat) {
    const float yaw = p.yaw + boat.heading();
    const glm::vec3 look{std::cos(p.pitch) * std::sin(yaw), std::sin(p.pitch), std::cos(p.pitch) * std::cos(yaw)};
    return {p.position + glm::vec3(0.0f, kEyeHeight, 0.0f), glm::conjugate(boat.rotation) * look};
}

Placement placementFor(const ItemType& type, int turn, const Gaze& gaze, const BoatType& ship, std::span<const Fitting> fittings, std::span<const glm::vec3> people) {
    const glm::vec3 size = type.extent();
    const Mount mount = type.mount();
    const bool flat = mount == Mount::Floor && size.y < 0.05f; // rugs go under everything
    const auto all = solidsWith(ship, flat ? std::span<const Fitting>{} : fittings);
    const auto hit = castRay(*all, gaze.eye, gaze.look, kFitReach);
    Placement out;
    glm::vec3 at = hit ? hit->point : gaze.eye + gaze.look * (kFitReach - 0.6f);
    const float turned = static_cast<float>(turn) * kTurn, facing = std::atan2(-gaze.look.x, -gaze.look.z);
    const bool side = hit && std::abs(hit->normal.y) < 0.5f;

    if (mount == Mount::Wall) {
        out.yaw = facing;
        out.position = at;
        if (!side) return out;
        // Planks of the hull are curved: measure from the lining, not from the box behind it.
        const float skin = ship.hull.halfWidth(at.z, at.y) - 0.19f;
        const Solid& wall = (*all)[hit->solid];
        out.yaw = std::atan2(hit->normal.x, hit->normal.z);
        if (skin > 0.3f && std::abs(at.x) > skin - 0.35f && wall.half.x < 0.1f) at.x = std::copysign(skin, at.x);
        else at += hit->normal * 0.035f; // the skirting and the dado stand out a little
        out.position = at;
        const Solid room = roomOf(type, at + hit->normal * 0.03f, out.yaw);
        const bool solidWall = wall.top() > at.y + 0.3f * size.y && wall.bottom() < at.y - 0.3f * size.y && hit->solid < ship.solids.size();
        out.fits = solidWall;
        for (const Solid& s : *all) {
            if (s.half.y < 0.12f && std::max(s.half.x, s.half.z) > 0.2f) { // decks and ceilings
                if (pushOut(room, s)) out.fits = false;
                continue;
            }
            const auto push = pushOut(room, s);
            if (push && glm::length(*push) > 0.09f && &s != &wall) out.fits = false;
        }
        Solid flush = room; // two pictures an inch apart in depth would still hang over each other
        flush.half.z += 0.15f;
        for (const Fitting& f : fittings)
            if (f.spec().mount() != Mount::Floor && pushOut(flush, roomOf(f.spec(), f.position, f.yaw))) out.fits = false;
        return out;
    }

    if (mount == Mount::Ceiling) {
        out.yaw = snapped(facing + turned);
        if (side) at += hit->normal * (size.x + 0.05f);
        const glm::vec3 below{at.x, gaze.eye.y - 0.2f, at.z};
        const auto above = castRay(*all, below, {0.0f, 1.0f, 0.0f}, 2.0f);
        out.position = above ? above->point : at;
        out.fits = above && above->normal.y < -0.5f;
        const Solid room = roomOf(type, out.position - glm::vec3(0.0f, 0.03f, 0.0f), out.yaw);
        for (const Solid& s : *all)
            if (pushOut(room, s)) out.fits = false;
        for (const Fitting& f : fittings)
            if (f.spec().mount() != Mount::Floor && pushOut(room, roomOf(f.spec(), f.position, f.yaw))) out.fits = false;
        return out;
    }

    // Against a wall it turns its back to it; elsewhere it faces whoever puts it there.
    out.yaw = side ? std::atan2(hit->normal.x, hit->normal.z) + turned : snapped(facing + turned);
    if (side) {
        const float c = std::abs(std::cos(turned)), s = std::abs(std::sin(turned));
        at += hit->normal * (size.x * s + size.z * c + 0.01f);
    }
    at.y = floorUnder(*all, at + glm::vec3(0.0f, 0.02f, 0.0f));
    if (!std::isfinite(at.y) || at.y < gaze.eye.y - 4.0f) {
        out.position = gaze.eye + gaze.look * 2.0f;
        return out;
    }
    // Shuffled clear of what it would stand in, if that is not far.
    const glm::vec3 wanted = at;
    std::vector<Solid> others;
    for (const Solid& s : *all) others.push_back(s);
    if (!flat)
        for (const Fitting& f : fittings)
            if (f.spec().solid().y <= 0.0f && f.spec().extent().y > 0.05f) others.push_back(roomOf(f.spec(), f.position, f.yaw)); // shelves, lamps, the cat
    for (const glm::vec3& p : people)
        if (!flat) others.push_back({p + glm::vec3(0.0f, 0.875f, 0.0f), {0.27f, 0.875f, 0.27f}});
    bool clear = false;
    for (int pass = 0; pass < 8 && !clear; ++pass) {
        clear = true;
        const Solid room = roomOf(type, at, out.yaw);
        glm::vec2 most{0.0f};
        for (const Solid& s : others)
            if (const auto push = pushOut(room, s)) {
                clear = false;
                if (glm::length(*push) > glm::length(most)) most = *push;
            }
        at += glm::vec3(most.x, 0.0f, most.y) * 1.01f;
    }
    out.position = at;
    if (!clear || glm::length(at - wanted) > 0.9f || glm::length(at - gaze.eye) > kFitReach + 1.2f || overTheSide(ship, at, -0.1f)) return out;
    // Something level under all of it
    const Solid room = roomOf(type, at, out.yaw);
    int firm = 0;
    for (const float x : {-0.8f, 0.8f})
        for (const float z : {-0.8f, 0.8f}) {
            const glm::vec2 d = room.directionToWorld({x * size.x, z * size.z});
            firm += std::abs(floorUnder(*all, at + glm::vec3(d.x, 0.02f, d.y), 0.01f) - at.y) < 0.03f;
        }
    out.fits = firm == 4 && std::abs(floorUnder(*all, at + glm::vec3(0.0f, 0.02f, 0.0f), 0.01f) - at.y) < 0.03f;
    return out;
}

const Fitting* fittingInView(const Gaze& gaze, const BoatType& ship, std::span<const Fitting> fittings) {
    const auto wall = castRay(ship.solids, gaze.eye, gaze.look, kFitReach);
    float nearest = wall ? wall->distance + 0.12f : kFitReach; // rugs lie on the deck, pictures on the wall
    const Fitting* found = nullptr;
    for (const Fitting& f : fittings) {
        Solid room = roomOf(f.spec(), f.position, f.yaw);
        room.half = glm::max(room.half, glm::vec3(0.07f, 0.03f, 0.07f));
        const auto hit = castRay({&room, 1}, gaze.eye, gaze.look, nearest);
        if (hit && hit->distance < nearest) nearest = hit->distance, found = &f;
    }
    return found;
}

void settleFittings(const Fitting& gone, const BoatType& ship, std::vector<Fitting>& fittings) {
    if (gone.spec().mount() != Mount::Floor || gone.spec().solid().y <= 0.0f) return;
    const Solid was = roomOf(gone.spec(), gone.position, gone.yaw);
    const float top = gone.position.y + gone.spec().solid().y;
    for (size_t i = 0; i < fittings.size(); ++i) {
        Fitting& f = fittings[i];
        if (f.spec().mount() != Mount::Floor || std::abs(f.position.y - top) > 0.04f || !within(was, {f.position.x, f.position.z}, 0.05f)) continue;
        const Fitting before = f;
        std::vector<Fitting> others = fittings;
        others.erase(others.begin() + static_cast<std::ptrdiff_t>(i));
        const float floor = floorUnder(*solidsWith(ship, others), f.position - glm::vec3(0.0f, 0.06f, 0.0f));
        if (!std::isfinite(floor)) continue;
        f.position.y = floor;
        f = rounded(f);
        settleFittings(before, ship, fittings); // and what stood on that
    }
}

} // namespace ocean
