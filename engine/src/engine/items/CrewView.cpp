#include "engine/items/ItemView.hpp"

#include "engine/characters/Outfits.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/items/Uses.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/traffic/TradeFleet.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WalkMap.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>

// The people on the islanders' ships, and the goods they carry aboard and ashore. All of it
// follows from BoatState::trading, so that everybody sees the same.
namespace ocean {

namespace {

constexpr glm::vec3 kY{0, 1, 0}, kZ{0, 0, 1};
constexpr float kFar = 260.0f;
constexpr float kGrab = 0.10f; // share of the way at either end where a crate is lifted or put down
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }

struct Step { // of the way a porter goes: a point on the pier or on deck
    glm::vec3 at;
    bool aboard;
};
struct Stand {
    glm::vec3 at{0.0f};
    float heading = 0.0f;
    bool aboard = false;
};
Stand along(const std::vector<Step>& way, float share, bool back) {
    float length = 0.0f;
    for (size_t i = 0; i + 1 < way.size(); ++i) length += glm::length(way[i + 1].at - way[i].at);
    float left = std::clamp(back ? 1.0f - share : share, 0.0f, 1.0f) * length;
    for (size_t i = 0; i + 1 < way.size(); ++i) {
        const glm::vec3 d = way[i + 1].at - way[i].at;
        const float leg = glm::length(d);
        if (leg < left && i + 2 < way.size()) {
            left -= leg;
            continue;
        }
        const float sign = back ? -1.0f : 1.0f;
        return {way[i].at + d * std::min(left / std::max(leg, 1e-3f), 1.0f), std::atan2(sign * d.x, sign * d.z), way[i].aboard && way[i + 1].aboard};
    }
    return {way.back().at, 0.0f, way.back().aboard};
}

// Where a ship lies and her goods are put, worked out anew every frame: she moves on the waves.
struct Wharf {
    glm::vec3 top, foot;    // of the gangplank
    std::vector<Step> way;  // from the pile to the hold
    glm::vec3 pile, across, down; // corner of the pile; onto the pier; along it
    float height;           // of one crate

