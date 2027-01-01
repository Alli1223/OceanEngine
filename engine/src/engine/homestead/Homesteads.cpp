#include "engine/homestead/Homesteads.hpp"

#include "engine/homestead/HarbourPlan.hpp"
#include "engine/homestead/Office.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <set>

namespace ocean {

namespace {
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
constexpr double kNever = 1e300;
constexpr size_t kMostTiles = 400;
constexpr float kLongestStride = 240.0f; // seconds a yard may catch up at once
} // namespace

// --- Trees and rocks

std::optional<Felled> workInReach(const PlayerState& p, const SimulationWorld& sim) {
    if (p.boat || p.carrying || p.use || p.station >= 0 || p.mode != PlayerMode::Walk || !chops(p.tool)) return std::nullopt;
    std::vector<Felled> near;
    sim.colliders->gatherRaw(flat(p.position), 7.0f, near);
    const auto gone = sim.world->edits().felled();
    const Raw wanted = p.tool == Tool::Axe ? Raw::Timber : Raw::Stone;
    const glm::vec2 look{std::sin(p.yaw), std::cos(p.yaw)};
    std::optional<Felled> best;
    float least = 1e9f;
    for (const Felled& f : near) {
        if (rawOf(f.kind) != wanted || gone->contains(f.key())) continue;
        const glm::vec2 to = f.at - flat(p.position);
        const float centre = glm::length(to), far = std::max(centre - (wanted == Raw::Stone ? 0.9f * f.scale : 0.35f * f.scale), 0.0f);
        const float aim = centre > 0.05f ? glm::dot(to / centre, look) : 1.0f;
        if (far > kChopReach || aim < (centre < 1.2f ? 0.2f : 0.62f)) continue;
        if (const float score = far + 1.8f * (1.0f - aim); score < least) least = score, best = f;
    }
    return best;
}
int blowsFor(const Felled& f) { return rawOf(f.kind) == Raw::Stone ? std::clamp(static_cast<int>(std::lround(3.0f + 2.0f * f.scale)), 4, 9) : std::clamp(static_cast<int>(std::lround(2.0f + 3.0f * f.scale)), 3, 8); }
int yieldOf(const Felled& f) { return f.scale > 1.05f ? 3 : f.scale > 0.6f ? 2 : 1; }

void Homesteads::fell(const Felled& what, bool forGood) {
    if (std::ranges::any_of(m_felled, [&](const FelledTree& t) { return t.what.key() == what.key(); })) return;
    if (m_felled.size() >= kMaxFelled) { // what was felled first is back a little early
        const auto oldest = std::ranges::min_element(m_felled, {}, &FelledTree::back);
        if (oldest->back >= kNever) return;
        m_felled.erase(oldest);
    }
    m_felled.push_back({what, forGood ? kNever : m_sim->sea->time() + kGrowsAgain});
    std::vector<Felled> all;
    for (const FelledTree& t : m_felled) all.push_back(t.what);
    m_sim->world->edits().setFelled(all);
    ++m_felledRevision;
}

int Homesteads::uproot(const Felled& what) {
    if (const Homestead* land = homesteadNear(m_lands, *m_sim->world, what.at)) {
        Homestead& h = *at(land->cellX, land->cellZ);
        const auto planted = std::ranges::find_if(h.pieces, [&](const Built& p) { return !p.spec().fixed && glm::length(flat(p.position) - what.at) < 0.05f; });
        if (planted != h.pieces.end()) { // by themselves
            h.pieces.erase(planted);
            changed(h, true);
            return 1;
        }
        fell(what, true);
    } else fell(what, false);
    return yieldOf(what);
}

void Homesteads::water(uint8_t id, PlayerState& p, float dt) {
    Pour& pour = m_pours[id];
    Homestead* h = p.acting && p.tool == Tool::WateringCan && !p.carrying && !p.use ? landOf(p) : nullptr;
    if (!h) return void(pour = {});
    if (p.canful < kCanful && waterInReach(*h, p.position, p.yaw)) {
        if (pour.piece) pour = {};
        if ((pour.seconds += dt) >= kFillSeconds) p.canful = kCanful, pour = {0, -1e9f}; // nothing more until they let go
        return;
    }
    if (pour.seconds < 0.0f) return;
    const Built* field = p.canful ? fieldInReach(*h, p.position, p.yaw) : nullptr;
    const double now = m_sim->sea->time();
    const auto plot = field ? std::ranges::find(h->plots, field->id, &Plot::piece) : h->plots.end();
    if (plot == h->plots.end() || plot->ripeAt(now) || plot->wetAt(now) > 0.85f * kWetSeconds) return void(pour = {});
    if (pour.piece != field->id) pour = {field->id, 0.0f};
    if ((pour.seconds += dt) < kPourSeconds) return;
    pour = {};
    --p.canful;
    plot->settle(now), plot->wet = kWetSeconds;
    changed(*h);
}

void Homesteads::work(uint8_t id, PlayerState& p, std::span<const BoatState>, float dt) {
    if (!m_sim) return;
    water(id, p, dt);
    float& stroke = m_strokes[id];
    if (!p.acting || !chops(p.tool) || p.boat) {
        stroke = 0.0f;
        return;
    }
    const float before = stroke;
    stroke += dt;
    if (before < kChopLands && stroke >= kChopLands)
        if (const auto hit = workInReach(p, *m_sim)) {
            Blows& b = m_blows[hit->key()];
            b.last = m_sim->sea->time();
            if (++b.count >= blowsFor(*hit)) {
                m_blows.erase(hit->key());
                const bool stone = rawOf(hit->kind) == Raw::Stone;
                const int count = uproot(*hit);
                Rng rng(hit->key());
                for (int i = 0; i < count; ++i) {
                    const float a = p.yaw + 1.2f * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)) + rng.range(-0.2f, 0.2f);
                    const glm::vec2 at = hit->at + (stone ? 0.8f : 1.1f) * glm::vec2(std::sin(a), std::cos(a));
                    if (ItemState* item = m_adventure.spawn(itemType(stone ? "stone" : "timber"), {at.x, m_sim->world->height(at) + 0.7f, at.y})) item->yaw = rng.range(-3.0f, 3.0f);
                }
                if (stone && rng.chance(hit->kind == PropKind::Basalt ? 0.45f : 0.12f)) // a vein
                    m_adventure.spawn(itemType("iron"), {hit->at.x, m_sim->world->height(hit->at) + 0.9f, hit->at.y});
                m_adventure.announce(stone ? EventKind::RockBroken : EventKind::TreeFelled, static_cast<uint16_t>(count), id);
            }
        }
    if (stroke >= kChopSeconds) stroke -= kChopSeconds;
}

