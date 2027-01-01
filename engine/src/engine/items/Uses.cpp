#include "engine/items/Uses.hpp"

#include "engine/items/Adventure.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::vec3;

namespace {

constexpr PropKind kNothing = PropKind::Count;
constexpr float kReachOut = 2.1f, kAim = 0.78f, kBack = glm::pi<float>(), kQuarterTurn = glm::half_pi<float>();

vec3 turned(vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}

std::vector<FurnitureUse> makeUses() {
    using F = Furniture;
    using M = Motion;
    using S = Stance;
    std::vector<FurnitureUse> all;
    auto sit = [&](F kind, const char* verb, float height, float x, float z, M hands = M::LapHands) { all.push_back({kind, kNothing, verb, S::Sit, hands, {x, height - kSeat, z}}); };
    auto lie = [&](F kind, const char* verb, vec3 heels, float yaw = 0.0f) { all.push_back({kind, kNothing, verb, S::Lie, M::None, heels, yaw}); };
    auto stand = [&](F kind, const char* verb, M hands, float gap = 0.42f, PropKind held = kNothing, float x = 0.0f) { all.push_back({kind, kNothing, verb, S::Foot, hands, {x, 0.0f, furnitureSize(kind).z + gap}, kBack, held}); };
    auto pullUp = [&](F kind, const char* verb, M hands, float z, float yaw) { all.push_back({kind, kNothing, verb, S::Sit, hands, {0.0f, 0.46f - kSeat, z}, yaw, kNothing, true}); };

    // Head and washroom
    all.push_back({F::Toilet, kNothing, "use the toilet", S::Sit, M::Privy, {0.0f, 0.50f - kSeat, 0.10f}, 0.0f, kNothing, false, "flush and get up"});
    all.push_back({F::HighTankToilet, kNothing, "use the toilet", S::Sit, M::Privy, {0.0f, 0.45f - kSeat, 0.08f}, 0.0f, kNothing, false, "pull the chain and get up"});
    all.push_back({F::Bathtub, kNothing, "get in the bath", S::Soak, M::None, {0.0f, 0.17f, 0.36f}, kBack, kNothing, false, "get out"});
    all.push_back({F::CopperTub, kNothing, "get in the bath", S::Soak, M::None, {0.0f, 0.16f, 0.42f}, kBack, kNothing, false, "get out"});
    for (const F f : {F::WashStand, F::MarbleBasin, F::FarmSink}) stand(f, "wash your face", M::WashFace, 0.34f);
    // Beds
    for (const float x : {-0.34f, 0.34f}) lie(F::Bed, "lie down", {x, 0.57f, 0.78f});
    for (const float x : {-0.36f, 0.36f}) lie(F::CaptainBed, "lie down", {x, 0.59f, 0.76f});
    for (const float x : {-0.38f, 0.38f}) lie(F::FourPoster, "lie down", {x, 0.60f, 0.76f});
    lie(F::Bunk, "lie down in the lower bunk", {0.80f, 0.50f, 0.0f}, kQuarterTurn);
    lie(F::Bunk, "climb into the upper bunk", {0.80f, 1.38f, 0.0f}, kQuarterTurn);
    for (const float x : {-0.40f, 0.40f}) lie(F::Futon, "lie down", {x, 0.17f, 0.78f});
    lie(F::Hammock, "get in the hammock", {0.0f, 0.78f, 0.72f});
    // Seats
    sit(F::Chair, "sit down", 0.50f, 0.0f, 0.02f);
    sit(F::Stool, "sit down", 0.46f, 0.0f, 0.0f);
    sit(F::ArmChair, "sit down", 0.48f, 0.0f, 0.10f);
    sit(F::BarberChair, "sit in the barber's chair", 0.53f, 0.0f, 0.06f);
    sit(F::SeaChest, "sit on the chest", 0.55f, 0.0f, 0.04f);
    for (const float x : {-0.55f, 0.0f, 0.55f}) sit(F::Sofa, "sit on the sofa", 0.47f, x, 0.10f);
    for (const float x : {-0.55f, 0.55f}) sit(F::Bench, "sit down", 0.48f, x, 0.0f);
    for (const float x : {-0.42f, 0.42f}) all.push_back({std::nullopt, PropKind::TownBench, "sit down", S::Sit, M::LapHands, {x, 0.475f - kSeat, 0.06f}});
    for (const float a : {0.4f, 2.5f, 4.6f}) all.push_back({std::nullopt, PropKind::HotSpring, "get in the hot spring", S::Soak, M::None, turned({0.0f, 0.02f, 1.25f}, a), a + kBack, kNothing, false, "get out"});
    // To pass the time
    pullUp(F::Piano, "play the piano", M::PlayPiano, 0.64f, kBack);
    pullUp(F::ChessTable, "play chess", M::Chess, 0.68f, kBack);
    pullUp(F::ChessTable, "play chess", M::Chess, -0.68f, 0.0f);
    pullUp(F::DressingTable, "sit at the mirror", M::Admire, 0.72f, kBack);
    stand(F::Gramophone, "dance to the gramophone", M::Dance, 0.75f), all.back().round = true;
    stand(F::Bookshelf, "read a book", M::Read, 0.45f, PropKind::OpenBook);
    stand(F::Aquarium, "watch the fish", M::Peer, 0.36f);
    all.push_back({F::Cat, kNothing, "stroke the cat", S::Foot, M::Pet, {0.0f, 0.0f, 0.50f}, kBack}), all.back().round = true;
    stand(F::Treasure, "run your hands through the gold", M::Rummage, 0.24f);
    // Food, drink and warmth
    stand(F::Stove, "stir the pot", M::Cook, 0.24f, kNothing, -0.40f);
    stand(F::Range, "stir the pot", M::Cook, 0.20f, kNothing, -0.02f);
    stand(F::Counter, "knead some dough", M::Rummage, 0.30f), all.back().variant = 0;
    stand(F::Counter, "do the washing-up", M::Rummage, 0.30f), all.back().variant = 1;
    stand(F::Apples, "eat a piece of fruit", M::Eat, 0.45f, PropKind::Apple), all.back().round = true;
    stand(F::KegRack, "draw a mug of ale", M::Drink, 0.42f, PropKind::Mug);
    stand(F::BarCounter, "have a drink", M::Drink, 0.40f, PropKind::Mug);
    for (const F f : {F::Hearth, F::PotBellyStove}) stand(f, "warm your hands", M::WarmHands, 0.50f);
    stand(F::Irori, "warm your hands", M::WarmHands, 0.35f), all.back().round = true;
    all.push_back({std::nullopt, PropKind::Campfire, "warm your hands at the fire", S::Foot, M::WarmHands, {0.0f, 0.0f, 0.95f}, kBack}), all.back().round = true;
    // Trades
    stand(F::Anvil, "hammer at the anvil", M::Forge, 0.36f, PropKind::Hammer);
    stand(F::Loom, "weave", M::Weave, 0.36f);
    stand(F::Millstone, "turn the millstone", M::Stir, 0.30f), all.back().round = true;
    all.push_back({std::nullopt, PropKind::SawBench, "saw boards", S::Foot, M::Rummage, {0.28f, 0.0f, 0.74f}, kBack});
    return all;
}

struct Piece {
    std::optional<Furniture> kind;
    PropKind prop;
    vec3 at;
    float yaw;
    vec3 size;
    int variant = 0;
};

std::vector<vec3> villagersNear(vec3 p, const SimulationWorld& sim) {
    std::vector<vec3> there;
    const auto island = sim.world->nearestIsland({p.x, p.z}, 100.0f);
    const auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
    if (!life) return there;
    for (size_t i = 0; i < life->people.size(); ++i)
        if (const VillagerPose v = sim.pose(*island, *life, i, sim.sea->time()); !v.walking && glm::length(v.position - p) < 4.0f) there.push_back(v.position);
    return there;
}
bool same(vec3 a, vec3 b) { return glm::length(glm::vec2(a.x - b.x, a.z - b.z)) < 0.45f && std::abs(a.y - b.y) < 0.5f; }

} // namespace

