#include "engine/crew/Crew.hpp"

#include "engine/homestead/Town.hpp"

#include "engine/core/Hash.hpp"
#include "engine/items/Fittings.hpp"
#include "engine/items/Uses.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/Furniture.hpp"
#include "engine/world/IslandName.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace ocean {

const CrewTaskInfo& crewTask(CrewTask task) {
    static constexpr std::array<CrewTaskInfo, kCrewTasks> kTasks{{
        {"relax", "Time off", "Wanders about the ship, sits down with the others, sleeps in a bunk"},
        {"navigate", "Navigate", "Sails to the next mark on the chart, round islands and shoals, and anchors there. Ports are marks too: there the ship goes alongside"},
        {"sails", "Sails", "Sets the sails when she is free, keeps them trimmed, furls them at anchor"},
        {"galley", "Fish and cook", "Catches fish, cooks it and fills the ice box for everybody, however tired"},
        {"lookout", "Lookout", "Climbs to the crow's nest and calls out islands, ships, whales and storms"},
        {"carpenter", "Carpenter", "Patches holes, pumps and bails, and looks after the hull"},
        {"gunner", "Gunner", "Keeps the cannons loaded, and fires a broadside when you say so"},
        {"shore", "Shore party", "Comes ashore with you: digs, gathers, and carries chests aboard"},
        {"mate", "Trader's mate", "In harbour: brings aboard what you buy, and sells what is wanted there"},
    }};
    return kTasks[std::min(static_cast<size_t>(task), kCrewTasks - 1)];
}

const TemperInfo& temperInfo(Temper temper) {
    //                                                                          relax nav sails galley lookout carpenter gunner shore mate
    static constexpr std::array<TemperInfo, static_cast<size_t>(Temper::Count)> kTempers{{
        {"sunny", "Sunny", "Hums at work and is happy with everything. Hardly ever any trouble.", {2, 2, 2, 2, 2, 2, 1, 3, 2}, 0.10f, 0.82f, 0.92f, 1.0f, 130},
        {"grump", "Grumpy", "Complains about all of it, and then does it better than anybody.", {1, 2, 3, 2, 2, 3, 2, 1, 2}, 0.15f, 0.48f, 0.88f, 1.0f, 120},
        {"dreamer", "Dreamer", "Looks at clouds. Sees everything from up there, and forgets the rest.", {3, 1, 1, 2, 3, 1, 1, 2, 1}, 0.45f, 0.70f, 0.72f, 0.8f, 70},
        {"rascal", "Rascal", "Quick, cheeky and cheap. Keep an eye on the ship's bell.", {2, 2, 3, 1, 2, 1, 3, 3, 1}, 1.30f, 0.66f, 1.0f, 1.2f, 45},
        {"old-salt", "Old salt", "Has been round every cape twice, and tells you so. Nobody steers a finer course.", {2, 3, 2, 1, 2, 2, 3, 1, 2}, 0.12f, 0.64f, 0.70f, 0.9f, 170},
        {"timid", "Timid", "Afraid of storms, whales and heights. Careful, tidy, and never late.", {1, 2, 2, 3, 1, 3, 1, 1, 3}, 0.05f, 0.56f, 0.86f, 0.8f, 85},
        {"glutton", "Gourmand", "Lives for the next meal. A wonder at the stove, but count the fish.", {2, 1, 1, 3, 1, 2, 2, 2, 2}, 0.50f, 0.68f, 0.76f, 1.7f, 90},
        {"peacock", "Show-off", "The finest sailor on all the seas, as you will hear. Mornings are difficult.", {3, 2, 2, 1, 2, 1, 2, 2, 3}, 0.70f, 0.72f, 0.90f, 1.0f, 65},
    }};
    return kTempers[std::min(static_cast<size_t>(temper), kTempers.size() - 1)];
}

int bond(Temper a, Temper b) {
    using enum Temper;
    static constexpr std::array<std::pair<Temper, Temper>, 5> kFriends{{{Dreamer, OldSalt}, {Sunny, Timid}, {Rascal, Glutton}, {Sunny, Peacock}, {Grump, OldSalt}}};
    static constexpr std::array<std::pair<Temper, Temper>, 4> kFoes{{{Grump, Peacock}, {Timid, Rascal}, {OldSalt, Rascal}, {Glutton, Peacock}}};
    const auto are = [&](const auto& pairs) { return std::ranges::any_of(pairs, [&](const auto& p) { return (p.first == a && p.second == b) || (p.first == b && p.second == a); }); };
    return are(kFriends) ? 1 : are(kFoes) ? -1 : 0;
}