// --- State

void Homesteads::attach(SimulationWorld& sim) {
    m_sim = &sim;
    m_lands.clear(), m_yards.clear(), m_felled.clear(), m_tiles.clear(), m_blows.clear(), m_strokes.clear(), m_pours.clear(), m_folk.clear(), m_pushers.clear();
    ++m_felledRevision;
}

std::vector<std::pair<WorldEdits::TileKey, WorldEdits::Tile>> Homesteads::landSave() const {
    std::vector<std::pair<WorldEdits::TileKey, WorldEdits::Tile>> all;
    for (const Tile& t : m_tiles) all.emplace_back(t.key, m_sim->world->edits().tile(t.key));
    return all;
}

void Homesteads::restore(const HomesteadSave& save) {
    m_lands = save.lands, m_folk.clear(), m_felled = save.felled, m_nextPiece = save.nextPiece;
    for (const auto& [key, tile] : save.land) m_sim->world->edits().setTile(key, tile), m_tiles.push_back({key, ++m_revision});
    std::vector<Felled> all;
    for (const FelledTree& t : m_felled) all.push_back(t.what);
    m_sim->world->edits().setFelled(all);
    ++m_felledRevision;
    for (Homestead& h : m_lands) {
        for (Settler& s : h.settlers) s.revision = ++m_revision, s.now.start = m_sim->sea->time();
        h.revision = h.built = ++m_revision, rebuild(h);
    }
}

Homestead* Homesteads::at(int cellX, int cellZ) {
    const auto it = std::ranges::find_if(m_lands, [&](const Homestead& h) { return h.cellX == cellX && h.cellZ == cellZ; });
    return it == m_lands.end() ? nullptr : &*it;
}
Homestead* Homesteads::landOf(const PlayerState& p) {
    const Homestead* h = p.boat ? nullptr : homesteadNear(m_lands, *m_sim->world, flat(p.position));
    return h ? at(h->cellX, h->cellZ) : nullptr;
}

void Homesteads::changed(Homestead& h, bool pieces) {
    h.revision = ++m_revision;
    if (pieces) {
        h.built = h.revision;
        std::erase_if(h.plots, [&](const Plot& p) { return !h.find(p.piece); });
        for (const Beast& b : h.beasts) // somebody else has room for them
            if (!h.find(b.pen)) m_adventure.earn(worthOf(b, m_sim->sea->time()));
        std::erase_if(h.beasts, [&](const Beast& b) { return !h.find(b.pen); });
        std::erase_if(h.sown, [&](const auto& s) { return !h.find(s.first); });
        for (const Job& j : h.jobs)
            if (j.begun && !h.find(j.piece))
                for (const Material& m : j.spec().takes) addStock(h, m.type(), m.count);
        std::erase_if(h.jobs, [&](const Job& j) { return !h.find(j.piece); });
        rebuild(h);
    }
    m_sim->homesteads = m_lands;
}