const std::vector<FurnitureUse>& uses() {
    static const std::vector<FurnitureUse> all = makeUses();
    return all;
}

vec3 useFocus(const FurnitureUse& u, vec3 size) {
    switch (u.stance) {
    case Stance::Sit: return u.stool ? vec3(0.0f, 0.7f * size.y, 0.4f * u.at.z) : u.at + vec3(0.0f, kSeat, 0.0f);
    case Stance::Soak: return u.at + vec3(0.0f, 0.35f, 0.0f) + turned({0.0f, 0.0f, 0.3f}, u.yaw);
    case Stance::Lie: return u.at + vec3(0.0f, 0.10f, 0.0f) + turned({0.0f, 0.0f, -0.7f}, u.yaw);
    default: return {0.0f, std::max(0.6f * size.y, 0.12f), 0.0f};
    }
}

vec3 useEye(const FurnitureUse& u) {
    switch (u.stance) {
    case Stance::Sit: return {0.0f, 1.34f, 0.10f};
    case Stance::Lie: return {0.0f, 0.36f, -1.38f};
    case Stance::Soak: return {0.0f, 0.82f, -0.28f};
    default: return {0.0f, kEyeHeight, 0.0f};
    }
}

std::vector<UsePlace> findUses(const PlayerState& p, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Seat> taken, bool cooking) {
    if (p.use || (p.carrying != 0) != cooking || p.station >= 0 || p.mode != PlayerMode::Walk) return {};
    Gaze gaze{p.position + vec3(0.0f, kEyeHeight, 0.0f), {std::cos(p.pitch) * std::sin(p.yaw), std::sin(p.pitch), std::cos(p.pitch) * std::cos(p.yaw)}};
    std::vector<Piece> pieces;
    std::vector<Solid> world;
    std::span<const Solid> solids;
    const auto near = [&](vec3 at, float reach) { return glm::length(glm::vec2(at.x - p.position.x, at.z - p.position.z)) < reach && std::abs(at.y - p.position.y) < 1.1f; };
    if (p.boat) {
        const BoatState* boat = findBoat(boats, p.boat);
        const auto ship = std::ranges::find(ships, p.boat, &FittedBoat::boat);
        if (!boat || ship == ships.end()) return {};
        gaze = gazeAboard(p, *boat);
        solids = boat->solids();
        for (const Fitting& f : ship->fittings)
            if (f.spec().furniture() && near(f.position, 3.6f)) {
                const Furniture kind = kPieces[static_cast<size_t>(f.spec().piece)].kind;
                pieces.push_back({kind, PropKind::Count, f.position, f.yaw, furnitureExtent(kind, 0), kPieces[static_cast<size_t>(f.spec().piece)].variant});
            }
    } else {
        const auto island = sim.world->nearestIsland({p.position.x, p.position.z}, 100.0f);
        const auto village = island ? sim.colliders->layoutIfReady(*island) : nullptr; // camps have a fire too
        if (!village) return {};
        for (const IslandLayout::Furnished& f : village->furniture)
            if (near(f.piece.at, 3.6f)) pieces.push_back({f.piece.kind, PropKind::Count, f.piece.at, f.piece.yaw, furnitureExtent(f.piece.kind, f.piece.variant), f.piece.variant});
        for (const PlacedProp& prop : village->props) {
            const vec3 at{prop.instance.positionScale};
            if (glm::length(glm::vec2(at.x - p.position.x, at.z - p.position.z)) > 14.0f) continue;
            const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
            if (prop.kind == PropKind::TownBench && near(at, 3.0f)) pieces.push_back({std::nullopt, prop.kind, at, yaw, {0.80f, 0.90f, 0.25f}});
            if (prop.kind == PropKind::Campfire && near(at, 3.4f)) pieces.push_back({std::nullopt, prop.kind, at, yaw, {0.45f, 0.70f, 0.45f}});
            if (prop.kind == PropKind::SawBench && near(at, 3.4f)) pieces.push_back({std::nullopt, prop.kind, at, yaw, {0.98f, 0.95f, 0.30f}});
            if (prop.kind == PropKind::HotSpring && near(at, 4.4f)) pieces.push_back({std::nullopt, prop.kind, at, yaw, {1.9f, 0.50f, 1.9f}});
            const HouseType* house = houseType(prop.kind);
            if (!house) continue;
            for (const Furnishing& f : house->furniture)
                if (const vec3 there = at + turned(f.at, yaw); near(there, 3.6f)) pieces.push_back({f.kind, PropKind::Count, there, yaw + f.yaw, furnitureExtent(f.kind, f.variant), f.variant});
        }
        if (pieces.empty()) return {};
        sim.colliders->gather({p.position.x, p.position.z}, 4.0f, world);
        solids = world;
    }

    struct Candidate {
        UsePlace place;
        const FurnitureUse* use;
        float score;
    };
    std::vector<Candidate> found;
    // Benches and stools have no back: one sits down facing the table, on whichever side of it they stand
    const auto tableBehind = [&](const FurnitureUse& u, vec3 at, float yaw) {
        if (u.kind != Furniture::Bench && u.kind != Furniture::Stool) return false;
        bool behind = false;
        for (const Piece& t : pieces) {
            if ((t.kind != Furniture::MessTable && t.kind != Furniture::TeaTable) || std::abs(t.at.y - at.y) > 1.0f) continue;
            const vec3 to = turned(t.at - at, -yaw);
            if (std::abs(to.x) > 1.5f || std::abs(to.z) > 1.3f) continue;
            if (to.z > 0.0f) return false;
            behind = true;
        }
        return behind;
    };
    for (const Piece& piece : pieces)
        for (size_t i = 0; i < uses().size(); ++i) {
            const FurnitureUse& u = uses()[i];
            if ((u.kind ? u.kind != piece.kind : u.prop != piece.prop || piece.kind) || (cooking && !cooksOn(u)) || (u.variant >= 0 && u.variant != piece.variant)) continue;
            const float yaw = u.round ? std::atan2(p.position.x - piece.at.x, p.position.z - piece.at.z) : piece.yaw;
            const vec3 focus = piece.at + turned(useFocus(u, piece.size), yaw), to = focus - gaze.eye;
            const float away = glm::length(to), aim = glm::dot(gaze.look, to / std::max(away, 1e-3f));
            if (glm::length(glm::vec2(to.x, to.z)) > kReachOut || aim < kAim) continue;
            const auto wall = castRay(solids, gaze.eye, to / std::max(away, 1e-3f), away);
            if (wall && wall->distance < away - std::hypot(piece.size.x, piece.size.z) - 0.25f) continue; // on the other side of something
            const vec3 at = piece.at + turned(u.at, yaw);
            const float faces = yaw + u.yaw + (tableBehind(u, at, yaw + u.yaw) ? glm::pi<float>() : 0.0f);
            found.push_back({{static_cast<uint8_t>(i), at, std::remainder(faces, glm::two_pi<float>()), aim, piece.at}, &u, aim - 0.04f * away});
        }
    if (found.empty()) return {};
    std::ranges::stable_sort(found, std::ranges::greater{}, &Candidate::score);
    const std::vector<vec3> villagers = p.boat ? std::vector<vec3>{} : villagersNear(p.position, sim);
    std::vector<UsePlace> free;
    for (const Candidate& c : found) {
        const vec3 at = c.place.position;
        if (std::ranges::contains(free, c.place.use, &UsePlace::use)) continue;
        if (std::ranges::any_of(taken, [&](const Seat& s) { return s.boat == p.boat && same(s.position, at); })) continue;
        if (std::ranges::any_of(villagers, [&](vec3 v) { return same(v, at); })) continue;
        if (c.use->stance == Stance::Foot || c.use->stool) { // is there room for them?
            Body body{at + vec3(0.0f, c.use->stool ? kSeat - 0.46f + 0.02f : 0.02f, 0.0f), {}};
            const vec3 before = body.position;
            resolveSolids(solids, {.radius = 0.24f}, body);
            if (glm::length(glm::vec2(body.position.x - before.x, body.position.z - before.z)) > 0.12f) continue;
        }
        free.push_back(c.place);
    }
    return free;
}

std::optional<UsePlace> findUse(const PlayerState& p, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Seat> taken, bool cooking) {
    const auto all = findUses(p, ships, boats, sim, taken, cooking);
    return all.empty() ? std::nullopt : std::optional(all.front());
}

bool villagerAt(vec3 place, const SimulationWorld& sim) {
    return std::ranges::any_of(villagersNear(place, sim), [&](vec3 v) { return same(v, place); });
}

vec3 useOrigin(const FurnitureUse& u, vec3 position, float yaw) { return position - turned(u.at, yaw - u.yaw); }

Swing hammockSwing(vec3 lying, float yaw, double time) {
    const vec3 middle = lying - turned({0.0f, 0.78f, 0.72f}, yaw);
    return {middle + vec3(0.0f, 2.2f, 0.0f), 0.085f * static_cast<float>(std::sin(1.55 * time))};
}

} // namespace ocean