int Hand::stars(CrewTask task) const {
    const auto t = static_cast<size_t>(task);
    return std::min(character().knack[t] + (practice[t] >= 30) + (practice[t] >= 75), 5);
}

std::string wishWords(const CrewWish& wish, const WorldGenerator& world) {
    switch (wish.kind) {
    case CrewWish::Kind::Islands: {
        const auto& types = world.params().types;
        return wish.what < types.size() ? "would love to see an island like this: " + types[wish.what].name : "";
    }
    case CrewWish::Kind::Village: {
        const auto island = world.nearestIsland(wish.at, 1.0f);
        return "would love to visit family in " + (island ? islandName(world, *island) : std::string("a village"));
    }
    case CrewWish::Kind::Whales: return "would love to see a whale";
    case CrewWish::Kind::Treasure: return "dreams of digging up a treasure";
    default: return "";
    }
}

std::span<const char* const> uniforms() {
    static constexpr std::array<const char*, 5> kStyles{"Their own clothes", "Striped jerseys", "Smart jackets", "Woollies", "Fine coats"};
    return kStyles;
}
Appearance inUniform(Appearance a, Uniform u) {
    using F = Feature;
    const auto wear = [&](F what, uint8_t which, F dye, uint8_t colour) { a[what] = which, a[dye] = colour; };
    constexpr uint8_t kLinen = 0, kUmber = 3, kWoad = 12, kGrey = 14, kBlack = 15;
    switch (u.style) {
    case 1: wear(F::Top, 2, F::TopDye, u.dye), wear(F::Hat, 2, F::HatDye, u.dye), wear(F::Bottom, 2, F::BottomDye, kLinen), wear(F::Shoes, 1, F::ShoeDye, kBlack), a[F::Over] = 0, a[F::Neck] = 0; break;
    case 2: wear(F::Top, 0, F::TopDye, kLinen), wear(F::Over, 2, F::OverDye, u.dye), wear(F::Hat, 5, F::HatDye, u.dye), wear(F::Bottom, 0, F::BottomDye, kLinen), wear(F::Shoes, 2, F::ShoeDye, kBlack), wear(F::Neck, 1, F::NeckDye, kWoad); break;
    case 3: wear(F::Top, 3, F::TopDye, u.dye), wear(F::Hat, 4, F::HatDye, u.dye), wear(F::Bottom, 0, F::BottomDye, kGrey), wear(F::Shoes, 3, F::ShoeDye, kUmber), wear(F::Neck, 2, F::NeckDye, kLinen), a[F::Over] = 0; break;
    case 4: wear(F::Top, 5, F::TopDye, kLinen), wear(F::Over, 3, F::OverDye, u.dye), wear(F::Hat, 1, F::HatDye, u.dye), wear(F::Bottom, 1, F::BottomDye, kLinen), wear(F::Shoes, 2, F::ShoeDye, kBlack), a[F::Neck] = 0; break;
    default: break;
    }
    return a;
}

const char* sailWords(uint8_t steps) {
    static constexpr std::array<const char*, kSailSteps + 1> kWords{"no sail", "a quarter of the sail", "half sail", "three quarters of the sail", "full sail"};
    return kWords[std::min<size_t>(steps, kSailSteps)];
}

const char* doingWords(CrewDoing doing) {
    static constexpr std::array<const char*, static_cast<size_t>(CrewDoing::Count)> kWords{
        "having a look round", "coming aboard", "casting off", "weighing anchor", "setting the sails", "at the helm", "letting go the anchor", "waiting for a mark on the chart", "waiting for you to come aboard", "leaving the helm to you",
        "trimming the sails", "furling the sails", "fishing", "cooking", "stowing the food", "there is food enough", "on the way up", "keeping a lookout", "eating", "asleep", "taking a stroll", "having a rest", "up to no good!", "walking the plank", "overboard",
        "nailing planks over a hole", "bailing", "at the pump", "the hull is sound", "loading the cannons", "the cannons are loaded", "firing!", "ashore with you", "digging", "carrying something", "gathering", "having a chat", "having a quarrel", "sulking",
        "making music", "dancing", "refusing to work!", "washed up on a beach", "too tired to work, off to bed", "too hungry to work", "at dinner with the others", "warping the ship in or out of harbour"};
    return kWords[std::min(static_cast<size_t>(doing), kWords.size() - 1)];
}