void Homesteads::rebuild(Homestead& h) {
    const auto island = m_sim->world->islandInCell(h.cellX, h.cellZ);
    if (!island) return;
    Yard& y = yard(h);
    auto layout = layoutOf(h, *m_sim->world, *island);
    y.deep = !layout->berths.empty();
    y.changed = false;
    ++y.version;
    m_sim->world->edits().setBuilt(island->id(), island->center, island->radius, std::move(layout));
    m_sim->homesteads = m_lands;
}

void Homesteads::move(const std::vector<std::array<int, 3>>& points, Homestead* on) {
    if (points.empty()) return;
    std::set<WorldEdits::TileKey> touched;
    for (const auto& p : points) touched.insert(WorldEdits::tileOf(p[0], p[1]));
    size_t fresh = 0;
    for (const auto& key : touched) fresh += std::ranges::none_of(m_tiles, [&](const Tile& t) { return t.key == key; });
    if (m_tiles.size() + fresh > kMostTiles) return;
    m_sim->world->edits().setPoints(points);
    for (const auto& key : touched) {
        const auto it = std::ranges::find(m_tiles, key, &Tile::key);
        if (it == m_tiles.end()) m_tiles.push_back({key, ++m_revision});
        else it->revision = ++m_revision;
    }
    if (on) yard(*on).changed = true, yard(*on).at = m_sim->sea->time() + 1.0;
}

// --- Orders

const Homestead* Homesteads::settle(const Island& island, glm::vec2 where, float yaw) {
    Homestead h{.cellX = static_cast<int16_t>(island.cellX), .cellZ = static_cast<int16_t>(island.cellZ)};
    h.stock = firstStock();
    // All of it at one height, so that nobody trips over a step with a crate in their arms
    std::vector<Built> first = firstPieces(where, yaw);
    float height = 0.0f;
    for (const Built& p : first) height += levelFor(*m_sim->world, p.spec(), p.site()) / static_cast<float>(first.size());
    for (Built& p : first) {
        p.position.y = height;
        move(levelPoints(h, *m_sim->world, p.spec(), p.site(), height), nullptr);
    }
    h.pieces = std::move(first);
    m_lands.push_back(std::move(h));
    changed(m_lands.back(), true);
    return &m_lands.back();
}

bool Homesteads::shipAt(const Homestead& h, const Built& pier, std::span<const BoatState> boats) const {
    if (pier.spec().footing != Footing::Deck) return false;
    for (const BoatState& b : boats) {
        if (glm::length(flat(b.position) - flat(pier.position)) > boatModel(b.type).halfLength + 30.0f) continue;
        if (isTrader(b.id) ? b.trading.cellX == h.cellX && b.trading.cellZ == h.cellZ && b.trading.task != TradeTask::Sailing : linesTied(b) > 0) return true;
    }
    return false;
}

Obstacle Homesteads::build(Homestead& h, const Island& island, const Buildable& b, uint16_t kind, Site s, float floor, bool pay) {
    if (b.fixed) return Obstacle::Fixed;
    if (b.plan) return buildHarbour(h, island, b, s, pay);
    s = settled(h, *m_sim->world, b, s, floor);
    if (const Obstacle o = roomFor(h, *m_sim->world, island, b, s); o != Obstacle::None) return o;
    if (pay) {
        if (const Obstacle o = affordable(h, m_adventure.state().gold, b); o != Obstacle::None) return o;
        const uint8_t own = b.furniture() ? itemType(kPieces[static_cast<size_t>(b.piece)].id) : uint8_t{0};
        if (b.furniture() && h.stocked(own)) addStock(h, own, -1);
        else {
            for (const Material& m : b.cost) addStock(h, m.type(), -m.count);
            m_adventure.pay(b.gold);
        }
    }
    if (b.footing == Footing::Level) move(levelPoints(h, *m_sim->world, b, s, s.position.y), &h);
    while (h.find(m_nextPiece) || m_nextPiece < 100) ++m_nextPiece;
    h.pieces.push_back({m_nextPiece++, kind, s.position, s.yaw});
    changed(h, true);
    return Obstacle::None;
}

