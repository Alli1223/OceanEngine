#include "engine/multiplayer/GameServer.hpp"

#include "engine/boats/Stranding.hpp"

#include "engine/items/Trade.hpp"
#include "engine/core/FineTimer.hpp"
#include "engine/core/Log.hpp"
#include "engine/core/Time.hpp"
#include "engine/boats/Mooring.hpp"
#include "engine/boats/Tender.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>

namespace ocean {

namespace {
constexpr double kClientTimeout = 8.0;
constexpr double kStruckQuiet = 4.0; // the same for shots that hit a ship
constexpr double kBellQuiet = 8.0; // after this long the next stroke is news again
constexpr float kMaxBudget = 20.0f; // steps saved up for after a network hiccup
constexpr int kMaxPacketsPerStep = 512; // several times what a full server gets; a flood must not stop the clock
constexpr float kStray = 90.0f, kNearby = 250.0f; // seconds without anybody within so many metres, and a rowing boat goes back to her ship
constexpr float kPierBoats = 260.0f, kPierBoatsGone = 420.0f; // metres from somebody: they are there, and no longer
constexpr std::chrono::milliseconds kIdleWait{250}; // between steps while paused, unless a packet comes
constexpr double kChoiceTime = 90.0; // seconds the first player may keep others waiting for the choice of a ship
constexpr double kRefloatInterval = 2.0; // seconds; finding a berth is expensive
}

namespace {
uint32_t firstRevision(std::span<const uint8_t> config) { // different configurations, different numbers
    uint32_t h = 0;
    for (const uint8_t b : config) h = hashCombine(h, b);
    return std::max(h, 1u); // 0 = none yet
}
}

GameServer::GameServer(const SessionConfig& config) : m_config(config), m_adventure(config.world.seed), m_time(config.startTime) {
    m_land.nameOf = [this](uint8_t id) {
        const auto it = std::ranges::find_if(m_clients, [&](const auto& e) { return e.second.id == id; });
        return it != m_clients.end() ? it->second.name : std::string();
    };
}
GameServer::~GameServer() {
    if (m_thread.joinable()) {
        m_thread.request_stop();
        m_thread.join();
    }
}

bool GameServer::start(uint16_t port, bool anyFree) {
    bool bound = m_socket.bind(port);
    for (uint16_t i = 1; !bound && anyFree && i < 20; ++i) bound = m_socket.bind(static_cast<uint16_t>(port + i));
    if (!bound) {
        log::error("Server: port {} is not available", port);
        return false;
    }
    m_choosing = m_config.chooseShip;
    m_adventure.setDesigning(m_config.designing);
    buildWorld();
    if (m_startDesign) {
        m_flagDesign = m_boats.front().design = m_adventure.addDesign(*m_startDesign);
        m_flagType = m_startDesign->type;
    }
    if (m_saved) unpack(*std::exchange(m_saved, std::nullopt));
    // Clients who were here before a restart may still have revision 1 of the last server.
    m_revision = firstRevision(m_encodedConfig);
    m_thread = std::jthread([this](std::stop_token stop) { run(stop); });
    log::info("Server: listening on port {}", m_socket.port());
    return true;
}

void GameServer::setDesign(ShipDesign design) {
    m_config.ship = design.type;
    m_config.chooseShip = false;
    m_startDesign = std::move(design);
}

bool GameServer::resume(WorldSave save) {
    // Begun when there were fewer types of islands? Then go on with those, if all the rest is the same.
    if (WorldParams before; decodeWorld(save.world, before)) {
        WorldParams now = m_config.world;
        for (size_t i = 0; i < std::min(now.types.size(), before.types.size()); ++i)
            if (before.types[i].weight == 0.0f) now.types[i].weight = 0.0f;
        save.world = encodeWorld(before);
        if (encodeWorld(now) == save.world) m_config.world = std::move(now);
    }
    const bool same = save.world == encodeWorld(m_config.world);
    if (same) {
        m_time = save.time;
        if (!m_config.clockPaused) m_config.setHours(m_time, save.hours); // a clock that stands still shows what it was told to
        if (m_config.chooseShip && save.shipChosen && !save.boats.empty()) m_config.ship = save.boats.front().type, m_config.chooseShip = false;
    }
    m_saved = std::move(save);
    return same;
}

WorldSave GameServer::save() const {
    std::scoped_lock lock(m_mutex);
    WorldSave s{.seed = m_config.world.seed, .world = encodeWorld(m_config.world), .time = m_time, .hours = m_config.hoursAt(m_time), .boats = m_boats, .shipChosen = !m_choosing, .adventure = m_adventure.save(), .crew = m_crew.book(), .land = m_land.save()};
    for (BoatState& boat : s.boats) boat.fitted = nullptr;
    s.packs = m_packs;
    for (const auto& [address, c] : m_clients) keepPack(c, s.packs);
    s.crews = m_crews;
    for (const auto& [address, c] : m_clients) rememberCrew(c, s.crews);
    return s;
}

// The ships are there already, where new ones start. A ship is known by her family, as in Adventure::fitOut.
void GameServer::unpack(WorldSave save) {
    const bool same = save.world == encodeWorld(m_config.world);
    std::map<uint16_t, uint16_t> now; // her number then and now
    std::vector<uint16_t> moved;      // ships that lie somewhere else than then
    if (same) m_land.restore(save.land), m_sim->colliders->forget(); // first of all: ships may be tied up at a pier of their own
    provideTenders(m_tenders + save.adventure.state.yard.boats);
    if (same)
        for (BoatState& boat : m_boats) {
            const auto like = [&](bool free) { return std::ranges::find_if(save.boats, [&](const BoatState& b) { return b.spec().family == boat.spec().family && !now.contains(b.id) && ((!b.design && (b.owner.empty() || !free)) || &b == &save.boats.front()); }); };
            auto before = like(true);
            if (before == save.boats.end() && &boat != &m_boats.front()) before = like(false); // of the fleet, and somebody has taken her
            if (before == save.boats.end()) continue;
            if (boat.spec().tender) continue;
            now[before->id] = boat.id;
            BoatState resumed = *before;
            resumed.id = boat.id;
            resumed.type = boat.type; // perhaps in another style
            boat = resumed;
            m_sim->prefetch(boat.position, true);
            // Tied to a bollard that is no longer there? The piers are not where they were when this was saved, and she may lie right in one.
            std::vector<glm::vec3> posts;
            const bool adrift = std::ranges::any_of(boat.lines, [&](const MooringLine& l) {
                posts.clear();
                if (l.tied) m_sim->colliders->gatherPosts({l.post.x, l.post.z}, 0.5f, posts);
                return l.tied && posts.empty();
            });
            if (BoatState there = boat; adrift && dock(there)) {
                boat.position = there.position, boat.rotation = there.rotation, boat.lines = there.lines;
                boat.velocity = boat.spin = glm::vec3(0.0f);
                boat.cable = 0.0f, boat.dropping = boat.holding = false;
                m_sim->prefetch(boat.position, true);
                moved.push_back(boat.id);
            }
        }
    if (same) { // the ships that players have brought
        for (const BoatState& before : save.boats) {
            if ((!before.design && (before.owner.empty() || &before == &save.boats.front())) || before.spec().tender || now.contains(before.id) || m_boats.size() >= kMaxBoats) continue;
            BoatState ship = before;
            ship.id = nextShip();
            now[before.id] = ship.id;
            m_sim->prefetch(ship.position, true);
            addShip(std::move(ship));
        }
        m_flagDesign = m_boats.front().design, m_flagType = m_boats.front().type;
        m_flagOwner = m_boats.front().owner, m_unclaimed = m_flagOwner.empty();
        for (const auto& [name, ship] : save.crews)
            if (const auto it = now.find(ship); it != now.end()) m_crews.emplace_back(name, it->second);
    }
    if (same) { // the rowing boats, in their order
        auto before = save.boats.begin();
        const auto known = [&](uint16_t& id) {
            const auto ship = now.find(id);
            id = ship != now.end() ? ship->second : uint16_t{0};
            return id != 0;
        };
        for (BoatState& boat : m_boats) {
            if (!boat.spec().tender) continue;
            before = std::find_if(before, save.boats.end(), [](const BoatState& b) { return b.spec().tender && !isPierBoat(b.id); });
            if (before == save.boats.end()) {
                bringHome(boat); // the ship is not where she was launched
                continue;
            }
            BoatState resumed = *before;
            resumed.id = boat.id, resumed.home = boat.home;
            const bool tied = known(resumed.tow.ship), hung = known(resumed.hang.ship);
            const BoatState* ship = tied || hung ? findBoat(m_boats, tied ? resumed.tow.ship : resumed.hang.ship) : nullptr;
            now[before++->id] = boat.id;
            boat = resumed;
            if ((tied && resumed.tow.point >= tiePoints(ship->type).size()) || (hung && resumed.hang.davit >= ship->spec().davits.size())) boat.tow = {}, boat.hang = {}, bringHome(boat);
            else if (tied && std::ranges::contains(moved, ship->id)) bringHome(boat); // the rope would not reach
            m_sim->prefetch(boat.position, true);
        }
        for (BoatState boat : save.boats) { // and those that were borrowed
            if (!isPierBoat(boat.id) || !boat.spec().tender || m_boats.size() >= kMaxBoats || findBoat(m_boats, boat.id)) continue;
            if (boat.hang.ship && (!known(boat.hang.ship) || boat.hang.davit >= findBoat(m_boats, boat.hang.ship)->spec().davits.size() || !davitFree(m_boats, *findBoat(m_boats, boat.hang.ship), boat.hang.davit))) continue;
            if (boat.tow.ship && (!known(boat.tow.ship) || boat.tow.point >= tiePoints(findBoat(m_boats, boat.tow.ship)->type).size() || std::ranges::contains(moved, boat.tow.ship))) boat.tow = {};
            now[boat.id] = boat.id;
            m_boats.push_back(boat);
        }
    }
    AdventureState& state = save.adventure.state;
    std::vector<uint8_t> homeless; // furniture that lay about on a ship that is no longer here
    std::erase_if(state.items, [&](ItemState& item) {
        if (item.boat == 0) return false;
        const auto ship = now.find(item.boat);
        if (ship != now.end()) {
            item.boat = ship->second;
            return false;
        }
        homeless.push_back(item.type);
        for (const Loaded& l : item.load) homeless.push_back(l.type);
        return true;
    });
    if (!same) // what lay about on land or in the water
        for (const ItemState& item : state.items) {
            homeless.push_back(item.type);
            for (const Loaded& l : item.load) homeless.push_back(l.type);
        }
    m_packs = std::move(save.packs);
    m_adventure.restore(save.adventure, same);
    m_adventure.forgetDesigns(m_boats);
    if (!same) save.crew.gone.clear();
    m_crew.restore(std::move(save.crew));
    for (const uint8_t type : homeless) m_adventure.stow(type); // only takes furniture
}

double GameServer::time() const {
    std::scoped_lock lock(m_mutex);
    return m_time;
}
void GameServer::setConfig(const SessionConfig& config) {
    std::scoped_lock lock(m_mutex);
    m_pendingConfig = config;
}
SessionConfig GameServer::config() const {
    std::scoped_lock lock(m_mutex);
    return m_pendingConfig.value_or(m_config);
}
size_t GameServer::playerCount() const {
    std::scoped_lock lock(m_mutex);
    return m_clients.size();
}
std::vector<BoatState> GameServer::boatsAt(double time) const {
    std::scoped_lock lock(m_mutex);
    return m_history.empty() ? allShips() : m_history.at(time); // before the first step
}
void GameServer::movePlayer(uint8_t id, glm::vec3 position, std::optional<uint16_t> boat) {
    std::scoped_lock lock(m_mutex);
    for (auto& [address, c] : m_clients)
        if (c.id == id) {
            c.state.position = position, c.state.velocity = glm::vec3(0.0f), c.state.boat = boat.value_or(c.state.boat);
            if (boat == uint16_t{0}) c.state.station = -1, c.state.use = 0, c.state.mode = PlayerMode::Walk; // whatever held them stays behind
        }
    if (const auto it = m_hands.find(id); it != m_hands.end()) it->second.state.position = position, it->second.state.velocity = glm::vec3(0.0f), it->second.state.boat = boat.value_or(it->second.state.boat);
}
GameServer::Client* GameServer::playing(uint8_t id) {
    const auto it = std::ranges::find_if(m_clients, [&](const auto& e) { return e.second.id == id && e.second.spawned; });
    return it != m_clients.end() ? &it->second : nullptr;
}

void GameServer::put(Client& c, uint16_t boat, glm::vec3 position, float yaw) {
    m_adventure.leave(c.id);
    c.berth = 0;
    c.state = {.pack = c.state.pack, .ship = c.state.ship};
    c.state.boat = boat, c.state.position = position, c.state.yaw = yaw;
}

GameServer::Moved GameServer::board(uint8_t id, uint16_t ship) {
    std::scoped_lock lock(m_mutex);
    Client* c = playing(id);
    if (!c) return Moved::Nobody;
    const BoatState* to = ship ? findBoat(m_boats, ship) : nullptr;
    if (!ship) {
        to = findBoat(m_boats, c->state.ship);
        if (!to) to = &m_boats.front();
    }
    if (!to) return Moved::Nowhere;
    PlayerState aboard;
    placeOnBoat(aboard, *to, static_cast<size_t>(id - 1));
    put(*c, aboard.boat, aboard.position, aboard.yaw);
    return Moved::Yes;
}

GameServer::Moved GameServer::join(uint8_t id, uint8_t other) {
    std::scoped_lock lock(m_mutex);
    Client* c = playing(id);
    const Client* there = playing(other);
    if (!c || !there || c == there) return Moved::Nobody;
    const PlayerState to = there->state;
    if (const BoatState* ship = to.boat && to.mode == PlayerMode::Climb ? findBoat(m_boats, to.boat) : nullptr) { // not into the rigging
        PlayerState aboard;
        placeOnBoat(aboard, *ship, static_cast<size_t>(id - 1));
        put(*c, aboard.boat, aboard.position, aboard.yaw);
        return Moved::Yes;
    }
    put(*c, to.boat, to.use ? to.rise : to.position, to.yaw);
    if (to.mode == PlayerMode::Swim) c->state.mode = PlayerMode::Swim;
    return Moved::Yes;
}

GameServer::Moved GameServer::land(uint8_t id, int cellX, int cellZ) {
    std::scoped_lock lock(m_mutex);
    Client* c = playing(id);
    if (!c) return Moved::Nobody;
    const WorldGenerator& world = *m_sim->world;
    constexpr int kFarthest = 200; // cells: beyond that positions get too coarse to walk about
    const auto island = std::max(std::abs(cellX), std::abs(cellZ)) <= kFarthest ? world.islandInCell(cellX, cellZ) : std::nullopt;
    if (!island) return Moved::Nowhere;
    glm::vec2 to = island->square;
    if (const Homestead* own = homesteadAt(m_land.lands(), cellX, cellZ); own && !own->pieces.empty()) { // in front of the door
        const Built& office = own->pieces.front();
        const float out = (office.spec().house ? office.spec().house->half.y + office.spec().house->porch : 4.0f) + 2.0f;
        to = glm::vec2(office.position.x, office.position.z) + out * glm::vec2(std::sin(office.yaw), std::cos(office.yaw));
    } else if (!island->village) { // from the side of the ship towards the middle, until there is dry sand
        const glm::vec3 ship = m_boats.front().position;
        const glm::vec2 in = glm::normalize(island->center - glm::vec2(ship.x, ship.z) + glm::vec2(0.01f, 0.0f));
        to = island->center - in * (1.6f * island->radius + 60.0f);
        const auto steps = static_cast<int>(glm::length(to - island->center) / 1.5f);
        for (int i = 0; i < steps && world.height(to) < 1.2f; ++i) to += 1.5f * in;
    }
    m_sim->prefetch({to.x, 0.0f, to.y});
    if (!m_sim->colliders->prefetch(to)) return Moved::Loading;
    const auto spot = standingRoom(to);
    if (!spot) return Moved::Nowhere;
    put(*c, 0, *spot, c->state.yaw);
    return Moved::Yes;
}

std::optional<glm::vec3> GameServer::standingRoom(glm::vec2 near) const {
    const WorldGenerator& world = *m_sim->world;
    std::vector<Solid> solids;
    for (float r = 0.0f; r < 40.0f; r += 1.5f)
        for (int i = 0; i < (r > 0.0f ? 16 : 1); ++i) {
            const float a = static_cast<float>(i) * glm::pi<float>() / 8.0f;
            const glm::vec2 at = near + r * glm::vec2(std::sin(a), std::cos(a));
            const float ground = world.height(at);
            if (ground < 0.8f || world.normal(at).y < 0.85f || world.lava(at)) continue;
            solids.clear();
            m_sim->colliders->gather(at, 1.0f, solids);
            const bool blocked = std::ranges::any_of(solids, [&](const Solid& s) {
                const glm::vec2 beside = glm::max(glm::abs(s.toLocal(at)) - glm::vec2(s.half.x, s.half.z), glm::vec2(0.0f));
                return glm::length(beside) < 0.6f && s.top() > ground + 0.3f && s.bottom() < ground + 2.2f;
            });
            if (!blocked) return glm::vec3(at.x, ground + 0.2f, at.y);
        }
    return std::nullopt;
}

bool GameServer::refloatShip(uint16_t ship) {
    std::scoped_lock lock(m_mutex);
    const auto it = std::ranges::find(m_boats, ship, &BoatState::id);
    if (it == m_boats.end()) return false;
    refloat(static_cast<size_t>(it - m_boats.begin()));
    return true;
}
std::vector<GameServer::Crewmate> GameServer::crewmates() const {
    std::scoped_lock lock(m_mutex);
    std::vector<Crewmate> list;
    for (const auto& [address, c] : m_clients)
        if (c.spawned) list.push_back({c.id, c.name, c.state});
    std::ranges::sort(list, {}, &Crewmate::id);
    return list;
}
std::shared_ptr<const WorldGenerator> GameServer::world() const {
    std::scoped_lock lock(m_mutex);
    return m_sim->world;
}
void GameServer::modifyConfig(const std::function<void(SessionConfig&, double)>& change) {
    std::scoped_lock lock(m_mutex);
    if (!m_pendingConfig) m_pendingConfig = m_config;
    change(*m_pendingConfig, m_time);
}
void GameServer::fillCan(uint8_t id, uint8_t fields) {
    std::scoped_lock lock(m_mutex);
    for (auto& [address, c] : m_clients)
        if (c.id == id) c.state.canful = fields;
}
void GameServer::givePack(uint8_t id, const std::function<void(Pack&)>& change) {
    std::scoped_lock lock(m_mutex);
    for (auto& [address, c] : m_clients)
        if (c.id == id) change(c.state.pack);
}
// Kept by name, the latest last. Their rod is back in the rack
void GameServer::keepPack(const Client& c, std::vector<std::pair<std::string, Pack>>& packs) const {
    if (!c.ownsName) return;
    Pack pack = c.state.pack;
    if (const auto rod = pack.find(Tool::Rod)) pack.slots[*rod] = 0;
    std::erase_if(packs, [&](const auto& p) { return p.first == c.name; });
    packs.emplace_back(c.name, pack);
    if (packs.size() > kMaxKeptPacks) packs.erase(packs.begin());
}
void GameServer::giveRod(uint8_t id, RodKind rod) {
    std::scoped_lock lock(m_mutex);
    for (auto& [address, c] : m_clients)
        if (c.id == id) {
            const auto item = static_cast<uint8_t>(gearItem(Tool::Rod, static_cast<uint8_t>(rod)) + 1);
            c.state.rod = static_cast<uint8_t>(static_cast<int>(rod) + 1);
            if (const auto old = c.state.pack.find(Tool::Rod)) c.state.pack.slots[*old] = item;
            else if (const auto room = std::ranges::find(c.state.pack.slots, uint8_t{0}); room != c.state.pack.slots.end()) *room = item;
        }
}
void GameServer::modifyBoats(const std::function<void(std::vector<BoatState>&)>& change) {
    std::scoped_lock lock(m_mutex);
    change(m_boats);
}
void GameServer::moorAtPier() {
    std::scoped_lock lock(m_mutex);
    if (!m_boats.empty()) dock(m_boats.front());
}

// Alongside the pier nearest to where she lies, unless another ship has it.
bool GameServer::dock(BoatState& boat) const {
    const glm::vec2 here{boat.position.x, boat.position.z};
    const std::vector<BoatState> ships = allShips();
    for (const Island& island : villagesAround(*m_sim->world, here)) {
        const auto layout = m_sim->colliders->layout(island);
        std::vector<Berth> berths = layout->berths;
        if (layout->head) berths.insert(berths.begin(), *layout->head);
        for (const Berth& berth : berths) {
            if (!fits(boat.type, berth)) continue;
            m_sim->prefetch(berth.edge, true);
            BoatState moored = boat;
            moorAlongside(moored, berth, *m_sim->colliders);
            const bool taken = std::ranges::any_of(ships, [&](const BoatState& o) { // or somebody is just coming in
                return o.id != boat.id && !o.spec().tender && glm::length(o.position - moored.position) < boatModel(o.type).halfLength + boatModel(boat.type).halfLength;
            });
            if (taken || linesTied(moored) == 0) continue;
            moored.fitted = boat.fitted;
            boat = moored;
            return true;
        }
    }
    return false;
}

void GameServer::modifyAdventure(const std::function<void(Adventure&, const std::vector<BoatState>&, SimulationWorld&)>& change) {
    std::scoped_lock lock(m_mutex);
    change(m_adventure, m_boats, *m_sim);
}
AdventureState GameServer::adventure() const {
    std::scoped_lock lock(m_mutex);
    return m_adventure.state();
}
void GameServer::modifyCrew(const std::function<void(CrewMind&, double)>& change) {
    std::scoped_lock lock(m_mutex);
    change(m_crew, m_time);
}
void GameServer::maroon(uint8_t hand, glm::vec3 beach, bool angry, double stay) {
    std::scoped_lock lock(m_mutex);
    const std::vector<BoatState> ships = allShips();
    m_crew.maroon(hand, beach, angry, stay, aroundCrew(ships, {}, {}));
}
void GameServer::modifyLand(const std::function<void(Homesteads&, SimulationWorld&)>& change) {
    std::scoped_lock lock(m_mutex);
    change(m_land, *m_sim);
}
std::vector<Homestead> GameServer::homesteads() const {
    std::scoped_lock lock(m_mutex);
    return m_land.lands();
}
CrewBook GameServer::crew() const {
    std::scoped_lock lock(m_mutex);
    return m_crew.book();
}
CrewMind::Report GameServer::crewReport() const {
    std::scoped_lock lock(m_mutex);
    return m_crew.report();
}
void GameServer::hurry(double seconds) {
    for (double left = seconds; left > 0.0; left -= 0.5) {
        std::scoped_lock lock(m_mutex);
        for (auto& [address, c] : m_clients) c.lastHeard = m_time + 0.5;
        for (int i = 0; i < static_cast<int>(std::min(left, 0.5) / kServerStep); ++i) step();
    }
}
std::optional<PlayerState> GameServer::handState(uint8_t id) const {
    std::scoped_lock lock(m_mutex);
    const auto it = m_hands.find(id);
    return it != m_hands.end() ? std::optional(it->second.state) : std::nullopt;
}
std::vector<Shot> GameServer::shots() const {
    std::scoped_lock lock(m_mutex);
    return m_shots.list();
}
std::vector<std::pair<BoatState, TradeFleet::Report>> GameServer::traders() const {
    std::scoped_lock lock(m_mutex);
    std::vector<std::pair<BoatState, TradeFleet::Report>> list;
    const auto reports = m_traders.reports();
    for (size_t i = 0; i < std::min(reports.size(), m_traders.ships().size()); ++i) list.emplace_back(m_traders.ships()[i], reports[i]);
    return list;
}
float GameServer::stepMilliseconds() const {
    std::scoped_lock lock(m_mutex);
    return m_stepMs;
}
GameServer::Stats GameServer::takeStats() {
    std::scoped_lock lock(m_mutex);
    Stats s{.steps = m_steps, .stepMs = m_stepMs, .slowestStepMs = std::exchange(m_slowestMs, 0.0f), .time = m_time, .hours = std::fmod(m_config.hoursAt(m_time), 24.0), .paused = m_pauseWhenEmpty && m_clients.empty(), .ships = m_boats.size(), .ship = m_boats.empty() ? std::string{} : m_boats.front().spec().id, .players = {}, .weather = m_config.sea.weather.mode};
    for (const auto& [address, client] : m_clients) s.players.push_back(client.name);
    return s;
}

void GameServer::buildWorld() {
    m_encodedConfig = encodeConfig(m_config);
    m_sim = std::make_unique<SimulationWorld>(m_config, m_jobs);
    m_history.clear();
    m_traders.clear(m_config.world.seed);
    m_adventure.newWorld();
    m_land.attach(*m_sim);
    for (auto& [address, client] : m_clients) client.settled.clear(), client.dug.clear();
    m_shots.clear();
    launchBoats();
}

void GameServer::launchBoats() {
    m_history.clear();
    m_boats.clear();
    std::vector<uint16_t> types{m_config.ship};
    if (m_config.fleet)
        for (uint16_t t = 0; t < shipTypes().size() && types.size() + 2 * kMaxRowers < kMaxBoats; ++t)
            if (std::ranges::none_of(types, [&](uint16_t o) { return boatTypes()[o].family == boatTypes()[t].family; })) types.push_back(t);
    for (const uint16_t type : types) {
        BoatState boat = spawnBoat(type, m_boats.size());
        boat.id = static_cast<uint16_t>(m_boats.size() + 1);
        if (m_config.docked && m_boats.empty()) dock(boat);
        if (m_boats.empty()) boat.design = m_flagDesign, boat.owner = m_flagOwner;
        m_sim->prefetch(boat.position, true);
        m_boats.push_back(boat);
    }
    m_adventure.forgetDesigns(m_boats);
    for (auto& [address, client] : m_clients) client.berth = 0, client.state.ship = m_boats.front().id;
    m_crews.clear();
    // As many rowing boats as she has davits for, or one that she tows
    m_tenders = std::max<size_t>(m_boats.front().spec().davits.size(), 1);
    provideTenders(m_tenders + m_adventure.state().yard.boats);
    for (auto& [address, client] : m_clients) client.spawned = false;
    for (auto& [id, hand] : m_hands) hand.spawned = false;
    m_crew.forgetShip();
}

uint16_t GameServer::nextShip() const {
    uint16_t id = 0;
    for (const BoatState& b : m_boats)
        if (!isPierBoat(b.id)) id = std::max(id, b.id);
    return ++id < kFirstPierBoat ? id : [&] { // after many have come and gone
        for (id = 1; findBoat(m_boats, id);) ++id;
        return id;
    }();
}

void GameServer::addShip(BoatState ship) { m_boats.insert(std::ranges::find_if(m_boats, [](const BoatState& b) { return b.spec().tender; }), std::move(ship)); }

// Until the flagship has so many rowing boats of her own
void GameServer::provideTenders(size_t count) {
    auto own = static_cast<size_t>(std::ranges::count_if(m_boats, [](const BoatState& b) { return b.spec().tender && !isPierBoat(b.id); }));
    for (; own < count && m_boats.size() < kMaxBoats; ++own) {
        BoatState tender;
        tender.type = tenderType();
        tender.id = nextShip();
        tender.home = m_boats.front().id;
        // The crew's own come before those of the piers
        const auto at = m_boats.insert(std::ranges::find_if(m_boats, [](const BoatState& b) { return isPierBoat(b.id); }), tender);
        bringHome(*at);
    }
}

// At every pier near somebody lie plain rowing boats. One that has been taken is replaced when it is
// well away, and vanishes when it has been left alone.
void GameServer::stepPierBoats() {
    if (m_tick % 60 != 0) return;
    const std::vector<BoatState> ships = allShips();
    std::vector<glm::vec3> people;
    for (const auto& [address, c] : m_clients)
        if (c.spawned) people.push_back(worldPose(c.state, ships).position);
    const auto near = [&](glm::vec3 at, float reach) { return std::ranges::any_of(people, [&](glm::vec3 p) { return glm::length(p - at) < reach; }); };
    std::erase_if(m_boats, [&](const BoatState& b) {
        return isPierBoat(b.id) && !b.tow.ship && !b.hang.ship && !near(b.position, linesTied(b) ? kPierBoatsGone : kNearby) && (linesTied(b) || b.stray > kStray);
    });
    for (const glm::vec3 p : people) {
        const auto island = m_sim->world->nearestIsland({p.x, p.z}, kPierBoats);
        const auto village = island && island->village ? m_sim->colliders->layoutIfReady(*island) : nullptr;
        if (!village) continue;
        for (const IslandLayout::BoatPlace& place : village->boats) {
            const auto pier = std::ranges::count_if(m_boats, [](const BoatState& b) { return isPierBoat(b.id); });
            if (pier >= static_cast<std::ptrdiff_t>(kMostPierBoats) || m_boats.size() >= kMaxBoats) return;
            if (!near(place.position, kPierBoats)) continue;
            if (std::ranges::any_of(ships, [&](const BoatState& b) {
                    const glm::vec3 p = b.toLocal(place.position); // no room, or the last one is still about
                    return isPierBoat(b.id) ? glm::length(p) < 5.0f : std::abs(p.z) < boatModel(b.type).halfLength + 3.5f && std::abs(p.x) < boatModel(b.type).halfBeam + 1.8f;
                })) continue;
            BoatState boat;
            boat.type = tenderType();
            for (boat.id = kFirstPierBoat; findBoat(m_boats, boat.id);) ++boat.id;
            boat.position = place.position;
            boat.rotation = glm::angleAxis(place.yaw, glm::vec3(0, 1, 0));
            const size_t line = boat.toLocal(place.post).x > 0.0f ? 0 : 1;
            applyMooring(boat, {boat.id, static_cast<uint8_t>(line), false, place.post});
            m_boats.push_back(boat);
        }
    }
}

namespace {
void layAtAnchor(BoatState& boat, float yaw, const WorldGenerator& world) {
    boat.rotation = glm::angleAxis(yaw, glm::vec3(0, 1, 0));
    const glm::vec3 hawse = boat.toWorld(boat.spec().hawse);
    boat.anchor = {hawse.x, world.height(glm::vec2(hawse.x, hawse.z)), hawse.z};
    boat.cable = hawse.y - boat.anchor.y + 1.5f;
    boat.holding = true;
}
}

// At anchor off the home island: out from the village dock, or off the sheltered shore.
// berth: 0 = right there, higher = further along the shore.
BoatState GameServer::spawnBoat(uint16_t type, size_t berth) const {
    BoatState boat;
    boat.type = type;
    const WorldGenerator& world = *m_sim->world;
    const Island island = world.islandInCell(0, 0).value_or(Island{});
    const float wind = glm::radians(m_config.sea.waves.windDirectionDeg);
    const glm::vec2 out = island.village ? island.villageDir : glm::vec2(std::cos(wind), std::sin(wind));
    const auto place = static_cast<float>(berth);
    // They lie bow to stern: long ones need more room, she and the first one, which is in the middle
    const auto longer = [](uint16_t t) { return 1.25f * std::max(boatModel(t).halfLength - 17.0f, 0.0f); };
    const float aside = berth > 0 ? longer(type) + longer(m_boats.empty() ? m_config.ship : m_boats.front().type) : 0.0f;
    const glm::vec2 from = (island.village ? island.bay : island.center) + glm::vec2(-out.y, out.x) * (42.0f * place + aside);
    glm::vec2 spot = from;
    for (float r = 0.0f; r < 900.0f; r += 4.0f) {
        spot = from + out * r;
        if (clearAt(spot, type)) break;
    }
    boat.position = {spot.x, 0.0f, spot.y};
    // Broadside to the land, so everybody sees the island on joining.
    layAtAnchor(boat, std::atan2(-out.y, out.x), world);
    return boat;
}

bool GameServer::clearAt(glm::vec2 spot, uint16_t type) const {
    const WorldGenerator& world = *m_sim->world;
    const float room = boatModel(type).halfLength + 16.5f, deep = std::min(boatModel(type).lowest - 3.6f, -5.0f);
    float shallowest = world.height(spot);
    for (int i = 0; i < 12 && shallowest <= deep; ++i) {
        const float a = static_cast<float>(i) / 12.0f * glm::two_pi<float>();
        shallowest = std::max(shallowest, world.height(spot + glm::vec2(std::cos(a), std::sin(a)) * room));
    }
    if (shallowest > deep) return false;
    if (std::ranges::any_of(m_traders.ships(), [&](const BoatState& o) { return glm::length(glm::vec2(o.position.x, o.position.z) - spot) < room + boatModel(o.type).halfLength; })) return false;
    m_sim->colliders->prefetch(spot, true); // docks and moored boats
    std::vector<Solid> obstacles;
    m_sim->colliders->gather(spot, room, obstacles);
    return std::ranges::none_of(obstacles, [](const Solid& s) { return s.top() > -2.0f; });
}

// As near to the flagship as there is room.
std::optional<BoatState> GameServer::berthBeside(uint16_t type) const {
    const BoatState& flag = m_boats.front();
    const float half = boatModel(type).halfLength, heading = flag.heading();
    for (float r = boatModel(flag.type).halfLength + half + 10.0f; r < 1100.0f; r += 20.0f)
        for (int i = 0; i < 16; ++i) { // abeam of her first
            const float a = heading + (0.5f + static_cast<float>(i) / 8.0f) * glm::pi<float>();
            const glm::vec2 spot = glm::vec2(flag.position.x, flag.position.z) + r * glm::vec2(std::sin(a), std::cos(a));
            if (std::ranges::any_of(m_boats, [&](const BoatState& o) { return glm::length(glm::vec2(o.position.x, o.position.z) - spot) < half + boatModel(o.type).halfLength + 8.0f; }) || !clearAt(spot, type)) continue;
            BoatState boat;
            boat.type = type;
            boat.position = {spot.x, 0.0f, spot.y};
            layAtAnchor(boat, heading, *m_sim->world);
            return boat;
        }
    return std::nullopt;
}

// Back at her berth, as good as new. The furniture is still in its place.
void GameServer::refloat(size_t which) {
    if (m_boats[which].spec().tender) return bringHome(m_boats[which]);
    BoatState fresh = spawnBoat(m_boats[which].type, which);
    fresh.id = m_boats[which].id;
    fresh.fitted = m_boats[which].fitted;
    fresh.design = m_boats[which].design;
    if (m_config.docked && which == 0) dock(fresh);
    m_boats[which] = fresh;
    if (which == 0) m_crew.forgetShip();
    for (BoatState& tender : m_boats) {
        if (!tender.spec().tender) continue;
        const bool used = std::ranges::any_of(m_clients, [&](const auto& e) { return e.second.state.boat == tender.id; });
        if (holds(fresh, tender) ? !tender.hang.ship : tender.home == fresh.id && !used && !tender.tow.ship && !tender.hang.ship) bringHome(tender);
    }
}

std::span<const BoatState> GameServer::crewShips() const {
    const auto end = std::ranges::find_if(m_boats, [](const BoatState& b) { return b.spec().tender; });
    return {m_boats.data(), static_cast<size_t>(end - m_boats.begin())};
}

// Back to her ship: into the first davits that are free, or astern on a rope.
void GameServer::bringHome(BoatState& tender) {
    const BoatState* ship = findBoat(m_boats, tender.home);
    if (!ship) return;
    tender.tow = {}, tender.hang = {}, tender.lines = {}, tender.strokes = {};
    tender.stray = 0.0f;
    for (uint8_t i = 0; i < ship->spec().davits.size(); ++i)
        if (davitFree(m_boats, *ship, i)) return stow(tender, *ship, i);
    const auto rank = static_cast<int>(std::ranges::count_if(m_boats, [&](const BoatState& b) { return b.id != tender.id && b.tow.ship == ship->id && b.tow.point == 0; }));
    streamAstern(tender, *ship, rank);
}

// After the ships have moved: the boats that hang on them, and those on their ropes.
void GameServer::stepTenders() {
    const auto dt = static_cast<float>(kServerStep);
    const Shipyard& yard = m_adventure.state().yard;
    provideTenders(m_tenders + yard.boats);
    stepPierBoats();
    for (BoatState& boat : m_boats)
        if (boat.spec().tender) boat.refit = isPierBoat(boat.id) ? uint8_t{0} : static_cast<uint8_t>(yard.refits | kCrewsOwn);
    const std::vector<BoatState> ships = allShips();
    std::vector<Solid> solids;
    std::map<uint16_t, int> towed;
    for (BoatState& boat : m_boats) {
        if (!boat.spec().tender) continue;
        m_sim->prefetch(boat.position);
        const auto named = [&](uint16_t id) { const auto it = std::ranges::find(m_boats, id, &BoatState::id); return id != 0 && it != m_boats.end() ? &*it : nullptr; };
        if (boat.hang.ship) {
            m_sim->sea->setTime(m_time + kServerStep);
            if (const BoatState* ship = named(boat.hang.ship)) stepHanging(boat, *ship, *m_sim->sea, dt);
            else boat.hang = {};
            continue;
        }
        BoatState* ship = named(boat.tow.ship);
        if (ship) tendRope(boat, *ship, boat.tow.point == 0 ? towed[ship->id]++ : 0, dt);
        if (!boat.tow.ship) ship = nullptr;

        solids.clear();
        const float half = boatModel(boat.type).halfLength;
        m_sim->colliders->gather({boat.position.x, boat.position.z}, half + 1.0f, solids);
        std::erase_if(solids, [](const Solid& s) { return s.top() < -0.4f; });
        for (const BoatState& other : ships)
            if (other.id != boat.id && !other.hang.ship && !other.awash() && glm::length(other.position - boat.position) < half + boatModel(other.type).halfLength + 3.0f) appendHullBoxes(other, solids);
        TowLine line;
        if (ship) line = towLine(boat, *ship);
        const glm::vec3 post = line.post;
        const int substeps = static_cast<int>(std::lround(kServerStep / static_cast<double>(kBoatStep)));
        for (int i = 0; i < substeps; ++i) {
            m_sim->sea->setTime(m_time + (i + 1) * static_cast<double>(kBoatStep));
            line.post = post - line.velocity * (static_cast<float>(substeps - 1 - i) * kBoatStep); // the ship is there already
            stepBoat(boat, {*m_sim->sea, *m_sim->world, solids, ship ? &line : nullptr}, kBoatStep);
        }
        if (ship) ship->velocity -= std::exchange(boat.strain, glm::vec3(0.0f)) / boatModel(ship->type).mass;
        boat.strain = glm::vec3(0.0f);

        const bool company = std::ranges::any_of(m_clients, [&](const auto& e) { return glm::length(worldPose(e.second.state, ships).position - boat.position) < kNearby; });
        boat.stray = boat.tow.ship || company || m_clients.empty() ? 0.0f : boat.stray + dt;
        if (boat.stray > kStray && !isPierBoat(boat.id)) bringHome(boat);
    }
}

void GameServer::run(std::stop_token stop) {
    const FineTimer fineTimer;
    using Clock = std::chrono::steady_clock;
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(kServerStep));
    auto next = Clock::now();
    while (!stop.stop_requested()) {
        bool idle = false;
        {
            std::scoped_lock lock(m_mutex);
            Stopwatch watch;
            step();
            const auto ms = static_cast<float>(watch.milliseconds());
            m_stepMs += (ms - m_stepMs) * 0.02f;
            m_slowestMs = std::max(m_slowestMs, ms);
            ++m_steps;
            idle = m_pauseWhenEmpty && m_clients.empty();
        }
        next += period;
        if (Clock::now() > next + std::chrono::milliseconds(250)) next = Clock::now(); // was suspended: don't race to catch up
        std::this_thread::sleep_until(next); // also when idle: a flood of packets must not make it spin
        if (idle) {
            m_socket.wait(kIdleWait);
            next = Clock::now();
        }
    }
    std::scoped_lock lock(m_mutex);
    for (const auto& [address, client] : m_clients) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Bye, .session = client.session};
        serialize(w, h);
        m_socket.send(address, w.data());
    }
}