const Hand* CrewBook::find(uint8_t id) const {
    const auto it = std::ranges::find(hands, id, &Hand::id);
    return it != hands.end() ? &*it : nullptr;
}

std::array<Applicant, kApplicants> applicantsAt(const Island& island, int day) {
    static constexpr std::array kNames{"Barnaby", "Bess", "Cobb", "Dot", "Fergus", "Gull", "Hattie", "Inkpot", "Jory", "Kit", "Lark", "Marlow", "Nell", "Ozzy", "Peg", "Quill", "Rook", "Salty", "Tam", "Una",
                                       "Violet", "Wendell", "Yarrow", "Zeb", "Biscuit", "Clem", "Dorsey", "Flint", "Magpie", "Tansy", "Rusty", "Moss"};
    Rng rng(hashCombine(hashCombine(island.seed, 0xc4e3u), static_cast<uint32_t>(day)));
    std::array<uint8_t, static_cast<size_t>(Temper::Count)> tempers{};
    std::array<uint8_t, kNames.size()> names{};
    for (size_t i = 0; i < tempers.size(); ++i) tempers[i] = static_cast<uint8_t>(i);
    for (size_t i = 0; i < names.size(); ++i) names[i] = static_cast<uint8_t>(i);
    const auto shuffle = [&](auto& all, size_t first) { // no two alike on one day
        for (size_t i = 0; i < first; ++i) std::swap(all[i], all[static_cast<size_t>(rng.rangeInt(static_cast<int>(i), static_cast<int>(all.size()) - 1))]);
    };
    shuffle(tempers, kApplicants);
    shuffle(names, kApplicants);
    std::array<Applicant, kApplicants> all;
    for (size_t i = 0; i < kApplicants; ++i) {
        Applicant& a = all[i];
        a.key = std::max(rng.next(), 1u);
        a.temper = static_cast<Temper>(tempers[i]);
        a.name = kNames[names[i]];
        a.look = Appearance::random(a.key);
        a.price = static_cast<uint16_t>(5 * std::lround(static_cast<float>(temperInfo(a.temper).price) * rng.range(0.88f, 1.12f) / 5.0f));
    }
    return all;
}

std::vector<Applicant> onTheBoard(const Island& island, int day, const CrewBook& book, double time) {
    std::vector<Applicant> all;
    const auto about = [&](const Castaway& c) { return time > c.until && time < c.until + kTalkSeconds; };
    const bool talk = std::ranges::any_of(book.castaways, [&](const Castaway& c) { return c.angry && about(c); });
    for (Applicant& a : applicantsAt(island, day)) {
        if (!island.village) a.practice = kPractised; // in the tavern of one's own town
        if (talk) a.price = static_cast<uint16_t>(5 * ((a.price * 5 / 4 + 4) / 5));
        all.push_back(std::move(a));
    }
    for (const Castaway& c : book.castaways)
        if (about(c)) all.push_back({c.hand.key, c.hand.name, c.hand.temper, c.hand.look, c.price});
    return all;
}
uint32_t demands(const CrewBook& book) { return book.owed + 15u * static_cast<uint32_t>(book.hands.size()); }

std::vector<Bunk> bunksOf(std::span<const Fitting> fittings) {
    std::vector<Bunk> all;
    for (const Fitting& f : fittings) {
        if (!f.spec().furniture()) continue;
        const FurniturePiece& piece = kPieces[static_cast<size_t>(f.spec().piece)];
        if (piece.kind == Furniture::CaptainBed || piece.kind == Furniture::FourPoster) continue;
        for (size_t i = 0; i < uses().size(); ++i)
            if (const FurnitureUse& u = uses()[i]; u.kind == piece.kind && (u.variant < 0 || u.variant == piece.variant) && u.stance == Stance::Lie && !cooksOn(u)) all.push_back({f.id, static_cast<uint8_t>(i)});
    }
    return all;
}

