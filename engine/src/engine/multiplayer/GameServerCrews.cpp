#include "engine/multiplayer/GameServer.hpp"

#include "engine/core/Log.hpp"

#include <algorithm>
#include <format>

// Whose ship is whose, and who sails on which. Names tell: they are what a player comes back with.
namespace ocean {

namespace {
constexpr double kShortAbsence = 180.0; // seconds: they were cut off, and go on where they were
constexpr size_t kMaxKeptCrews = 64;
constexpr double kSilent = 3.0; // seconds: inputs come all the time
}

bool GameServer::isHere(const std::string& name) const {
    return !name.empty() && std::ranges::any_of(m_clients, [&](const auto& e) { return e.second.name == name; });
}

// Their game has crashed and they are back from another port: they are not to find their own name taken
void GameServer::dismissSilent(const std::string& name, const NetAddress& from) {
    std::erase_if(m_clients, [&](const auto& e) {
        if (e.first == from || e.second.name != name || m_time - e.second.lastHeard < kSilent) return false;
        keepPack(e.second, m_packs), depart(e.second, true);
        m_adventure.leave(e.second.id);
        return true;
    });
}

// Two with one name would be one and the same to everybody, and own the same ships
std::string GameServer::freeName(const std::string& wanted, const NetAddress& from) const {
    std::string name = wanted;
    for (int n = 2; std::ranges::any_of(m_clients, [&](const auto& e) { return e.first != from && e.second.name == name; }); ++n) {
        const std::string number = std::format(" {}", n);
        name = wanted.substr(0, kMaxNameLength - number.size()) + number;
    }
    return name;
}

void GameServer::rememberCrew(const Client& c, std::vector<std::pair<std::string, uint16_t>>& crews) const {
    if (!c.state.ship || c.asked) return;
    std::erase_if(crews, [&](const auto& e) { return e.first == c.name; });
    crews.emplace_back(c.name, c.state.ship);
    if (crews.size() > kMaxKeptCrews) crews.erase(crews.begin());
}

void GameServer::arrive(Client& c) {
    if (const auto was = std::ranges::find(m_clients, c.address, [](const auto& e) { return e.first; }); was != m_clients.end()) depart(was->second, true); // back before we knew that they had gone
    const auto before = std::ranges::find(m_crews, c.name, &std::pair<std::string, uint16_t>::first);
    const BoatState* ship = before != m_crews.end() ? findBoat(m_boats, before->second) : nullptr;
    c.state.ship = ship ? ship->id : m_boats.front().id;
    if (const auto left = m_left.find(c.name); ship && left != m_left.end() && m_time - left->second < kShortAbsence) return;
    // There is nothing to ask whoever is alone with their own ship
    const std::string& captain = m_boats.front().owner;
    const bool others = std::ranges::any_of(m_clients, [&](const auto& e) { return e.first != c.address; });
    c.asked = !m_config.designing && (others || (!captain.empty() && captain != c.name));
}

void GameServer::depart(const Client& c, bool cutOff) {
    rememberCrew(c, m_crews);
    m_left.erase(c.name);
    if (c.asked || !cutOff) return;
    if (m_left.size() > kMaxKeptCrews) m_left.clear();
    m_left[c.name] = m_time;
}

// The first ship is theirs who came first, unless somebody has chosen her
void GameServer::claimFlagship() {
    if (m_choosing || m_config.designing || m_clients.empty() || m_boats.empty() || m_pendingConfig) return;
    if (m_boats.front().owner.empty()) {
        const auto first = std::ranges::min_element(m_clients, {}, [](const auto& e) { return e.second.id; });
        m_flagOwner = m_boats.front().owner = first->second.name;
        if (m_unclaimed) m_land.foundBy(m_flagOwner);
    }
    m_unclaimed = false;
}

void GameServer::enrol() {
    std::vector<std::pair<uint16_t, std::string>> ships;
    for (const BoatState& b : crewShips())
        if (!b.owner.empty()) ships.emplace_back(b.id, b.owner);
    if (ships != m_roll.ships || m_roll.revision == 0) m_roll.ships = std::move(ships), ++m_roll.revision;
}

// One of their own ships makes room, or one whose owner has gone; but never one that somebody is on, or wants to come back to.
bool GameServer::makeRoom(const Client& c) {
    const auto guest = [](const BoatState& b) { return b.design != 0 || !b.owner.empty(); };
    if (static_cast<size_t>(std::ranges::count_if(crewShips().subspan(1), guest)) < kMaxBrought && m_boats.size() < kMaxBoats) return true;
    const auto used = [&](uint16_t boat) {
        return std::ranges::any_of(m_clients, [&](const auto& e) { return e.second.state.boat == boat || (e.second.id != c.id && e.second.state.ship == boat); }) ||
               std::ranges::any_of(m_hands, [&](const auto& e) { return e.second.state.boat == boat; });
    };
    const auto left = std::ranges::find_if(crewShips().subspan(1), [&](const BoatState& b) { return guest(b) && (b.owner == c.name || !isHere(b.owner)) && !used(b.id); });
    if (left == crewShips().end()) return false;
    sendAway(left->id);
    return true;
}

BringResult GameServer::goAboard(Client& c, uint16_t ship) {
    if (c.state.ship != ship || c.asked) m_adventure.announce(EventKind::CrewJoined, ship, c.id);
    c.state.ship = ship, c.asked = false;
    for (BoatState& b : m_boats)
        if (b.id == ship && b.owner.empty()) b.owner = c.name; // she was nobody's
    if (c.state.boat != ship) c.berth = ship;
    return BringResult::Welcome;
}

BringResult GameServer::fitNew(Client& c, BoatState ship, std::string_view what) {
    ship.id = nextShip(), ship.owner = c.name;
    const uint16_t id = ship.id, type = ship.type;
    addShip(std::move(ship));
    m_adventure.fitOut(m_boats);
    m_adventure.announce(EventKind::ShipBrought, id, c.id);
    log::info("Server: {} brings the {}, a {}", c.name, what, boatTypes()[type].name);
    return goAboard(c, id);
}

// As she comes from the yard. Of each type they have one; she waits for them here.
BringResult GameServer::sailOwn(Client& c, uint16_t type) {
    for (const BoatState& b : crewShips())
        if (b.owner == c.name && b.type == type && !b.design) return goAboard(c, b.id);
    for (const BoatState& b : crewShips().subspan(1))
        if (b.owner.empty() && b.type == type && !b.design) return goAboard(c, b.id);
    if (!makeRoom(c)) return BringResult::NoRoom;
    std::optional<BoatState> ship = berthBeside(type);
    return ship ? fitNew(c, std::move(*ship), boatTypes()[type].name) : BringResult::NoRoom;
}

bool GameServer::sign(Client& c, const PlayerInput& in) {
    const auto what = static_cast<Order>(in.target >> 8);
    if (isHand(c.id) || (what != Order::SailWith && what != Order::SailOwn && what != Order::StartAtHome)) return false;
    if (m_choosing || m_config.designing || m_pendingConfig) return true;
    if (what == Order::SailWith) {
        if (std::ranges::contains(crewShips(), in.extra, &BoatState::id)) goAboard(c, in.extra);
    } else if (what == Order::SailOwn) {
        if (const uint16_t type = in.target & 0xffu; type < shipTypes().size() && sailOwn(c, type) == BringResult::NoRoom) m_adventure.announce(EventKind::NoBerth, 0, c.id);
    } else if (const Homestead* home = c.asked ? m_land.homeOf(c.name) : nullptr; home && !home->pieces.empty()) { // in front of the door of its main building
        const Built& office = home->pieces.front();
        const float away = (office.spec().house ? office.spec().house->half.y + office.spec().house->porch : 4.0f) + 2.0f;
        const glm::vec2 at = glm::vec2(office.position.x, office.position.z) + away * glm::vec2(std::sin(office.yaw), std::cos(office.yaw));
        m_adventure.leave(c.id);
        m_sim->prefetch({at.x, 0.0f, at.y}, true);
        const Pack pack = c.state.pack;
        const uint16_t ship = c.state.ship;
        c.state = {.pack = pack, .ship = ship};
        c.state.position = {at.x, std::max(m_sim->world->height(at), office.position.y) + 0.2f, at.y}, c.state.yaw = office.yaw;
        c.asked = false, c.berth = 0;
    }
    return true;
}

} // namespace ocean