Obstacle Homesteads::buildHarbour(Homestead& h, const Island& island, const Buildable& b, const Site& s, bool pay) {
    const PlannedHarbour all = plannedHarbour(h, *m_sim->world, island, *b.plan, s);
    if (all.obstacle != Obstacle::None) return all.obstacle;
    if (pay) {
        if (const Obstacle o = affordable(h, m_adventure.state().gold, all.price); o != Obstacle::None) return o;
        for (const Material& m : all.price.materials) addStock(h, m.type(), -m.count);
        m_adventure.pay(all.price.gold);
    }
    move(basinPoints(h, *m_sim->world, *b.plan, all.site), &h);
    for (Built p : all.parts) {
        while (h.find(m_nextPiece) || m_nextPiece < 100) ++m_nextPiece;
        p.id = m_nextPiece++;
        h.pieces.push_back(p);
    }
    changed(h, true);
    return Obstacle::None;
}

void Homesteads::giveBack(Homestead& h, const Built& piece) {
    const Buildable& b = piece.spec();
    if (b.furniture()) return addStock(h, itemType(kPieces[static_cast<size_t>(b.piece)].id), 1); // the piece itself, for another place
    for (const Material& m : b.cost) addStock(h, m.type(), m.count);
    m_adventure.earn(b.gold);
}

Obstacle Homesteads::rebuildOffice(Homestead& h, const Island& island, const Office& to, bool pay) {
    if (h.pieces.front().kind == to.kind) return Obstacle::None;
    const Rebuilding r = rebuilding(h, *m_sim->world, island, to);
    if (r.obstacle != Obstacle::None) return r.obstacle;
    if (pay) {
        if (const Obstacle o = affordable(h, m_adventure.state().gold, r.price); o != Obstacle::None) return o;
        for (const Material& m : r.price.materials) addStock(h, m.type(), -m.count);
        m_adventure.pay(r.price.gold);
    }
    for (const uint16_t id : r.away)
        if (const Built* p = h.find(id)) {
            const Built gone = *p;
            std::erase_if(h.pieces, [&](const Built& o) { return o.id == id; });
            yard(h).grown.erase(id);
            giveBack(h, gone);
        }
    Built& office = h.pieces.front();
    office.kind = to.kind, office.position = r.site.position;
    if (r.moves) {
        Homestead without = h;
        without.pieces.erase(without.pieces.begin());
        move(levelPoints(without, *m_sim->world, office.spec(), office.site(), office.position.y), &h);
        m_rehoused.push_back({{h.cellX, h.cellZ}});
    }
    changed(h, true);
    return Obstacle::None;
}