void GameServer::receivePackets() {
    for (int n = 0; n < kMaxPacketsPerStep; ++n) {
        const auto packet = m_socket.receive();
        if (!packet) break;
        const auto& [from, data] = *packet;
        ByteReader r(data);
        MessageHeader h;
        serialize(r, h);
        if (!r.ok() || h.magic != kProtocolMagic) continue;
        const auto it = m_clients.find(from);
        Client* known = it != m_clients.end() && it->second.session == h.session ? &it->second : nullptr;

        if (h.type == MessageType::Hello) {
            uint32_t revision = 0;
            uint64_t token = 0;
            std::string name;
            r.value(revision);
            r.value(token);
            r.text(name, kMaxNameLength);
            Appearance look;
            serialize(r, look);
            if (!r.ok()) continue;
            if (!known) {
                if (const uint64_t expected = m_tokens.of(from, h.session); token != expected) {
                    ByteWriter w; // smaller than the Hello
                    MessageHeader challenge{.type = MessageType::Challenge, .session = h.session};
                    serialize(w, challenge);
                    w.value(expected);
                    m_socket.send(from, w.data());
                    continue;
                }
                if (it == m_clients.end() && m_clients.size() >= kMaxPlayers) {
                    ByteWriter w;
                    MessageHeader full{.type = MessageType::Full, .session = h.session};
                    serialize(w, full);
                    m_socket.send(from, w.data());
                    continue;
                }
                Client c;
                c.address = from;
                c.session = h.session;
                for (uint8_t id = 1; c.id == 0; ++id)
                    if (std::ranges::none_of(m_clients, [&](const auto& e) { return e.second.id == id && e.first != from; })) c.id = id;
                std::erase_if(name, [](char ch) { return static_cast<unsigned char>(ch) < 32 || static_cast<unsigned char>(ch) > 126; });
                if (name.empty()) name = std::format("Sailor {}", c.id);
                dismissSilent(name, from);
                c.name = freeName(name, from);
                c.look = look;
                if (it != m_clients.end()) keepPack(it->second, m_packs); // back again before we knew that they had gone
                c.ownsName = c.name == name;
                c.state.pack = firstPack();
                if (const auto kept = std::ranges::find(m_packs, c.name, &std::pair<std::string, Pack>::first); c.ownsName && kept != m_packs.end()) c.state.pack = kept->second;
                c.joined = c.lookedNew = m_time;
                arrive(c);
                known = &(m_clients[from] = std::move(c));
                log::info("Server: {} joined from {} ({} aboard)", known->name, from.toString(), m_clients.size());
            }
            known->lastHeard = m_time;
            if (revision != m_revision) sendConfig(*known);
        } else if (known && h.type == MessageType::Input) {
            known->lastHeard = m_time;
            uint8_t count = 0;
            r.value(count);
            for (int i = 0; i < std::min<int>(count, kInputsPerPacket); ++i) {
                PlayerInput in;
                serialize(r, in);
                if (!r.ok()) break;
                if (std::abs(in.yaw) > 100.0f) in.yaw = 0.0f; // no client sends that; it would overflow for everybody
                if (std::max(std::abs(in.mark.x), std::abs(in.mark.y)) > 1e6f) in.mark = glm::vec2(0.0f);
                const uint32_t newest = known->queue.empty() ? known->lastSequence : known->queue.back().sequence;
                if (in.sequence > newest && known->queue.size() < 120) known->queue.push_back(in);
            }
        } else if (known && h.type == MessageType::Look) {
            Appearance look;
            serialize(r, look);
            if (r.ok() && known->spawned && nearTownsperson(known->state, TownRole::Barber, m_boats, *m_sim) && known->look != look) known->look = look, known->lookedNew = m_time;
        } else if (known && h.type == MessageType::Sketch) {
            BuildSketch sketch;
            serialize(r, sketch);
            if (!r.ok() || !known->spawned || (m_time - known->sketched < 0.04 && sketch.doing != BuildSketch::Doing::Nothing)) continue;
            known->sketched = m_time, sketch.player = known->id;
            for (const auto& [address, c] : m_clients)
                if (c.id != known->id) {
                    ByteWriter w;
                    MessageHeader passed{.type = MessageType::Sketch, .session = c.session};
                    serialize(w, passed), serialize(w, sketch);
                    m_socket.send(address, w.data());
                }
        } else if (known && h.type == MessageType::Ship) {
            uint16_t type = 0;
            bool final = false;
            r.value(type);
            r.value(final);
            if (r.ok() && type < boatTypes().size() && m_choosing && known->id == m_chooser) chooseShip(type, final);
        } else if (known && h.type == MessageType::Design) {
            receiveDesign(*known, r);
        } else if (known && h.type == MessageType::Bye) {
            log::info("Server: {} left ({} aboard)", known->name, m_clients.size() - 1);
            keepPack(*known, m_packs), depart(*known, false);
            m_adventure.leave(known->id);
            m_clients.erase(it);
        }
    }
    std::erase_if(m_clients, [&](const auto& e) {
        const bool gone = m_time - e.second.lastHeard > kClientTimeout;
        if (gone) {
            log::info("Server: lost the connection to {}", e.second.name);
            keepPack(e.second, m_packs), depart(e.second, true);
            m_adventure.leave(e.second.id);
        }
        return gone;
    });
}