    glm::vec3 onPile(size_t i, size_t of) const { // two by two, in two layers
        const size_t floor = (of + 1) / 2, k = i % floor;
        return pile + across * (0.76f * static_cast<float>(k % 2)) + down * (0.78f * static_cast<float>(k / 2)) + kY * (i >= floor ? height : 0.0f);
    }
};

// The way over land, once a ship: round houses and through gates, not through them
std::vector<glm::vec3> wayToYard(const Homestead& h, const IslandLayout&, const SimulationWorld& sim, glm::vec3 foot) {
    const Built& yard = h.pieces[1];
    const glm::vec3 there = yard.position + turn(yard.yaw, kY) * glm::vec3(0.0f, kYardHalf.y, 1.6f);
    const glm::vec2 a{there.x, there.z}, b{foot.x, foot.z}, lo = glm::min(a, b) - 14.0f, hi = glm::max(a, b) + 14.0f;
    std::vector<Solid> solids;
    sim.colliders->gather(0.5f * (lo + hi), 0.5f * glm::length(hi - lo), solids);
    const WalkMap map({.min = lo, .max = hi, .ground = [&](glm::vec2 p) { return sim.world->height(p); }, .solids = solids, .paths = {}, .avoid = {}, .centre = foot});
    const std::vector<glm::vec3> all = map.route(there, foot);
    std::vector<glm::vec3> way{there};
    for (size_t i = 3; i + 3 < all.size(); i += 3) way.push_back(all[i]);
    if (all.empty()) // they manage somehow
        for (int i = 1; i < 16; ++i) {
            const glm::vec2 p = glm::mix(a, b, static_cast<float>(i) / 16.0f);
            way.push_back({p.x, floorAt(h, *sim.world, p), p.y});
        }
    return way;
}

std::optional<Wharf> wharfOf(const BoatState& boat, const IslandLayout& layout, const ItemType& good) {
    const BoatType& type = boat.spec();
    const float side = boat.trading.side;
    const Berth* berth = nullptr;
    float nearest = 14.0f;
    for (const Berth& b : layout.berths)
        if (const float away = glm::length(glm::vec2(b.edge.x - boat.position.x, b.edge.z - boat.position.z)); away < nearest) nearest = away, berth = &b;
    const auto gate = std::ranges::find_if(type.ladders, [&](const LadderSpec& l) { return !l.rigging && l.inward.x * side < 0.0f; });
    if (!berth || gate == type.ladders.end() || type.cargo.empty()) return std::nullopt;
    float half = 1.25f;
    for (const IslandLayout::Pier& p : layout.piers)
        if (std::abs(glm::dot(glm::vec2(berth->edge.x - p.root.x, berth->edge.z - p.root.z), glm::vec2(-p.way.y, p.way.x))) < p.half + 0.1f) half = p.half;

    const float beam = type.hull.halfWidth(gate->foot.z, gate->top - 0.05f), z = gate->foot.z;
    Wharf w;
    w.height = good.height + 0.01f;
    w.across = glm::vec3(-berth->out.x, 0.0f, -berth->out.y), w.down = glm::vec3(-berth->sea.x, 0.0f, -berth->sea.y);
    w.top = boat.toWorld({side * (beam - 0.12f), gate->top + 0.03f, z});
    const glm::vec2 off{w.top.x - berth->edge.x, w.top.z - berth->edge.z};
    const glm::vec3 edge = berth->edge - w.down * glm::dot(off, berth->sea); // beside the gate
    const float reach = std::clamp(1.4f * std::abs(w.top.y - edge.y), 0.9f, 2.0f * half - 0.5f);
    w.foot = edge + w.across * reach + kY * 0.03f;
    w.pile = edge + w.across * 0.72f + w.down * 2.1f;

    float fore = 1e9f, middle = 0.0f;
    for (const glm::vec3& c : type.cargo) fore = std::min(fore, c.z), middle += c.x / static_cast<float>(type.cargo.size());
    const float deck = gate->top, floor = type.cargo.front().y; // the goods may stand on a hatch
    w.way = {{w.pile + w.across * 0.38f - w.down * 0.68f, false}, {w.foot + w.across * 0.2f, false}, {w.top, false}};
    const glm::vec3 from{side * std::min(beam - 1.0f, 1.7f), deck, fore - 1.5f}, to{middle, floor, fore - 0.6f};
    w.way.push_back({boat.toWorld({side * (beam - 0.95f), deck, z + 0.3f}), true});
    w.way.push_back({boat.toWorld(from), true});
    if (floor > deck + 0.1f) // a step up
        for (const auto& [share, y] : {std::pair(0.42f, deck), std::pair(0.58f, floor)}) {
            const glm::vec3 p = glm::mix(from, to, share);
            w.way.push_back({boat.toWorld({p.x, y, p.z}), true});
        }
    w.way.push_back({boat.toWorld(to), true});
    return w;
}

} // namespace

void ItemView::plank(const CrewBook& crew, std::span<const PlayerSnapshot> people, std::span<const BoatState> boats) {
    for (const Hand& hand : crew.hands) {
        if (hand.doing != CrewDoing::Plank) continue;
        const BoatState* boat = boats.empty() ? nullptr : &boats.front(); // the flagship: they are hers, on the plank or already in the water
        const auto body = std::ranges::find(people, hand.id, &PlayerSnapshot::id);
        if (body != people.end() && body->state.boat) boat = findBoat(boats, body->state.boat);
        const auto& place = boat ? plankOf(boat->type) : plankOf(0);
        if (!boat || !place) continue;
        const auto lay = [&](glm::vec3 from, glm::vec3 to) {
            const glm::vec3 way = to - from;
            const float length = glm::length(way);
            const glm::vec3 z = way / length, x = glm::normalize(glm::cross(kY, z));
            const glm::quat along = glm::quat_cast(glm::mat3(x, glm::cross(z, x), z));
            for (int i = 0; i < static_cast<int>(std::ceil(length)); ++i) add(PropKind::Gangplank, boat->toWorld(from + z * std::min(static_cast<float>(i), std::max(length - 1.0f, 0.0f))), boat->rotation * along);
        };
        lay(place->deck, place->rail);
        lay(place->rail, place->tip + 0.35f * glm::normalize(place->tip - place->rail));
        return;
    }
}