bool Homesteads::obey(uint8_t id, PlayerState& p, const PlayerInput& in, std::span<const BoatState> boats) {
    const auto what = static_cast<Order>(in.target >> 8);
    const auto which = static_cast<uint8_t>(in.target & 0xff);
    if ((what < Order::ClaimIsland || what > Order::Harvest) && what != Order::BuyWagon && what != Order::RebuildOffice && (what < Order::Craft || what > Order::SellBeast)) return false;
    if (p.boat || !m_sim) return true;
    const WorldGenerator& world = *m_sim->world;
    const auto refuse = [&](Obstacle o) { m_adventure.announce(EventKind::CannotBuild, static_cast<uint16_t>(o), id); };

    if (what == Order::ClaimIsland) {
        const auto island = world.nearestIsland(flat(p.position), 40.0f);
        if (!island || !claimable(world, *island) || at(island->cellX, island->cellZ) || glm::length(in.mark - flat(p.position)) > 40.0f) return true;
        if (m_lands.size() >= kMaxHomesteads) return m_adventure.announce(EventKind::TooMuchLand, 0, id), true;
        if (const Obstacle o = roomToSettle(world, *island, in.mark, in.angle); o != Obstacle::None) return refuse(o), true;
        if (!m_adventure.pay(claimPrice(*island))) return m_adventure.announce(EventKind::CannotAfford, 0, id), true;
        settle(*island, in.mark, in.angle);
        m_adventure.announce(EventKind::IslandClaimed, 0, id);
        return true;
    }

    Homestead* h = landOf(p);
    if (!h || h->pieces.size() < 3) return true;
    const auto island = world.islandInCell(h->cellX, h->cellZ);
    if (!island) return true;
    const bool atPlans = glm::length(flat(p.position) - flat(planTable(h->pieces[0]))) < kOfficeReach;
    const bool atYard = glm::length(flat(p.position) - flat(h->pieces[1].position)) < kYardReach || glm::length(flat(p.position) - flat(h->pieces[2].position)) < kStockBoardReach + 1.5f;
    if (what >= Order::Tend && what <= Order::SellBeast) return herd(id, p, in, *h);
    if (what >= Order::Craft && what <= Order::SendAway) return sheet(id, p, in, boats, *h);
    switch (what) {
    case Order::Build:
        if (!atPlans || in.extra >= buildables().size()) return true;
        if (const Obstacle o = build(*h, *island, buildables()[in.extra], in.extra, {{in.mark.x, 0.0f, in.mark.y}, in.angle}, in.height, true); o != Obstacle::None) refuse(o);
        return true;
    case Order::RebuildOffice: {
        if (!atPlans || which >= offices().size()) return true;
        if (const Obstacle o = rebuildOffice(*h, *island, offices()[which], true); o != Obstacle::None) return refuse(o), true;
        m_adventure.announce(EventKind::OfficeRebuilt, which, id);
        return true;
    }
    case Order::BuyWagon: { // it waits in front of the yard
        if (!atPlans || which >= itemTypes().size() || !itemTypes()[which].wagon) return true;
        const uint32_t price = itemTypes()[which].wagon->price;
        if (!m_adventure.pay(price)) return m_adventure.announce(EventKind::CannotAfford, 0, id), true;
        const Built& yard = h->pieces[1];
        const float c = std::cos(yard.yaw), n = std::sin(yard.yaw);
        glm::vec2 at{0.0f};
        for (const float x : {0.0f, 2.2f, -2.2f, 4.4f, -4.4f, 1.1f}) { // beside the others there
            const float z = yard.spec().half.y + 1.9f;
            at = flat(yard.position) + glm::vec2(c * x + n * z, -n * x + c * z);
            if (std::ranges::none_of(m_adventure.state().items, [&](const ItemState& i) { return !i.boat && glm::length(flat(i.position) - at) < 1.7f; })) break;
        }
        ItemState* wagon = m_adventure.spawn(which, {at.x, world.height(at) + 0.1f, at.y});
        if (!wagon) return m_adventure.earn(price), true;
        wagon->yaw = yard.yaw;
        m_adventure.announce(EventKind::WagonBought, which, id);
        return true;
    }
    case Order::MovePiece:
    case Order::TakeDown: {
        const Built* piece = h->find(in.extra);
        if (!atPlans || !piece) return true;
        const Built old = *piece;
        const Buildable& b = old.spec();
        if (b.fixed) return refuse(Obstacle::Fixed), true;
        if (shipAt(*h, old, boats)) return refuse(Obstacle::ShipThere), true;
        // What stands in a house, or on a pier, goes where it goes
        std::vector<uint16_t> with;
        for (const Built& o : h->pieces)
            if (o.id != old.id && standsOn(o, old)) with.push_back(o.id);
        const auto along = [&](const Built& o) { return o.id == old.id || std::ranges::contains(with, o.id); };
        if (what == Order::TakeDown) {
            for (const Built& o : h->pieces) {
                if (!std::ranges::contains(with, o.id)) continue;
                giveBack(*h, o);
            }
            std::erase_if(h->pieces, along);
            yard(*h).grown.erase(old.id);
            giveBack(*h, old);
            return changed(*h, true), true;
        }
        Homestead without = *h; // it does not stand in its own way
        std::erase_if(without.pieces, along);
        const Site s = settled(without, world, b, {{in.mark.x, 0.0f, in.mark.y}, in.angle}, in.height);
        if (const Obstacle o = roomFor(without, world, *island, b, s); o != Obstacle::None) return refuse(o), true;
        if (b.footing == Footing::Level) move(levelPoints(without, world, b, s, s.position.y), h);
        for (Built& o : h->pieces)
            if (along(o)) {
                const float by = s.yaw - old.yaw, c = std::cos(by), n = std::sin(by);
                const glm::vec3 d = o.position - old.position;
                o.position = s.position + glm::vec3(c * d.x + n * d.z, d.y, -n * d.x + c * d.z), o.yaw += by;
            }
        return changed(*h, true), true;
    }
    case Order::ClearTree: {
        if (!atPlans) return true;
        std::vector<Felled> near;
        m_sim->colliders->gatherRaw(in.mark, 2.5f, near);
        const auto gone = world.edits().felled();
        std::erase_if(near, [&](const Felled& f) { return gone->contains(f.key()); });
        const auto best = std::ranges::min_element(near, {}, [&](const Felled& f) { return glm::length(f.at - in.mark); });
        if (best == near.end() || glm::length(best->at - island->center) > 1.5f * island->radius) return true;
        const Felled f = *best;
        const int count = uproot(f);
        addStock(*h, itemType(rawOf(f.kind) == Raw::Stone ? "stone" : "timber"), count);
        return changed(*h), true;
    }
    case Order::Landscape: {
        const LandStroke stroke{static_cast<Brush>(which & 15), in.mark, static_cast<float>(which >> 4), in.height};
        if (!atPlans || stroke.brush >= Brush::Count || glm::length(in.mark - island->center) > 1.5f * island->radius + 40.0f) return true;
        move(strokePoints(*h, world, stroke), h);
        return true;
    }
    case Order::Deposit: {
        if (atYard && p.carrying && itemTypes()[p.carrying - 1u].wagon) { // all that is in it
            const int count = m_adventure.unloadWagon(id, [&](const Loaded& l) { return storable(l.type) && h->stocked(l.type) < kMostInYard && (addStock(*h, l.type, 1), true); });
            if (count) changed(*h), m_adventure.announce(EventKind::WagonEmptied, static_cast<uint16_t>(count | kIntoTheYard), id);
            return true;
        }
        if (!atYard || !p.carrying || !storable(static_cast<uint8_t>(p.carrying - 1))) return true;
        const auto type = static_cast<uint8_t>(p.carrying - 1);
        if (h->stocked(type) >= kMostInYard || !m_adventure.takeFrom(id, p)) return true;
        addStock(*h, type, 1);
        return changed(*h), true;
    }
    case Order::Collect:
        if (!atYard || p.carrying || p.use || h->stocked(which) == 0) return true;
        if (!m_adventure.giveTo(id, p, which)) return true;
        addStock(*h, which, -1);
        return changed(*h), true;
    case Order::SetRule: {
        if (!atYard || !storable(which) || itemTypes()[which].price == 0 || (in.extra >> 14) >= static_cast<int>(StockRule::Count)) return true;
        const auto rule = static_cast<StockRule>(in.extra >> 14);
        if (rule != StockRule::Keep && !h->line(which)) { // there is none of it yet
            if (h->stock.size() >= kMaxStockLines) return true;
            h->stock.insert(std::ranges::lower_bound(h->stock, which, {}, &StockLine::type), {.type = which});
        }
        for (StockLine& l : h->stock)
            if (l.type == which) l.rule = rule, l.level = std::min<uint16_t>(in.extra & 0x3fff, kMostInYard);
        std::erase_if(h->stock, [](const StockLine& l) { return l.count == 0 && l.rule == StockRule::Keep; });
        return changed(*h), true;
    }
    case Order::UnloadShip: {
        if (!atYard || boats.empty() || glm::length(flat(boats.front().position) - flat(h->pieces[1].position)) > kUnloadReach) return true;
        const int count = m_adventure.unload([&](uint8_t type) { return itemTypes()[type].goods() && h->stocked(type) < kMostInYard ? (addStock(*h, type, 1), true) : false; }, boats.front().id);
        if (count) changed(*h);
        m_adventure.announce(EventKind::ShipUnloaded, static_cast<uint16_t>(count), id);
        return true;
    }
    case Order::Sow: { // one field, or all there are around
        if (which >= crops().size() || p.carrying) return true;
        std::vector<uint16_t> where;
        for (const Built* f : fallow(*h, p.position, kSowReach))
            if (in.extra == 0 || in.extra == f->id) where.push_back(f->id);
        size_t sown = 0;
        for (; sown < where.size() && m_adventure.pay(crops()[which].seed); ++sown) h->plots.push_back({.piece = where[sown], .crop = which, .since = m_sim->sea->time()}), h->sown[where[sown]] = which;
        if (sown) changed(*h);
        if (sown < where.size()) m_adventure.announce(EventKind::CannotAfford, 0, id);
        return true;
    }
    case Order::Harvest: {
        const double now = m_sim->sea->time();
        const Built* field = h->find(in.extra);
        const auto plot = std::ranges::find(h->plots, in.extra, &Plot::piece);
        if (!field || p.carrying || plot == h->plots.end() || !plot->ripeAt(now) || glm::length(flat(field->position) - flat(p.position)) > 5.0f) return true;
        const CropType& crop = plot->spec();
        const uint8_t type = itemType(crop.item);
        const bool cart = cartFor(*h, *field) && h->stocked(type) + crop.yield <= kMostInYard;
        if (cart) addStock(*h, type, crop.yield);
        else
            for (int i = 0; i < crop.yield; ++i) { // at their feet, side by side
                const float a = p.yaw + 0.75f * (static_cast<float>(i) - 0.5f * static_cast<float>(crop.yield - 1));
                const glm::vec2 at = flat(p.position) + 1.0f * glm::vec2(std::sin(a), std::cos(a));
                if (ItemState* item = m_adventure.spawn(type, {at.x, world.height(at) + 0.5f, at.y})) item->yaw = p.yaw;
            }
        m_adventure.announce(EventKind::Harvested, static_cast<uint16_t>(plot->crop | crop.yield << 8 | (cart ? kIntoTheYard : 0)), id);
        plot->settle(now);
        if (crop.stays()) plot->grown = crop.again * crop.seconds;
        else h->plots.erase(plot);
        return changed(*h), true;
    }
    default: return true;
    }
}