// Whoever came first, or the next if they have left.
void GameServer::appointChooser() {
    if (!m_choosing || m_clients.empty()) return void(m_chooser = 0);
    const auto who = [](const auto& e) { return e.second.id; };
    if (!std::ranges::contains(m_clients, m_chooser, who)) m_chooser = who(*std::ranges::min_element(m_clients, {}, who)), m_waited = 0.0;
    if (m_clients.size() > 1 && (m_waited += kServerStep) > kChoiceTime) m_choosing = false, m_chooser = 0; // perhaps they are not even there
}

// The one they look at is at the pier at once. Everybody starts again aboard her.
void GameServer::chooseShip(uint16_t type, bool final) {
    if (type != m_config.ship || m_pendingConfig) {
        if (!m_pendingConfig) m_pendingConfig = m_config;
        m_pendingConfig->ship = type;
    }
    if (!final) return;
    for (const auto& [address, c] : m_clients)
        if (c.id == m_chooser) m_flagOwner = m_boats.front().owner = c.name;
    m_choosing = false, m_chooser = 0;
    m_flagDesign = 0;
    log::info("Server: they take the {}", boatTypes()[type].name);
}

// All parts of it arrive again and again until the answer has got through.
void GameServer::receiveDesign(Client& c, ByteReader& r) {
    uint16_t request = 0;
    uint8_t part = 0, parts = 0;
    r.value(request);
    r.value(part);
    r.value(parts);
    if (!r.ok() || request == 0 || part >= parts || parts > kMaxDesignParts || r.rest().empty() || r.rest().size() > kPartSize || !c.spawned) return;
    if (request != c.answered) {
        if (c.upload.request != request || c.upload.parts.size() != parts) c.upload = {request, std::vector<std::vector<uint8_t>>(parts)};
        c.upload.parts[part].assign(r.rest().begin(), r.rest().end());
        if (std::ranges::any_of(c.upload.parts, [](const auto& p) { return p.empty(); })) return;
        std::vector<uint8_t> all;
        for (const auto& p : c.upload.parts) all.insert(all.end(), p.begin(), p.end());
        c.upload = {};
        const std::optional<ShipDesign> design = decodeDesign(all);
        c.answer = design ? bring(c, *design) : BringResult::Unusable;
        c.answered = request;
    } else if (part != 0) return; // one answer for all of them
    ByteWriter w;
    MessageHeader h{.type = MessageType::Brought, .session = c.session};
    serialize(w, h);
    w.value(c.answered);
    w.value(c.answer);
    m_socket.send(c.address, w.data());
}

