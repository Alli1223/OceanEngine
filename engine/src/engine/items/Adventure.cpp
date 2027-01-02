#include "engine/items/Music.hpp"
#include "engine/items/Pet.hpp"
#include "engine/items/Adventure.hpp"

#include "engine/homestead/Office.hpp"

#include "engine/homestead/Homestead.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

namespace ocean {

namespace {

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 ahead(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

struct Tier {
    const char* chest;
    int least, most; // gold
};
constexpr std::array<Tier, 3> kTiers{{{"castaway-chest", 40, 80}, {"seafarer-chest", 120, 220}, {"captain-chest", 300, 500}}};

constexpr float kSuits = 0.35f; // things that are looked at less than this are not meant
constexpr uint32_t kRevisionsPerRestart = 10000; // more than there are changes between two saves

template <class T> void keepLast(std::vector<T>& list, size_t limit) {
    if (list.size() > limit) list.erase(list.begin(), list.end() - static_cast<std::ptrdiff_t>(limit));
}

} // namespace

std::string townspersonName(const Townsperson& person) {
    constexpr std::array kNames{"Old Marlow", "Nan Pettigrew", "Silas Wick", "Greta Hawk", "Barnaby Finch", "Mother Teasel", "Jory Penhale", "Ida Crabtree"};
    return kNames[person.seed % kNames.size()];
}

uint16_t salePrice(const ItemState& item) { return item.spec().treasure ? item.worth : uint16_t{0}; }

uint16_t furniturePrice(uint8_t type) {
    const ItemType& t = itemTypes()[std::min<size_t>(type, itemTypes().size() - 1)];
    return t.furniture() ? kPieces[static_cast<size_t>(t.piece)].price : uint16_t{0};
}
uint16_t furnitureReturn(uint8_t type) { return static_cast<uint16_t>(furniturePrice(type) / 2); }

std::shared_ptr<const IslandLayout> villageAround(glm::vec3 p, const SimulationWorld& sim) {
    const auto island = sim.world->nearestIsland(flat(p), 100.0f);
    return island && (island->village || homesteadAt(sim.homesteads, island->cellX, island->cellZ)) ? sim.colliders->layoutIfReady(*island) : nullptr;
}

std::shared_ptr<const IslandLayout> seabedAround(glm::vec3 p, const SimulationWorld& sim) {
    const auto island = sim.world->nearestIsland(flat(p), 260.0f);
    return island ? sim.colliders->layoutIfReady(*island) : nullptr;
}
const SunkenSite* chestBelow(const SimulationWorld& sim, const IslandLayout& layout, glm::vec3 feet) {
    for (const SunkenSite& site : layout.sunken) {
        const glm::vec3 to = site.chest() - feet;
        if (glm::length(flat(to)) < 2.3f && to.y > -1.6f && to.y < 2.2f && !std::ranges::contains(sim.salvaged, site.key)) return &site;
    }
    return nullptr;
}

namespace {
// With things that lie about and with people, what comes first at the front
std::vector<Interaction> findCompany(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Delivery> deliveries, std::span<const Chat> chats, std::span<const uint32_t> taken) {
    using Kind = Interaction::Kind;
    std::vector<Interaction> all;
    if (state.station >= 0 || state.mode == PlayerMode::Climb) return all;
    const PlayerPose pose = worldPose(state, boats);
    const glm::vec3 eye = pose.position + glm::vec3(0.0f, kEyeHeight, 0.0f);
    const glm::vec3 look{std::cos(state.pitch) * std::sin(pose.yaw), std::sin(state.pitch), std::cos(state.pitch) * std::cos(pose.yaw)};
    auto aimAt = [&](glm::vec3 p) { return glm::dot(look, glm::normalize(p - eye + glm::vec3(0.0f, 1e-3f, 0.0f))); };

    const auto held = std::ranges::find_if(items, [&](const ItemState& i) { return i.holder == player; });
    const bool full = state.carrying != 0;
    if (!state.boat)
        if (const auto village = villageAround(pose.position, sim))
            for (size_t i = 0; i < village->people.size(); ++i) {
                const Townsperson& t = village->people[i];
                const float aim = aimAt(t.position + glm::vec3(0.0f, 1.1f, 0.0f));
                if (glm::length(t.position - pose.position) > kTalkReach || aim < 0.45f) continue;
                const auto offer = [&](Kind kind) { all.push_back({kind, static_cast<uint16_t>(kTownsperson | i), aim, t.position}); };
                if (t.role == TownRole::FurnitureSeller || t.role == TownRole::Barber || t.role == TownRole::Weaponsmith || t.role == TownRole::HarbourMaster) {
                    if (!full) offer(Kind::Browse);
                } else if (t.role == TownRole::Merchant) {
                    if (!full) offer(Kind::Browse);
                    else if (held == items.end()) continue;
                    else if (held->spec().goods() || held->spec().isFish() || std::ranges::any_of(held->load, [](const Loaded& l) { return l.spec().goods(); })) offer(Kind::Sell);
                    else {
                        const auto island = held->spec().parcel ? sim.world->nearestIsland(flat(pose.position), 100.0f) : std::nullopt;
                        const auto job = std::ranges::find(deliveries, held->worth, &Delivery::id);
                        if (island && job != deliveries.end() && job->cellX == island->cellX && job->cellZ == island->cellZ) offer(Kind::Deliver);
                    }
                } else if (!full) offer(Kind::AskForMap);
                else if (held != items.end() && salePrice(*held) > 0) offer(Kind::Sell);
            }
    if (!state.boat && (!full || (held != items.end() && held->spec().goods())))
        if (const auto island = sim.world->nearestIsland(flat(pose.position), 100.0f); island && island->village)
            if (const auto life = sim.colliders->life(*island)) { // whoever they look at most directly
                const double now = sim.sea->time();
                const std::vector<Wish> wishes = full ? wishesAt(*sim.world, *island, *life, now, taken) : std::vector<Wish>{};
                std::vector<Interaction> met;
                for (size_t i = 0; i < life->people.size(); ++i) {
                    if (full && std::ranges::none_of(wishes, [&](const Wish& w) { return w.villager == i && w.type == held->type; })) continue;
                    const VillagerPose p = sim.pose(*island, *life, i, villagerTime(chats, *island, i, now));
                    const glm::vec3 chest = p.position + (p.lying ? glm::vec3(0.0f, 0.3f, 0.0f) : glm::vec3(0.0f, 1.1f * life->people[i].size, 0.0f));
                    if (glm::length(p.position - pose.position) > kTalkReach) continue;
                    if (const float aim = aimAt(chest); aim > 0.72f) met.push_back({full ? Kind::Give : Kind::Talk, static_cast<uint16_t>(kVillager | i), aim, p.position});
                }
                std::ranges::stable_sort(met, std::ranges::greater{}, &Interaction::aim);
                all.insert(all.end(), met.begin(), met.end());
            }
    if (!full && state.mode == PlayerMode::Walk) { // a board to read
        const bool aboard = atCrewBoard(state, boats);
        if (atManifest(state, boats)) {
            const BoatState* under = findBoat(boats, state.boat);
            const glm::vec3 p = under->toWorld(glm::vec3(*under->spec().manifest) + glm::vec3(0.0f, 1.35f, 0.0f));
            if (const float aim = aimAt(p); aim > 0.80f) all.push_back({Kind::Manifest, 0, aim, p});
        }
        const auto harbour = aboard || state.boat ? std::nullopt : atJobBoard(state, boats, sim);
        if (aboard || harbour) {
            const BoatState* under = aboard ? findBoat(boats, state.boat) : nullptr;
            const glm::vec3 p = (under ? under->toWorld(glm::vec3(*under->spec().crewBoard)) : glm::vec3(*sim.colliders->layoutIfReady(*harbour)->jobBoard)) + glm::vec3(0.0f, 1.35f, 0.0f);
            if (const float aim = aimAt(p); aim > 0.80f) all.push_back({aboard ? Kind::CrewBoard : Kind::JobBoard, 0, aim, p});
        }
    }
    if (!state.boat && state.mode == PlayerMode::Walk) // an island of one's own
        if (const Homestead* h = homesteadNear(sim.homesteads, *sim.world, flat(pose.position)); h && h->pieces.size() > 2) {
            const glm::vec3 plans = planTable(h->pieces[0]) + glm::vec3(0.0f, 0.85f, 0.0f), board = h->pieces[2].position + glm::vec3(0.0f, 1.35f, 0.0f);
            if (!full) {
                if (const float aim = aimAt(plans); aim > 0.72f && glm::length(plans - eye) < 2.6f) all.push_back({Kind::Plans, 0, aim, plans}), all.push_back({Kind::Office, 0, aim - 0.001f, plans});
                if (const float aim = aimAt(board); aim > 0.80f && glm::length(flat(board - pose.position)) < kStockBoardReach) all.push_back({Kind::StockBoard, 0, aim, board});
            }
            if (full && held != items.end()) {
                for (const BeastInReach& b : beastsInReach(*h, pose.position, sim.sea->time(), sim.clock))
                    if (const Built* pen = b.what == BeastInReach::What::Trough ? h->find(b.id) : nullptr; pen && std::ranges::find(penOf(*pen)->eats, held->spec().id) != penOf(*pen)->eats.end() && hungry(*h, pen->id, sim.sea->time()))
                        if (const float aim = aimAt(b.at); aim > 0.5f) all.push_back({Kind::Feed, b.id, aim, b.at});
            }
            if (full && held != items.end() && (storable(held->type) || std::ranges::any_of(held->load, [](const Loaded& l) { return storable(l.type); }))) {
                const glm::vec3 p = glm::angleAxis(-h->pieces[1].yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * (pose.position - h->pieces[1].position);
                if (std::abs(p.x) < kYardHalf.x + 1.4f && std::abs(p.z) < kYardHalf.z + 1.4f && std::abs(p.y) < 3.0f) all.push_back({Kind::Yard, 0, 1.0f, pose.position});
            }
        }
    const BoatState* boat = state.boat ? findBoat(boats, state.boat) : nullptr;
    const auto ship = std::ranges::find(ships, state.boat, &FittedBoat::boat);
    const Fitting* before = boat && ship != ships.end() ? fittingInView(gazeAboard(state, *boat), boat->spec(), ship->fittings) : nullptr;
    const bool moving = state.tool == Tool::Hammer; // furniture, to another place
    const auto isA = [&](auto what) { return before && !moving && before->spec().furniture() && what(kPieces[static_cast<size_t>(before->spec().piece)].kind); };
    const auto wagonIn = [&](const ItemState& w) -> std::optional<Interaction> { // is that within reach?
        const glm::vec3 p = worldPosition(w, boats) + glm::vec3(0.0f, 0.5f * w.spec().height, 0.0f), d = p - pose.position;
        const float aim = aimAt(p), distance = glm::length(flat(d));
        if (w.holder || distance > kItemReach + w.spec().radius || d.y < -1.3f || d.y > 2.1f || (aim < 0.55f && distance > 1.0f)) return std::nullopt;
        return Interaction{Kind::Load, w.id, aim, p};
    };
    if (full) {
        if (held != items.end() && held->spec().wagon) {
            if (held->load.size() < held->spec().wagon->holds)
                if (const auto about = aroundWagon(*held, items); !about.empty()) all.push_back({Kind::LoadUp, about.front()->id, 1.0f, pose.position});
            all.push_back({Kind::PutDown, 0, 1.0f, pose.position});
            return all;
        }
        if (held != items.end() && held->spec().loadable())
            for (const ItemState& w : items)
                if (w.spec().wagon && w.load.size() < w.spec().wagon->holds)
                    if (const auto into = wagonIn(w)) all.push_back(*into);
        if (held != items.end() && held->spec().isFish() && isA(holdsFish)) all.push_back({Kind::Stow, before->id, 1.0f, boat->toWorld(before->position)});
        if (held != items.end() && isA(keepsStores) && provisionsIn(held->type, held->worth).units) all.push_back({Kind::Shelve, before->id, 1.0f, boat->toWorld(before->position)});
        all.push_back({boat && !(held != items.end() && held->spec().pet) ? Kind::Place : Kind::PutDown, 0, 1.0f, pose.position});
        return all;
    }

    std::vector<std::pair<float, Interaction>> loose; // with how well it suits
    if (!state.boat && !full)
        if (const auto layout = seabedAround(pose.position, sim))
            if (const SunkenSite* site = chestBelow(sim, *layout, pose.position)) {
                const glm::vec3 p = site->chest() + glm::vec3(0.0f, 0.3f, 0.0f);
                if (const float aim = aimAt(p); aim > 0.2f) loose.push_back({aim, {Kind::Salvage, static_cast<uint16_t>(site->key & 0x7fffu), aim, p}});
            }
    for (const ItemState& item : items) {
        if (item.holder) continue;
        const glm::vec3 p = worldPosition(item, boats) + glm::vec3(0.0f, 0.5f * item.spec().height, 0.0f), d = p - pose.position;
        const float reach = kItemReach + (item.spec().wagon ? item.spec().radius : 0.0f) + (state.mode == PlayerMode::Swim ? 0.5f : 0.0f), distance = glm::length(flat(d));
        if (distance > reach || d.y < -1.3f || d.y > 2.1f) continue;
        const float aim = aimAt(p), s = aim - 0.12f * distance + (distance < 0.7f ? 0.5f : 0.0f); // at one's feet it is out of sight
        if (s >= kSuits) loose.push_back({s, {item.spec().use == ItemUse::Read ? Kind::Read : Kind::PickUp, item.id, aim, p}});
        if (s >= kSuits && item.spec().pet && state.mode == PlayerMode::Walk) loose.push_back({s + 0.002f, {Kind::Pet, item.id, aim, p}}), loose.push_back({s + 0.001f, {Kind::CallPet, item.id, aim, p}});
        if (s >= kSuits && !item.load.empty() && state.mode == PlayerMode::Walk) loose.push_back({s - 0.001f, {Kind::TakeFrom, item.id, aim, p}});
    }
    if (!state.boat && state.mode == PlayerMode::Walk) {
        std::vector<FindSpot> spots;
        sim.forage->near(sim, flat(pose.position), kItemReach + kRoams, spots);
        for (const FindSpot& spot : spots) {
            if (findType(spot.kind).net || !present(sim, spot)) continue;
            const glm::vec3 p = findNow(sim, spot, sim.sea->time()).position + glm::vec3(0.0f, 0.5f * findType(spot.kind).size, 0.0f), d = p - pose.position;
            if (d.y < -1.3f || d.y > 2.1f) continue;
            const float aim = aimAt(p), distance = glm::length(flat(d)), s = aim - 0.12f * distance + (distance < 0.7f && !spot.pool ? 0.5f : 0.0f); // in a pool there are several: the one looked at
            if (s >= kSuits && distance <= kItemReach) loose.push_back({s, {Kind::Gather, spot.target(), aim, p}});
        }
    }
    if (!state.boat && state.mode == PlayerMode::Walk)
        if (const Homestead* h = homesteadNear(sim.homesteads, *sim.world, flat(pose.position)))
            for (const BeastInReach& b : beastsInReach(*h, pose.position, sim.sea->time(), sim.clock)) {
                const float aim = aimAt(b.at), s = aim - 0.10f * glm::length(flat(b.at - pose.position));
                const bool gives = b.what == BeastInReach::What::Gather;
                if (aim > 0.55f) loose.push_back({s + (gives ? 0.05f : 0.0f), {gives ? Kind::Tend : b.what == BeastInReach::What::Trough ? Kind::Pen : Kind::Beast, b.id, aim, b.at}});
            }
    std::ranges::stable_sort(loose, std::ranges::greater{}, [](const auto& l) { return l.first; });
    // What stands in its place: furniture that holds something, treasure for anybody, furniture for those who came to move it
    std::optional<Kind> fixed;
    if (isA([](Furniture k) { return k == Furniture::RodRack; })) fixed = Kind::Rack;
    else if (isA([&](Furniture k) { return holdsFish(k) && (k != Furniture::SeaChest || before->worth); })) fixed = Kind::OpenChest; // an empty sea chest is for sitting on
    else if (isA(keepsStores)) fixed = Kind::Manifest;
    else if (isA([](Furniture k) { return chartSheet(k).has_value(); })) fixed = Kind::Chart;
    else if (before && (moving || !before->spec().furniture())) fixed = Kind::PickUp;
    const auto stands = [&] {
        if (fixed) all.push_back({*fixed, before->id, 1.0f, boat->toWorld(before->position)});
    };
    const bool straight = !loose.empty() && loose.front().second.aim > 0.985f;
    if (!straight) stands();
    for (const auto& [s, what] : loose) all.push_back(what);
    if (straight) stands();
    if (!full && !state.boat && state.mode == PlayerMode::Walk) // a field: last, for one stands in it with other things about
        if (const Homestead* h = homesteadNear(sim.homesteads, *sim.world, flat(pose.position)))
            if (const Built* field = fieldInReach(*h, pose.position, pose.yaw)) {
                const Plot* plot = h->plot(field->id);
                if (!plot || plot->ripeAt(sim.sea->time())) all.push_back({plot ? Kind::Harvest : Kind::Sow, field->id, 0.8f, pose.position + 0.8f * glm::vec3(std::sin(pose.yaw), 0.0f, std::cos(pose.yaw))});
            }
    return all;
}
} // namespace

std::vector<Interaction> findInteractions(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Delivery> deliveries, std::span<const Chat> chats, std::span<const uint32_t> taken, std::span<const Seat> seats) {
    using Kind = Interaction::Kind;
    if (state.use) return {};
    std::vector<Interaction> all = findCompany(player, state, items, ships, boats, sim, deliveries, chats, taken);
    const BoatState* boat = state.boat ? findBoat(boats, state.boat) : nullptr;
    const auto using_ = [&](Kind kind, const UsePlace& u) { return Interaction{kind, static_cast<uint16_t>(kUsable | u.use), u.aim, boat ? boat->toWorld(u.position) : u.position}; };
    if (state.carrying) {
        if (itemTypes()[state.carrying - 1u].isFish() && (all.empty() || all.front().kind == Kind::Place || all.front().kind == Kind::PutDown))
            if (const auto held = std::ranges::find(items, player, &ItemState::holder); held != items.end() && fishDone(held->worth) != Doneness::Burnt)
                if (const auto fire = findUse(state, ships, boats, sim, seats, true)) all.insert(all.begin(), using_(Kind::Cook, *fire));
        return all;
    }
    if (state.tool == Tool::Hammer) return all;
    const auto places = findUses(state, ships, boats, sim, seats);
    if (places.empty()) return all;
    const bool person = !all.empty() && (all.front().kind == Kind::Browse || all.front().kind == Kind::AskForMap || all.front().kind == Kind::Talk);
    const bool first = all.empty() || (person && places.front().aim >= all.front().aim + 0.03f); // people first, unless it is the chair beside them that is looked at
    std::vector<Interaction> usable;
    for (const UsePlace& u : places) usable.push_back(using_(Kind::Use, u));
    if (!boat) // at a bench on an island of one's own, things can be made
        if (const Homestead* h = homesteadNear(sim.homesteads, *sim.world, flat(state.position)))
            for (size_t i = 0; i < places.size(); ++i)
                if (benchFor(uses()[places[i].use]) && workplaceAt(*h, *sim.world, places[i].use, useOrigin(uses()[places[i].use], places[i].position, places[i].yaw))) usable[i].kind = Kind::Craft;
    all.insert(first ? all.begin() : all.end(), usable.begin(), usable.begin() + 1);
    all.insert(all.end(), usable.begin() + 1, usable.end());
    return all;
}

std::vector<const ItemState*> aroundWagon(const ItemState& wagon, std::span<const ItemState> items) {
    std::vector<const ItemState*> all;
    const auto far = [&](const ItemState* i) { return glm::length(i->position - wagon.position); };
    for (const ItemState& i : items)
        if (!i.holder && i.boat == wagon.boat && i.spec().loadable() && far(&i) < kLoadReach) all.push_back(&i);
    std::ranges::sort(all, {}, far);
    return all;
}

namespace {
void press(std::vector<Glut>& gluts, const Island& island, uint8_t type, int count) {
    const auto x = static_cast<int16_t>(island.cellX), z = static_cast<int16_t>(island.cellZ);
    auto it = std::ranges::find_if(gluts, [&](const Glut& g) { return g.cellX == x && g.cellZ == z && g.type == type; });
    if (it == gluts.end()) {
        gluts.push_back({x, z, type, 0});
        keepLast(gluts, kMaxGluts);
        it = gluts.end() - 1;
    }
    it->count = static_cast<int8_t>(std::clamp(it->count + count, -20, 20));
}
} // namespace

uint16_t loadOffer(const ItemState& wagon, const SimulationWorld& sim, const Island& island, std::vector<Glut> gluts, std::span<const Standing> standings) {
    int sum = 0;
    for (const Loaded& l : wagon.load)
        if (l.spec().goods()) sum += quote(*sim.world, island, l.type, sim.sea->time(), gluts, standings).sell, press(gluts, island, l.type, -1); // every one brings a little less
    return static_cast<uint16_t>(std::min(sum, 0xffff));
}

std::optional<Interaction> findInteraction(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Delivery> deliveries, std::span<const Chat> chats, std::span<const uint32_t> taken, std::span<const Seat> seats) {
    const auto all = findInteractions(player, state, items, ships, boats, sim, deliveries, chats, taken, seats);
    return all.empty() ? std::nullopt : std::optional(all.front());
}

std::vector<Interaction> stacked(std::vector<Interaction> all) {
    using Kind = Interaction::Kind;
    constexpr float kTogether = 1.3f;
    std::vector<Interaction> some;
    for (const Interaction& what : all) {
        if (!some.empty()) {
            if (what.kind == Kind::Place || what.kind == Kind::PutDown || some.front().kind == Kind::Stow || some.front().kind == Kind::Cook) continue; // that is for want of anything better
            if (glm::length(flat(what.at - some.front().at)) > kTogether) continue;
            const auto verb = [](const Interaction& i) { return std::string_view(uses()[i.target & 0xffu].verb); };
            if (what.kind == Kind::Use && std::ranges::any_of(some, [&](const Interaction& o) { return o.kind == Kind::Use && verb(o) == verb(what); })) continue; // a second chair
        }
        some.push_back(what);
    }
    return some;
}

std::optional<Townsperson> townspersonFor(uint16_t target, glm::vec3 near, const SimulationWorld& sim) {
    const auto village = villageAround(near, sim);
    const size_t n = target & (kTownsperson - 1u);
    return (target & kTownsperson) && village && n < village->people.size() ? std::optional(village->people[n]) : std::nullopt;
}

std::optional<MetVillager> villagerFor(uint16_t target, glm::vec3 near, const SimulationWorld& sim, std::span<const Chat> chats) {
    if ((target & kVillager) != kVillager) return std::nullopt;
    const auto island = sim.world->nearestIsland(flat(near), 100.0f);
    auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
    const size_t who = target & ~kVillager;
    if (!life || who >= life->people.size()) return std::nullopt;
    const VillagerPose pose = sim.pose(*island, *life, who, villagerTime(chats, *island, who, sim.sea->time()));
    return MetVillager{std::move(life), *island, who, pose};
}

bool nearTownsperson(const PlayerState& state, TownRole role, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const glm::vec3 p = worldPose(state, boats).position;
    const auto village = villageAround(p, sim);
    return village && std::ranges::any_of(village->people, [&](const Townsperson& t) { return t.role == role && glm::length(t.position - p) < kTalkReach + 1.0f; });
}

Adventure::Adventure(uint32_t seed) : m_fishing(seed), m_rng(hashCombine(seed, 0x7a11u)) {
    stow(itemType("table-lantern"), 2); // something to begin with
    stow(itemType("flower-vase"));
    stow(itemType("coffee-pot"));
    stow(itemType("wagon"));
    stow(gearItem(Tool::Weapon)); // and one cutlass
}

static constexpr uint16_t kNowhere = 0xffff; // a ship that there is not

void Adventure::newWorld() {
    AdventureState fresh;
    fresh.gold = m_state.gold;
    fresh.arsenal = m_state.arsenal;
    fresh.yard = m_state.yard;
    fresh.store = std::move(m_state.store);
    fresh.stores = m_state.stores;
    for (ItemState& i : m_state.items) // nobody leaves them behind
        if (i.spec().pet) i.holder = i.follows = 0, i.boat = kNowhere, fresh.items.push_back(i);
    const std::vector<ItemState> lay = std::move(m_state.items);
    m_state = std::move(fresh);
    for (const ItemState& i : lay) // tools that lay about; rods are back in the rack by themselves
        if (i.spec().packed() && i.spec().gear != Tool::Rod) stow(i.type);
    m_forage.picked.clear();
    m_forage.salvaged.clear();
    ++m_forage.revision;
    m_chart = {.revision = m_chart.revision + 1, .islands = {}, .course = {}};
    m_hands.clear();
    m_fishing.clear();
    m_visited.clear();
    m_errands.clear();
    m_boats.clear();
    m_sinceLook = 1e9f;
}

AdventureSave Adventure::save() const {
    AdventureSave s;
    s.state = m_state;
    s.state.events.clear();
    s.state.chats.clear();
    s.state.performances.clear();
    s.state.sightings.clear();
    s.state.swarms.clear();
    s.state.startled.clear();
    for (ItemState& item : s.state.items) item.holder = 0;
    for (const auto& [family, own] : m_fitted) {
        FamilyFittings& f = s.fitted.emplace_back(FamilyFittings{.family = family, .fittings = own.fittings.fittings, .title = own.fittings.title, .design = own.design, .checksum = own.checksum, .brought = {}});
        for (const auto& [type, count] : own.brought) f.brought.push_back({type, static_cast<uint16_t>(count)});
    }
    for (const auto& [type, count] : m_strays) s.strays.push_back({type, static_cast<uint16_t>(std::min(count, 0xffff))});
    s.chart = m_chart;
    s.visited.assign(m_visited.begin(), m_visited.end());
    s.nextItem = m_nextItem;
    s.nextHunt = m_nextHunt;
    s.nextEvent = m_nextEvent;
    s.nextDelivery = m_nextDelivery;
    s.revision = m_revision;
    s.luck = Rng(m_rng).next();
    s.tackle = m_tackle;
    s.nextChest = m_nextChest;
    s.forage = m_forage;
    return s;
}

void Adventure::restore(const AdventureSave& s, bool sameWorld) {
    m_state = {};
    m_state.gold = s.state.gold;
    m_state.arsenal = s.state.arsenal;
    m_state.yard = s.state.yard;
    for (const Stored& stored : s.state.store) stow(stored.type, stored.count);
    m_state.stores = s.state.stores;
    m_errands.clear();
    m_ships.clear();
    m_family.clear();
    m_fitted.clear();
    m_nextItem = std::max<uint16_t>(s.nextItem, 1);
    m_nextEvent = s.nextEvent;
    // Clients who were there before the restart only believe higher numbers, and after a crash
    // they have seen higher ones than were saved.
    m_revision = s.revision + kRevisionsPerRestart;
    m_chart = {.revision = s.chart.revision + kRevisionsPerRestart, .islands = {}, .course = {}};
    for (const FamilyFittings& f : s.fitted) {
        Fitted& fitted = m_fitted[f.family];
        FittedBoat& own = fitted.fittings;
        own.fittings = f.fittings;
        keepLast(own.fittings, kMaxFittings);
        own.revision = ++m_revision;
        own.title = f.title.substr(0, kMaxDesignName);
        fitted.design = f.design, fitted.checksum = f.checksum;
        for (const Pieces& p : f.brought) fitted.brought[p.type] = p.count;
    }
    m_strays.clear();
    for (const Pieces& p : s.strays) m_strays[p.type] = p.count;
    m_tackle = s.tackle.value_or(firstTackle());
    m_tackle.revision += kRevisionsPerRestart;
    m_nextChest = std::max<uint16_t>(s.nextChest, 1);
    m_forage = s.forage.value_or(ForageBox{});
    m_forage.revision += kRevisionsPerRestart;
    keepLast(m_forage.picked, kMaxPicked);
    keepLast(m_forage.salvaged, kMaxSalvaged);
    if (!sameWorld) m_forage.picked.clear(), m_forage.salvaged.clear();
    if (!s.tackle) // her furniture was left without these, so they wait in the store
        for (const char* id : {"rod-rack", "fish-chest", "fishing-step"}) stow(itemType(id));
    const auto lostFish = [&] { // of chests that are no more
        std::erase_if(m_tackle.larder, [&](const Stowed& fish) {
            const auto holds = [&](const auto& chest) { return chest.worth == fish.chest && chest.spec().furniture() && holdsFish(kPieces[static_cast<size_t>(chest.spec().piece)].kind); };
            return std::ranges::none_of(m_state.items, holds) && std::ranges::none_of(m_fitted, [&](const auto& own) { return std::ranges::any_of(own.second.fittings.fittings, holds); });
        });
        keepLast(m_tackle.larder, kMaxStowed);
    };
    const auto tidyGalleys = [&] { // once the numbers of all things are known
        for (auto& [family, own] : m_fitted)
            if (const auto type = std::ranges::find(boatTypes(), family, &BoatType::family); s.chestsOnDeck && type != boatTypes().end()) moveFishChest(*type, own.fittings.fittings, [&] { return newId(); });
        if (s.noShelves)
            for (auto& [family, own] : m_fitted)
                if (const auto type = std::ranges::find(boatTypes(), family, &BoatType::family); type != boatTypes().end())
                    for (const uint8_t put : addShelves(*type, own.fittings.fittings, [&] { return newId(); })) stow(put);
    };
    if (!sameWorld) return tidyGalleys(), lostFish();

    m_state.items = s.state.items;
    tidyGalleys();
    m_state.hunts = s.state.hunts;
    m_state.holes = s.state.holes;
    m_state.deliveries = s.state.deliveries;
    m_state.gluts = s.state.gluts;
    m_state.taken = s.state.taken;
    m_state.standings = s.state.standings;
    keepLast(m_state.items, kMaxItems);
    keepLast(m_state.hunts, kMaxHunts);
    keepLast(m_state.holes, kMaxHoles);
    keepLast(m_state.deliveries, kMaxDeliveries);
    keepLast(m_state.gluts, kMaxGluts);
    keepLast(m_state.taken, kMaxTaken);
    keepLast(m_state.standings, kMaxStandings);
    m_chart.islands = s.chart.islands;
    m_chart.course = s.chart.course;
    keepLast(m_chart.islands, kMaxCharted);
    if (m_chart.course.size() > kMaxCourse) m_chart.course.resize(kMaxCourse);
    m_visited = {s.visited.begin(), s.visited.end()};
    m_nextHunt = s.nextHunt;
    m_nextDelivery = s.nextDelivery;
    m_rng = Rng(s.luck);
    lostFish();
}

void Adventure::tell(EventKind kind, uint8_t player, uint16_t value) {
    m_state.events.push_back({m_nextEvent++, kind, player, value});
    keepLast(m_state.events, kMaxEvents);
}

uint16_t Adventure::newId() {
    for (;;) {
        const uint16_t id = m_nextItem;
        m_nextItem = static_cast<uint16_t>(m_nextItem % (kTownsperson - 1) + 1);
        const bool taken = std::ranges::any_of(m_state.items, [&](const ItemState& i) { return i.id == id; }) ||
                           std::ranges::any_of(m_fitted, [&](const auto& e) { return std::ranges::any_of(e.second.fittings.fittings, [&](const Fitting& f) { return f.id == id; }); });
        if (!taken) return id;
    }
}

// --- Furniture

namespace {
std::string familyOf(const BoatState& boat) { return boat.design ? std::format("{}#{}", boat.spec().family, boat.design) : boat.spec().family; }
uint64_t checksumOf(const ShipDesign& design) { // FNV-1a
    uint64_t h = 0xcbf29ce484222325u;
    for (const uint8_t b : encodeDesign(design)) h = (h ^ b) * 0x100000001b3u;
    return h;
}
}

int Adventure::Fitted::missing(uint8_t type) const {
    const auto it = brought.find(type);
    return it == brought.end() ? 0 : std::max(it->second - static_cast<int>(std::ranges::count(fittings.fittings, type, &Fitting::type)), 0);
}
int Adventure::notForSale(uint8_t type) const {
    const auto stray = m_strays.find(type);
    int all = stray != m_strays.end() ? stray->second : 0;
    for (const auto& [family, own] : m_fitted) all += own.missing(type);
    return all;
}

uint16_t Adventure::addDesign(const ShipDesign& design) {
    const auto used = [&](uint16_t n) { return std::ranges::any_of(m_fitted, [&](const auto& e) { return e.first.ends_with(std::format("#{}", n)); }); };
    uint16_t number = 1;
    while (used(number)) ++number;
    m_fitted[std::format("{}#{}", boatTypes()[design.type].family, number)];
    refit(number, design);
    return number;
}

std::optional<uint16_t> Adventure::knownDesign(uint64_t id, std::span<const BoatState> among) const {
    for (const BoatState& boat : among)
        if (const auto it = m_fitted.find(familyOf(boat)); boat.design && it != m_fitted.end() && it->second.design == id) return boat.design;
    return std::nullopt;
}

void Adventure::refit(uint16_t number, const ShipDesign& design) {
    const auto it = m_fitted.find(std::format("{}#{}", boatTypes()[design.type].family, number));
    if (it == m_fitted.end()) return;
    Fitted& own = it->second;
    const uint64_t sum = checksumOf(design);
    if (own.checksum == sum) return;
    for (const auto& [type, count] : own.brought)
        if (const int gone = own.missing(type); gone > 0) m_strays[type] += gone;
    own.brought.clear();
    own.design = design.id, own.checksum = sum;
    own.fittings.title = design.name;
    own.fittings.fittings = design.pieces;
    for (Fitting& f : own.fittings.fittings) f.id = 0;
    for (Fitting& f : own.fittings.fittings) f.id = newId(), ++own.brought[f.type];
    own.fittings.revision = ++m_revision;
    own.solids = nullptr;
}

void Adventure::forgetDesigns(std::span<const BoatState> boats) {
    std::erase_if(m_fitted, [&](const auto& e) {
        const auto& [family, own] = e;
        if (!family.contains('#') || std::ranges::any_of(boats, [&](const BoatState& b) { return familyOf(b) == family; })) return false;
        for (const auto& [type, count] : own.brought)
            if (const int gone = own.missing(type); gone > 0) m_strays[type] += gone;
        return true;
    });
}

void Adventure::shipshape(uint8_t id, const PlayerState& p, Order what, std::span<const BoatState> boats) {
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    FittedBoat* ship = shipOf(p.boat);
    if (!m_designing || !boat || !ship || boat->spec().tender) return;
    const auto used = [&](const auto& seat) { return seat.second.boat == p.boat; };
    if (std::ranges::any_of(m_seats, used)) return tell(EventKind::ShipFull, id); // somebody is sitting there
    ship->fittings.clear();
    if (what == Order::FurnishShip) {
        // An empty ship as her furnished sister comes
        const auto sister = std::ranges::find_if(shipTypes(), [&](const BoatType& t) { return !t.bare && boat->spec().id.starts_with(t.id); });
        ship->fittings = deliveredWith(boat->spec().bare && sister != shipTypes().end() ? *sister : boat->spec());
        for (Fitting& f : ship->fittings) f.id = newId();
    }
    changed(*ship);
}

void Adventure::fitOut(std::span<BoatState> boats) {
    bool same = m_ships.size() == boats.size();
    if (!boats.empty()) {
        m_room = boats.front().spec().stockpile;
        if (m_state.stores.fresh)
            for (size_t i = 0; i < kProvisions; ++i) m_state.stores.have[i] = static_cast<uint16_t>(m_room.of(i) / 2);
    }
    for (size_t i = 0; i < boats.size(); ++i) {
        BoatState& boat = boats[i];
        const BoatType& type = boat.spec();
        const std::string family = familyOf(boat);
        const auto [it, fresh] = m_fitted.try_emplace(family);
        Fitted& own = it->second;
        if (fresh) {
            own.fittings.fittings = deliveredWith(type);
            for (Fitting& f : own.fittings.fittings) f.id = newId();
            own.fittings.revision = ++m_revision;
        }
        else if (const auto last = m_family.find(boat.id); last == m_family.end() || last->second != family) own.fittings.revision = ++m_revision; // news to everybody
        if (!own.solids) own.solids = solidsWith(type, own.fittings.fittings);
        boat.fitted = own.solids;
        same = same && m_ships[i].boat == boat.id && m_ships[i].revision == own.fittings.revision;
    }
    if (same) return;
    m_ships.clear();
    m_family.clear();
    for (const BoatState& boat : boats) {
        m_family[boat.id] = familyOf(boat);
        m_ships.push_back(m_fitted[m_family[boat.id]].fittings);
        m_ships.back().boat = boat.id;
    }
}

FittedBoat* Adventure::shipOf(uint16_t boat) {
    const auto it = std::ranges::find(m_ships, boat, &FittedBoat::boat);
    return it != m_ships.end() ? &*it : nullptr;
}
void Adventure::changed(FittedBoat& ship) {
    ship.revision = ++m_revision;
    Fitted& own = m_fitted[m_family[ship.boat]];
    own.fittings = ship;
    own.solids = nullptr; // fitOut makes them anew
}

bool Adventure::takeFrom(uint8_t player, PlayerState& p) {
    const auto item = std::ranges::find(m_state.items, player, &ItemState::holder);
    if (item == m_state.items.end()) return false;
    m_state.items.erase(item);
    p.carrying = 0;
    return true;
}
bool Adventure::giveTo(uint8_t player, PlayerState& p, uint8_t type) {
    if (itemTypes()[type].packed()) return pocket(player, p, type);
    if (p.carrying) return false;
    ItemState* item = spawn(type, arms(p), p.boat);
    if (!item) return false;
    item->holder = player;
    p.carrying = static_cast<uint8_t>(type + 1);
    p.tool = Tool::Hands;
    return true;
}
int Adventure::unload(const std::function<bool(uint8_t type)>& ashore, uint16_t boat) {
    int count = 0;
    for (Stored& s : m_state.store)
        while (s.count > 0 && ashore(s.type)) --s.count, ++count;
    std::erase_if(m_state.store, [](const Stored& s) { return s.count == 0; });
    std::erase_if(m_state.items, [&](const ItemState& i) { return i.boat == boat && !i.holder && i.worth == 0 && ashore(i.type) && ++count; });
    for (ItemState& i : m_state.items)
        if (i.boat == boat && !i.holder) std::erase_if(i.load, [&](const Loaded& l) { return l.worth == 0 && ashore(l.type) && ++count; });
    if (FittedBoat* ship = shipOf(boat); ship && std::erase_if(ship->fittings, [&](const Fitting& f) { return !f.spec().furniture() && f.worth == 0 && ashore(f.type) && ++count; })) changed(*ship);
    return count;
}

int Adventure::unloadWagon(uint8_t player, const std::function<bool(const Loaded&)>& take) {
    const auto wagon = std::ranges::find(m_state.items, player, &ItemState::holder);
    if (wagon == m_state.items.end()) return 0;
    return static_cast<int>(std::erase_if(wagon->load, take));
}

bool Adventure::clearAway(uint16_t id) {
    return std::erase_if(m_state.items, [&](const ItemState& i) { return i.id == id && !i.holder; }) > 0;
}
bool Adventure::grip(uint16_t id, uint8_t by) {
    const auto it = std::ranges::find(m_state.items, id, &ItemState::id);
    if (it == m_state.items.end() || !it->spec().wagon || (by && it->holder && it->holder != by)) return false;
    it->holder = by, it->velocity = glm::vec3(0.0f);
    return true;
}

bool Adventure::stow(uint8_t type, int count) {
    if (type >= itemTypes().size() || !itemTypes()[type].kept()) return false;
    auto it = std::ranges::lower_bound(m_state.store, type, {}, &Stored::type);
    if (it == m_state.store.end() || it->type != type) it = m_state.store.insert(it, {type, 0});
    if (it->count + count > 99) return false;
    it->count = static_cast<uint8_t>(it->count + count);
    return true;
}

bool Adventure::place(uint8_t id, PlayerState& p, uint8_t turn, std::span<const BoatState> boats) {
    const auto item = std::ranges::find(m_state.items, id, &ItemState::holder);
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    FittedBoat* ship = shipOf(p.boat);
    if (item == m_state.items.end() || !boat || !ship) return false;
    if (ship->fittings.size() >= kMaxFittings) {
        tell(EventKind::ShipFull, id);
        return false;
    }
    std::vector<glm::vec3> people{p.position};
    for (const Toes& t : m_toes)
        if (t.id != id && t.boat == p.boat) people.push_back(t.position);
    const Placement where = placementFor(item->spec(), turn % kTurnSteps, gazeAboard(p, *boat), boat->spec(), ship->fittings, people);
    if (!where.fits) return false;
    ship->fittings.push_back(rounded({newId(), item->type, item->worth, where.position, where.yaw}));
    m_state.items.erase(item);
    p.carrying = 0;
    changed(*ship);
    return true;
}

bool Adventure::takeUp(uint8_t id, PlayerState& p, uint16_t fitting, std::span<const BoatState> boats) {
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    FittedBoat* ship = shipOf(p.boat);
    if (!boat || !ship) return false;
    const auto it = std::ranges::find(ship->fittings, fitting, &Fitting::id);
    if (it == ship->fittings.end()) return false;
    const Fitting f = *it;
    for (const auto& [who, seat] : m_seats) // not from under somebody
        if (seat.boat == p.boat && glm::length(seat.piece - f.position) < 0.05f) return false;
    ItemState* item = spawn(f.type, f.position, p.boat, f.worth);
    if (!item) return false;
    item->holder = id;
    item->yaw = f.yaw;
    p.carrying = static_cast<uint8_t>(f.type + 1);
    p.tool = Tool::Hands;
    ship->fittings.erase(it);
    settleFittings(f, boat->spec(), ship->fittings);
    changed(*ship);
    return true;
}

std::vector<Seat> Adventure::seats() const {
    std::vector<Seat> all;
    for (const auto& [who, seat] : m_seats) all.push_back(seat);
    return all;
}

void Adventure::sitDown(uint8_t id, PlayerState& p, uint8_t use, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const bool cooking = p.carrying && itemTypes()[p.carrying - 1u].isFish();
    const auto places = findUses(p, m_ships, boats, sim, seats(), cooking);
    const auto place = std::ranges::find(places, use, &UsePlace::use);
    if (place == places.end()) return;
    p.rise = p.position;
    p.position = place->position;
    p.velocity = glm::vec3(0.0f);
    p.useYaw = place->yaw;
    p.use = static_cast<uint8_t>(use + 1);
    p.tool = Tool::Hands;
    p.acting = false;
    p.charge = 0.0f;
    m_hands[id].cooking = cooking;
    m_seats[id] = {p.boat, p.position, place->piece};
}

bool Adventure::useHere(uint8_t id, PlayerState& p, uint8_t use, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (!p.use) sitDown(id, p, use, boats, sim);
    return p.use == use + 1;
}

uint16_t Adventure::fit(uint16_t boat, uint8_t type, glm::vec3 position, float yaw) {
    FittedBoat* ship = shipOf(boat);
    if (!ship || ship->fittings.size() >= kMaxFittings) return 0;
    ship->fittings.push_back(rounded({newId(), type, 0, position, yaw}));
    changed(*ship);
    return ship->fittings.back().id;
}

// To the whole crew. The same thing again only shows it for longer.
void Adventure::callOut(uint8_t id, const PlayerState& p, std::span<const BoatState> boats, const SimulationWorld& sim) {
    report(id, lookOut(p, boats, *sim.world, *sim.sea), sim.sea->time());
}
void Adventure::report(uint8_t id, const Sight& sight, double now) {
    auto same = [&](const Sighting& s) { return s.kind == sight.kind && (sight.kind == SightKind::Spot ? s.player == id : glm::length(s.position - sight.position) < 60.0f); };
    const auto before = std::ranges::find_if(m_state.sightings, same);
    Sighting s{m_nextSighting, sight.kind, id, sight.clear, sight.position, now + kSightingSeconds * (sight.kind == SightKind::Spot ? 0.25 : 1.0)};
    if (before != m_state.sightings.end()) {
        s.clear |= before->clear;
        const bool news = sight.kind == SightKind::Spot || s.clear != before->clear || before->until - now < kSightingSeconds - 5.0;
        if (!news) return;
        m_state.sightings.erase(before);
    }
    m_nextSighting = static_cast<uint16_t>(m_nextSighting % 0xffff + 1);
    m_state.sightings.push_back(s);
    keepLast(m_state.sightings, kMaxSightings);
    tell(EventKind::Called, id, s.id);
    if (sight.island && s.clear) m_chart.learn(*sight.island, Known::Seen);
}

// --- The chart

void Adventure::draw(const PlayerState& p, Order what, uint8_t which, glm::vec2 at, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (!atChart(p, m_ships)) return;
    std::vector<CourseMark>& course = m_chart.course;
    if (what == Order::AddMark || what == Order::AddPort) {
        const glm::vec2 from = flat(worldPose(p, boats).position);
        if (course.size() >= kMaxCourse || !(glm::length(at - from) < kMarkFurthest)) return;
        CourseMark mark{at, false};
        if (what == Order::AddPort) {
            const auto island = sim.world->nearestIsland(at, 150.0f);
            if (!island || !m_chart.find(*island)) return;
            const auto port = portOf(*island, sim.colliders->layoutSoon(*island).get());
            if (!port) return;
            mark = {*port, true};
        }
        course.push_back(mark);
    } else if (what == Order::RemoveMark) {
        if (which >= course.size()) return;
        course.erase(course.begin() + which);
    } else {
        if (course.empty()) return;
        course.clear();
    }
    ++m_chart.revision;
}

void Adventure::strikeMark() {
    if (m_chart.course.empty()) return;
    m_chart.course.erase(m_chart.course.begin());
    ++m_chart.revision;
}

void Adventure::keepChart(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim) {
    std::vector<Island> near;
    for (const Person& person : people) {
        const glm::vec3 eye = worldPose(*person.state, boats).position + glm::vec3(0.0f, kEyeHeight, 0.0f);
        const float range = 0.72f * sightRange(eye.y, false, sim.sea->weather(flat(eye)).y); // as in lookOut(): clear enough to draw
        near.clear();
        sim.world->islandsInBox(flat(eye) - range, flat(eye) + range, near);
        for (const Island& i : near) {
            const float shore = glm::length(i.center - flat(eye)) - i.radius;
            if (shore < range) m_chart.learn(i, shore < 45.0f ? Known::Visited : Known::Seen);
        }
        const BoatState* boat = person.state->boat ? findBoat(boats, person.state->boat) : nullptr;
        if (boat && reachMarks(m_chart.course, flat(boat->position), *sim.world, linesTied(*boat) > 0) > 0) {
            ++m_chart.revision;
            tell(EventKind::MarkReached, person.id, static_cast<uint16_t>(m_chart.course.size()));
        }
    }
}

void Adventure::obey(uint8_t id, PlayerState& p, const PlayerInput& in, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const auto what = static_cast<Order>(in.target >> 8);
    const auto type = static_cast<uint8_t>(in.target & 0xff);
    if (what == Order::AddMark || what == Order::RemoveMark || what == Order::ClearCourse || what == Order::AddPort) return draw(p, what, type, in.mark, boats, sim);
    if (what == Order::CallOut) return callOut(id, p, boats, sim);
    if (what == Order::BuyGoods || what == Order::TakeJob || what == Order::GiveUpJob) return trade(id, p, what, type, boats, sim);
    if (what == Order::BuyWeapon || what == Order::BuyUpgrade || what == Order::BuyAmmo) return arms(id, p, what, type, boats, sim);
    if (what == Order::BuyBoat || what == Order::BuyRefit || what == Order::ChooseLook) return shipyard(id, p, what, type, boats, sim);
    if (what >= Order::PackMove && what <= Order::SellGear) return handleGear(id, p, what, type, in.extra, nearTownsperson(p, TownRole::HarbourMaster, boats, sim) ? GearShop::Everything : nearTownsperson(p, TownRole::Merchant, boats, sim) ? GearShop::Basics : GearShop::None, boats, sim);
    if (storesOrder(id, p, what, type, boats, sim)) return;
    if (petOrder(id, p, what, in.extra, boats)) return;
    if (performOrder(id, p, what, type, boats, sim.sea->time())) return;
    if (tackleOrder(id, p, what, type, boats, sim) || forageOrder(id, p, what, type, boats, sim)) return;
    if (what == Order::TakeFromWagon) {
        const auto wagon = std::ranges::find(m_state.items, in.extra, &ItemState::id);
        if (p.carrying || p.station >= 0 || p.use || wagon == m_state.items.end() || wagon->holder || wagon->load.empty() || glm::length(worldPosition(*wagon, boats) - worldPose(p, boats).position) > kItemReach + 1.5f) return;
        const Loaded last = wagon->load.back();
        if (last.spec().packed()) {
            if (pocket(id, p, last.type)) wagon->load.pop_back();
            return;
        }
        wagon->load.pop_back(); // before there is one more item: that may move them all
        if (ItemState* item = spawn(last.type, arms(p), p.boat, last.worth)) item->holder = id, p.carrying = static_cast<uint8_t>(last.type + 1), p.tool = Tool::Hands;
        return;
    }
    if (what == Order::EmptyShip || what == Order::FurnishShip) return shipshape(id, p, what, boats);
    if (type >= itemTypes().size() || !itemTypes()[type].kept()) return;
    const auto stored = std::ranges::find(m_state.store, type, &Stored::type);
    const bool have = stored != m_state.store.end() && stored->count > 0;
    auto takeOne = [&] {
        if (--stored->count == 0) m_state.store.erase(stored);
    };
    switch (what) {
    case Order::Buy: {
        const uint16_t price = furniturePrice(type);
        if (price == 0 || !nearTownsperson(p, TownRole::FurnitureSeller, boats, sim)) return;
        if (m_state.gold < price) return tell(EventKind::CannotAfford, id, type);
        if (!stow(type)) return tell(EventKind::StoreFull, id, type);
        m_state.gold -= price;
        return tell(EventKind::Bought, id, type);
    }
    case Order::SellBack:
        if (!have || furnitureReturn(type) == 0 || !nearTownsperson(p, TownRole::FurnitureSeller, boats, sim)) return;
        if (stored->count <= notForSale(type)) return tell(EventKind::NotForSale, id, type);
        takeOne();
        m_state.gold += furnitureReturn(type);
        return tell(EventKind::SoldBack, id, type);
    case Order::TakeOut:
        if (itemTypes()[type].packed()) {
            if (have && p.boat && p.station < 0 && pocket(id, p, type)) takeOne();
            return;
        }
        if (!(have || (m_designing && itemTypes()[type].furniture())) || !p.boat || p.carrying || p.station >= 0) return;
        if (ItemState* item = spawn(type, arms(p), p.boat)) {
            item->holder = id;
            p.carrying = static_cast<uint8_t>(type + 1);
            p.tool = Tool::Hands;
            if (!m_designing) takeOne();
        }
        return;
    case Order::PutAway:
        if (!p.boat || !p.carrying) return;
        if (const auto item = std::ranges::find(m_state.items, id, &ItemState::holder); item != m_state.items.end() && item->type == type) {
            if (!item->load.empty()) { // that first
                const int count = unloadWagon(id, [&](const Loaded& l) { return l.worth == 0 && stow(l.type); });
                return tell(count ? EventKind::WagonEmptied : EventKind::StoreFull, id, count ? static_cast<uint16_t>(count) : type);
            }
            if (item->worth && stowedIn(m_tackle, item->worth)) return tell(EventKind::ChestNotEmpty, id, type);
            if (!(m_designing && item->spec().furniture()) && !stow(type)) return tell(EventKind::StoreFull, id, type);
            m_state.items.erase(item);
            p.carrying = 0;
        }
        return;
    default: return;
    }
}

// --- Weapons

void Adventure::spend(Ammo ammo) {
    if (uint16_t& left = m_state.arsenal.ammo[static_cast<size_t>(ammo)]; left > 0) --left;
}

void Adventure::arms(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (!nearTownsperson(p, TownRole::Weaponsmith, boats, sim)) return;
    Arsenal& own = m_state.arsenal;
    auto pay = [&](uint16_t price, EventKind done) {
        if (m_state.gold < price) return tell(EventKind::CannotAfford, id, 0), false;
        m_state.gold -= price;
        tell(done, id, which);
        return true;
    };
    auto stock = [&](Ammo ammo, uint16_t count) { own.ammo[static_cast<size_t>(ammo)] = std::min<uint16_t>(static_cast<uint16_t>(own.left(ammo) + count), kMostAmmo); };
    if (what == Order::BuyWeapon) {
        if (which >= weapons().size()) return;
        if (m_state.gold < weapons()[which].price) return tell(EventKind::CannotAfford, id, 0);
        if (!pocket(id, p, gearItem(Tool::Weapon, which)) || !pay(weapons()[which].price, EventKind::BoughtWeapon)) return;
        ownWeapon(which);
    } else if (what == Order::BuyUpgrade) {
        const auto weapon = static_cast<uint8_t>(which >> 4);
        const size_t upgrade = which & 15u;
        if (!own.owns(weapon) || upgrade >= upgradesFor(weapon).size() || (own.weapons[weapon].upgrades >> upgrade & 1) || !pay(upgradePrice(weapon, upgrade), EventKind::BoughtUpgrade)) return;
        own.weapons[weapon].upgrades = static_cast<uint8_t>(own.weapons[weapon].upgrades | 1u << upgrade);
    } else {
        const auto ammo = static_cast<Ammo>(which);
        if (ammo == Ammo::None || ammo >= Ammo::Count) return;
        if (own.left(ammo) >= kMostAmmo) return tell(EventKind::AmmoFull, id, which);
        if (pay(ammoType(ammo).price, EventKind::BoughtAmmo)) stock(ammo, ammoType(ammo).bundle);
    }
}

// --- At the harbour master's. The server sees to the boats themselves (GameServer::stepTenders).

void Adventure::shipyard(uint8_t id, const PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (!nearTownsperson(p, TownRole::HarbourMaster, boats, sim)) return;
    Shipyard& yard = m_state.yard;
    auto pay = [&](uint16_t price) {
        if (m_state.gold < price) return tell(EventKind::CannotAfford, id, 0), false;
        m_state.gold -= price;
        return true;
    };
    if (what == Order::BuyBoat) {
        if (yard.boats >= kMostExtraBoats || !pay(kBoatPrice)) return;
        ++yard.boats;
        tell(EventKind::BoughtBoat, id);
    } else if (what == Order::BuyRefit) {
        if (which >= kRefitCount || yard.has(static_cast<Refit>(which)) || !pay(refitType(static_cast<Refit>(which)).price)) return;
        yard.refits = static_cast<uint8_t>(yard.refits | 1u << which);
        tell(EventKind::BoughtRefit, id, which);
    } else {
        const size_t part = which >> 4, choice = which & 15u;
        if (part >= kLookParts || choice >= choices(static_cast<LookPart>(part)).size() || yard.look[part] == choice) return;
        if (!yard.has(static_cast<LookPart>(part), choice)) {
            if (!pay(choices(static_cast<LookPart>(part))[choice].price)) return;
            yard.owned[part] = static_cast<uint16_t>(yard.owned[part] | 1u << choice);
        }
        yard.look[part] = static_cast<uint8_t>(choice);
        tell(EventKind::NewLook, id, which);
    }
}

// --- Trade

// What was bought goes into the buyer's arms, or beside the merchant if those are full.
ItemState* Adventure::handOver(uint8_t id, PlayerState& p, uint8_t type, uint16_t worth, const Townsperson& from) {
    const auto loose = std::ranges::count_if(m_state.items, [](const ItemState& i) { return !i.boat; });
    if (loose >= 20 || m_state.items.size() >= kMaxItems) {
        tell(EventKind::PierFull, id);
        return nullptr;
    }
    const auto slot = static_cast<float>(loose % 6);
    ItemState* item = spawn(type, from.position + ahead(from.yaw) * (1.0f + 0.75f * std::floor(slot / 3.0f)) + ahead(from.yaw + glm::half_pi<float>()) * (0.8f * (std::fmod(slot, 3.0f) - 1.0f)) + glm::vec3(0.0f, 0.35f, 0.0f), 0, worth);
    if (item && !p.carrying && !p.boat && p.mode == PlayerMode::Walk) {
        item->holder = id;
        p.carrying = static_cast<uint8_t>(type + 1);
        p.tool = Tool::Hands;
    }
    return item;
}

void Adventure::press(const Island& island, uint8_t type, int count) { ocean::press(m_state.gluts, island, type, count); }

void Adventure::trade(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (what == Order::GiveUpJob) { // the parcel goes with it: see lookAfterDeliveries
        if (which < m_state.deliveries.size()) m_state.deliveries.erase(m_state.deliveries.begin() + which);
        m_sinceLook = 1e9f;
        return;
    }
    const glm::vec3 here = worldPose(p, boats).position;
    const auto village = villageAround(here, sim);
    const auto island = sim.world->nearestIsland(flat(here), 100.0f);
    if (!village || !island || !nearTownsperson(p, TownRole::Merchant, boats, sim)) return;
    const Townsperson merchant = *std::ranges::find(village->people, TownRole::Merchant, &Townsperson::role);
    const double now = sim.sea->time();
    if (what == Order::BuyGoods) {
        if (which >= itemTypes().size()) return;
        const uint16_t price = quote(*sim.world, *island, which, now, m_state.gluts, m_state.standings).buy;
        if (price == 0) return;
        if (m_state.gold < price) return tell(EventKind::CannotAfford, id, which);
        if (!handOver(id, p, which, itemTypes()[which].pet ? static_cast<uint16_t>(m_rng.next() % 0xfffeu + 1u) : uint16_t{0}, merchant)) return;
        m_state.gold -= price;
        press(*island, which, 1);
        return tell(EventKind::BoughtGoods, id, which);
    }
    if (which >> 4 != (marketPeriod(now) & 15)) return; // that one was taken down a moment ago
    const auto offers = offersAt(*sim.world, *island, now, m_state.taken, m_state.standings);
    const auto offer = std::ranges::find(offers, static_cast<uint8_t>(which & 15), &Offer::index);
    if (offer == offers.end()) return;
    if (m_state.deliveries.size() >= kMaxDeliveries) return tell(EventKind::TooManyJobs, id);
    while (m_nextDelivery == 0 || std::ranges::find(m_state.deliveries, m_nextDelivery, &Delivery::id) != m_state.deliveries.end()) ++m_nextDelivery;
    if (!handOver(id, p, offer->type, m_nextDelivery, merchant)) return;
    m_state.deliveries.push_back({m_nextDelivery, offer->type, offer->cellX, offer->cellZ, offer->reward, now + static_cast<double>(offer->seconds)});
    if (const auto goal = sim.world->islandInCell(offer->cellX, offer->cellZ)) m_chart.learn(*goal, Known::Heard);
    m_state.taken.push_back(offer->key);
    keepLast(m_state.taken, kMaxTaken);
    tell(EventKind::JobTaken, id, m_nextDelivery++);
}

// --- Villagers

void Adventure::talk(const MetVillager& to, const SimulationWorld& sim) {
    const double now = sim.sea->time();
    const auto x = static_cast<int16_t>(to.island.cellX), z = static_cast<int16_t>(to.island.cellZ);
    const auto who = static_cast<uint8_t>(to.who);
    const double held = villagerTime(m_state.chats, to.island, to.who, now);
    if (const Chat* c = chatWith(m_state.chats, to.island, to.who); c && c->line && now < c->until && now > c->until - kSpeakSeconds && now < c->until - kSpeakSeconds + 0.8) return; // let them finish the word
    std::erase_if(m_state.chats, [&](const Chat& c) { return c.cellX == x && c.cellZ == z && c.villager == who; });
    uint8_t& line = m_lines[{to.island.id(), who}];
    line = static_cast<uint8_t>(line % 250 + 1);
    m_state.chats.push_back({x, z, who, line, held, now + kSpeakSeconds});
    keepLast(m_state.chats, kMaxChats);
    if (const Talk said = gossip(sim, to.island, *to.life, to.who, line, now, m_state.gluts, m_state.taken, m_state.standings); said.about) m_chart.learn(*said.about, Known::Heard);
}

void Adventure::grant(uint8_t id, PlayerState& p, const MetVillager& to, const SimulationWorld& sim) {
    const double now = sim.sea->time();
    const auto goods = std::ranges::find(m_state.items, id, &ItemState::holder);
    if (goods == m_state.items.end()) return;
    for (const Wish& w : wishesAt(*sim.world, to.island, *to.life, now, m_state.taken, m_state.standings)) {
        if (w.villager != to.who || w.type != goods->type) continue;
        m_state.gold += w.pays;
        m_state.taken.push_back(w.key);
        keepLast(m_state.taken, kMaxTaken);
        m_state.items.erase(goods);
        p.carrying = 0;
        tell(EventKind::WishGranted, id, w.pays);
        please(to.island, kPointsWish, id, sim);
        return;
    }
}

// --- What they think of the crew

void Adventure::please(const Island& island, int points, uint8_t player, const SimulationWorld& sim) {
    std::vector<Standing>& all = m_state.standings;
    const auto x = static_cast<int16_t>(island.cellX), z = static_cast<int16_t>(island.cellZ);
    auto it = std::ranges::find_if(all, [&](const Standing& s) { return s.cellX == x && s.cellZ == z; });
    if (it == all.end()) {
        if (all.size() >= kMaxStandings) all.erase(std::ranges::min_element(all, {}, &Standing::points)); // where they are least known
        it = all.insert(all.end(), Standing{.cellX = x, .cellZ = z});
    }
    const int before = it->points, after = std::min(before + points, 0xffff);
    it->points = static_cast<uint16_t>(after);
    const auto which = static_cast<uint16_t>(it - all.begin());
    if (regardFor(after) != regardFor(before)) {
        tell(EventKind::RegardRose, player, which);
        if (regardFor(after) >= Regard::Dear && regardFor(after) > regardFor(before)) m_luck.push_back({player, 2, false});
    }
    if (festivalsEarned(after) <= festivalsEarned(before)) return;
    const double hours = sim.clock.hoursAt(sim.sea->time());
    if (it->festival != kNoFestival && hours < 24.0 * it->festival + static_cast<double>(kFestivalUntil)) return; // they are looking forward to one already
    it->festival = nextFestival(*it, sim.sea->time(), sim.clock);
    it->thanked = false;
    tell(EventKind::FestivalCalled, player, which);
}

// The first of the crew to come to the festival gets the present for all of them.
void Adventure::celebrate(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim) {
    for (Standing& s : m_state.standings) {
        if (s.thanked || !Festival{s.cellX, s.cellZ, s.festival}.on(sim.clock.hoursAt(sim.sea->time()))) continue;
        const auto island = sim.world->islandInCell(s.cellX, s.cellZ);
        if (!island) continue;
        for (const Person& person : people) {
            if (glm::length(flat(worldPose(*person.state, boats).position) - island->square) > 11.0f) continue;
            s.thanked = true;
            const uint16_t present = festivalPresent(regardFor(s.points));
            m_state.gold += present;
            tell(EventKind::FestivalPresent, person.id, present);
            break;
        }
    }
}

// Villagers don't walk through people: they wait a moment, and give up being polite after a while.
void Adventure::makeWay(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const double now = sim.sea->time();
    std::erase_if(m_state.chats, [&](const Chat& c) { return now > c.until && c.held + (now - c.until) * kCatchUp >= now; });
    if (sim.clock.paused) return;
    for (const Person& person : people) {
        if (person.state->boat) continue;
        const glm::vec3 here = worldPose(*person.state, boats).position;
        const auto island = sim.world->nearestIsland(flat(here), 60.0f);
        const auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
        if (!life) continue;
        for (size_t i = 0; i < life->people.size(); ++i) {
            const double held = villagerTime(m_state.chats, *island, i, now);
            const VillagerPose pose = sim.pose(*island, *life, i, held);
            const glm::vec3 d = here - pose.position;
            if (!pose.walking || std::abs(d.y) > 1.2f || glm::length(flat(d)) > 1.0f || glm::dot(flat(d), flat(ahead(pose.yaw))) < 0.15f || now - held > 25.0) continue;
            const Chat* c = chatWith(m_state.chats, *island, i);
            if (c && now < c->until - 0.3) continue;
            if (c) m_state.chats.erase(m_state.chats.begin() + (c - m_state.chats.data()));
            m_state.chats.push_back({static_cast<int16_t>(island->cellX), static_cast<int16_t>(island->cellZ), static_cast<uint8_t>(i), 0, held, now + 0.5});
            keepLast(m_state.chats, kMaxChats);
        }
    }
}

// A job without its parcel is over, and so is a parcel without its job.
void Adventure::lookAfterDeliveries(std::span<const Person> people) {
    std::set<uint16_t> parcels;
    for (const ItemState& i : m_state.items)
        if (i.spec().parcel) parcels.insert(i.worth);
    for (const auto& [family, own] : m_fitted)
        for (const Fitting& f : own.fittings.fittings)
            if (f.spec().parcel) parcels.insert(f.worth);
    std::erase_if(m_state.deliveries, [&](const Delivery& d) {
        if (parcels.contains(d.id)) return false;
        tell(EventKind::JobLost, 0, d.type);
        return true;
    });
    auto stray = [&](uint8_t type, uint16_t worth) { return worth != 0 && itemTypes()[type].parcel && std::ranges::find(m_state.deliveries, worth, &Delivery::id) == m_state.deliveries.end(); };
    std::erase_if(m_state.items, [&](const ItemState& i) {
        if (!stray(i.type, i.worth)) return false;
        for (const Person& person : people)
            if (i.holder == person.id) person.state->carrying = 0;
        return true;
    });
    for (auto& [family, own] : m_fitted)
        if (std::erase_if(own.fittings.fittings, [&](const Fitting& f) { return stray(f.type, f.worth); }) > 0) {
            own.fittings.revision = ++m_revision;
            own.solids = nullptr;
        }
}

void Adventure::shipLost(const BoatState& boat, const SimulationWorld& sim) {
    FittedBoat* ship = shipOf(boat.id);
    if (!ship) return;
    std::vector<Fitting> cargo;
    std::erase_if(ship->fittings, [&](const Fitting& f) {
        if (f.spec().furniture()) return false;
        cargo.push_back(f);
        return true;
    });
    if (cargo.empty()) return;
    changed(*ship);
    if (cargo.size() > 24) cargo.resize(24);
    for (const Fitting& f : cargo) {
        glm::vec3 p = boat.toWorld({1.6f * f.position.x, 0.0f, f.position.z});
        p.y = sim.sea->height(flat(p)) - 0.2f;
        spawn(f.type, p, 0, f.worth);
    }
}

void Adventure::shipGone(uint16_t boat) {
    std::vector<uint8_t> left;
    std::erase_if(m_state.items, [&](const ItemState& i) {
        if (i.boat != boat || i.holder || i.spec().pet) return false; // it is with somebody again before long: walkPet()
        left.push_back(i.type);
        for (const Loaded& l : i.load) left.push_back(l.type);
        return true;
    });
    for (const uint8_t type : left) stow(type); // only takes furniture
    m_boats.erase(boat);
}

ItemState* Adventure::spawn(uint8_t type, glm::vec3 position, uint16_t boat, uint16_t worth) {
    if (m_state.items.size() >= kMaxItems) { // the oldest thing lying ashore or adrift makes room, then the oldest of all
        auto old = std::ranges::find_if(m_state.items, [](const ItemState& i) { return !i.holder && !i.boat && !i.spec().lasting(); });
        if (old == m_state.items.end()) old = std::ranges::find_if(m_state.items, [](const ItemState& i) { return !i.holder && !i.spec().lasting(); });
        if (old == m_state.items.end()) return nullptr;
        m_state.items.erase(old);
    }
    ItemState item;
    item.id = newId();
    item.type = type;
    item.boat = boat;
    item.worth = worth;
    item.position = position;
    item.yaw = m_rng.range(0.0f, glm::two_pi<float>());
    m_state.items.push_back(item);
    return &m_state.items.back();
}

glm::vec3 Adventure::arms(const PlayerState& p) const { return p.position + ahead(p.yaw) * 0.5f + glm::vec3(0.0f, 0.62f, 0.0f); }

void Adventure::drop(uint8_t id, PlayerState& p, std::span<const BoatState> boats, const SimulationWorld& sim) {
    for (ItemState& item : m_state.items)
        if (item.holder == id) {
            item.holder = 0;
            item.boat = p.boat;
            item.yaw = p.yaw;
            item.velocity = glm::vec3(p.velocity.x, 0.0f, p.velocity.z) * 0.5f;
            const glm::vec3 from = p.position + glm::vec3(0.0f, item.spec().wagon ? 0.12f : 0.55f, 0.0f);
            letGo(item, from, from + ahead(p.yaw) * (item.spec().wagon ? item.spec().wagon->ahead() : 0.45f + item.spec().radius), {boats, m_motions, *sim.sea, *sim.world, *sim.colliders});
        }
    p.carrying = 0;
}

void Adventure::leave(uint8_t id) {
    for (ItemState& item : m_state.items)
        if (item.holder == id) item.holder = 0; // falls where they stood
    for (ItemState& item : m_state.items)
        if (item.follows == id) item.follows = 0;
    m_hands.erase(id);
    m_seats.erase(id);
    m_rods.erase(id); // back in the rack
    std::erase_if(m_crew, [&](const Person& c) { return c.id == id; });
    m_fishing.bringIn(id);
}

void Adventure::act(uint8_t id, PlayerState& p, const PlayerInput& in, std::span<const BoatState> boats, SimulationWorld& sim) {
    Hands& hands = m_hands[id];
    const bool pressed = (in.buttons & buttons::Act) && !hands.acting;
    if ((in.buttons & buttons::Order) && in.target >> 8 == static_cast<uint16_t>(Order::PackMove)) return handleGear(id, p, Order::PackMove, static_cast<uint8_t>(in.target & 0xff), in.extra, GearShop::None, boats, sim); // whatever they are doing
    hands.acting = (in.buttons & buttons::Act) != 0;

    if (p.use) {
        if (!p.boat && in.sequence % 30 == 0 && villagerAt(p.position, sim)) p.use = 0, p.position = p.rise; // they have come home to their own bed
        if (p.use && hands.cooking && p.carrying) {
            const auto fish = std::ranges::find(m_state.items, id, &ItemState::holder);
            if (fish != m_state.items.end()) p.charge += kPlayerStep / cookingSeconds(fishWeight(fish->worth));
        }
        if (p.use && !((in.buttons & buttons::Order) && in.target == orderFor(Order::CallOut, 0))) return;
    }
    if (!p.use) {
        m_seats.erase(id);
        if (std::exchange(hands.cooking, false)) takeOffTheFire(id, p, std::exchange(p.charge, 0.0f));
    }
    if (angle(id, p, in, hands, boats)) return;
    if ((in.buttons & buttons::Grab) && in.target >= kUsable) return sitDown(id, p, static_cast<uint8_t>(in.target & 0xffu), boats, sim);

    if ((in.buttons & buttons::Order) && (p.mode == PlayerMode::Walk || in.target == orderFor(Order::CallOut, 0))) return obey(id, p, in, boats, sim);
    if (pressed && p.station < 0 && p.mode == PlayerMode::Walk && instrumentOf(p) >= 0) { // nobody throws a fiddle either
        const bool playing = std::ranges::any_of(m_state.performances, [&](const Performance& x) { return x.player == id && x.tune != Performance::kNone; });
        performOrder(id, p, playing ? Order::StopPerforming : Order::Play, kAnyTune, boats, sim.sea->time());
        return;
    }
    if (p.carrying && pressed && p.station < 0 && (itemTypes()[p.carrying - 1u].furniture() || itemTypes()[p.carrying - 1u].wagon || itemTypes()[p.carrying - 1u].pet)) { // nobody throws a piano
        if (p.boat && itemTypes()[p.carrying - 1u].furniture()) place(id, p, in.turn, boats);
        else drop(id, p, boats, sim);
        return;
    }
    if (p.carrying && pressed && p.station < 0) { // throw it
        for (ItemState& item : m_state.items)
            if (item.holder == id) {
                const ItemType& type = item.spec();
                drop(id, p, boats, sim);
                item.velocity = glm::vec3(p.velocity.x, 0.0f, p.velocity.z) + type.throwSpeed * (ahead(p.yaw) * std::cos(p.pitch) + glm::vec3(0.0f, std::sin(p.pitch) + 0.45f, 0.0f));
                break;
            }
        return;
    }
    if ((in.buttons & buttons::Grab) && (in.target & kVillager) == kVillager) { // they may have taken a step since the player saw them
        const glm::vec3 here = worldPose(p, boats).position;
        const auto met = p.boat ? std::nullopt : villagerFor(in.target, here, sim, m_state.chats);
        if (!met || glm::length(met->pose.position - here) > kTalkReach + 1.0f) return;
        if (p.carrying) grant(id, p, *met, sim);
        else talk(*met, sim);
        return;
    }
    if (in.buttons & buttons::Grab) {
        const auto all = findInteractions(id, p, m_state.items, m_ships, boats, sim, m_state.deliveries); // whichever of them they chose
        const auto what = std::ranges::find_if(all, [&](const Interaction& i) { return i.target == in.target && i.kind != Interaction::Kind::Pet && i.kind != Interaction::Kind::CallPet && i.kind != Interaction::Kind::Beast && i.kind != Interaction::Kind::Tend && i.kind != Interaction::Kind::Pen && i.kind != Interaction::Kind::Feed; }); // those are orders
        if (what != all.end()) {
            const glm::vec2 here = flat(worldPose(p, boats).position);
            const auto item = std::ranges::find(m_state.items, in.target, &ItemState::id);
            switch (what->kind) {
            case Interaction::Kind::PutDown: drop(id, p, boats, sim); break;
            case Interaction::Kind::Place: // where there is no room, a chest is simply let go of
                if (!place(id, p, in.turn, boats) && !itemTypes()[p.carrying - 1u].furniture()) drop(id, p, boats, sim);
                break;
            case Interaction::Kind::Rack: // to choose another: see Order
                p.rod = 0;
                if (const auto slot = p.pack.find(Tool::Rod)) p.pack.slots[*slot] = 0;
                m_rods.erase(id);
                break;
            case Interaction::Kind::Shelve: shelve(id, p); break;
            case Interaction::Kind::Stow: stowFish(id, p, in.target); break;
            case Interaction::Kind::Gather: gather(id, p, in.target, sim); break;
            case Interaction::Kind::Salvage: salvage(id, p, in.target, sim); break;
            case Interaction::Kind::OpenChest:
            case Interaction::Kind::JobBoard:
            case Interaction::Kind::CrewBoard:
            case Interaction::Kind::Manifest:
            case Interaction::Kind::Plans:
            case Interaction::Kind::Office:
            case Interaction::Kind::StockBoard:
            case Interaction::Kind::Yard:
            case Interaction::Kind::Sow:
            case Interaction::Kind::Harvest:
            case Interaction::Kind::TakeFrom:
            case Interaction::Kind::Beast:
            case Interaction::Kind::Tend:
            case Interaction::Kind::Pen:
            case Interaction::Kind::Feed:
            case Interaction::Kind::Pet:
            case Interaction::Kind::CallPet:
            case Interaction::Kind::Hand:
            case Interaction::Kind::Settler:
            case Interaction::Kind::Craft:
            case Interaction::Kind::Cook:
            case Interaction::Kind::Browse:
            case Interaction::Kind::Chart: break; // see Order
            case Interaction::Kind::Use:
            case Interaction::Kind::Talk:
            case Interaction::Kind::Give: break; // see above
            case Interaction::Kind::Load:
                if (const auto held = std::ranges::find(m_state.items, id, &ItemState::holder); held != m_state.items.end() && item != m_state.items.end() && item->spec().wagon && item->load.size() < item->spec().wagon->holds) {
                    item->load.push_back({held->type, held->worth});
                    m_state.items.erase(held);
                    p.carrying = 0;
                }
                break;
            case Interaction::Kind::LoadUp:
                if (const auto wagon = std::ranges::find(m_state.items, id, &ItemState::holder); wagon != m_state.items.end()) {
                    std::vector<uint16_t> taken;
                    for (const ItemState* i : aroundWagon(*wagon, m_state.items))
                        if (wagon->load.size() < wagon->spec().wagon->holds) wagon->load.push_back({i->type, i->worth}), taken.push_back(i->id);
                    std::erase_if(m_state.items, [&](const ItemState& i) { return std::ranges::contains(taken, i.id); });
                    tell(EventKind::WagonLoaded, id, static_cast<uint16_t>(taken.size()));
                }
                break;
            case Interaction::Kind::PickUp:
                if (item == m_state.items.end()) {
                    takeUp(id, p, in.target, boats);
                    break;
                }
                if (item->spec().packed()) {
                    if (item->spec().gear == Tool::Weapon) ownWeapon(item->spec().kind);
                    if (pocket(id, p, item->type)) m_state.items.erase(item);
                    break;
                }
                item->holder = id, item->follows = 0;
                p.carrying = static_cast<uint8_t>(item->type + 1);
                p.tool = Tool::Hands;
                break;
            case Interaction::Kind::Read:
                sendForMap(0, id, here, true, item->id);
                break;
            case Interaction::Kind::AskForMap: sendForMap(m_rng.chance(0.3f) ? 2 : 1, id, here, false, 0); break;
            case Interaction::Kind::Deliver: {
                const auto parcel = std::ranges::find(m_state.items, id, &ItemState::holder);
                const auto job = parcel != m_state.items.end() ? std::ranges::find(m_state.deliveries, parcel->worth, &Delivery::id) : m_state.deliveries.end();
                if (job == m_state.deliveries.end()) break;
                const double now = sim.sea->time();
                const uint16_t pay = payment(*job, now);
                m_state.gold += pay;
                tell(now > job->due ? EventKind::DeliveredLate : EventKind::Delivered, id, pay);
                const int trust = now > job->due ? kPointsLate : itemTypes()[job->type].special ? kPointsSpecial : kPointsDelivery;
                if (const auto island = sim.world->islandInCell(job->cellX, job->cellZ)) please(*island, std::max(trust * job->condition / 100, 1), id, sim);
                m_state.deliveries.erase(job);
                m_state.items.erase(parcel);
                p.carrying = 0;
                break;
            }
            case Interaction::Kind::Sell:
                if (p.carrying && itemTypes()[p.carrying - 1u].wagon) { // all the goods in it
                    const auto island = sim.world->nearestIsland(here, 100.0f);
                    const auto wagon = std::ranges::find(m_state.items, id, &ItemState::holder);
                    if (!island || wagon == m_state.items.end()) break;
                    const uint16_t price = loadOffer(*wagon, sim, *island, m_state.gluts, m_state.standings);
                    bool foreign = false;
                    unloadWagon(id, [&](const Loaded& l) {
                        if (!l.spec().goods()) return false;
                        press(*island, l.type, -1);
                        foreign = foreign || !madeHere(*sim.world, *island, l.type);
                        return true;
                    });
                    m_state.gold += price;
                    tell(EventKind::SoldGoods, id, price);
                    if (foreign) please(*island, kPointsSale, id, sim);
                    break;
                }
                if (const auto goods = std::ranges::find(m_state.items, id, &ItemState::holder); goods != m_state.items.end() && goods->spec().goods()) {
                    const auto island = sim.world->nearestIsland(here, 100.0f);
                    if (!island) break;
                    const uint16_t price = quote(*sim.world, *island, goods->type, sim.sea->time(), m_state.gluts, m_state.standings).sell;
                    m_state.gold += price;
                    press(*island, goods->type, -1);
                    tell(EventKind::SoldGoods, id, price);
                    if (!madeHere(*sim.world, *island, goods->type)) please(*island, kPointsSale, id, sim);
                    m_state.items.erase(goods);
                    p.carrying = 0;
                    break;
                }
                if (const auto fish = std::ranges::find(m_state.items, id, &ItemState::holder); fish != m_state.items.end() && fish->spec().isFish()) {
                    const auto island = sim.world->nearestIsland(here, 100.0f);
                    if (!island) break;
                    const uint16_t price = fishOffer(*fish, *island, m_state.gluts, m_state.standings);
                    m_state.gold += price;
                    press(*island, fish->type, -1);
                    tell(EventKind::SoldFish, id, price);
                    m_state.items.erase(fish);
                    p.carrying = 0;
                    break;
                }
                for (auto it = m_state.items.begin(); it != m_state.items.end(); ++it)
                    if (it->holder == id) {
                        const uint16_t price = salePrice(*it);
                        m_state.gold += price;
                        tell(EventKind::Sold, id, price);
                        m_state.items.erase(it);
                        break;
                    }
                p.carrying = 0;
                break;
            }
        }
    }
    sweep(id, p, hands, pressed, sim);
    if (p.acting && p.tool == Tool::Shovel && !p.boat) {
        hands.dig += kPlayerStep;
        if (hands.dig >= kDigSeconds) {
            hands.dig = 0.0f;
            strike(id, p, sim);
        }
    } else {
        hands.dig = 0.0f;
    }
}

void Adventure::strike(uint8_t id, const PlayerState& p, const SimulationWorld& sim) {
    const glm::vec2 at = flat(p.position + ahead(p.yaw) * 1.0f);
    const float ground = sim.world->height(at);
    if (std::abs(ground - p.position.y) > 0.9f || ground < 0.15f) return; // on planks, or under water
    auto hole = std::ranges::find_if(m_state.holes, [&](const Hole& h) { return glm::length(flat(h.position) - at) < 1.4f; });
    if (hole == m_state.holes.end()) {
        m_state.holes.push_back({{at.x, ground, at.y}, 0});
        keepLast(m_state.holes, kMaxHoles);
        hole = m_state.holes.end() - 1;
    }
    if (hole->depth > kDigStrokes) return;
    ++hole->depth;
    if (hole->depth < kDigStrokes) return;
    const auto hunt = std::ranges::find_if(m_state.hunts, [&](const Hunt& h) { return glm::length(h.spot - flat(hole->position)) < kDigReach; });
    if (hunt == m_state.hunts.end()) {
        if (hole->depth == kDigStrokes) tell(EventKind::NothingHere, id);
        hole->depth = kDigStrokes + 1;
        return;
    }
    const Tier& tier = kTiers[hunt->tier % kTiers.size()];
    if (ItemState* chest = spawn(itemType(tier.chest), hole->position + glm::vec3(0.0f, 0.15f, 0.0f), 0, static_cast<uint16_t>(m_rng.rangeInt(tier.least, tier.most)))) {
        const glm::vec3 to = p.position - hole->position;
        chest->velocity = glm::vec3(0.5f * to.x, 3.6f, 0.5f * to.z);
        chest->yaw = p.yaw + glm::pi<float>();
    }
    hole->depth = kDigStrokes + 1;
    tell(EventKind::TreasureFound, id, hunt->tier);
    m_luck.push_back({id, hunt->tier, true});
    m_state.hunts.erase(hunt);
}

void Adventure::salvage(uint8_t id, PlayerState& p, uint16_t target, SimulationWorld& sim) {
    const auto layout = seabedAround(p.position, sim);
    const SunkenSite* site = layout ? chestBelow(sim, *layout, p.position) : nullptr;
    if (!site || (site->key & 0x7fffu) != target || p.carrying) return;
    const Tier& tier = kTiers[site->tier % kTiers.size()];
    ItemState* chest = spawn(itemType(tier.chest), site->chest(), 0, static_cast<uint16_t>(m_rng.rangeInt(tier.least, tier.most)));
    if (!chest) return;
    chest->holder = id;
    p.carrying = static_cast<uint8_t>(chest->type + 1);
    p.tool = Tool::Hands;
    m_forage.salvaged.push_back(site->key);
    keepLast(m_forage.salvaged, kMaxSalvaged);
    ++m_forage.revision;
    showPicked(sim);
    tell(EventKind::Salvaged, id, site->tier);
    std::erase_if(m_state.hunts, [&](const Hunt& h) { return glm::length(h.spot - flat(site->chest())) < 1.0f; });
}

// Open, level ground that somebody can stand on and dig in.
Adventure::Search Adventure::treasureSpot(const Island& island, SimulationWorld& sim, Rng& rng, bool wait, glm::vec2& spot) const {
    const auto layout = wait ? sim.colliders->layout(island) : sim.colliders->layoutSoon(island);
    if (!layout) return Search::Loading;
    for (int attempt = 0; attempt < 300; ++attempt) {
        const float r = 1.1f * island.radius * std::sqrt(rng.uniform()), a = rng.range(0.0f, glm::two_pi<float>());
        const glm::vec2 p = island.center + glm::vec2(std::cos(a), std::sin(a)) * r;
        const float h = sim.world->height(island, p);
        if (h < 1.3f || h > 24.0f || sim.world->normal(island, p).y < 0.94f || (attempt < 200 && sim.world->forest(island, p) > 0.55f)) continue;
        if (std::ranges::any_of(layout->clearings, [&](const glm::vec3& c) { return glm::length(glm::vec2(c) - p) < c.z + 2.0f; })) continue;
        if (!sim.colliders->prefetch(p, wait)) return Search::Loading;
        std::vector<Solid> solids;
        sim.colliders->gather(p, 1.6f, solids);
        if (!solids.empty()) continue;
        spot = p;
        return Search::Found;
    }
    return Search::Nothing;
}

bool Adventure::giveMap(uint8_t tier, uint8_t player, glm::vec2 from, SimulationWorld& sim, bool here) {
    return seekMap({.kind = Errand::Kind::Map, .from = from, .tier = tier, .player = player, .here = here, .rng = Rng(m_rng.next())}, sim, true) == Search::Found;
}

void Adventure::sendForMap(uint8_t tier, uint8_t player, glm::vec2 from, bool here, uint16_t opened) {
    if (std::ranges::any_of(m_errands, [&](const Errand& e) { return e.kind == Errand::Kind::Map && (e.player == player || (opened && e.opened == opened)); })) return; // on its way
    m_errands.push_back({.kind = Errand::Kind::Map, .from = from, .tier = tier, .player = player, .here = here, .opened = opened, .rng = Rng(m_rng.next())});
}

void Adventure::runErrands(SimulationWorld& sim) {
    std::erase_if(m_errands, [&](const Errand& e) {
        if (e.kind == Errand::Kind::Bottle) return washUpBottle(e, sim) != Search::Loading;
        const Search result = seekMap(e, sim, false);
        if (result == Search::Found && e.opened) std::erase_if(m_state.items, [&](const ItemState& i) { return i.id == e.opened; });
        return result != Search::Loading;
    });
}

Adventure::Search Adventure::seekMap(const Errand& e, SimulationWorld& sim, bool wait) {
    if (m_state.hunts.size() >= kMaxHunts) {
        tell(EventKind::TooManyMaps, e.player);
        return Search::Nothing;
    }
    Rng rng = e.rng;
    std::vector<Island> islands;
    sim.world->islandsInBox(e.from - 3600.0f, e.from + 3600.0f, islands);
    auto distance = [&](const Island& i) { return std::max(glm::length(i.center - e.from) - i.radius, 0.0f); };
    std::erase_if(islands, [&](const Island& i) {
        return std::abs(i.cellX) > 30000 || std::abs(i.cellZ) > 30000 || std::ranges::any_of(m_state.hunts, [&](const Hunt& h) { return h.cellX == i.cellX && h.cellZ == i.cellZ; }) ||
               (!e.here && distance(i) < 150.0f);
    });
    std::ranges::sort(islands, {}, distance);
    // Bottles tell of the island they wash up on; seafarers hide things close by, captains further off.
    const size_t first = e.here ? 0 : std::min<size_t>(e.tier >= 2 ? 3 : 0, islands.size() / 2), range = e.here ? 1 : 3;
    if (!e.here && first < islands.size()) std::swap(islands[first], islands[std::min(first + static_cast<size_t>(rng.rangeInt(0, static_cast<int>(range) - 1)), islands.size() - 1)]);
    for (size_t i = first; i < std::min(first + 6, islands.size()); ++i) {
        glm::vec2 spot{0.0f};
        uint8_t tier = e.tier;
        Search found = Search::Nothing;
        if (Rng dice(hashCombine(m_nextHunt, islands[i].seed)); !e.here && dice.chance(0.35f)) { // some lies at the bottom of the sea
            const auto layout = wait ? sim.colliders->layout(islands[i]) : sim.colliders->layoutSoon(islands[i]);
            if (!layout) return Search::Loading;
            for (const SunkenSite& site : layout->sunken)
                if (!std::ranges::contains(m_forage.salvaged, site.key)) spot = flat(site.chest()), tier = site.tier, found = Search::Found;
        }
        if (found != Search::Found) found = treasureSpot(islands[i], sim, rng, wait, spot);
        if (found == Search::Loading) return found;
        if (found == Search::Nothing) continue;
        const uint16_t id = m_nextHunt++;
        m_state.hunts.push_back({id, static_cast<int16_t>(islands[i].cellX), static_cast<int16_t>(islands[i].cellZ), spot, tier});
        m_chart.learn(islands[i], Known::Heard);
        tell(e.here ? EventKind::MapInBottle : EventKind::MapFromTrader, e.player, id);
        return Search::Found;
    }
    tell(EventKind::NoMapsLeft, e.player);
    return Search::Nothing;
}

// Every island people come near has a message in a bottle, on the beach on their side.
Adventure::Search Adventure::washUpBottle(const Errand& e, SimulationWorld& sim) {
    Rng rng = e.rng;
    const Island& island = e.island;
    const glm::vec2 to = e.from - island.center;
    const float base = std::atan2(to.y, to.x);
    for (int attempt = 0; attempt < 24; ++attempt) {
        const float a = base + (rng.chance(0.5f) ? 1.0f : -1.0f) * rng.range(0.2f, 0.75f);
        const glm::vec2 out{std::cos(a), std::sin(a)};
        float r = 1.7f * island.radius;
        while (r > 0.0f && sim.world->height(island, island.center + out * r) < 1.35f) r -= 1.0f;
        const glm::vec2 p = island.center + out * r;
        if (r <= 0.0f || sim.world->normal(island, p).y < 0.93f) continue;
        if (!sim.colliders->prefetch(p)) return Search::Loading;
        std::vector<Solid> solids;
        sim.colliders->gather(p, 1.0f, solids);
        if (!solids.empty()) continue;
        spawn(itemType("bottle"), {p.x, sim.world->height(p) + 0.02f, p.y});
        return Search::Found;
    }
    return Search::Nothing;
}

void Adventure::step(std::span<const Person> people, std::span<const BoatState> boats, SimulationWorld& sim, float dt) {
    sim.festivals = festivalsOf(m_state.standings);
    m_motions.clear();
    for (const BoatState& boat : boats) {
        const auto [it, fresh] = m_boats.try_emplace(boat.id);
        Before& b = it->second;
        if (fresh || glm::length(boat.position - b.position) > 5.0f) b = {boat.velocity, boat.spin, {}, {}, boat.position};
        const float ease = 1.0f - std::exp(-12.0f * dt);
        auto limited = [](glm::vec3 v, float most) { const float l = glm::length(v); return l > most ? v * (most / l) : v; };
        b.acceleration += (limited((boat.velocity - b.velocity) / dt, 14.0f) - b.acceleration) * ease;
        b.twist += (limited((boat.spin - b.spin) / dt, 2.0f) - b.twist) * ease;
        b.velocity = boat.velocity;
        b.spin = boat.spin;
        b.position = boat.position;
        m_motions.push_back({boat.id, b.acceleration, b.twist});
    }

    std::erase_if(m_state.sightings, [&](const Sighting& s) { return s.until < sim.sea->time(); });

    m_toes.clear();
    for (const Person& person : people) m_toes.push_back({person.id, person.state->boat, person.state->position});

    const ItemEnvironment env{boats, m_motions, *sim.sea, *sim.world, *sim.colliders};
    for (ItemState& item : m_state.items) {
        if (item.holder) {
            const auto who = std::ranges::find(people, item.holder, &Person::id);
            if (who != people.end()) { // follows them about
                item.boat = who->state->boat;
                item.position = item.spec().wagon ? wagonSpot(*who->state, *sim.sea, *sim.world) : arms(*who->state);
                item.velocity = who->state->velocity;
                item.yaw = who->state->yaw;
                continue;
            }
            item.holder = 0;
        }
        if (const BoatState* boat = item.boat ? findBoat(boats, item.boat) : nullptr; boat && boat->awash()) { // floats off
            changeFrame(item, 0, boats);
            item.position.y = std::max(item.position.y, sim.sea->height(flat(item.position)) - 0.2f);
        }
        if (item.spec().pet) {
            walkPet(item, people, boats, env, dt);
            if (item.boat && !findBoat(boats, item.boat)) continue;
        }
        if (!item.boat) { // the world only exists around people
            const glm::vec2 p = flat(item.position);
            if (std::ranges::none_of(people, [&](const Person& w) { return glm::length(flat(worldPose(*w.state, boats).position) - p) < 220.0f; })) continue;
            if (item.velocity != glm::vec3(0.0f) || item.position.y < 2.5f) sim.prefetch(item.position);
        }
        const glm::vec3 before = item.velocity;
        const uint16_t frame = item.boat;
        stepItem(item, env, dt);
        if (!item.spec().fragile || item.boat != frame) continue;
        const float knock = glm::length(item.velocity - before);
        const auto job = std::ranges::find(m_state.deliveries, item.worth, &Delivery::id);
        if (knock < 4.0f || job == m_state.deliveries.end()) continue; // setting it down is no harm
        job->condition = static_cast<uint8_t>(std::max(static_cast<int>(job->condition) - static_cast<int>(9.0f * (knock - 2.5f)), 10));
        tell(EventKind::Knocked, 0, job->condition);
    }
    separateItems(m_state.items);
    stepMusic(people, boats, sim, dt);
    stepFishing(people, boats, sim, dt);
    stepForaging(people, sim, dt);

    m_sinceCalm += dt;
    if (m_sinceCalm > 45.0f) { // markets recover
        m_sinceCalm = 0.0f;
        for (Glut& g : m_state.gluts) g.count = static_cast<int8_t>(g.count - (g.count > 0) + (g.count < 0));
        std::erase_if(m_state.gluts, [](const Glut& g) { return g.count == 0; });
    }
    m_sinceStep += dt;
    if (m_sinceStep > 0.1f) m_sinceStep = 0.0f, makeWay(people, boats, sim), runErrands(sim);
    m_sinceLook += dt;
    if (m_sinceLook > 1.0f) {
        m_sinceLook = 0.0f;
        lookAfterDeliveries(people);
        celebrate(people, boats, sim);
        keepChart(people, boats, sim);
        for (const Person& person : people) {
            const glm::vec2 p = flat(worldPose(*person.state, boats).position);
            const auto island = sim.world->nearestIsland(p, 250.0f);
            if (island && m_visited.insert(island->id()).second)
                m_errands.push_back({.kind = Errand::Kind::Bottle, .island = *island, .from = p, .rng = Rng(m_rng.next())});
        }
    }
}

} // namespace ocean
