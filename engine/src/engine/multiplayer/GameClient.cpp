#include "engine/multiplayer/GameClient.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/core/Log.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <random>
#include <tuple>
#include <utility>

namespace ocean {

namespace {
constexpr double kSnapshotInterval = kServerStep * kStepsPerSnapshot;
constexpr double kLostAfter = 4.0;
constexpr double kSilentAfter = 0.75; // it may have been started again: say hello

float wrapAngle(float a) { return std::remainder(a, glm::two_pi<float>()); }
} // namespace

GameClient::GameClient(JobSystem& jobs) : m_jobs(jobs) {}
GameClient::~GameClient() {
    if (m_session == 0) return;
    m_socket.setConditions({});
    for (int i = 0; i < 3; ++i) { // may get lost; the server also notices by itself
        ByteWriter w;
        MessageHeader h{.type = MessageType::Bye, .session = m_session};
        serialize(w, h);
        m_socket.send(m_server, w.data());
    }
}

double GameClient::now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool GameClient::connect(const NetAddress& server, const std::string& name, const NetConditions& conditions) {
    if (!m_socket.bind(0)) {
        log::error("Client: cannot open a network socket");
        return false;
    }
    m_socket.setConditions(conditions);
    m_server = server;
    m_name = name;
    std::random_device random;
    m_session = (static_cast<uint64_t>(random()) << 32 | random()) | 1u;
    m_lastHeard = now();
    return true;
}

void GameClient::setLook(const Appearance& look) {
    if (m_session == 0) m_look = look;
    else m_wish = look, m_wishedAt = now(), m_lastWish = 0.0;
}

void GameClient::sendLook(double now) {
    if (!m_wish || now - m_lastWish < 0.1) return;
    if (now - m_wishedAt > 2.0) return m_wish.reset(); // walked away from the mirror
    m_lastWish = now;
    ByteWriter w;
    MessageHeader h{.type = MessageType::Look, .session = m_session};
    serialize(w, h);
    serialize(w, *m_wish);
    m_socket.send(m_server, w.data());
}

void GameClient::sendSketch(double now) {
    if (now - m_lastSketch < 0.1) return;
    if (m_sketched) m_sketchEnds = 3;
    else if (m_sketchEnds-- > 0) m_sketch = {};
    else return void(m_sketchEnds = 0);
    m_sketched = false, m_lastSketch = now;
    ByteWriter w;
    MessageHeader h{.type = MessageType::Sketch, .session = m_session};
    serialize(w, h);
    serialize(w, m_sketch);
    m_socket.send(m_server, w.data());
}

void GameClient::showSketches(double now, float dt) {
    std::erase_if(m_heard, [&](const auto& e) { return e.second.first.doing == BuildSketch::Doing::Nothing || now - e.second.second > 2.0; });
    std::vector<BuildSketch> shown;
    for (const auto& [id, heard] : m_heard) {
        BuildSketch s = heard.first;
        const auto before = std::ranges::find(m_sketches, id, &BuildSketch::player);
        if (before != m_sketches.end() && before->doing == s.doing && before->kind == s.kind && glm::length(before->at - s.at) < 12.0f) {
            const float k = 1.0f - std::exp(-14.0f * dt);
            s.at = glm::mix(before->at, s.at, k), s.yaw = before->yaw + k * std::remainder(s.yaw - before->yaw, glm::two_pi<float>());
        }
        shown.push_back(s);
    }
    m_sketches = std::move(shown);
}

void GameClient::chooseShip(uint16_t type, bool final) {
    if (m_ship != std::pair(type, final)) m_ship = {type, final}, m_lastShip = 0.0;
}

void GameClient::sendShip(double now) {
    if (!m_ship || now - m_lastShip < 0.1) return;
    m_lastShip = now;
    ByteWriter w;
    MessageHeader h{.type = MessageType::Ship, .session = m_session};
    serialize(w, h);
    w.value(m_ship->first);
    w.value(m_ship->second);
    m_socket.send(m_server, w.data());
}

void GameClient::bringShip(const ShipDesign& design) {
    m_design = {.request = static_cast<uint16_t>(m_design.request % 0xffff + 1), .data = encodeDesign(design)};
    m_ship.reset();
}

const std::string& GameClient::nameOf(uint8_t player) const {
    static const std::string nobody;
    const auto known = m_known.find(player);
    return known != m_known.end() ? known->second.name : nobody;
}
const std::string& GameClient::ownerOf(uint16_t ship) const {
    static const std::string nobody;
    const auto known = std::ranges::find(m_roll.ships, ship, &std::pair<uint16_t, std::string>::first);
    return known != m_roll.ships.end() ? known->second : nobody;
}

void GameClient::sendDesign(double now) {
    if (!bringing() || now - m_design.sent < 0.25) return;
    m_design.sent = now;
    const size_t parts = (m_design.data.size() + kPartSize - 1) / kPartSize;
    for (size_t i = 0; i < parts; ++i) {
        ByteWriter w;
        MessageHeader h{.type = MessageType::Design, .session = m_session};
        serialize(w, h);
        w.value(m_design.request);
        w.value(static_cast<uint8_t>(i));
        w.value(static_cast<uint8_t>(parts));
        w.bytes(std::span(m_design.data).subspan(i * kPartSize, std::min(kPartSize, m_design.data.size() - i * kPartSize)));
        m_socket.send(m_server, w.data());
    }
}

void GameClient::sendHello() {
    ByteWriter w;
    MessageHeader h{.type = MessageType::Hello, .session = m_session};
    serialize(w, h);
    w.value(m_revision);
    w.value(m_token);
    w.text(m_name, kMaxNameLength);
    serialize(w, m_look);
    m_socket.send(m_server, w.data());
}

void GameClient::receivePackets(double now) {
    while (const auto packet = m_socket.receive())
        if (packet->first == m_server) take(packet->second, now);
}

// Whole again once all its parts are there; true then.
bool GameClient::join(ByteReader& r, std::vector<uint8_t>& whole) {
    uint16_t number = 0;
    uint8_t part = 0, parts = 0;
    r.value(number);
    r.value(part);
    r.value(parts);
    if (!r.ok() || part >= parts || parts > kMaxParts || r.rest().empty()) return false;
    auto it = std::ranges::find(m_cutUp, number, &CutUp::number);
    if (it == m_cutUp.end() || it->parts.size() != parts) {
        if (it != m_cutUp.end()) m_cutUp.erase(it);
        if (m_cutUp.size() >= 16) m_cutUp.pop_front(); // the rest of it was lost
        m_cutUp.push_back({number, std::vector<std::vector<uint8_t>>(parts)});
        it = std::prev(m_cutUp.end());
    }
    it->parts[part].assign(r.rest().begin(), r.rest().end());
    if (std::ranges::any_of(it->parts, [](const auto& p) { return p.empty(); })) return false;
    for (const auto& p : it->parts) whole.insert(whole.end(), p.begin(), p.end());
    m_cutUp.erase(it);
    return true;
}

void GameClient::take(std::span<const uint8_t> data, double now, bool joined) {
    ByteReader r(data);
    MessageHeader h;
    serialize(r, h);
    if (!r.ok() || h.magic != kProtocolMagic || h.session != m_session) return;
    m_lastHeard = now;
    if (h.type == MessageType::Part) {
        std::vector<uint8_t> whole;
        if (!joined && join(r, whole)) take(whole, now, true); // no parts of parts
        return;
    }
    if (h.type == MessageType::Config) {
        uint32_t revision = 0;
        uint8_t part = 0, parts = 0;
        r.value(revision);
        r.value(part);
        r.value(parts);
        if (!r.ok() || part >= parts || revision == m_revision) return;
        if (revision != m_partsRevision || m_configParts.size() != parts) m_configParts.assign(parts, {});
        m_partsRevision = revision;
        m_configParts[part].assign(r.rest().begin(), r.rest().end());
        if (std::ranges::any_of(m_configParts, [](const auto& p) { return p.empty(); })) return;
        std::vector<uint8_t> all;
        for (const auto& p : m_configParts) all.insert(all.end(), p.begin(), p.end());
        m_configParts.clear();
        SessionConfig config;
        if (!decodeConfig(all, config)) {
            log::error("Client: the server runs a different version of the game");
            return;
        }
        m_revision = m_wantedRevision = revision;
        applyConfig(std::move(config));
    } else if (h.type == MessageType::Snapshot) {
        Snapshot s;
        serialize(r, s);
        if (r.ok()) onSnapshot(s, now);
    } else if (h.type == MessageType::Adventure) {
        AdventureState a;
        serialize(r, a);
        if (!r.ok() || !m_sim) return;
        if (!m_adventures.empty() && a.time < m_adventures.back().time - 5.0) m_adventures.clear();
        if (!m_adventures.empty() && a.time <= m_adventures.back().time) return;
        m_adventures.push_back(std::move(a));
        while (m_adventures.size() > 2 && m_adventures[1].time < m_viewTime) m_adventures.pop_front();
        if (m_adventures.size() > 60) m_adventures.pop_front();
    } else if (h.type == MessageType::Fittings) {
        FittedBoat f;
        serialize(r, f);
        if (!r.ok()) return;
        const auto known = std::ranges::find(m_fitted, f.boat, &FittedBoat::boat);
        if (known == m_fitted.end()) m_fitted.push_back(std::move(f));
        else if (f.revision > known->revision) *known = std::move(f);
    } else if (h.type == MessageType::Sketch) {
        BuildSketch sketch;
        serialize(r, sketch);
        if (r.ok()) m_heard[sketch.player] = {sketch, now};
    } else if (h.type == MessageType::Brought) {
        uint16_t request = 0;
        BringResult answer = BringResult::None;
        r.value(request);
        r.value(answer);
        if (r.ok() && request == m_design.request && answer <= BringResult::NotHere) m_design.answer = answer;
    } else if (h.type == MessageType::Chart) {
        SeaChart c;
        serialize(r, c);
        if (r.ok() && m_sim && c.revision > m_chart.revision) m_chart = std::move(c);
    } else if (h.type == MessageType::Shots) {
        std::vector<Shot> shots;
        serializeList(r, shots, kShotsPerPacket);
        if (r.ok() && m_sim)
            for (const Shot& shot : shots) learnOf(shot);
    } else if (h.type == MessageType::Tackle) {
        TackleBox b;
        serialize(r, b);
        if (r.ok() && m_sim && b.revision > m_tackle.revision) m_tackle = std::move(b);
    } else if (h.type == MessageType::Forage) {
        ForageBox b;
        serialize(r, b);
        if (r.ok() && m_sim && b.revision > m_forage.revision) {
            m_forage = std::move(b);
            m_sim->picked.clear();
            for (const Picked& p : m_forage.picked) m_sim->picked.push_back(p.key);
            m_sim->salvaged = m_forage.salvaged;
        }
    } else if (h.type == MessageType::Crew) {
        CrewBook b;
        serialize(r, b);
        if (r.ok() && m_sim && b.revision > m_crew.revision) m_crew = std::move(b);
    } else if (h.type == MessageType::Roll) {
        ShipRoll roll;
        serialize(r, roll);
        if (r.ok() && roll.revision > m_roll.revision) m_roll = std::move(roll);
    } else if (h.type == MessageType::Homestead) {
        Homestead land;
        serialize(r, land);
        if (!r.ok() || !m_sim) return;
        auto known = std::ranges::find_if(m_sim->homesteads, [&](const Homestead& o) { return o.cellX == land.cellX && o.cellZ == land.cellZ; });
        if (known != m_sim->homesteads.end() && known->revision >= land.revision) return;
        const auto alike = [](const Built& a, const Built& b) { return a.id == b.id && a.kind == b.kind && a.position == b.position && a.yaw == b.yaw && a.plan == b.plan; };
        const bool same = known != m_sim->homesteads.end() && std::ranges::equal(known->pieces, land.pieces, alike) && std::ranges::equal(known->works, land.works, {}, &Work::step, &Work::step); // only the yard is another
        if (known == m_sim->homesteads.end()) known = m_sim->homesteads.insert(known, std::move(land));
        else land.settlers = std::move(known->settlers), *known = std::move(land);
        if (!same) rebuildLand(*known);
    } else if (h.type == MessageType::Yard) {
        Homestead yard;
        serializeYard(r, yard);
        uint8_t count = 0;
        r.value(count);
        std::vector<uint8_t> living(std::min<size_t>(count, kMostSettlers));
        for (uint8_t& id : living) r.value(id);
        if (!r.ok() || !m_sim) return;
        const auto known = std::ranges::find_if(m_sim->homesteads, [&](const Homestead& o) { return o.cellX == yard.cellX && o.cellZ == yard.cellZ; });
        if (known == m_sim->homesteads.end() || known->built != yard.built || known->revision > yard.revision) return; // the buildings are still on their way
        yard.pieces = std::move(known->pieces), yard.settlers = std::move(known->settlers);
        std::erase_if(yard.settlers, [&](const Settler& s) { return std::ranges::find(living, s.id) == living.end(); });
        *known = std::move(yard);
    } else if (h.type == MessageType::Settler) {
        int16_t cellX = 0, cellZ = 0;
        Settler s;
        r.value(cellX), r.value(cellZ);
        serialize(r, s);
        if (!r.ok() || !m_sim) return;
        const auto known = std::ranges::find_if(m_sim->homesteads, [&](const Homestead& o) { return o.cellX == cellX && o.cellZ == cellZ; });
        if (known == m_sim->homesteads.end()) return;
        const auto before = std::ranges::find(known->settlers, s.id, &Settler::id);
        if (before == known->settlers.end()) known->settlers.push_back(std::move(s));
        else if (before->revision < s.revision) *before = std::move(s);
    } else if (h.type == MessageType::Felled) {
        uint32_t revision = 0;
        std::vector<Felled> all;
        r.value(revision);
        serializeList<uint16_t>(r, all, kMaxFelled);
        if (!r.ok() || !m_sim || revision <= m_felledRevision) return;
        m_felledRevision = revision;
        m_sim->world->edits().setFelled(all);
    } else if (h.type == MessageType::Land) {
        WorldEdits::TileKey key;
        uint32_t revision = 0;
        WorldEdits::Tile tile{};
        r.value(key.x), r.value(key.z), r.value(revision);
        for (int16_t& p : tile) r.value(p);
        if (!r.ok() || !m_sim || revision <= m_tiles[key]) return;
        m_tiles[key] = revision;
        m_sim->world->edits().setTile(key, tile);
        m_dug = std::chrono::steady_clock::now();
    } else if (h.type == MessageType::Bye) {
        m_status = Status::Lost;
    } else if (h.type == MessageType::Challenge) {
        uint64_t token = 0;
        r.value(token);
        if (!r.ok() || token == m_token) return;
        if (std::exchange(m_token, token) != 0) forgetServer(); // every server has its own: this is a new one
        m_lastHello = -1.0; // answer at once
    } else if (h.type == MessageType::Full) {
        m_status = Status::Full;
    }
}

void GameClient::applyConfig(SessionConfig config) {
    const bool rebuild = !m_sim || !sameWorld(config, m_config);
    m_config = std::move(config);
    ++m_configGeneration;
    if (rebuild) {
        m_sim = std::make_unique<SimulationWorld>(m_config, m_jobs);
        m_history.clear();
        m_received.clear();
        m_adventures.clear();
        m_adventure = {};
        m_chart = {};
        m_forage = {};
        m_crew = {};
        m_tiles.clear(), m_felledRevision = 0, m_dug.reset();
        m_shots.clear();
        m_ownShots.clear();
        m_pending.clear();
        m_haveSelf = false;
        ++m_worldGeneration;
    } else {
        m_sim->configure(m_config);
    }
}

// Another server answers there now. Its clock and its revisions have nothing to do with the last one's.
void GameClient::forgetServer() {
    m_received.clear();
    m_history.clear();
    m_offsets.clear();
    m_adventures.clear();
    m_pending.clear();
    m_fitted.clear();
    m_solids.clear();
    m_shots.clear();
    m_ownShots.clear();
    m_glides.clear();
    m_known.clear();
    m_cutUp.clear();
    m_chart = {};
    m_tackle = {};
    m_forage = {};
    m_crew = {};
    m_roll = {};
    if (m_sim) { // whatever was built there was another server's
        for (const Homestead& h : m_sim->homesteads)
            if (const auto island = m_sim->world->islandInCell(h.cellX, h.cellZ)) m_sim->world->edits().setBuilt(island->id(), island->center, island->radius, nullptr);
        m_sim->homesteads.clear();
        m_sim->world->edits().setFelled({});
        for (const auto& [key, revision] : m_tiles) m_sim->world->edits().setTile(key, {});
    }
    m_tiles.clear(), m_felledRevision = 0, m_dug.reset();
    m_jitter = 0.0f;
    m_haveSelf = m_clockSet = false;
    m_revision = 0;
}

void GameClient::onSnapshot(Snapshot& s, double now) {
    if (!m_received.empty() && s.time < m_received.back().time - 5.0) { // the server was restarted
        forgetServer();
    }
    for (PlayerSnapshot& p : s.players) { // also while the configuration is still on its way: it is not said every time
        if (p.introduced) m_known[p.id] = {p.name, p.look, p.state.ship};
        else if (const auto known = m_known.find(p.id); known != m_known.end()) {
            p.name = known->second.name, p.look = known->second.look;
            if (p.id != s.you) p.state.ship = known->second.ship;
        }
        else p.look = Appearance::ordinary();
    }
    m_wantedRevision = s.configRevision;
    if (!m_sim || s.configRevision != m_revision) return; // the configuration comes first
    if (!m_received.empty() && s.time <= m_received.back().time) return; // late or out of order
    m_status = Status::Playing; // connected at last, found again, or somebody has made room
    ++m_stats.snapshots;

    // Clock: the packet that travelled fastest tells the time best.
    const double offset = s.time - now;
    m_offsets.emplace_back(now, offset);
    while (now - m_offsets.front().first > 3.0) m_offsets.pop_front();
    double best = offset;
    for (const auto& o : m_offsets) best = std::max(best, o.second);
    m_jitter = std::max(static_cast<float>(best - offset), m_jitter * 0.985f); // rises at once, relaxes over seconds

    fitOut(s.boats);
    m_history.push(s.time, s.boats);
    m_received.push_back({s.time, s.players});
    while (m_received.size() > 2 && m_received.front().time < s.time - kHistorySeconds) m_received.pop_front();
    m_id = s.you;
    m_choosing = s.choosing;
    m_asked = s.asked;
    if (m_ship && (m_choosing != m_id || (!m_ship->second && !s.boats.empty() && s.boats.front().type == m_ship->first))) m_ship.reset(); // she is there
    const auto me = std::ranges::find(s.players, m_id, &PlayerSnapshot::id);
    if (me != s.players.end()) {
        reconcile(me->state, s.acknowledged);
        m_look = me->look;
        if (m_wish == m_look) m_wish.reset();
    }
}

void GameClient::fitOut(std::vector<BoatState>& boats) {
    std::erase_if(m_fitted, [&](const FittedBoat& f) { return std::ranges::none_of(boats, [&](const BoatState& b) { return b.id == f.boat; }); });
    for (BoatState& boat : boats) {
        const auto f = std::ranges::find(m_fitted, boat.id, &FittedBoat::boat);
        if (f == m_fitted.end()) continue;
        Fitted& own = m_solids[boat.id];
        if (!own.solids || own.revision != f->revision || own.type != boat.type) own = {f->revision, boat.type, solidsWith(boat.spec(), f->fittings)};
        boat.fitted = own.solids;
    }
}

void GameClient::reconcile(const PlayerState& truth, uint32_t acknowledged) {
    if (!m_haveSelf) {
        m_state = m_previous = m_shown = truth;
        m_yaw = truth.yaw;
        m_pitch = truth.pitch;
        m_haveSelf = true;
        m_pending.clear();
        return;
    }
    const PlayerState* expected = nullptr;
    while (!m_pending.empty() && m_pending.front().input.sequence <= acknowledged) {
        if (m_pending.front().input.sequence == acknowledged) {
            expected = &m_pending.front().result;
            m_stats.roundTrip += (static_cast<float>(now() - m_pending.front().sentAt) - m_stats.roundTrip) * 0.05f;
            if (expected->boat == truth.boat && expected->ship == truth.ship && expected->station == truth.station && expected->mode == truth.mode && expected->use == truth.use && expected->carrying == truth.carrying && expected->pack == truth.pack && expected->held == truth.held && expected->rod == truth.rod && expected->bobber == truth.bobber && expected->lineOut == truth.lineOut && std::abs(expected->fed - truth.fed) < 0.5f &&
                expected->tool == truth.tool && expected->canful == truth.canful && expected->bucketFull == truth.bucketFull && expected->weapon == truth.weapon && expected->handling == truth.handling && expected->loaded == truth.loaded && expected->salvo == truth.salvo &&
                glm::length(expected->position - truth.position) < 0.01f && glm::length(expected->velocity - truth.velocity) < 0.1f) {
                if (truth.use) m_state.charge = truth.charge; // what is on the fire: only the server knows
                m_pending.pop_front();
                return; // the prediction was right
            }
        }
        m_pending.pop_front();
    }
    if (!expected && acknowledged != 0) return; // already judged

    // Start again from the truth and repeat what the server has not seen yet.
    const PlayerState before = m_state;
    PlayerState state = truth;
    for (Pending& p : m_pending) {
        predict(state, p.input);
        p.result = state;
    }
    m_state = state;
    const std::vector<BoatState> boats = m_history.at(m_viewTime);
    const PlayerPose old = worldPose(before, boats), corrected = worldPose(m_state, boats);
    m_stats.correction = glm::length(old.position - corrected.position);
    if (m_stats.correction < 0.005f && before.boat == m_state.boat) return;
    if (m_stats.correction > 0.005f) ++m_stats.corrections;
    if (before.boat != m_state.boat) m_yaw = wrapAngle(m_yaw + old.yaw - before.yaw - (corrected.yaw - m_state.yaw));
    PlayerState shift = before;
    changeFrame(shift, m_state.boat, boats);
    changeFrame(m_previous, m_state.boat, boats);
    const glm::vec3 delta = shift.position - m_state.position;
    m_previous.position -= delta;
    if (glm::length(delta) < 3.0f) m_error += delta; // glide there
    else {
        m_error = glm::vec3(0.0f);
        m_previous = m_state;
    }
}

void GameClient::advanceClock(double now, float dt) {
    if (m_offsets.empty()) return;
    double best = m_offsets.front().second;
    for (const auto& o : m_offsets) best = std::max(best, o.second);
    // One snapshot interval to interpolate in, half of one in hand, and what the network's jitter needs.
    const double delay = 1.5 * kSnapshotInterval + std::clamp(static_cast<double>(m_jitter), 0.0, 0.25);
    const double target = now + best - delay;
    const double error = target - (m_viewTime + static_cast<double>(dt));
    if (!m_clockSet || std::abs(error) > 0.5) {
        m_viewTime = target;
        m_clockSet = true;
    } else { // time runs up to 5 % faster or slower, never backwards
        m_viewTime += static_cast<double>(dt) * (1.0 + std::clamp(error * 1.5, -0.05, 0.05));
    }
    m_stats.delay = static_cast<float>(now + best - m_viewTime);
}

bool GameClient::stationTaken(uint16_t boat, int station) const {
    if (isTrader(boat)) return true; // her own crew
    if (m_received.empty()) return false;
    return std::ranges::any_of(m_received.back().players, [&](const PlayerSnapshot& p) { return p.id != m_id && !isHand(p.id) && p.state.boat == boat && p.state.station == station; }); // hired hands make room
}

std::optional<TenderAction> GameClient::tender() const {
    const auto action = reachableTender(m_state, m_boats);
    return action && yieldsToMooring(*action, m_state) && mooring() ? std::nullopt : action;
}
std::optional<MooringAction> GameClient::mooring() const {
    return m_sim && !m_state.use && !m_state.lineOut ? reachableMooring(m_state, m_boats, *m_sim->colliders) : std::nullopt;
}
bool GameClient::pierWithinReach() const {
    const BoatState* boat = m_sim && m_state.boat ? findBoat(m_boats, m_state.boat) : nullptr;
    return boat && !isTrader(boat->id) && ocean::pierWithinReach(*boat, *m_sim->colliders);
}

GameClient::Options GameClient::options() const {
    Options o;
    if (!m_sim || m_state.lineOut) return o;
    PlayerState state = m_state;
    state.yaw = m_yaw;
    state.pitch = m_pitch;
    std::vector<Seat> seats;
    if (!m_received.empty())
        for (const PlayerSnapshot& p : m_received.back().players)
            if (p.id != m_id && p.state.use) seats.push_back({p.state.boat, p.state.position});
    auto things = stacked(findInteractions(m_id, state, m_adventure.items, m_fitted, m_boats, *m_sim, m_adventure.deliveries, m_adventure.chats, m_adventure.taken, seats));
    if (!state.carrying && !state.use && state.station < 0 && state.mode == PlayerMode::Walk) // the hired hands
        for (const PlayerSnapshot& p : m_others) {
            if (!isHand(p.id) || p.state.boat != state.boat) continue;
            const glm::vec3 to = p.state.position + glm::vec3(0.0f, 1.25f, 0.0f) - state.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
            const float away = glm::length(to), aim = glm::dot(to / std::max(away, 0.01f), glm::vec3(std::sin(m_yaw) * std::cos(m_pitch), std::sin(m_pitch), std::cos(m_yaw) * std::cos(m_pitch)));
            if (away < 2.6f && aim > 0.88f) things.push_back({Interaction::Kind::Hand, p.id, aim, worldPose(p.state, m_boats).position + glm::vec3(0.0f, 1.25f, 0.0f)});
        }
    if (!state.carrying && !state.use && state.mode == PlayerMode::Walk && !state.boat)
        if (const Homestead* land = homestead())
            for (const Settler& s : land->settlers) {
                const SettlerBody body = bodyOf(s, m_viewTime);
                const glm::vec3 chest = body.state.position + glm::vec3(0.0f, body.state.use && uses()[body.state.use - 1u].stance == Stance::Lie ? 0.3f : 1.25f, 0.0f), to = chest - state.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
                const float away = glm::length(to), aim = glm::dot(to / std::max(away, 0.01f), glm::vec3(std::sin(m_yaw) * std::cos(m_pitch), std::sin(m_pitch), std::cos(m_yaw) * std::cos(m_pitch)));
                if (away < 2.8f && aim > 0.88f) things.insert(aim > 0.95f ? things.begin() : things.end(), {Interaction::Kind::Settler, s.id, aim, chest});
            }
    for (const Interaction& what : things) o.list.push_back({what});

    // The ship's gear
    Gear first = Gear::Any;
    if (!state.carrying && !state.use && state.station < 0 && state.mode == PlayerMode::Walk) {
        const BoatState* boat = state.boat ? findBoat(m_boats, state.boat) : nullptr;
        const int station = boat ? reachableStation(state, *boat) : -1;
        const bool rigging = boat && reachableRigging(state, *boat) >= 0, bell = boat && reachableBell(state, *boat);
        first = tender() ? Gear::Tender : mooring() ? Gear::Mooring : rigging ? Gear::Rigging : bell ? Gear::Bell : station >= 0 ? Gear::Station : Gear::Any;
        const auto offer = [&](Gear gear, bool there) {
            if (there) o.list.push_back({std::nullopt, gear});
        };
        offer(Gear::Tender, reachableTender(state, m_boats, true).has_value());
        offer(Gear::Rope, reachableRope(state, m_boats).has_value());
        offer(Gear::Mooring, reachableMooring(state, m_boats, *m_sim->colliders, true).has_value());
        offer(Gear::Rigging, rigging);
        offer(Gear::Bell, bell);
        offer(Gear::Station, station >= 0 && (first == Gear::Station || !stationTaken(state.boat, station)));
    }
    if (o.list.empty()) return o;
    // Gear comes before a thing they hardly look at, but for the rigging
    const bool gear = first != Gear::Any && (things.empty() || (first != Gear::Rigging && things.front().aim < 0.9f));
    const uint32_t usual = gear ? static_cast<uint32_t>(first) : o.list.front().key();
    std::ranges::sort(o.list, {}, &Option::key);
    const auto at = [&](uint32_t key) { return std::ranges::find(o.list, key, &Option::key); };
    const auto it = m_choice && at(*m_choice) != o.list.end() ? at(*m_choice) : at(usual);
    o.chosen = it != o.list.end() ? static_cast<size_t>(it - o.list.begin()) : 0;
    return o;
}
void GameClient::choose(int step) {
    const Options o = options();
    if (o.list.size() < 2 || step == 0) return;
    const auto last = static_cast<int>(o.list.size()) - 1;
    m_choice = o.list[static_cast<size_t>(std::clamp(static_cast<int>(o.chosen) + step, 0, last))].key();
}
std::optional<Interaction> GameClient::interaction() const {
    const Options o = options();
    return o.list.empty() ? std::nullopt : o.list[o.chosen].what;
}
std::optional<FindSpot> GameClient::find(uint16_t target) const {
    if (!m_sim) return std::nullopt;
    const glm::vec3 here = worldPose(m_state, m_boats).position;
    std::vector<FindSpot> spots;
    m_sim->forage->near(*m_sim, {here.x, here.z}, kItemReach + 0.5f, spots);
    const auto it = std::ranges::find(spots, target, &FindSpot::target);
    return it != spots.end() ? std::optional(*it) : std::nullopt;
}
const ItemState* GameClient::item(uint16_t id) const {
    const auto it = std::ranges::find(m_adventure.items, id, &ItemState::id);
    return it != m_adventure.items.end() ? &*it : nullptr;
}

const Fitting* GameClient::fitting(uint16_t id) const {
    const auto ship = std::ranges::find(m_fitted, m_state.boat, &FittedBoat::boat);
    if (ship == m_fitted.end()) return nullptr;
    const auto it = std::ranges::find(ship->fittings, id, &Fitting::id);
    return it != ship->fittings.end() ? &*it : nullptr;
}
std::optional<Placement> GameClient::placement() const {
    const BoatState* boat = m_sim && m_state.carrying && m_state.boat && m_state.station < 0 && !m_state.use ? findBoat(m_boats, m_state.boat) : nullptr;
    const auto ship = std::ranges::find(m_fitted, m_state.boat, &FittedBoat::boat);
    if (!boat || ship == m_fitted.end() || boat->spec().tender || itemTypes()[m_state.carrying - 1u].wagon || itemTypes()[m_state.carrying - 1u].pet) return std::nullopt; // no room for furniture
    PlayerState state = m_state;
    state.yaw = m_yaw;
    state.pitch = m_pitch;
    std::vector<glm::vec3> people{state.position};
    for (const PlayerSnapshot& p : m_others)
        if (p.state.boat == state.boat) people.push_back(p.state.position);
    return placementFor(itemTypes()[m_state.carrying - 1u], m_turn, gazeAboard(state, *boat), boat->spec(), ship->fittings, people);
}

void GameClient::learnOf(Shot shot) {
    const auto known = std::ranges::find_if(m_shots, [&](const Shot& s) { return s.id == shot.id && s.fired == shot.fired; });
    if (known == m_shots.end()) {
        if (!shot.salvo || shot.shooter != m_id) shot.heard = m_viewTime; // our own have been shown already
        m_shots.push_back(shot);
    } else if (known->end == ShotEnd::Flying) shot.heard = known->heard, *known = shot; // otherwise an old packet has overtaken a new one
}

void GameClient::updateShots() {
    std::erase_if(m_shots, [&](const Shot& s) { return m_viewTime > s.over() + static_cast<double>(s.end == ShotEnd::Flying ? 1.0f : shotType(s.kind).trace); });
    std::erase_if(m_ownShots, [&](const Shot& own) { return m_viewTime > own.fired + 1.0 || std::ranges::any_of(m_shots, [&](const Shot& s) { return s.same(own); }); });
    m_shownShots = m_shots;
    m_shownShots.insert(m_shownShots.end(), m_ownShots.begin(), m_ownShots.end());
}

std::array<uint8_t, kRodCount> GameClient::rack() const {
    std::vector<uint8_t> out{m_state.rod};
    if (!m_received.empty())
        for (const PlayerSnapshot& p : m_received.back().players)
            if (p.id != m_id) out.push_back(p.state.rod);
    for (const ItemState& i : m_adventure.items) // and those that somebody has put down
        if (i.spec().gear == Tool::Rod) out.push_back(static_cast<uint8_t>(i.spec().kind + 1));
    return rodsInRack(m_tackle, out);
}
std::optional<FishingLine> GameClient::line() const {
    const auto it = std::ranges::find(m_adventure.lines, m_id, &FishingLine::player);
    return it != m_adventure.lines.end() ? std::optional(*it) : std::nullopt;
}

void GameClient::rebuildLand(const Homestead& land) {
    if (const auto island = m_sim->world->islandInCell(land.cellX, land.cellZ)) m_sim->world->edits().setBuilt(island->id(), island->center, island->radius, layoutOf(land, *m_sim->world, *island));
}
// Paths and fences follow the ground, and ships find room where it has been dug away: but not while they are still at it
void GameClient::followLand() {
    m_sim->colliders->followEdits();
    if (!m_dug || std::chrono::steady_clock::now() - *m_dug < std::chrono::milliseconds(500)) return;
    m_dug.reset();
    for (const Homestead& h : m_sim->homesteads) rebuildLand(h);
}
const std::vector<Homestead>& GameClient::homesteads() const {
    static const std::vector<Homestead> none;
    return m_sim ? m_sim->homesteads : none;
}
const Homestead* GameClient::homestead() const {
    return m_sim && m_haveSelf && !m_state.boat ? homesteadNear(m_sim->homesteads, *m_sim->world, {m_state.position.x, m_state.position.z}) : nullptr;
}
void GameClient::updateAdventure() {
    if (m_adventures.empty()) return;
    const AdventureState *a = &m_adventures.front(), *b = a;
    for (const AdventureState& s : m_adventures) {
        b = &s;
        if (s.time >= m_viewTime) break;
        a = &s;
    }
    const float t = b->time > a->time ? static_cast<float>(std::clamp((m_viewTime - a->time) / (b->time - a->time), 0.0, 1.0)) : 1.0f;
    m_adventure = *b;
    m_sim->festivals = festivalsOf(m_adventure.standings);
    m_sim->startled = m_adventure.startled;
    for (ItemState& item : m_adventure.items)
        if (const auto from = std::ranges::find(a->items, item.id, &ItemState::id); from != a->items.end() && from->holder == item.holder) item = interpolateItems(*from, item, t, m_boats);
    for (FishingLine& l : m_adventure.lines)
        if (const auto from = std::ranges::find(a->lines, l.player, &FishingLine::player); from != a->lines.end() && glm::length(from->bobber - l.bobber) < 4.0f) {
            l.bobber = glm::mix(from->bobber, l.bobber, t);
            l.length = glm::mix(from->length, l.length, t);
            l.tension = glm::mix(from->tension, l.tension, t);
            if (from->hasFish() && l.hasFish()) l.fish = glm::mix(from->fish, l.fish, t);
        }
}

void GameClient::predict(PlayerState& state, const PlayerInput& input) {
    const std::vector<BoatState> boats = m_history.at(input.viewTime);
    m_sim->sea->setTime(input.viewTime);
    const PlayerEnvironment env{boats, *m_sim->sea, *m_sim->world, *m_sim->colliders, [this](uint16_t b, int s) { return stationTaken(b, s); }, &m_adventure.arsenal, m_adventure.yard.has(Refit::Helmets) ? kHelmetLungs : kLungs};
    stepPlayer(state, input, env, kPlayerStep);
}

void GameClient::stepInput(const PlayerControls& c, double when) {
    PlayerInput in;
    in.sequence = ++m_sequence;
    in.viewTime = when;
    in.frame = m_state.boat;
    in.yaw = m_yaw;
    in.pitch = m_pitch;
    if (glm::length(c.move) < 0.1f) m_still = false;
    in.moveX = m_still ? 0.0f : c.move.x;
    in.moveY = m_still ? 0.0f : c.move.y;
    in.buttons = static_cast<uint16_t>((c.jump ? buttons::Jump : 0) | (c.run ? buttons::Run : 0) | (c.act ? buttons::Act : 0) | (c.aim ? buttons::Aim : 0) | (c.dive ? buttons::Dive : 0) | m_oneShot);
    in.tool = static_cast<uint8_t>(c.tool);
    in.weapon = c.weapon;
    in.turn = static_cast<uint8_t>(m_turn);
    in.target = m_target;
    if (m_order && !(in.buttons & (buttons::Grab | buttons::Use))) {
        in.buttons |= buttons::Order;
        in.target = std::exchange(m_order, uint16_t{0});
        in.mark = m_mark, in.height = m_height, in.angle = m_angle, in.extra = m_extra;
    }
    m_oneShot = 0;
    m_previous = m_state;
    const uint16_t frame = m_state.boat;
    predict(m_state, in);
    if (m_state.salvo != m_previous.salvo) // the bang comes with the click, not once the server has heard of it
        for (const Shot& shot : discharge(m_id, m_state, m_adventure.arsenal, m_history.at(when), when)) m_ownShots.push_back(shot);
    if (m_state.boat != frame) { // stepped on or off a boat: keep looking the same way
        m_yaw = wrapAngle(m_state.yaw);
        const std::vector<BoatState> boats = m_history.at(when);
        changeFrame(m_previous, m_state.boat, boats);
        const BoatState *from = findBoat(boats, frame), *to = findBoat(boats, m_state.boat);
        if (from) m_error = from->rotation * m_error;
        if (to) m_error = glm::conjugate(to->rotation) * m_error;
    }
    if (m_previous.use && !m_state.use && m_previous.boat == m_state.boat) { // got up: not in one jerk
        m_error += m_previous.position - m_state.position;
        m_previous.position = m_state.position;
    }
    m_pending.push_back({in, m_state, now()});
    if (m_pending.size() > 240) m_pending.pop_front();
}

void GameClient::sendInputs() {
    ByteWriter w;
    MessageHeader h{.type = MessageType::Input, .session = m_session};
    serialize(w, h);
    // The oldest unacknowledged first: the server needs them in order.
    const auto count = static_cast<uint8_t>(std::min(m_pending.size(), kInputsPerPacket));
    w.value(count);
    for (size_t i = 0; i < count; ++i) serialize(w, m_pending[i].input);
    m_socket.send(m_server, w.data());
}

void GameClient::interpolateOthers(float dt) {
    m_others.clear();
    if (m_received.empty()) return;
    const Received *a = &m_received.front(), *b = a;
    for (const Received& r : m_received) {
        b = &r;
        if (r.time >= m_viewTime) break;
        a = &r;
    }
    const float t = b->time > a->time ? static_cast<float>(std::clamp((m_viewTime - a->time) / (b->time - a->time), 0.0, 1.0)) : 1.0f;
    // Snapshots lost: people carry on the way they were going for a moment.
    const float overdue = std::clamp(static_cast<float>(m_viewTime - b->time), 0.0f, 0.15f);
    std::map<uint8_t, Glide> glides;
    for (const PlayerSnapshot& to : b->players) {
        if (to.id == m_id) continue;
        PlayerSnapshot shown = to;
        const auto from = std::ranges::find(a->players, to.id, &PlayerSnapshot::id);
        if (from != a->players.end()) {
            PlayerState start = from->state;
            changeFrame(start, to.state.boat, m_boats);
            if (glm::length(start.position - to.state.position) < 3.0f) {
                shown.state.position = glm::mix(start.position, to.state.position, t);
                shown.state.velocity = glm::mix(start.velocity, to.state.velocity, t);
                shown.state.yaw = start.yaw + wrapAngle(to.state.yaw - start.yaw) * t;
                shown.state.pitch = glm::mix(start.pitch, to.state.pitch, t);
            }
        }
        PlayerState& s = shown.state;
        if (overdue > 0.0f && s.station < 0) s.position += (s.boat || s.mode != PlayerMode::Walk ? s.velocity : s.velocity * glm::vec3(1, 0, 1)) * overdue;
        Glide glide{s.boat, s.position, s.velocity, glm::vec3(0.0f)};
        if (const auto last = m_glides.find(to.id); last != m_glides.end() && last->second.boat == s.boat) {
            const glm::vec3 surprise = last->second.position + last->second.velocity * dt - s.position;
            const float size = glm::length(surprise);
            glide.offset = last->second.offset * std::exp(-10.0f * dt);
            if (size > 0.03f && size < 1.5f) glide.offset += surprise; // further: they were moved, e.g. back to the ship
        }
        s.position += glide.offset;
        glides[to.id] = glide;
        m_others.push_back(std::move(shown));
    }
    m_glides = std::move(glides);
}

void GameClient::lookAround(glm::vec3 p) {
    if (m_sim) m_sim->prefetch(p);
}

void GameClient::update(float dt, const PlayerControls& controls) {
    if (m_session == 0) return;
    const double t = now();
    receivePackets(t);
    if (t - m_lastHeard > kLostAfter && m_status == Status::Playing) m_status = Status::Lost;
    if ((m_status != Status::Playing || m_wantedRevision != m_revision || t - m_lastHeard > kSilentAfter) && t - m_lastHello > 0.25) {
        sendHello();
        m_lastHello = t;
    }
    if (m_status == Status::Playing) sendLook(t), sendShip(t), sendDesign(t), sendSketch(t);
    showSketches(t, dt);
    advanceClock(t, dt);
    if (!playing() || !m_clockSet || m_history.empty()) return;

    m_yaw = wrapAngle(m_yaw + controls.look.x);
    if (m_state.carrying && itemTypes()[m_state.carrying - 1u].wagon && !m_state.use) m_yaw = m_state.yaw + std::clamp(wrapAngle(m_yaw - m_state.yaw), -0.8f, 0.8f); // it has to come along
    m_pitch = std::clamp(m_pitch + controls.look.y, -1.5f, 1.5f);
    m_turn = ((controls.turn % kTurnSteps) + kTurnSteps) % kTurnSteps;
    if (controls.order) m_order = controls.order, m_mark = controls.mark, m_height = controls.height, m_angle = controls.angle, m_extra = controls.extra;
    uint16_t use = 0;
    const Options all = m_choice || controls.use ? options() : Options{};
    if (m_choice && !std::ranges::contains(all.list, *m_choice, &Option::key)) m_choice.reset(); // it is out of reach
    if (controls.use) { // on the ship's gear, or on something lying or standing about?
        use = buttons::Use;
        m_target = static_cast<uint16_t>(all.list.empty() ? Gear::Any : all.list[all.chosen].gear);
        if (const auto what = all.list.empty() ? std::nullopt : all.list[all.chosen].what) {
            use = buttons::Grab;
            m_target = what->target;
            if (what->kind == Interaction::Kind::Yard) use = 0, m_order = orderFor(Order::Deposit, 0);
            if (what->kind == Interaction::Kind::Harvest) use = 0, m_order = orderFor(Order::Harvest, 0), m_extra = what->target;
            if (what->kind == Interaction::Kind::TakeFrom) use = 0, m_order = orderFor(Order::TakeFromWagon, 0), m_extra = what->target;
            const auto order = [&](Interaction::Kind kind, Order that, uint8_t which) { if (what->kind == kind) use = 0, m_order = orderFor(that, which), m_extra = what->target; };
            order(Interaction::Kind::Beast, Order::Tend, 0), order(Interaction::Kind::Tend, Order::Tend, 1), order(Interaction::Kind::Feed, Order::FeedPen, 1);
            order(Interaction::Kind::Pet, Order::StrokePet, 0), order(Interaction::Kind::CallPet, Order::CallPet, 0);
            if (what->kind == Interaction::Kind::Pen || what->kind == Interaction::Kind::Sow || what->kind == Interaction::Kind::Craft || what->kind == Interaction::Kind::Settler) use = 0; // that takes a choice
            m_still = what->kind == Interaction::Kind::Use || what->kind == Interaction::Kind::Cook; // the keys that brought them here must not take them away again
        }
    }
    m_oneShot |= static_cast<uint16_t>(use | (controls.returnAboard ? buttons::Return : 0) | (controls.refloat ? buttons::Refloat : 0));

    const PlayerPose here = worldPose(m_state, m_history.at(m_viewTime));
    m_sim->prefetch(here.position);
    m_accumulator = std::min(m_accumulator + dt, 0.25f);
    bool stepped = false;
    while (m_accumulator >= kPlayerStep) {
        m_accumulator -= kPlayerStep;
        if (m_status == Status::Playing) stepInput(controls, m_viewTime - static_cast<double>(m_accumulator));
        stepped = true;
    }
    if (stepped && m_status == Status::Playing) sendInputs();

    m_boats = m_history.at(m_viewTime);
    m_error *= std::exp(-10.0f * dt);
    m_shown = m_state;
    const float blend = m_accumulator / kPlayerStep;
    if (m_previous.boat == m_state.boat && glm::length(m_previous.position - m_state.position) < 2.0f)
        m_shown.position = glm::mix(m_previous.position, m_state.position, blend);
    m_shown.position += m_error;
    const bool wagon = m_state.carrying && itemTypes()[m_state.carrying - 1u].wagon; // that comes round more slowly than they look
    m_shown.yaw = wagon && m_previous.boat == m_state.boat ? m_previous.yaw + wrapAngle(m_state.yaw - m_previous.yaw) * blend : m_yaw;
    m_shown.pitch = m_pitch;
    interpolateOthers(dt);
    updateAdventure();
    updateShots();
    followLand();
}

} // namespace ocean