BringResult GameServer::bring(Client& c, const ShipDesign& design) {
    if (m_config.designing) return BringResult::NotHere;
    if (m_choosing) {
        if (c.id != m_chooser) return BringResult::NotHere;
        chooseShip(design.type, true);
        m_flagDesign = m_adventure.addDesign(design), m_flagType = design.type;
        m_boats.front().design = m_boats.front().type == design.type ? m_flagDesign : uint16_t{0};
        return BringResult::Welcome;
    }
    // Here already, perhaps since the last time they played? Then as she is now, or with what they have changed at home.
    for (BoatState& boat : std::span(m_boats).first(crewShips().size()))
        if (boat.design && boat.type == design.type && (boat.owner == c.name || !isHere(boat.owner)) && m_adventure.knownDesign(design.id, {&boat, 1})) {
            m_adventure.refit(boat.design, design);
            boat.owner = c.name;
            return goAboard(c, boat.id);
        }
    if (!makeRoom(c)) return BringResult::NoRoom;
    std::optional<BoatState> ship = berthBeside(design.type);
    if (!ship) return BringResult::NoRoom;
    ship->design = m_adventure.addDesign(design);
    return fitNew(c, std::move(*ship), design.name);
}

void GameServer::sendAway(uint16_t id) {
    for (BoatState& tender : m_boats)
        if (tender.tow.ship == id || tender.hang.ship == id) {
            if (isPierBoat(tender.id)) tender.tow = {}, tender.hang = {};
            else bringHome(tender);
        }
    m_adventure.shipGone(id);
    std::erase_if(m_boats, [&](const BoatState& b) { return b.id == id; });
    for (auto& [address, client] : m_clients)
        if (client.state.ship == id) client.state.ship = m_boats.front().id;
    std::erase_if(m_crews, [&](const auto& c) { return c.second == id; });
    m_adventure.forgetDesigns(m_boats);
}