// --- Time

void Homesteads::step(std::span<const Person> people, float dt) {
    if (!m_sim) return;
    m_sim->colliders->followEdits();
    for (const Rehoused& r : m_rehoused)
        if (const Homestead* h = homesteadAt(m_lands, r.port.first, r.port.second))
            for (const Person& w : people) {
                const Built& office = h->pieces.front();
                const Buildable& b = office.spec();
                const glm::vec2 d = flat(w.state->position) - flat(office.position);
                if (w.state->boat || glm::length(d) > glm::length(b.half) + b.ahead + 1.0f || std::abs(w.state->position.y - office.position.y) > b.height) continue;
                if (r.seconds > 0.0f && w.state->position.y > office.position.y + b.house->floor - 0.12f) continue;
                if (r.seconds > 0.0f && !(std::abs(d.x * std::cos(office.yaw) - d.y * std::sin(office.yaw)) < b.house->half.x && std::abs(d.x * std::sin(office.yaw) + d.y * std::cos(office.yaw)) < b.house->half.y)) continue; // on the ground outside
                w.state->position = beforeTable(office) + glm::vec3(0.0f, 0.05f, 0.0f), w.state->velocity = glm::vec3(0.0f), w.state->use = {};
            }
    for (Rehoused& r : m_rehoused) r.seconds += dt;
    std::erase_if(m_rehoused, [](const Rehoused& r) { return r.seconds > 3.0f; });
    stepPeople(people, dt);
    m_sinceLook += dt;
    if (m_sinceLook < 0.5f) return;
    const float gone = std::min(std::exchange(m_sinceLook, 0.0f), kLongestStride);
    const double now = m_sim->sea->time();
    for (Homestead& h : m_lands) {
        Yard& y = yard(h);
        if (y.changed && now > y.at) rebuild(h);
        bool more = false;
        for (const Built& p : h.pieces) {
            const auto& makes = p.spec().produce;
            if (!makes) continue;
            float& grown = y.grown[p.id];
            const uint8_t type = itemType(std::string(makes->item));
            if (h.stocked(type) < 60) grown += gone; // enough is enough
            if (grown < makes->seconds) continue;
            grown -= makes->seconds;
            addStock(h, type, 1);
            more = true;
        }
        // Rain waters everything
        if (!h.plots.empty() && std::ranges::any_of(h.plots, [&](const Plot& p) { return p.wetAt(now) < 0.6f * kWetSeconds && !p.ripeAt(now); }) && m_sim->sea->weather(flat(h.pieces.front().position)).z > 0.25f) {
            for (Plot& p : h.plots) p.settle(now), p.wet = kWetSeconds;
            more = true;
        }
        more = multiply(h, gone) || more;
        if (more) changed(h);
    }
    std::erase_if(m_blows, [&](const auto& b) { return now - b.second.last > 60.0; });
    // Not while somebody stands on the stump
    const size_t before = m_felled.size();
    std::erase_if(m_felled, [&](const FelledTree& t) {
        return t.back < now && std::ranges::none_of(people, [&](const Person& w) { return !w.state->boat && glm::length(flat(w.state->position) - t.what.at) < 30.0f; });
    });
    if (m_felled.size() == before) return;
    std::vector<Felled> all;
    for (const FelledTree& t : m_felled) all.push_back(t.what);
    m_sim->world->edits().setFelled(all);
    ++m_felledRevision;
}