// Something of their own on the foot of the bed, or under the hammock
void ItemView::belongings(const CrewBook& crew, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye) {
    if (boats.empty() || crew.hands.empty()) return;
    const BoatState& boat = boats.front();
    const auto fitted = std::ranges::find(ships, boat.id, &FittedBoat::boat);
    if (fitted == ships.end() || glm::length(boat.position - eye.position) > 120.0f) return;
    constexpr std::array<std::array<PropKind, 2>, static_cast<size_t>(Temper::Count)> kThings{{{PropKind::Basket, PropKind::Apple}, {PropKind::Mug, PropKind::Bottle}, {PropKind::OpenBook, PropKind::HandLantern}, {PropKind::Bottle, PropKind::Bucket},
                                                                                             {PropKind::Spyglass, PropKind::Bottle}, {PropKind::HandLantern, PropKind::OpenBook}, {PropKind::CheeseBox, PropKind::Mug}, {PropKind::SilkRolls, PropKind::Mug}}};
    for (const Hand& hand : crew.hands) {
        const auto own = bedOf(boat.spec(), fitted->fittings, hand.id);
        if (!own || std::ranges::any_of(crew.hands, [&](const Hand& o) { const auto theirs = bedOf(boat.spec(), fitted->fittings, o.id); return o.id < hand.id && theirs && theirs->fitting == own->fitting && theirs->use == own->use; })) continue; // they share one
        const auto bed = std::ranges::find(fitted->fittings, own->fitting, &Fitting::id);
        const FurnitureUse& u = uses()[own->use];
        const bool hammock = u.kind == Furniture::Hammock;
        const glm::quat piece = turn(bed->yaw, kY), lies = piece * turn(u.yaw, kY);
        const glm::vec3 heels = bed->position + piece * glm::vec3(u.at.x, hammock ? 0.0f : u.at.y, u.at.z);
        for (size_t i = 0; i < 2; ++i) {
            const PropKind what = kThings[static_cast<size_t>(hand.temper)][i];
            const float size = what == PropKind::CheeseBox || what == PropKind::SilkRolls ? 0.45f : what == PropKind::Bucket ? 0.7f : 0.9f;
            const glm::vec3 at = heels + lies * glm::vec3(i ? 0.25f : -0.25f, 0.0f, hammock ? 0.0f : -0.36f);
            add(what, boat.toWorld(at + glm::vec3(0.0f, 0.02f, 0.0f)), boat.rotation * lies * turn(i ? 0.25f : -0.12f, kY), {0.5f, 0.0f, 0.0f, 0.0f}, size);
        }
    }
}

Motion poseOf(const Hand& hand, double time) {
    const bool speaks = hand.saying.until > time;
    const double now = time + 3.7 * hand.id;
    switch (hand.doing) {
    case CrewDoing::Chatting: return speaks ? Motion::Talk : Motion::Listen;
    case CrewDoing::Quarrelling: return speaks ? Motion::Talk : std::fmod(now, 9.0) < 5.0 ? Motion::ArmsFolded : Motion::HandsOnHips;
    case CrewDoing::Sulking: return Motion::ArmsFolded;
    case CrewDoing::Striking: return speaks ? Motion::Talk : hand.id % 2 ? Motion::ArmsFolded : Motion::HandsOnHips;
    case CrewDoing::Playing: return Motion::Concertina;
    case CrewDoing::Dancing: return Motion::Dance;
    case CrewDoing::AllSound:
    case CrewDoing::GunsReady: return std::fmod(now, 23.0) < 8.0 ? Motion::HandsOnHips : Motion::None;
    case CrewDoing::Castaway:
        if (hand.mood < 20) return speaks ? Motion::Talk : std::fmod(now, 14.0) < 8.0 ? Motion::ArmsFolded : Motion::HandsOnHips;
        return speaks ? Motion::Wave : std::fmod(now, 14.0) < 5.0 ? Motion::Wave : std::fmod(now, 14.0) < 10.0 ? Motion::Ponder : Motion::ArmsFolded;
    default: return Motion::None;
    }
}