void GameServer::sendConfig(const Client& client) {
    const auto parts = static_cast<uint8_t>((m_encodedConfig.size() + kConfigPartSize - 1) / kConfigPartSize);
    for (uint8_t i = 0; i < parts; ++i) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Config, .session = client.session};
        serialize(w, h);
        w.value(m_revision);
        w.value(i);
        w.value(parts);
        const size_t begin = i * kConfigPartSize;
        w.bytes(std::span(m_encodedConfig).subspan(begin, std::min(kConfigPartSize, m_encodedConfig.size() - begin)));
        m_socket.send(client.address, w.data());
    }
}

void GameServer::stepClient(Client& c) {
    c.budget = std::min(c.budget + 1.0f, kMaxBudget);
    if (!c.spawned) {
        m_adventure.leave(c.id);
        const BoatState* own = shipOf(c.state, m_boats);
        placeOnBoat(c.state, own ? *own : m_boats.front(), static_cast<size_t>(c.id - 1));
        if (!c.state.ship) c.state.ship = m_boats.front().id;
        c.spawned = true;
    }
    if (const BoatState* own = c.berth ? findBoat(m_boats, c.berth) : nullptr) { // they have brought her, and go aboard as soon as she is there in what they see
        if (!m_history.empty() && findBoat(m_history.at(c.lastViewTime), c.berth)) {
            m_adventure.leave(c.id);
            placeOnBoat(c.state, *own, static_cast<size_t>(c.id - 1));
            c.berth = 0;
        }
    } else c.berth = 0;
    // One input per step, however unevenly they arrive, so others see smooth movement.
    // What the first burst leaves in the queue becomes the buffer for the next gap.
    const size_t allowed = c.queue.size() > 20 ? 4 : c.queue.size() > 6 ? 2 : 1;
    size_t done = 0;
    while (done < std::min(allowed, c.queue.size()) && c.budget >= 1.0f) {
        const PlayerInput& in = c.queue[done++];
        c.budget -= 1.0f;
        // The world as this player saw it: with that, their own prediction comes out exactly right.
        const double when = std::clamp(in.viewTime, std::max(c.lastViewTime, m_time - 1.0), std::max(c.lastViewTime, m_time));
        c.lastViewTime = when;
        c.lastSequence = in.sequence;
        const std::vector<BoatState> seen = m_history.empty() ? allShips() : m_history.at(when);
        m_sim->sea->setTime(when);
        const PlayerEnvironment env{seen, *m_sim->sea, *m_sim->world, *m_sim->colliders, [&](uint16_t boat, int station) {
                                        return isTrader(boat) || std::ranges::any_of(m_clients, [&](const auto& e) {
                                            return e.second.id != c.id && e.second.state.boat == boat && e.second.state.station == station;
                                        }) || (isHand(c.id) && std::ranges::any_of(m_hands, [&](const auto& e) { // the hired hands make room for everybody
                                            return e.first != c.id && e.second.state.boat == boat && e.second.state.station == station;
                                        }));
                                    }, &m_adventure.state().arsenal, m_adventure.state().yard.has(Refit::Helmets) ? kHelmetLungs : kLungs};
        const bool chosen = in.target != static_cast<uint16_t>(Gear::Any);
        const auto mooring = usesGear(in, Gear::Mooring) && !c.state.use && !c.state.lineOut ? reachableMooring(c.state, seen, *m_sim->colliders, chosen) : std::nullopt;
        auto tender = usesGear(in, Gear::Tender) ? reachableTender(c.state, seen, chosen) : std::nullopt;
        if (!tender && chosen && usesGear(in, Gear::Rope)) tender = reachableRope(c.state, seen);
        if (tender && mooring && yieldsToMooring(*tender, c.state)) tender.reset();
        const BoatState* frame = findBoat(seen, c.state.boat);
        if ((in.buttons & buttons::Return) && (!frame || isTrader(frame->id) || frame->spec().tender) && c.state.carrying) m_adventure.drop(c.id, c.state, seen, *m_sim); // no short cut for treasure
        if (faints(c.state) && shipOf(c.state, seen)) {
            if (c.state.carrying) m_adventure.drop(c.id, c.state, seen, *m_sim);
            m_adventure.announce(EventKind::Fainted, 0, c.id);
        }
        const bool free = c.state.station < 0 && !c.state.use && !c.state.lineOut && c.state.mode == PlayerMode::Walk;
        const uint8_t salvo = c.state.salvo;
        stepPlayer(c.state, in, env, kPlayerStep);
        if (c.state.salvo != salvo) { // from where and when they saw it go off: they have been shown the same
            for (Shot& shot : discharge(c.id, c.state, m_adventure.state().arsenal, seen, when)) m_shots.fire(shot);
            m_adventure.spend(weapons()[c.state.weapon].ammo);
        }
        const auto forCrew = [&] { // told to a hired hand, or about one?
            const auto crew = players(), hired = hands();
            return m_crew.obey(c.id, c.state, in.target, aroundCrew(seen, crew, hired));
        };
        const auto pushes = [&] {
            if (static_cast<Order>(in.target >> 8) != Order::PushShip) return false;
            const bool already = m_pushing.contains(c.id); // until she floats freely, not just until she lifts
            if (const BoatState* ship = pushable(c.state, m_boats, *m_sim->world, already ? 1.0f : 0.6f); ship && ship->id == in.extra) m_pushing[c.id] = {ship->id, m_time + kPushLasts};
            return true;
        };
        if (isHand(c.id) || !(in.buttons & buttons::Order) || pushes() || sign(c, in) || (!forCrew() && !m_land.obey(c.id, c.state, in, seen))) m_adventure.act(c.id, c.state, in, seen, *m_sim);
        m_land.work(c.id, c.state, seen, kPlayerStep);
        if (tender) applyTender(m_boats, *tender);
        else if (mooring)
            for (BoatState& boat : m_boats)
                if (boat.id == mooring->boat) applyMooring(boat, *mooring);
        if (usesGear(in, Gear::Bell) && free && !mooring && !tender)
            for (BoatState& boat : m_boats)
                if (reachableBell(c.state, boat)) {
                    ++boat.bell;
                    if (m_time - boat.rung > kBellQuiet) m_adventure.announce(EventKind::BellRung, boat.id, c.id); // once, however long they go on
                    boat.rung = m_time;
                }
        // Hands on the ship's gear act on the ship as it is now.
        const auto under = std::ranges::find(m_boats, c.state.boat, &BoatState::id);
        const uint16_t planks = m_adventure.state().stores.of(Provision::Wood);
        uint16_t left = planks;
        workOnHull(c.work, c.state, in, under != m_boats.end() ? &*under : nullptr, kPlayerStep, &left);
        if (left < planks) m_adventure.useUp(Provision::Wood, static_cast<uint16_t>(planks - left));
        if (auto shot = workGun(c.gun, c.state, in, under != m_boats.end() ? &*under : nullptr, kPlayerStep)) shot->shooter = c.id, shot->fired = m_time, m_shots.fire(*shot);
        if (c.state.station >= 0)
            for (BoatState& boat : m_boats)
                if (boat.id == c.state.boat)
                    operateStation(boat, boat.spec().stations[static_cast<size_t>(c.state.station)],
                                   glm::clamp(glm::vec2(in.moveX, in.moveY), -1.0f, 1.0f), kPlayerStep);
        if ((in.buttons & buttons::Refloat) && m_time - m_lastRefloat > kRefloatInterval) {
            m_lastRefloat = m_time;
            size_t which = 0; // the one they are on, or the flagship
            for (size_t i = 0; i < m_boats.size(); ++i)
                if (m_boats[i].id == c.state.boat) which = i;
            refloat(which);
        }
    }
    c.queue.erase(c.queue.begin(), c.queue.begin() + static_cast<std::ptrdiff_t>(done));
    m_sim->prefetch(worldPose(c.state, isTrader(c.state.boat) ? std::span<const BoatState>(m_traders.ships()) : std::span<const BoatState>(m_boats)).position);
}