// --- Trade

std::vector<Island> Homesteads::ports() const {
    std::vector<Island> all;
    for (const Homestead& h : m_lands)
        if (const auto y = m_yards.find({h.cellX, h.cellZ}); y != m_yards.end() && y->second.deep)
            if (auto island = m_sim->world->islandInCell(h.cellX, h.cellZ)) {
                island->square = flat(h.pieces[1].position);
                all.push_back(*island);
            }
    return all;
}
uint32_t Homesteads::version(Port port) const {
    const auto y = m_yards.find(port);
    return y == m_yards.end() ? 0 : y->second.version;
}
std::vector<Homesteads::Lot> Homesteads::wanted(Port port) const {
    std::vector<Lot> all;
    if (const Homestead* h = homesteadAt(m_lands, port.first, port.second))
        for (const StockLine& l : h->stock)
            if (l.rule == StockRule::Buy && l.count < l.level && traderAsks(l.type) <= m_adventure.state().gold) all.emplace_back(l.type, l.level - l.count);
    return all;
}
Homesteads::Lot Homesteads::forSale(Port port) const {
    Lot best{0, 0};
    int worth = 0;
    if (const Homestead* h = homesteadAt(m_lands, port.first, port.second))
        for (const StockLine& l : h->stock)
            if (const int spare = static_cast<int>(l.count) - l.level; l.rule == StockRule::Sell && itemTypes()[l.type].goods() && spare * traderPays(l.type) > worth) worth = spare * traderPays(l.type), best = {l.type, spare};
    return best;
}
bool Homesteads::take(Port port, uint8_t type) {
    Homestead* h = at(port.first, port.second);
    const StockLine* l = h ? h->line(type) : nullptr;
    if (!l || l->rule != StockRule::Buy || l->count >= l->level || !m_adventure.pay(traderAsks(type))) return false;
    yard(*h).bought += traderAsks(type), h->spent += traderAsks(type);
    addStock(*h, type, 1);
    changed(*h);
    return true;
}
bool Homesteads::give(Port port, uint8_t type) {
    Homestead* h = at(port.first, port.second);
    const StockLine* l = h ? h->line(type) : nullptr;
    if (!l || l->rule != StockRule::Sell || l->count <= l->level) return false;
    addStock(*h, type, -1);
    m_adventure.earn(traderPays(type));
    yard(*h).sold += traderPays(type), h->earned += traderPays(type);
    changed(*h);
    return true;
}
void Homesteads::settleUp(Port port) {
    Homestead* h = at(port.first, port.second);
    if (!h) return;
    Yard& y = yard(*h);
    if (y.sold) m_adventure.announce(EventKind::YardSold, static_cast<uint16_t>(std::min(y.sold, 65535)));
    if (y.bought) m_adventure.announce(EventKind::YardBought, static_cast<uint16_t>(std::min(y.bought, 65535)));
    y.sold = y.bought = 0;
}