std::optional<Mess> messOf(std::span<const Fitting> fittings) {
    const auto kindOf = [](const Fitting& f) { return f.spec().furniture() ? std::optional(kPieces[static_cast<size_t>(f.spec().piece)].kind) : std::nullopt; };
    struct Place {
        Bunk seat;
        glm::vec3 at;
    };
    std::vector<glm::vec3> tables;
    for (const Fitting& f : fittings)
        if (kindOf(f) == Furniture::MessTable) tables.push_back(f.position);
    std::vector<Place> places;
    for (const Fitting& f : fittings) {
        const auto kind = kindOf(f);
        if (kind != Furniture::Bench && kind != Furniture::Chair && kind != Furniture::Stool) continue;
        for (size_t i = 0; i < uses().size(); ++i) {
            const FurnitureUse& u = uses()[i];
            if (u.kind != kind || u.stance != Stance::Sit) continue;
            const float c = std::cos(f.yaw), s = std::sin(f.yaw);
            const glm::vec3 at = f.position + glm::vec3(c * u.at.x + s * u.at.z, 0.0f, c * u.at.z - s * u.at.x);
            if (std::ranges::any_of(tables, [&](const glm::vec3& t) { return std::abs(t.y - at.y) < 0.5f && glm::length(t - at) < 1.9f; })) places.push_back({{f.id, static_cast<uint8_t>(i)}, at});
        }
    }
    const auto away = [](glm::vec3 table, const Place& p) { return glm::length(p.at - table) + 20.0f * std::abs(p.at.y - table.y); };
    std::optional<Mess> best;
    size_t most = 0;
    for (const glm::vec3& table : tables)
        if (const auto n = static_cast<size_t>(std::ranges::count_if(places, [&](const Place& p) { return away(table, p) < 6.0f; })); n > most) most = n, best = Mess{table, {}};
    if (!best) return best;
    std::ranges::stable_sort(places, {}, [&](const Place& p) { return away(best->table, p); });
    for (size_t i = 0; i < most; ++i) best->seats.push_back(places[i].seat);
    return best;
}

const Cabin* cabinOf(const BoatType& type, uint8_t hand) {
    const size_t slot = static_cast<size_t>(hand - kFirstHand);
    return type.cabins.size() >= kMostHands && slot < kMostHands ? &type.cabins[slot] : nullptr;
}

std::optional<Bunk> bedOf(const BoatType& type, std::span<const Fitting> fittings, uint8_t hand, std::span<const uint16_t> but) {
    if (const Cabin* own = cabinOf(type, hand))
        for (const Fitting& f : fittings) {
            if (!f.spec().furniture() || !own->holds(f.position) || std::ranges::contains(but, f.id)) continue;
            const FurniturePiece& piece = kPieces[static_cast<size_t>(f.spec().piece)];
            for (size_t i = 0; i < uses().size(); ++i)
                if (const FurnitureUse& u = uses()[i]; u.kind == piece.kind && (u.variant < 0 || u.variant == piece.variant) && u.stance == Stance::Lie && !cooksOn(u)) return Bunk{f.id, static_cast<uint8_t>(i)};
        }
    const std::vector<Bunk> bunks = bunksOf(fittings);
    for (size_t i = 0; i < bunks.size(); ++i)
        if (const Bunk& b = bunks[(static_cast<size_t>(hand - kFirstHand) + i) % bunks.size()]; !std::ranges::contains(but, b.fitting)) return b;
    return std::nullopt;
}

Applicant anybody(const CrewBook& book, uint32_t dice) {
    Island nowhere;
    nowhere.seed = dice;
    for (int day = 0;; ++day) // more names than places in a crew: there is always one
        for (Applicant& a : applicantsAt(nowhere, day))
            if (available(a, book)) return std::move(a);
}

bool available(const Applicant& who, const CrewBook& book) { return !std::ranges::contains(book.gone, who.key) && std::ranges::none_of(book.hands, [&](const Hand& h) { return h.key == who.key || h.name == who.name; }); }

int dayOf(const SimulationWorld& sim, double time) { return static_cast<int>(std::floor(sim.clock.hoursAt(time) / 24.0)); }

std::optional<Island> atJobBoard(const PlayerState& player, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const glm::vec3 p = worldPose(player, boats).position;
    const auto island = sim.world->nearestIsland({p.x, p.z}, 100.0f);
    if (!island || (!island->village && !homesteadAt(sim.homesteads, island->cellX, island->cellZ))) return std::nullopt;
    const auto layout = sim.colliders->layoutIfReady(*island);
    return layout && layout->jobBoard && glm::length(glm::vec3(*layout->jobBoard) - p) < kBoardReach ? island : std::nullopt;
}