std::vector<CrewMind::Person> GameServer::players() {
    std::vector<CrewMind::Person> list;
    for (auto& [address, c] : m_clients)
        if (c.spawned) list.push_back({c.id, &c.state});
    return list;
}
std::vector<CrewMind::Person> GameServer::hands() {
    std::vector<CrewMind::Person> list;
    for (auto& [id, c] : m_hands)
        if (c.spawned) list.push_back({id, &c.state});
    return list;
}
CrewMind::Around GameServer::aroundCrew(std::span<const BoatState> ships, std::span<const CrewMind::Person> players, std::span<const CrewMind::Person> hands) {
    return {ships, m_boats.front().id, *m_sim, m_adventure, players, hands, m_time};
}

void GameServer::muster() {
    std::erase_if(m_hands, [&](const auto& e) {
        const Hand* hand = m_crew.anybody(e.first, m_time);
        const bool gone = !hand || hand->key != e.second.session;
        if (gone) m_adventure.leave(e.first);
        return gone;
    });
    const auto enlist = [&](const Hand& hand, bool aboard) -> Client* {
        const auto [it, fresh] = m_hands.try_emplace(hand.id);
        Client& c = it->second;
        if (const Appearance look = aboard ? inUniform(hand.look, m_crew.book().uniform) : hand.look; fresh || c.look != look) c.look = look, c.lookedNew = m_time;
        if (!fresh) return nullptr;
        c.id = hand.id, c.session = hand.key, c.name = hand.name;
        c.joined = c.lastViewTime = m_time;
        return &c;
    };
    for (const Hand& hand : m_crew.book().hands) enlist(hand, true);
    for (const Castaway& who : m_crew.book().castaways)
        if (m_time < who.until)
            if (Client* c = enlist(who.hand, false)) c->state = {}, c->state.position = who.beach + glm::vec3(0.0f, 0.1f, 0.0f), c->state.grounded = true, c->spawned = true;
}

// The hired hands press keys like everybody else, only that nobody has to send them.
void GameServer::stepCrew() {
    muster();
    if (m_hands.empty()) return;
    constexpr auto dt = static_cast<float>(kServerStep);
    for (auto& [id, c] : m_hands)
        if (!c.spawned) placeOnBoat(c.state, m_boats.front(), static_cast<size_t>(id - kFirstHand) + 2), c.state.ship = m_boats.front().id, c.spawned = true;
    const std::vector<CrewMind::Person> crew = players(), hired = hands();
    const auto now = [&] { m_sim->sea->setTime(m_time); };
    now();
    const std::vector<BoatState> ships = allShips();
    m_crew.step(aroundCrew(ships, crew, hired), dt);
    for (auto& [id, c] : m_hands) {
        now();
        const std::vector<BoatState> seen = allShips(); // the last one may have turned the wheel
        const auto in = m_crew.think(id, c.state, aroundCrew(seen, crew, hired), dt);
        if (!in) continue;
        c.queue = {*in};
        stepClient(c);
    }
    for (const uint8_t line : m_crew.takeCastOff())
        if (line < m_boats.front().lines.size()) m_boats.front().lines[line] = {};
    if (const auto side = m_crew.takeTie()) tieAlongside(m_boats.front(), *side, *m_sim->colliders);
    now();
    m_crew.publish();
}