// --- Tests and tools

Obstacle Homesteads::office(int cellX, int cellZ, std::string_view house) {
    Homestead* h = at(cellX, cellZ);
    const auto island = m_sim->world->islandInCell(cellX, cellZ);
    const auto to = std::ranges::find(offices(), house, &Office::house);
    return h && island && to != offices().end() ? rebuildOffice(*h, *island, *to, false) : Obstacle::NotHere;
}
uint16_t Homesteads::put(int cellX, int cellZ, std::string_view buildable, glm::vec2 where, float yaw) {
    Homestead* h = at(cellX, cellZ);
    const auto island = m_sim->world->islandInCell(cellX, cellZ);
    const uint16_t kind = buildableIndex(buildable);
    if (!h || !island || kind == kNoBuildable) return 0;
    return build(*h, *island, buildables()[kind], kind, {{where.x, 0.0f, where.y}, yaw}, floorAt(*h, *m_sim->world, where), false) == Obstacle::None ? h->pieces.back().id : uint16_t{0};
}
void Homesteads::plant(int cellX, int cellZ, uint16_t field, std::string_view crop, float grown, float wet) {
    Homestead* h = at(cellX, cellZ);
    const uint8_t kind = cropIndex(crop);
    if (!h || kind == kNoCrop || !h->find(field) || !h->find(field)->spec().field) return;
    std::erase_if(h->plots, [&](const Plot& p) { return p.piece == field; });
    h->plots.push_back({field, kind, grown * crops()[kind].seconds, wet * kWetSeconds, m_sim->sea->time()});
    h->sown[field] = kind;
    changed(*h);
}
void Homesteads::dig(int cellX, int cellZ, const LandStroke& stroke) {
    if (Homestead* h = at(cellX, cellZ)) move(strokePoints(*h, *m_sim->world, stroke), h);
}
void Homesteads::stock(int cellX, int cellZ, std::string_view item, int count) {
    if (Homestead* h = at(cellX, cellZ)) addStock(*h, itemType(std::string(item)), count), changed(*h);
}
void Homesteads::rule(int cellX, int cellZ, std::string_view item, StockRule rule, uint16_t level) {
    Homestead* h = at(cellX, cellZ);
    if (!h) return;
    const uint8_t type = itemType(std::string(item));
    if (!h->line(type)) h->stock.insert(std::ranges::lower_bound(h->stock, type, {}, &StockLine::type), {.type = type});
    for (StockLine& l : h->stock)
        if (l.type == type) l.rule = rule, l.level = level;
    changed(*h);
}

} // namespace ocean