bool beforeBoard(const PlayerState& player, glm::vec4 board) {
    const glm::vec3 to = player.position - glm::vec3(board);
    return glm::length(to) < kBoardReach && to.x * std::sin(board.w) + to.z * std::cos(board.w) > 0.0f;
}

bool atCrewBoard(const PlayerState& player, std::span<const BoatState> boats) {
    const BoatState* boat = player.boat ? findBoat(boats, player.boat) : nullptr;
    return boat && !isTrader(boat->id) && boat->spec().crewBoard && beforeBoard(player, *boat->spec().crewBoard);
}

bool outAtSea(const BoatState& boat, const WorldGenerator& world) {
    const glm::vec2 at{boat.position.x, boat.position.z};
    return std::ranges::none_of(boat.lines, &MooringLine::tied) && !world.nearestIsland(at, 90.0f) && world.height(at) < -4.0f;
}

const std::optional<PlankPlace>& plankOf(uint16_t type) {
    static std::mutex mutex;
    static std::map<uint16_t, std::optional<PlankPlace>> known;
    const std::scoped_lock lock(mutex);
    const auto [it, fresh] = known.try_emplace(type);
    if (!fresh) return it->second;
    const BoatType& t = boatTypes()[type];
    if (t.tender || t.spawns.empty()) return it->second;
    // Along the rail from where people come aboard, the first place with nothing in the way
    const float deck = t.spawns.front().y;
    for (float away = 0.0f; away < 0.45f * (t.hull.zMax() - t.hull.zMin()); away += 0.25f)
        for (const float way : {-1.0f, 1.0f})
            for (const float side : {-1.0f, 1.0f}) {
                const float z = t.spawns.front().z + way * away;
                if (z < t.hull.zMin() + 2.0f || z > t.hull.zMax() - 2.0f) continue;
                const HullSection s = t.hull.at(z);
                const float half = t.hull.halfWidth(z, s.rim - 0.05f), rim = s.rim;
                if (rim < deck + 0.3f || rim > deck + 1.7f) continue;
                const glm::vec3 foot{side * (half - 1.15f), deck, z}, rail{side * half, rim, z};
                const auto blocked = [&](const Solid& o) {
                    const glm::vec2 q = glm::abs(o.toLocal({side * (half - 0.9f), z}));
                    if (q.x < o.half.x + 0.55f && q.y < o.half.z + 0.45f && o.top() > deck + 0.15f && o.bottom() < deck + 1.7f && !(std::abs(o.center.x) + o.half.x > half - 0.25f && o.half.x < 0.35f)) return true; // on deck
                    const glm::vec2 r = glm::abs(o.toLocal({side * (half + 0.4f), z}));
                    return r.x < o.half.x + 1.0f && r.y < o.half.z + 0.4f && o.bottom() < rim + 2.0f && o.top() > rim + 0.35f; // over the side
                };
                if (std::ranges::none_of(t.solids, [&](const Solid& o) { // something to stand on
                        const glm::vec2 q = glm::abs(o.toLocal({foot.x, z}));
                        return q.x < o.half.x && q.y < o.half.z && std::abs(o.top() - deck) < 0.12f;
                    })) continue;
                const auto near = [&](const glm::vec3& p, float room) { return p.x * side > 0.0f && std::abs(p.z - z) < room; };
                if (std::ranges::any_of(t.ladders, [&](const LadderSpec& l) { return near(l.foot, 1.1f); }) || std::ranges::any_of(t.davits, [&](const DavitSpec& d) { return near(d.stowed, 3.2f); }) ||
                    std::ranges::any_of(t.guns, [&](const GunSpec& g) { return near(g.trunnion, 1.0f); }) || std::ranges::any_of(t.cleats, [&](const glm::vec3& c) { return near(c, 0.5f); }) || std::ranges::any_of(t.solids, blocked))
                    continue;
                bool ropes = false;
                for (const CrowsNest& n : t.nests)
                    for (const float o : n.shrouds) ropes = ropes || std::abs(n.floor.z + o - z) < 0.7f;
                if (ropes) continue;
                it->second = PlankPlace{foot, rail, {side * (half + 2.3f), rim + 0.04f, z}};
                return it->second;
            }
    return it->second;
}

} // namespace ocean