void GameServer::stepShots() {
    std::vector<BoatState> ships = allShips();
    std::vector<Mark> people;
    for (const auto& [address, c] : m_clients)
        if (c.spawned) people.push_back({c.id, worldPose(c.state, ships).position});
    for (const auto& [id, c] : m_hands)
        if (c.spawned) people.push_back({id, worldPose(c.state, ships).position});
    for (const Strike& strike : m_shots.step(m_time, ships, *m_sim, people)) {
        if (strike.shot.end == ShotEnd::Person) knock(strike.shot);
        if (strike.shot.end == ShotEnd::Ground && !strike.shot.pellet) score(strike.shot);
        if (!strike.boat || !m_config.damage || shotType(strike.shot.kind).hole == 0) continue;
        const auto boat = std::ranges::find(m_boats, strike.boat->id, &BoatState::id);
        if (boat == m_boats.end()) continue; // nothing holes the ships of the islanders
        if (const int hole = holeFrom(strike)) springLeak(*boat, strike.local, hole);
        boat->spin += boat->rotation * glm::vec3(0.0f, 0.0f, strike.velocity.x > 0.0f ? -shotType(strike.shot.kind).kick : shotType(strike.shot.kind).kick);
        if (m_time - boat->struck > kStruckQuiet) m_adventure.announce(EventKind::Struck, boat->id, strike.shot.shooter); // one broadside is one piece of news
        boat->struck = m_time;
    }
}

// Nobody gets hurt: they are only sent flying.
void GameServer::knock(const Shot& shot) {
    const auto it = std::ranges::find_if(m_clients, [&](const auto& e) { return e.second.id == shot.struck; });
    const auto hand = m_hands.find(shot.struck);
    if (it == m_clients.end() && hand == m_hands.end()) return;
    PlayerState& p = hand != m_hands.end() ? hand->second.state : it->second.state;
    if (p.station >= 0 || p.use || p.mode == PlayerMode::Climb) return; // they hold on to something
    const glm::vec3 blow = shot.velocityAt(shot.flight);
    const float share = parries(p, m_boats, blow) ? 0.2f : 1.0f;
    const glm::vec2 way = glm::normalize(glm::vec2(blow.x, blow.z) + glm::vec2(1e-5f, 0.0f));
    glm::vec3 push{way.x, 0.45f, way.y};
    if (const BoatState* boat = p.boat ? findBoat(m_boats, p.boat) : nullptr) push = glm::conjugate(boat->rotation) * push;
    p.velocity += push * (shot.push * share);
    p.velocity.y = std::min(p.velocity.y, 6.0f); // a whole charge of shot at once
    if (const float fast = glm::length(p.velocity); fast > 16.0f) p.velocity *= 16.0f / fast;
    if (share == 1.0f) p.grounded = false;
}

void GameServer::score(const Shot& shot) {
    if (shot.kind != ShotKind::MusketBall && shot.kind != ShotKind::Arrow) return;
    const glm::vec3 at = shot.at(shot.flight);
    const auto village = villageAround(at, *m_sim);
    if (!village) return;
    for (const IslandLayout::Target& t : village->targets) {
        const glm::vec3 d = at - t.centre, face{std::sin(t.yaw), 0.0f, std::cos(t.yaw)};
        const float off = glm::length(d - face * glm::dot(d, face));
        if (glm::length(d) > 0.95f || off > kTargetRadius) continue;
        m_adventure.announce(EventKind::TargetHit, static_cast<uint16_t>(2 * (5 - std::min(static_cast<int>(off / kTargetRadius * 5.0f), 4))), shot.shooter);
        return;
    }
}

void GameServer::step() {
    if (m_pendingConfig) {
        const bool rebuild = !sameWorld(*m_pendingConfig, m_config), relaunch = m_pendingConfig->ship != m_config.ship || m_pendingConfig->fleet != m_config.fleet;
        m_config = std::move(*m_pendingConfig);
        m_pendingConfig.reset();
        ++m_revision;
        if (m_config.ship != m_flagType) m_flagDesign = 0; // somebody has taken another
        m_adventure.setDesigning(m_config.designing);
        if (rebuild) {
            buildWorld();
        } else {
            m_encodedConfig = encodeConfig(m_config);
            m_sim->configure(m_config);
            const uint16_t ship = m_config.ship;
            if (relaunch && m_config.fleet == (std::ranges::count_if(crewShips().subspan(1), [](const BoatState& b) { return !b.design && b.owner.empty(); }) > 0) && boatTypes()[m_boats.front().type].family == boatTypes()[ship].family) m_boats.front().type = ship, m_boats.front().design = m_flagDesign; // only the style changes: sail on
            else if (relaunch) launchBoats();
        }
    }
    receivePackets();
    appointChooser();
    claimFlagship();
    if (m_pauseWhenEmpty && m_clients.empty()) return;
    m_adventure.fitOut(m_boats);
    for (auto& [address, client] : m_clients) stepClient(client);
    stepCrew();
    m_adventure.fitOut(m_boats);

    std::vector<Solid> solids;
    const int substeps = static_cast<int>(std::lround(kServerStep / static_cast<double>(kBoatStep)));
    std::erase_if(m_pushing, [&](const auto& e) { return e.second.second < m_time; });
    for (BoatState& boat : m_boats) {
        if (boat.spec().tender) continue; // too light to be felt by a ship
        m_sim->prefetch(boat.position);
        solids.clear();
        m_sim->colliders->gather({boat.position.x, boat.position.z}, boatModel(boat.type).halfLength + 1.0f, solids);
        std::erase_if(solids, [&](const Solid& s) { return s.top() < boatModel(boat.type).lowest - 0.1f; });
        for (const BoatState& other : m_boats)
            if (other.id != boat.id && !other.spec().tender && glm::length(other.position - boat.position) < boatModel(boat.type).halfLength + boatModel(other.type).halfLength + 3.0f) appendHullBoxes(other, solids);
        for (const BoatState& other : m_traders.ships())
            if (glm::length(other.position - boat.position) < boatModel(boat.type).halfLength + boatModel(other.type).halfLength + 3.0f) appendHullBoxes(other, solids);
        std::optional<Shove> shove;
        if (const auto people = std::ranges::count_if(m_pushing, [&](const auto& e) { return e.second.first == boat.id; })) {
            shove = shoveOf(boat, *m_sim->world, static_cast<int>(people));
            boat.holding = boat.dropping = false, boat.cable = 0.0f; // the anchor is taken up first
        }
        for (int i = 0; i < substeps; ++i) {
            m_sim->sea->setTime(m_time + (i + 1) * static_cast<double>(kBoatStep));
            stepBoat(boat, {*m_sim->sea, *m_sim->world, solids, nullptr, &boat == &m_boats.front() && !m_hands.empty() && m_crew.warping() ? &*m_crew.warping() : nullptr, shove ? &*shove : nullptr}, kBoatStep);
        }
        if (!m_config.damage) {
            boat.leaks = {};
            boat.water = 0.0f;
            boat.blow = {};
            continue;
        }
        const bool manned = std::ranges::any_of(m_clients, [&](const auto& e) { return e.second.state.boat == boat.id; });
        const DamageEvent event = stepDamage(boat, m_sim->sea->weather({boat.position.x, boat.position.z}).x, manned, m_rng, static_cast<float>(kServerStep));
        if (event == DamageEvent::Lost) {
            for (auto& [address, client] : m_clients) // up in the rigging
                if (client.state.boat == boat.id) client.state.station = -1, changeFrame(client.state, 0, m_boats);
            for (auto& [id, hand] : m_hands)
                if (hand.state.boat == boat.id) hand.state.station = -1, changeFrame(hand.state, 0, m_boats);
            m_adventure.shipLost(boat, *m_sim);
            refloat(static_cast<size_t>(&boat - m_boats.data()));
        }
        if (event != DamageEvent::None && (manned || &boat == &m_boats.front()))
            m_adventure.announce(event == DamageEvent::Holed ? EventKind::Holed : event == DamageEvent::Foundering ? EventKind::Foundering : EventKind::ShipLost, boat.id);
    }
    m_land.mend(m_boats, static_cast<float>(kServerStep));
    stepTenders();
    m_time += kServerStep;
    m_sim->sea->setTime(m_time);
    stepTraders();
    stepShots();
    const std::vector<BoatState> ships = allShips();
    std::vector<Adventure::Person> people;
    for (auto& [address, client] : m_clients) people.push_back({client.id, &client.state});
    for (auto& [id, hand] : m_hands) people.push_back({id, &hand.state});
    const size_t bodies = people.size();
    for (const Homesteads::Person& p : m_land.pushers()) people.push_back({p.id, p.state});
    m_adventure.step(people, ships, *m_sim, static_cast<float>(kServerStep));
    std::vector<Homesteads::Person> settlers;
    for (const Adventure::Person& p : std::span(people).first(bodies)) settlers.push_back({p.id, p.state});
    m_land.step(settlers, static_cast<float>(kServerStep));
    m_history.push(m_time, ships);
    if (++m_tick % kStepsPerSnapshot == 0) sendSnapshots();
}

std::vector<BoatState> GameServer::allShips() const {
    std::vector<BoatState> ships = m_boats;
    ships.insert(ships.end(), m_traders.ships().begin(), m_traders.ships().end());
    return ships;
}

void GameServer::stepTraders() {
    const std::vector<BoatState> ships = allShips();
    std::vector<glm::vec2> people;
    std::vector<uint16_t> boarded;
    for (const auto& [address, client] : m_clients) {
        if (!client.spawned) continue;
        const glm::vec3 p = worldPose(client.state, ships).position;
        people.emplace_back(p.x, p.z);
        boarded.push_back(client.state.boat);
    }
    m_traders.step(m_choosing ? 0 : m_config.traders, {*m_sim, crewShips(), people, boarded, &m_land}, static_cast<float>(kServerStep));
    for (const uint16_t id : m_traders.takeGone()) m_adventure.shipGone(id);
}

