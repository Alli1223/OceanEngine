#include "engine/boats/Mooring.hpp"

#include "engine/player/Player.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kLead = 3.5f;  // metres ahead of the cleat
constexpr float kReach = 1.6f; // from the feet to a cleat or bollard

float flatDistance(glm::vec3 a, glm::vec3 b) { return glm::length(glm::vec2(a.x - b.x, a.z - b.z)); }

// The best bollard for a line: near, on the right side of the ship, not in use by her already.
// Bow lines lead forward and stern lines aft, which keeps her from surging along the pier.
std::optional<glm::vec3> postFor(const BoatState& boat, size_t line, const WorldColliders& colliders) {
    const glm::vec3 local = boat.spec().cleats[line], cleat = boat.toWorld(local);
    std::vector<glm::vec3> posts;
    colliders.gatherPosts({cleat.x, cleat.z}, kThrow, posts);
    std::optional<glm::vec3> best;
    float bestScore = 1e9f;
    for (const glm::vec3& post : posts) {
        const float outward = (boat.toLocal(post).x - local.x) * (local.x < 0.0f ? -1.0f : 1.0f);
        if (outward < -0.8f) continue; // the rope would lie across the deck
        float score = flatDistance(post, boat.toWorld(local + glm::vec3(0.0f, 0.0f, local.z < 0.0f ? -kLead : kLead)));
        for (const MooringLine& l : boat.lines)
            if (l.tied && glm::length(l.post - post) < 0.5f) score += 5.0f;
        if (score < bestScore) {
            bestScore = score;
            best = post;
        }
    }
    return best;
}

} // namespace

std::optional<MooringAction> reachableMooring(const PlayerState& player, std::span<const BoatState> boats, const WorldColliders& colliders, bool chosen) {
    if (player.mode != PlayerMode::Walk || player.station >= 0) return std::nullopt;
    if (player.boat) { // at the rail
        const BoatState* boat = findBoat(boats, player.boat);
        if (!boat || isTrader(boat->id)) return std::nullopt; // her own crew sees to that
        const auto& cleats = boat->spec().cleats;
        size_t line = cleats.size();
        float nearest = kReach;
        for (size_t i = 0; i < cleats.size(); ++i) {
            const float above = cleats[i].y - player.position.y, distance = flatDistance(cleats[i], player.position);
            if (above > 0.0f && above < 2.0f && distance < nearest) nearest = distance, line = i;
        }
        if (line == cleats.size()) return std::nullopt;
        if (const int s = reachableStation(player, *boat); !chosen && s >= 0 && flatDistance(boat->spec().stations[static_cast<size_t>(s)].stand, player.position) < nearest) return std::nullopt;
        MooringAction a{boat->id, static_cast<uint8_t>(line), boat->lines[line].tied, boat->lines[line].post};
        if (!a.castOff) {
            const auto post = postFor(*boat, line, colliders);
            if (!post) return std::nullopt;
            a.post = *post;
        }
        return a;
    }
    // On the pier, by a bollard
    std::vector<glm::vec3> posts;
    colliders.gatherPosts({player.position.x, player.position.z}, kReach, posts);
    std::erase_if(posts, [&](const glm::vec3& p) { return std::abs(p.y - player.position.y) > 1.2f; });
    if (posts.empty()) return std::nullopt;
    const glm::vec3 post = *std::ranges::min_element(posts, {}, [&](const glm::vec3& p) { return flatDistance(p, player.position); });
    for (const BoatState& boat : boats)
        for (size_t i = 0; i < boat.spec().cleats.size(); ++i)
            if (!isTrader(boat.id) && boat.lines[i].tied && glm::length(boat.lines[i].post - post) < 0.5f) return MooringAction{boat.id, static_cast<uint8_t>(i), true, post};
    std::optional<MooringAction> best;
    float nearest = kThrow;
    for (const BoatState& boat : boats)
        for (size_t i = 0; i < boat.spec().cleats.size(); ++i) {
            const glm::vec3 local = boat.spec().cleats[i];
            const float outward = (boat.toLocal(post).x - local.x) * (local.x < 0.0f ? -1.0f : 1.0f), distance = flatDistance(boat.toWorld(local), post);
            if (isTrader(boat.id) || boat.lines[i].tied || outward < -0.8f || distance >= nearest) continue;
            nearest = distance;
            best = MooringAction{boat.id, static_cast<uint8_t>(i), false, post};
        }
    return best;
}

void applyMooring(BoatState& boat, const MooringAction& action) {
    if (action.line >= boat.spec().cleats.size()) return;
    MooringLine& line = boat.lines[action.line];
    if (line.tied != action.castOff) return; // somebody else was quicker
    line = {};
    if (action.castOff) return;
    line = {true, action.post, glm::length(boat.toWorld(boat.spec().cleats[action.line]) - action.post) + 0.4f};
}

size_t linesTied(const BoatState& boat) {
    return static_cast<size_t>(std::ranges::count_if(boat.lines, &MooringLine::tied));
}

bool pierWithinReach(const BoatState& boat, const WorldColliders& colliders) {
    for (size_t i = 0; i < boat.spec().cleats.size(); ++i)
        if (!boat.lines[i].tied && postFor(boat, i, colliders)) return true;
    return false;
}

// The berths beside a pier are as long as a galleon: a longer ship keeps her stern out of the shallows
float mooredFurther(uint16_t type, const Berth& berth) { return berth.across ? 0.0f : std::max(boatModel(type).halfLength - 27.0f, 0.0f); }

bool fits(uint16_t type, const Berth& berth) {
    return 2.0f * boatModel(type).halfLength <= berth.longest && (berth.arm <= 0.0f || mooredFurther(type, berth) + boatModel(type).halfLength < berth.head - 3.5f);
}

void moorAlongside(BoatState& boat, const Berth& berth, const WorldColliders& colliders) {
    const float off = boatModel(boat.type).halfBeam + 0.3f;
    BoatState b;
    b.id = boat.id;
    b.type = boat.type;
    const float ahead = mooredFurther(boat.type, berth);
    b.position = {berth.edge.x + berth.out.x * off + berth.sea.x * ahead, 0.0f, berth.edge.z + berth.out.y * off + berth.sea.y * ahead};
    b.rotation = glm::angleAxis(std::atan2(berth.out.y, -berth.out.x), glm::vec3(0, 1, 0));
    tieAlongside(b, 1.0f, colliders);
    boat = b;
}

void tieAlongside(BoatState& boat, float side, const WorldColliders& colliders) {
    for (size_t i = 0; i < boat.spec().cleats.size(); ++i)
        if (boat.spec().cleats[i].x * side > 0.0f && !boat.lines[i].tied)
            if (const auto post = postFor(boat, i, colliders)) applyMooring(boat, {boat.id, static_cast<uint8_t>(i), false, *post});
}

} // namespace ocean