void ItemView::crews(std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    for (const BoatState& boat : boats) {
        if (!isTrader(boat.id) || glm::length(boat.position - eye.position) > kFar) continue;
        const BoatType& type = boat.spec();
        const Trading& trade = boat.trading;
        const size_t total = type.cargo.size();
        const ItemType* good = trade.good > 0 && trade.good <= itemTypes().size() ? &itemTypes()[trade.good - 1u] : nullptr;
        const glm::quat deck = boat.rotation * turn(-boat.heading(), kY); // tilts with her, but does not turn
        const uint32_t key = PeopleView::kOthers + 4u * boat.id;
        const auto look = [&](uint32_t k) { return dress(k == 0 ? Outfit::Elder : Outfit::Fisher, 0x9e37u * (4u * boat.id + k)); };

        // --- Which crate is on its way: 0 = the pile, 1 = its place on deck
        const bool loading = trade.task == TradeTask::Loading, unloading = trade.task == TradeTask::Unloading;
        const auto crates = static_cast<float>(total);
        const float aboard = std::clamp(trade.aboard, 0.0f, crates);
        size_t stowed = static_cast<size_t>(loading ? std::floor(aboard) : unloading ? std::ceil(aboard) - 1.0f : std::round(aboard));
        if (unloading && aboard <= 0.0f) stowed = 0;
        const bool carrying = good && ((loading && stowed < total) || (unloading && aboard > 0.0f));
        const float share = loading ? aboard - static_cast<float>(stowed) : static_cast<float>(stowed) + 1.0f - aboard; // of the carrier's way
        stowed = std::min(stowed, total);

        if (good)
            for (size_t i = 0; i < stowed; ++i) {
                glm::vec3 at = type.cargo[i];
                const float floor = type.cargo.front().y;
                if (at.y > floor + 0.1f) at.y = floor + good->height + 0.01f; // on top of another
                add(good->mesh, boat.toWorld(at), boat.rotation * turn(i % 3 == 1 ? 0.07f : -0.05f, kY));
            }

        std::optional<Wharf> wharf;
        const Homestead* land = nullptr; // of the crew's own
        if (trade.alongside() && good) {
            const auto island = sim.world->nearestIsland({boat.position.x, boat.position.z}, 250.0f);
            land = island ? homesteadAt(sim.homesteads, island->cellX, island->cellZ) : nullptr;
            const auto layout = island && (island->village || land) ? sim.colliders->layoutSoon(*island) : nullptr;
            if (layout) wharf = wharfOf(boat, *layout, *good);
            if (wharf && land && (loading || unloading) && land->pieces.size() > 1) { // between the yard and the hold
                Errand& e = m_errands[boat.id];
                if (e.layout != layout.get() || e.good != trade.good || e.way.empty()) e = {layout.get(), trade.good, wayToYard(*land, *layout, sim, wharf->foot + wharf->across * 0.2f)};
                std::vector<Step> way;
                for (const glm::vec3& p : e.way) way.push_back({p, false});
                way.insert(way.end(), wharf->way.begin() + 1, wharf->way.end());
                wharf->way = std::move(way);
            }
        }
        if (wharf) {
            const Wharf& w = *wharf;
            const glm::vec3 plank = w.foot - w.top;
            const float length = glm::length(plank);
            const glm::quat along1 = glm::quat_cast(glm::mat3(glm::normalize(glm::cross(kY, plank)), glm::normalize(glm::cross(plank, glm::normalize(glm::cross(kY, plank)))), plank / length));
            for (int i = 0; i < static_cast<int>(std::ceil(length)); ++i) add(PropKind::Gangplank, w.top + plank / length * std::min(static_cast<float>(i), std::max(length - 1.0f, 0.0f)), along1);

            // The pile: while goods are carted off or brought, it changes by one at a time
            const float ashore = loading || unloading ? crates - static_cast<float>(stowed) - (carrying ? 1.0f : 0.0f) : std::clamp(trade.ashore, 0.0f, crates);
            const glm::quat square = turn(boat.heading(), kY);
            const auto whole = static_cast<size_t>(ashore);
            if (!land) for (size_t i = 0; i < whole; ++i) add(good->mesh, w.onPile(i, total), square * turn(i % 2 ? 0.06f : -0.04f, kY));
            if (const float part = ashore - static_cast<float>(whole); !land && part > 0.05f && whole < total) add(good->mesh, w.onPile(whole, total), square, {0.5f, 0.0f, 1.0f, 0.0f}, part);

            // --- Two porters take turns: one brings a crate while the other walks back
            float pace = 1.6f;
            if (land) {
                pace = 0.0f;
                for (size_t i = 0; i + 1 < w.way.size(); ++i) pace += glm::length(w.way[i + 1].at - w.way[i].at) / kYardSeconds;
            }
            const size_t turnOf = loading ? stowed : total - 1 - std::min(stowed, total - 1);
            for (uint32_t k = 0; k < 2; ++k) {
                Act act;
                act.seed = key + k;
                const bool mine = carrying && turnOf % 2 == k;
                Stand s;
                if (loading || unloading) {
                    const float at = glm::smoothstep(0.0f, 1.0f, share) * 0.35f + share * 0.65f; // in and out of a stop
                    const bool walks = carrying && (mine || turnOf > 0);
                    s = along(w.way, walks ? at : 0.0f, mine ? unloading : walks ? loading : false);
                    if (!mine && !walks && unloading) s = along(w.way, 1.0f, false);
                    if (walks) {
                        const glm::vec2 way{std::sin(s.heading), std::cos(s.heading)};
                        act.velocity = pace * glm::vec3(way.x, 0.0f, way.y);
                        s.at += (mine ? 0.18f : -0.18f) * glm::vec3(way.y, 0.0f, -way.x); // they pass each other on the plank
                    }
                } else { // time for a breather, next to the goods
                    s.at = w.foot + w.across * 0.15f - w.down * (0.8f + 0.9f * static_cast<float>(k));
                    s.heading = std::atan2(w.down.x, w.down.z) + (k ? 0.5f : -0.6f);
                    act.hands = std::fmod(time + 9.0 * k + boat.id, 21.0) < 9.0 ? Motion::Talk : k ? Motion::ArmsFolded : Motion::HandsOnHips;
                    act.lookAt = w.foot - w.down * (0.8f + 0.9f * static_cast<float>(1 - k)) + 1.45f * kY;
                }
                act.position = s.at, act.heading = s.heading;
                if (s.aboard) act.frame = deck;
                if (mine) act.hands = Motion::Carry;
                const Actor& body = m_people.play(key + k, look(k + 1), act, dt).actor;
                if (!mine) continue;
                const glm::quat q = body.rotation();
                const glm::vec3 held = body.position() + q * glm::vec3(0.0f, 0.93f - 0.5f * good->height, 0.18f + good->radius);
                const size_t place = loading ? stowed : std::min(stowed, total - 1);
                glm::vec3 berth = type.cargo[std::min(place, total - 1)];
                if (berth.y > type.cargo.front().y + 0.1f) berth.y = type.cargo.front().y + good->height + 0.01f;
                const glm::vec3 ends[2]{land ? w.way.front().at + 0.5f * glm::normalize(w.way.front().at - w.way[1].at) : w.onPile(static_cast<size_t>(ashore), total), boat.toWorld(berth)};
                const float lifted = glm::smoothstep(0.0f, kGrab, share), down = glm::smoothstep(1.0f - kGrab, 1.0f, share);
                add(good->mesh, glm::mix(glm::mix(ends[loading ? 0 : 1], held, lifted), ends[loading ? 1 : 0], down), q);
            }
            continue;
        }
        if (trade.alongside()) continue;

        // --- At sea: one at the helm, another who sees to the ropes now and then
        const auto person = [&](uint32_t k, int station, bool busy) {
            PlayerState p;
            p.boat = boat.id, p.grounded = true;
            const StationSpec& s = type.stations[static_cast<size_t>(station)];
            p.position = s.stand, p.yaw = s.facing;
            if (busy) p.station = static_cast<int8_t>(station);
            else p.yaw += 0.8f * std::sin(static_cast<float>(std::fmod(0.21 * time + k + boat.id, glm::two_pi<double>())));
            m_people.sailor(key + k, p, look(k), {.time = time}, boats, sim, false, dt);
        };
        const auto stationOf = [&](StationKind kind) {
            const auto it = std::ranges::find(type.stations, kind, &StationSpec::kind);
            return it != type.stations.end() ? static_cast<int>(it - type.stations.begin()) : -1;
        };
        const bool atAnchor = trade.task == TradeTask::Waiting && boat.holding;
        if (const int helm = stationOf(StationKind::Helm); helm >= 0) person(0, helm, !atAnchor);
        if (const int ropes = stationOf(StationKind::Sail); ropes >= 0) person(1, ropes, !atAnchor && std::fmod(time + 7.0 * boat.id, 40.0) < 14.0);
    }
}

} // namespace ocean