void GameServer::deliver(const NetAddress& to, uint64_t session, std::span<const uint8_t> message) {
    if (message.size() <= kMaxPacketSize) return m_socket.send(to, message);
    const size_t parts = (message.size() + kPartSize - 1) / kPartSize;
    if (parts > kMaxParts) return log::error("Server: a message of {} bytes is too long", message.size());
    ++m_cutUp;
    for (size_t i = 0; i < parts; ++i) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Part, .session = session};
        serialize(w, h);
        w.value(m_cutUp);
        w.value(static_cast<uint8_t>(i));
        w.value(static_cast<uint8_t>(parts));
        w.bytes(message.subspan(i * kPartSize, std::min(kPartSize, message.size() - i * kPartSize)));
        m_socket.send(to, w.data());
    }
}

void GameServer::sendSnapshots() {
    Snapshot s;
    s.time = m_time;
    s.configRevision = m_revision;
    s.boats = allShips();
    s.choosing = m_chooser;
    for (auto& [address, c] : m_clients)
        if (std::exchange(c.toldShip, c.state.ship) != c.state.ship) c.lookedNew = m_time;
    for (const auto& [address, c] : m_clients) s.players.push_back({c.id, c.name, c.state, c.look});
    for (const auto& [id, c] : m_hands) s.players.push_back({id, c.name, c.state, c.look});
    std::vector<double> news; // when each of them last became somebody else
    for (const auto& [address, c] : m_clients) news.push_back(c.lookedNew);
    for (const auto& [id, c] : m_hands) news.push_back(c.lookedNew);
    for (const auto& [address, c] : m_clients) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Snapshot, .session = c.session};
        serialize(w, h);
        s.you = c.id;
        s.acknowledged = c.lastSequence;
        s.asked = c.asked;
        for (size_t i = 0; i < s.players.size(); ++i) s.players[i].introduced = m_time - std::max(news[i], c.joined) < 1.0 || (m_tick / kStepsPerSnapshot + s.players[i].id) % 15 == 0;
        serialize(w, s);
        deliver(address, c.session, w.data());
    }
    AdventureState a = m_adventure.state();
    a.time = m_time;
    for (const auto& [address, c] : m_clients) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Adventure, .session = c.session};
        serialize(w, h);
        serialize(w, a);
        deliver(address, c.session, w.data());
    }
    // What is in the air or has just ended; the rest every second, for whoever missed it or has just come.
    std::vector<Shot> shots;
    for (const Shot& shot : m_shots.list())
        if (shot.end == ShotEnd::Flying || m_time - shot.over() < 0.4 || (m_tick / kStepsPerSnapshot + shot.id) % 30 == 0) shots.push_back(shot);
    for (size_t first = 0; first < shots.size(); first += kShotsPerPacket) {
        std::vector<Shot> some(shots.begin() + static_cast<std::ptrdiff_t>(first), shots.begin() + static_cast<std::ptrdiff_t>(std::min(first + kShotsPerPacket, shots.size())));
        for (const auto& [address, c] : m_clients) {
            ByteWriter w;
            MessageHeader h{.type = MessageType::Shots, .session = c.session};
            serialize(w, h);
            serializeList(w, some, kShotsPerPacket);
            deliver(address, c.session, w.data());
        }
    }
    SeaChart chart = m_adventure.chart(); // as with the furniture below
    for (auto& [address, c] : m_clients) {
        auto& [revision, times] = c.charted;
        if (revision != chart.revision) revision = chart.revision, times = 0;
        if (times >= 3 && (m_tick / kStepsPerSnapshot + 11) % 30 != 0) continue;
        ++times;
        ByteWriter w;
        MessageHeader h{.type = MessageType::Chart, .session = c.session};
        serialize(w, h);
        serialize(w, chart);
        deliver(address, c.session, w.data());
    }
    TackleBox tackle = m_adventure.tackle();
    for (auto& [address, c] : m_clients) {
        auto& [revision, times] = c.tackled;
        if (revision != tackle.revision) revision = tackle.revision, times = 0;
        if (times >= 3 && (m_tick / kStepsPerSnapshot + 19) % 30 != 0) continue;
        ++times;
        ByteWriter w;
        MessageHeader h{.type = MessageType::Tackle, .session = c.session};
        serialize(w, h);
        serialize(w, tackle);
        deliver(address, c.session, w.data());
    }
    ForageBox forage = m_adventure.forage();
    for (auto& [address, c] : m_clients) {
        auto& [revision, times] = c.foraged;
        if (revision != forage.revision) revision = forage.revision, times = 0;
        if (times >= 3 && (m_tick / kStepsPerSnapshot + 27) % 30 != 0) continue;
        ++times;
        ByteWriter w;
        MessageHeader h{.type = MessageType::Forage, .session = c.session};
        serialize(w, h);
        serialize(w, forage);
        deliver(address, c.session, w.data());
    }
    enrol();
    for (auto& [address, c] : m_clients) {
        auto& [revision, times] = c.enrolled;
        if (revision != m_roll.revision) revision = m_roll.revision, times = 0;
        if (times >= 3 && (m_tick / kStepsPerSnapshot + 23) % 30 != 0) continue;
        ++times;
        ByteWriter w;
        MessageHeader h{.type = MessageType::Roll, .session = c.session};
        serialize(w, h);
        serialize(w, m_roll);
        deliver(address, c.session, w.data());
    }
    CrewBook crew = m_crew.book();
    for (auto& [address, c] : m_clients) {
        auto& [revision, times] = c.mustered;
        if (revision != crew.revision) revision = crew.revision, times = 0;
        if (times >= 3 && (m_tick / kStepsPerSnapshot + 5) % 30 != 0) continue;
        ++times;
        ByteWriter w;
        MessageHeader h{.type = MessageType::Crew, .session = c.session};
        serialize(w, h);
        serialize(w, crew);
        deliver(address, c.session, w.data());
    }
    sendLand();
    // Furniture seldom changes: three times when it does, then every second in case all were lost.
    for (auto& [address, c] : m_clients)
        for (size_t i = 0; i < m_adventure.ships().size(); ++i) {
            FittedBoat ship = m_adventure.ships()[i];
            if (const BoatState* boat = findBoat(m_boats, ship.boat); boat && boat->spec().tender) continue; // there is none in a rowing boat
            auto& [revision, times] = c.fitted[ship.boat];
            if (revision != ship.revision) revision = ship.revision, times = 0;
            if (times >= 3 && (m_tick / kStepsPerSnapshot + i * 7) % 30 != 0) continue;
            ++times;
            ByteWriter w;
            MessageHeader h{.type = MessageType::Fittings, .session = c.session};
            serialize(w, h);
            serialize(w, ship);
            deliver(address, c.session, w.data());
        }
}

// The islands of the crew's own. Like the furniture; but there can be a great many tiles of dug ground: only a few of them
// at a time, and then one after the other for whoever missed some.
void GameServer::sendLand() {
    const uint64_t beat = m_tick / kStepsPerSnapshot;
    const auto send = [&](const NetAddress& address, uint64_t session, MessageType type, auto&& write) {
        ByteWriter w;
        MessageHeader h{.type = type, .session = session};
        serialize(w, h);
        write(w);
        deliver(address, session, w.data());
    };
    std::vector<Homestead> lands = m_land.lands();
    std::vector<Felled> felled;
    for (const FelledTree& t : m_land.felled()) felled.push_back(t.what);
    for (auto& [address, c] : m_clients) {
        for (size_t i = 0; i < lands.size(); ++i) {
            Homestead& land = lands[i];
            const auto due = [&](std::pair<uint32_t, int>& told, uint32_t is, uint64_t every, uint64_t offset) {
                if (told.first != is) told = {is, 0};
                if (told.second >= 3 && (beat + offset) % every != 0) return false;
                return ++told.second, true;
            };
            if (due(c.settled[{land.cellX, land.cellZ}], land.built, 90, i * 13)) send(address, c.session, MessageType::Homestead, [&](ByteWriter& w) { serialize(w, land); });
            if (due(c.yards[{land.cellX, land.cellZ}], land.revision, 20, i * 7))
                send(address, c.session, MessageType::Yard, [&](ByteWriter& w) {
                    serializeYard(w, land);
                    w.value(static_cast<uint8_t>(land.settlers.size()));
                    for (const Settler& s : land.settlers) w.value(s.id);
                });
            for (Settler& s : land.settlers)
                if (due(c.settlers[s.id], s.revision, 45, s.id * 5u))
                    send(address, c.session, MessageType::Settler, [&](ByteWriter& w) { w.value(land.cellX), w.value(land.cellZ), serialize(w, s); });
        }
        if (auto& [revision, times] = c.felled; revision != m_land.felledRevision() || times < 3 || (beat + 9) % 90 == 0) {
            if (revision != m_land.felledRevision()) revision = m_land.felledRevision(), times = 0;
            ++times;
            send(address, c.session, MessageType::Felled, [&](ByteWriter& w) { w.value(revision), serializeList<uint16_t>(w, felled, kMaxFelled); });
        }
        const auto& tiles = m_land.tiles();
        int left = 6;
        const auto tile = [&](const Homesteads::Tile& t) {
            const WorldEdits::Tile points = m_sim->world->edits().tile(t.key);
            send(address, c.session, MessageType::Land, [&](ByteWriter& w) {
                w.value(t.key.x), w.value(t.key.z), w.value(t.revision);
                for (const int16_t p : points) w.value(p);
            });
        };
        for (const Homesteads::Tile& t : tiles) {
            auto& [revision, times] = c.dug[t.key];
            if (revision != t.revision) revision = t.revision, times = 0;
            if (times >= 3 || left == 0) continue;
            ++times, --left;
            tile(t);
        }
        if (left == 6 && !tiles.empty() && beat % 3 == 0) tile(tiles[beat / 3 % tiles.size()]);
    }
}

} // namespace ocean
