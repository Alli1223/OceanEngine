#include "engine/traffic/TradeFleet.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/items/Trade.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kReach = 3200.0f;      // villages this near to somebody take part
constexpr float kLeftBehind = 4200.0f; // ships further from everybody are taken away
constexpr float kOutOfSight = 900.0f;  // new ones do not appear nearer than this
constexpr float kFirstSeconds = 12.0f; // ... except at the very beginning
constexpr size_t kHarbours = 10;
constexpr float kCrateSeconds = 5.0f;  // to carry one aboard or ashore
constexpr float kPause = 9.0f;         // while goods are carted away, or brought
constexpr float kWarps = 5.0f;         // metres off her place where she comes to a stop, to be hauled in
constexpr float kPatience = 240.0f;    // seconds at anchor before she tries another village
constexpr float kDocile = 8.0f;        // seconds that something is in her way before she goes round it

glm::vec2 ahead(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float headingOf(glm::vec2 d) { return std::atan2(d.x, d.y); }
float wrap(float a) { return std::remainder(a, glm::two_pi<float>()); }
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
float approach(float from, float to, float most) { return from + std::clamp(to - from, -most, most); }

// A ship from above: a line along her keel, and half her beam round it
struct Outline {
    glm::vec2 a{0.0f}, b{0.0f};
    float radius = 0.0f;
};
Outline outline(glm::vec2 at, float heading, uint16_t type) {
    const BoatModel& m = boatModel(type);
    const glm::vec2 half = ahead(heading) * std::max(m.halfLength - 0.5f * m.halfBeam, 0.1f);
    return {at - half, at + half, m.halfBeam};
}
Outline outline(const BoatState& b) { return outline(flat(b.position), b.heading(), b.type); }

float pointToLine(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 ab = b - a;
    return glm::length(p - a - ab * std::clamp(glm::dot(p - a, ab) / std::max(glm::dot(ab, ab), 1e-6f), 0.0f, 1.0f));
}
float gap(const Outline& p, const Outline& q) { // between their sides; < 0 = they touch
    auto cross = [](glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; };
    const glm::vec2 u = p.b - p.a, v = q.b - q.a;
    const bool crossing = cross(u, q.a - p.a) * cross(u, q.b - p.a) < 0.0f && cross(v, p.a - q.a) * cross(v, p.b - q.a) < 0.0f;
    const float apart = crossing ? 0.0f : std::min({pointToLine(p.a, q.a, q.b), pointToLine(p.b, q.a, q.b), pointToLine(q.a, p.a, p.b), pointToLine(q.b, p.a, p.b)});
    return apart - p.radius - q.radius;
}

// Where she lies at a pier: bow to the land, so that she can sail straight in.
struct Place {
    glm::vec2 at, abreast, gate; // made fast; off it, where she stops; and outside the piers
    glm::vec2 basin;             // in the middle of the channel, with room to turn round
    float heading;
};
Place placeAt(const Berth& b, uint16_t type) {
    const BoatModel& m = boatModel(type);
    const float off = m.halfBeam + 0.3f, lane = std::max(off + kWarps, b.arm + m.halfBeam + 3.0f);
    const glm::vec2 edge = flat(b.edge);
    const glm::vec2 outside = edge + b.sea * (b.head + m.halfLength + 12.0f);
    return {edge + b.out * off, edge + b.out * lane, outside + b.out * lane, outside + b.out * 4.0f + b.sea * 14.0f, headingOf(-b.sea)};
}

float cruise(const BoatType& type) { return 0.62f * type.topSpeed; }

} // namespace

void TradeFleet::clear(uint32_t seed) {
    m_rng = Rng(hashCombine(seed, 0x54ade5u));
    for (const Trader& t : m_traders) m_gone.push_back(t.boat.id);
    m_surveys.clear(), m_anew.clear(), m_private.clear();
    m_near.clear();
    m_traders.clear();
    m_arrivals.clear();
    m_boats.clear();
    m_age = 0.0f, m_sinceLook = 1e9f, m_sinceCount = 0.0f;
    m_launched = 0;
}

std::vector<TradeFleet::Report> TradeFleet::reports() const {
    std::vector<Report> list;
    for (const Trader& t : m_traders) list.push_back({t.port, t.berth});
    return list;
}

// --- Harbours ------------------------------------------------------------------------------------

const Harbour* TradeFleet::harbour(Port port) const {
    const auto it = m_surveys.find(port);
    return it != m_surveys.end() && it->second && it->second->done && it->second->harbour ? &*it->second->harbour : nullptr;
}

std::vector<TradeFleet::Port> TradeFleet::usable() const {
    std::vector<Port> ports;
    for (const Port& p : m_near)
        if (harbour(p)) ports.push_back(p);
    return ports;
}

void TradeFleet::lookAround(const Surroundings& around) {
    std::vector<std::pair<float, Island>> villages;
    for (const glm::vec2 p : around.people)
        for (const Island& island : villagesAround(*around.sim.world, p, kReach)) {
            const float away = glm::length(island.square - p);
            const auto same = std::ranges::find_if(villages, [&](const auto& v) { return v.second.id() == island.id(); });
            if (same == villages.end()) villages.emplace_back(away, island);
            else same->first = std::min(same->first, away);
        }
    // Ports of the crew's own come first
    m_private.clear();
    if (around.store)
        for (const Island& island : around.store->ports()) {
            float away = 1e9f;
            for (const glm::vec2 p : around.people) away = std::min(away, glm::length(island.square - p));
            if (away < kReach) villages.emplace_back(-1.0f, island), m_private.insert({island.cellX, island.cellZ});
        }
    std::ranges::sort(villages, {}, [](const auto& v) { return v.first; });
    if (villages.size() > kHarbours) villages.resize(kHarbours);
    m_near.clear();
    for (const auto& [away, island] : villages) {
        const Port port{island.cellX, island.cellZ};
        m_near.push_back(port);
        const uint32_t version = m_private.contains(port) ? around.store->version(port) : 0;
        if (const auto anew = m_anew.find(port); anew != m_anew.end()) { // not while a ship lies there, or is on her way in or out
            if (anew->second->done && std::ranges::none_of(m_traders, [&](const Trader& t) { return t.port == port && (t.berth >= 0 || t.inHarbour); })) m_surveys[port] = anew->second, m_anew.erase(anew);
            continue;
        }
        const auto known = m_surveys.find(port);
        if (known != m_surveys.end() && (known->second->version == version || !known->second->done)) continue;
        const auto layout = around.sim.colliders->layoutSoon(island);
        if (!layout) continue; // next time
        auto survey = std::make_shared<Survey>();
        survey->version = version;
        (known == m_surveys.end() ? m_surveys : m_anew)[port] = survey;
        m_jobs.submit([survey, world = around.sim.world, island, layout] {
            survey->harbour = surveyHarbour(*world, island, *layout);
            survey->done = true;
        });
    }
}

// Does no ship lie moored across the way in and out? A very long one at the end of the pier does.
bool TradeFleet::laneClear(const Harbour& h, int berth, uint16_t type, const Surroundings& around) const {
    const Berth& b = h.berths[static_cast<size_t>(berth)];
    const Place place = placeAt(b, type);
    const Outline lane{place.abreast, place.gate + b.sea * 18.0f, boatModel(type).halfBeam};
    return std::ranges::none_of(around.boats, [&](const BoatState& o) { return linesTied(o) > 0 && gap(lane, outline(o)) < 1.5f; });
}

bool TradeFleet::berthFree(const Harbour& h, int berth, uint16_t type, const Surroundings& around, uint16_t self) const {
    const Port port{h.cellX, h.cellZ};
    if (std::ranges::any_of(m_traders, [&](const Trader& t) { return t.boat.id != self && t.port == port && t.berth == berth; })) return false;
    if (!laneClear(h, berth, type, around)) return false;
    const Place place = placeAt(h.berths[static_cast<size_t>(berth)], type);
    return std::ranges::none_of(around.boats, [&](const BoatState& b) { return gap(outline(place.at, place.heading, type), outline(b)) < 1.5f; });
}

std::optional<int> TradeFleet::freeBerth(const Harbour& h, uint16_t type, const Surroundings& around, uint16_t self) const {
    for (int i = static_cast<int>(h.berths.size()) - 1; i >= 0; --i) // the main pier last: that is where the crew likes to moor
        if (berthFree(h, i, type, around, self)) return i;
    return std::nullopt;
}

bool TradeFleet::busy(Port port, uint16_t self) const {
    return std::ranges::any_of(m_traders, [&](const Trader& t) { return t.boat.id != self && t.port == port && t.inHarbour; });
}

size_t TradeFleet::boundFor(Port port) const {
    return static_cast<size_t>(std::ranges::count_if(m_traders, [&](const Trader& t) { return t.next ? *t.next == port : t.port == port; }) +
                               std::ranges::count(m_arrivals, port, &Arrival::port));
}

// --- The fleet -----------------------------------------------------------------------------------

uint16_t TradeFleet::pickType() {
    const auto& types = boatTypes();
    float total = 0.0f;
    for (const BoatType& t : types) total += t.trade;
    float u = m_rng.uniform() * total;
    for (size_t i = 0; i < types.size(); ++i)
        if ((u -= types[i].trade) < 0.0f) return static_cast<uint16_t>(i);
    return 0;
}

uint8_t TradeFleet::pickGood(Port port, const Surroundings& around) {
    if (privatePort(port)) return 0; // see deal()
    const auto island = around.sim.world->islandInCell(port.first, port.second);
    std::vector<uint8_t> made, any;
    for (size_t i = 0; i < itemTypes().size(); ++i) {
        if (!itemTypes()[i].goods()) continue;
        any.push_back(static_cast<uint8_t>(i));
        if (island && madeHere(*around.sim.world, *island, any.back())) made.push_back(any.back());
    }
    const auto& list = made.empty() ? any : made;
    return list.empty() ? uint8_t{0} : static_cast<uint8_t>(list[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(list.size()) - 1))] + 1);
}

// Another village, preferably near and with nobody waiting there.
std::optional<TradeFleet::Port> TradeFleet::pickPort(Port from, const Surroundings& around) {
    const Harbour* here = harbour(from);
    if (!here) return std::nullopt;
    std::vector<std::pair<Port, float>> choice;
    float total = 0.0f;
    for (const Port& p : usable()) {
        const Harbour* h = harbour(p);
        const size_t bound = boundFor(p);
        if (p == from || bound >= h->berths.size() + h->roads.size()) continue;
        const float way = glm::length(h->mouth - here->mouth) / 1000.0f, business = !privatePort(p) || !around.store ? 1.0f : around.store->wanted(p).empty() && around.store->forSale(p).second == 0 ? 0.25f : 3.0f, weight = business * (bound < h->berths.size() ? 1.0f : 0.35f) / (0.4f + way * way);
        choice.emplace_back(p, weight);
        total += weight;
    }
    float u = m_rng.uniform() * total;
    for (const auto& [port, weight] : choice)
        if ((u -= weight) < 0.0f) return port;
    return choice.empty() ? std::nullopt : std::optional(choice.back().first);
}

void TradeFleet::launch(uint16_t type, glm::vec2 at, float heading, Port port, Trader&& t) {
    t.boat.id = m_nextId;
    m_nextId = m_nextId >= 0xfff0u ? kFirstTrader : static_cast<uint16_t>(m_nextId + 1);
    t.boat.type = type;
    t.at = at, t.heading = heading, t.port = port;
    t.boat.position = {at.x, 0.0f, at.y};
    t.boat.rotation = glm::angleAxis(heading, glm::vec3(0, 1, 0));
    t.boat.trading.cellX = static_cast<int16_t>(port.first), t.boat.trading.cellZ = static_cast<int16_t>(port.second);
    m_traders.push_back(std::move(t));
}

void TradeFleet::keepNumbers(int wanted, const Surroundings& around) {
    auto nearest = [&](glm::vec2 p) {
        float d = 1e9f;
        for (const glm::vec2 q : around.people) d = std::min(d, glm::length(p - q));
        return d;
    };
    int spare = static_cast<int>(m_traders.size()) - wanted;
    std::erase_if(m_traders, [&](const Trader& t) {
        if (std::ranges::find(around.boarded, t.boat.id) != around.boarded.end()) return false;
        const float away = nearest(t.at);
        if (away < kLeftBehind && !(spare > 0 && (wanted == 0 || away > kOutOfSight))) return false;
        --spare;
        m_gone.push_back(t.boat.id);
        return true;
    });

    const std::vector<Port> ports = usable();
    if (ports.size() < 2) return; // nowhere to go
    size_t room = 0;
    for (const Port& p : ports) room += harbour(p)->berths.size();
    const bool early = m_age < kFirstSeconds;
    if (early && ports.size() < std::min<size_t>(m_near.size(), 4)) return; // more of them will be known in a moment

    // Those on their way appear as soon as the way is known
    std::erase_if(m_arrivals, [&](const Arrival& a) {
        if (!a.voyage->done) return false;
        const auto& way = a.voyage->way;
        const Harbour* h = harbour(a.port);
        if (way.size() < 2 || !h) return true;
        float left = 0.0f;
        for (size_t i = 0; i + 1 < way.size(); ++i) left += glm::length(way[i + 1] - way[i]);
        left *= a.left;
        for (size_t i = way.size() - 1; i > 0; --i) {
            const float leg = glm::length(way[i] - way[i - 1]);
            if (leg < left) {
                left -= leg;
                continue;
            }
            const glm::vec2 d = (way[i - 1] - way[i]) / std::max(leg, 1e-3f), at = way[i] + d * left;
            const Outline here = outline(at, headingOf(-d), a.type);
            const bool taken = std::ranges::any_of(m_traders, [&](const Trader& t) { return gap(here, outline(t.boat)) < 30.0f; }) || std::ranges::any_of(around.boats, [&](const BoatState& b) { return gap(here, outline(b)) < 30.0f; });
            if (taken || nearest(at) < (early ? 150.0f : kOutOfSight)) return m_age > kFirstSeconds; // later perhaps
            Trader t;
            t.boat.trading.task = TradeTask::Sailing;
            t.boat.type = a.type;
            chooseCargo(t, a.port, ports[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(ports.size()) - 1))], around);
            t.boat.trading.aboard = static_cast<float>(t.cargo);
            t.speed = cruise(boatTypes()[a.type]);
            for (size_t k = i; k < way.size(); ++k) t.legs.push_back({.kind = Leg::Kind::Sail, .to = way[k], .speed = t.speed});
            launch(a.type, at, headingOf(-d), a.port, std::move(t));
            for (SailState& s : m_traders.back().boat.sails) s.lowered = 1.0f;
            return true;
        }
        return true;
    });

    const int most = std::min(wanted, static_cast<int>(room + ports.size()));
    while (static_cast<int>(m_traders.size() + m_arrivals.size()) < most) {
        const int n = m_launched++;
        const uint16_t type = pickType();
        // At the beginning every other one is at sea; the first of them comes to the village where the crew is
        if (early && n % 2 == 0) {
            const Port to = ports[static_cast<size_t>(n / 2) % ports.size()], from = ports[static_cast<size_t>(n / 2 + 1 + m_rng.rangeInt(0, static_cast<int>(ports.size()) - 2)) % ports.size()];
            if (from == to || boundFor(to) >= harbour(to)->berths.size() + harbour(to)->roads.size()) continue;
            m_arrivals.push_back({type, to, n == 0 ? 0.25f : m_rng.range(0.3f, 0.85f), plan(harbour(from)->mouth, harbour(to)->mouth, {}, around)});
            continue;
        }
        const Port port = ports[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(ports.size()) - 1))];
        const Harbour& h = *harbour(port);
        const auto berth = freeBerth(h, type, around, 0);
        if (privatePort(port)) return; // there they only call
        if (!berth || busy(port, 0) || (!early && nearest(h.mouth) < kOutOfSight) || boundFor(port) >= h.berths.size()) return; // another time
        const Place place = placeAt(h.berths[static_cast<size_t>(*berth)], type);
        Trader t;
        t.berth = *berth;
        t.boat.trading.task = TradeTask::Loading;
        t.boat.trading.good = pickGood(port, around);
        const auto crates = static_cast<float>(boatTypes()[type].cargo.size());
        t.boat.trading.aboard = std::floor(m_rng.uniform() * crates);
        t.boat.trading.ashore = crates - t.boat.trading.aboard;
        t.cargo = static_cast<int>(crates);
        launch(type, place.at, place.heading, port, std::move(t));
    }
}

// --- One ship ------------------------------------------------------------------------------------

std::shared_ptr<TradeFleet::Voyage> TradeFleet::plan(glm::vec2 from, glm::vec2 to, std::vector<Shoal> shoals, const Surroundings& around) {
    auto voyage = std::make_shared<Voyage>();
    m_jobs.submit([voyage, world = around.sim.world, from, to, shoals = std::move(shoals)] {
        voyage->way = planRoute(*world, from, to, shoals);
        voyage->done = true;
    });
    return voyage;
}

void TradeFleet::chooseCargo(Trader& t, Port to, Port from, const Surroundings& around) {
    t.cargo = static_cast<int>(t.boat.spec().cargo.size());
    if (privatePort(to) && around.store) {
        if (const auto wanted = around.store->wanted(to); !wanted.empty()) {
            const auto [type, count] = wanted[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(wanted.size()) - 1))];
            t.boat.trading.good = static_cast<uint8_t>(type + 1), t.cargo = std::min(t.cargo, count);
            return;
        }
        if (around.store->forSale(to).second > 0) { // she comes to fetch something
            t.boat.trading.good = 0, t.cargo = 0;
            return;
        }
    }
    t.boat.trading.good = pickGood(from, around);
}

// Crate by crate, as far as the crew's rules for the yard go and their purse. What is not wanted stays aboard and is
// sold elsewhere; when the hold is empty she takes something away, however little.
void TradeFleet::deal(Trader& t, const Surroundings& around, float dt) {
    Trading& trade = t.boat.trading;
    const auto crates = static_cast<float>(t.boat.spec().cargo.size());
    const float walk = dt / kYardSeconds;
    const auto done = [&] { // nothing (more) to do
        trade.ashore = 0.0f;
        around.store->settleUp(t.port);
        begin(t, TradeTask::Ready);
    };
    switch (trade.task) {
    case TradeTask::Unloading: {
        // A crate is paid for when it leaves the ship: `aboard` is a whole number just then
        const float before = trade.aboard;
        const bool fresh = before - std::floor(before) < 1e-3f;
        if (before < 1e-3f || trade.good == 0) {
            trade.aboard = 0.0f;
            begin(t, TradeTask::Clearing);
            break;
        }
        if (fresh && !around.store->take(t.port, static_cast<uint8_t>(trade.good - 1))) {
            trade.aboard = std::round(before);
            if (around.store->forSale(t.port).second > 0) trade.aboard = 0.0f, begin(t, TradeTask::Clearing); // the rest goes below
            else done();
            break;
        }
        trade.aboard = std::max(before - walk, std::ceil(before - 1e-3f) - 1.0f);
        if (trade.aboard - std::floor(trade.aboard) < 1e-3f) trade.aboard = std::round(trade.aboard);
        break;
    }
    case TradeTask::Clearing:
        if (t.clock < 3.0f) break;
        trade.good = 0;
        if (const auto [kind, count] = around.store->forSale(t.port); count > 0) trade.good = static_cast<uint8_t>(kind + 1), t.cargo = std::min(count, static_cast<int>(crates));
        if (trade.good == 0) done();
        else begin(t, TradeTask::Stocking);
        break;
    case TradeTask::Stocking:
        if (t.clock >= 2.0f) begin(t, TradeTask::Loading);
        break;
    case TradeTask::Loading: {
        const float before = trade.aboard;
        const bool fresh = before - std::floor(before) < 1e-3f;
        if (fresh && (before >= static_cast<float>(t.cargo) - 1e-3f || !around.store->give(t.port, static_cast<uint8_t>(trade.good - 1)))) {
            trade.aboard = std::round(before);
            done();
            break;
        }
        trade.aboard = std::min(before + walk, std::floor(before + 1e-3f) + 1.0f);
        if (std::ceil(trade.aboard) - trade.aboard < 1e-3f) trade.aboard = std::round(trade.aboard);
        break;
    }
    default: break;
    }
}

void TradeFleet::stranded(Trader& t, const Surroundings& around) {
    const auto survey = m_surveys.find(t.port);
    if (survey == m_surveys.end() || !survey->second->done) return;
    if (!t.next) {
        float nearest = 1e9f;
        for (const Port& p : usable())
            if (const float d = glm::length(harbour(p)->mouth - t.at); p != t.port && d < nearest) nearest = d, t.next = p;
        if (!t.next) return;
        t.voyage = plan(t.at, harbour(*t.next)->mouth, {}, around);
        t.legs.clear(), t.berth = -1, t.inHarbour = false;
        begin(t, TradeTask::Sailing);
    } else if (t.voyage && t.voyage->done) {
        if (t.voyage->way.empty()) return t.next.reset(), t.voyage.reset();
        t.port = *t.next;
        for (const glm::vec2 p : t.voyage->way) t.legs.push_back({.kind = Leg::Kind::Sail, .to = p, .speed = cruise(t.boat.spec())});
        t.next.reset(), t.voyage.reset();
    } else if (!t.voyage) t.next.reset();
}

void TradeFleet::begin(Trader& t, TradeTask task) {
    t.boat.trading.task = task;
    t.clock = 0.0f;
}

void TradeFleet::chooseVoyage(Trader& t, glm::vec2 from, const Surroundings& around) {
    t.next = pickPort(t.port, around);
    t.voyage = t.next ? plan(from, harbour(*t.next)->mouth, {}, around) : nullptr;
}

void TradeFleet::leave(Trader& t, const Harbour& h) {
    const Place p = placeAt(h.berths[static_cast<size_t>(t.berth)], t.boat.type);
    t.boat.lines = {};
    t.inHarbour = true;
    t.legs = {{.kind = Leg::Kind::Shift, .to = p.abreast, .heading = p.heading, .speed = 0.8f},
              {.kind = Leg::Kind::Shift, .to = p.gate, .heading = p.heading, .speed = 2.0f},
              {.kind = Leg::Kind::Shift, .to = p.basin, .heading = p.heading, .speed = 1.5f},
              {.kind = Leg::Kind::Turn, .to = p.basin, .heading = headingOf(h.mouth - p.basin)},
              {.kind = Leg::Kind::Sail, .to = h.mouth, .speed = 3.0f}};
    begin(t, TradeTask::Leaving);
}

void TradeFleet::enter(Trader& t, const Harbour& h, int berth) {
    const Berth& b = h.berths[static_cast<size_t>(berth)];
    const Place p = placeAt(b, t.boat.type);
    t.berth = berth;
    t.inHarbour = true;
    t.legs = {{.kind = Leg::Kind::Sail, .to = p.gate + b.sea * 18.0f, .speed = 3.2f},
              {.kind = Leg::Kind::Line, .to = p.abreast, .from = p.gate + b.sea * 18.0f, .speed = 2.4f},
              {.kind = Leg::Kind::Shift, .to = p.at, .heading = p.heading, .speed = 0.6f}};
    if (glm::length(h.mouth - t.at) > 25.0f) { // from where she waited: by way of the mouth, the rest may be shallow
        t.legs.push_front({.kind = Leg::Kind::Sail, .to = h.mouth, .speed = 2.5f});
        t.legs.push_front({.kind = Leg::Kind::Turn, .to = t.at, .heading = headingOf(h.mouth - t.at)});
    }
    begin(t, TradeTask::Entering);
}

// Somebody else was quicker: out again, and back to the queue at its head.
void TradeFleet::backOut(Trader& t, const Harbour& h) {
    const Place p = placeAt(h.berths[static_cast<size_t>(t.berth)], t.boat.type);
    const bool inside = t.legs.front().kind == Leg::Kind::Line || t.legs.front().kind == Leg::Kind::Shift || (t.legs.front().kind == Leg::Kind::Sail && t.legs.size() == 3);
    t.berth = -1;
    toRoads(t, h);
    if (!inside) {
        t.inHarbour = false;
        return;
    }
    t.legs.push_front({.kind = Leg::Kind::Sail, .to = h.mouth, .speed = 2.5f});
    t.legs.push_front({.kind = Leg::Kind::Turn, .to = p.basin, .heading = headingOf(h.mouth - p.basin)});
    t.legs.push_front({.kind = Leg::Kind::Shift, .to = p.basin, .heading = p.heading, .speed = 2.0f});
}

void TradeFleet::toRoads(Trader& t, const Harbour& h) {
    glm::vec2 spot = h.roads.back();
    for (const glm::vec2 p : h.roads)
        if (std::ranges::none_of(m_traders, [&](const Trader& o) { return &o != &t && o.port == t.port && (o.legs.empty() ? glm::length(o.at - p) : glm::length(o.legs.back().to - p)) < 25.0f; })) {
            spot = p;
            break;
        }
    t.legs = {{.kind = Leg::Kind::Sail, .to = spot, .speed = 2.5f}};
    begin(t, TradeTask::Waiting);
}

void TradeFleet::think(Trader& t, const Surroundings& around, float dt) {
    const Harbour* h = harbour(t.port);
    if (!h || (t.berth >= 0 && static_cast<size_t>(t.berth) >= h->berths.size())) return stranded(t, around);
    Trading& trade = t.boat.trading;
    const BoatType& type = t.boat.spec();
    const auto crates = static_cast<float>(t.cargo);
    t.clock += dt;
    const bool dealing = privatePort(t.port) && around.store && trade.task <= TradeTask::Loading;
    if (dealing) deal(t, around, dt);
    else switch (trade.task) {
    case TradeTask::Unloading:
        trade.aboard = std::max(trade.aboard - dt / kCrateSeconds, 0.0f);
        trade.ashore = crates - trade.aboard;
        if (trade.aboard <= 0.0f) begin(t, TradeTask::Clearing);
        break;
    case TradeTask::Clearing:
        trade.ashore = std::max(crates * (1.0f - t.clock / kPause), 0.0f);
        if (t.clock < kPause) break;
        if (!t.voyage) chooseVoyage(t, h->mouth, around); // that decides what is worth taking there
        chooseCargo(t, t.next.value_or(t.port), t.port, around);
        if (trade.good == 0) {
            begin(t, TradeTask::Ready);
            break;
        }
        begin(t, TradeTask::Stocking);
        break;
    case TradeTask::Stocking:
        trade.ashore = std::min(crates * t.clock / kPause, crates);
        if (t.clock >= kPause) begin(t, TradeTask::Loading);
        break;
    case TradeTask::Loading:
        if (!t.voyage) chooseVoyage(t, h->mouth, around);
        trade.aboard = std::min(trade.aboard + dt / kCrateSeconds, crates);
        trade.ashore = crates - trade.aboard;
        if (trade.aboard >= crates) begin(t, TradeTask::Ready);
        break;
    case TradeTask::Ready:
        if (!t.voyage || (t.voyage->done && t.voyage->way.empty())) { // nowhere to go, or no way there
            if (t.clock > 3.0f) t.clock = 0.0f, chooseVoyage(t, h->mouth, around);
        } else if (t.voyage->done && !busy(t.port, t.boat.id) && laneClear(*h, t.berth, t.boat.type, around)) leave(t, *h);
        break;
    case TradeTask::Leaving:
        if (t.legs.size() < 2) t.berth = -1, t.inHarbour = t.legs.size() == 1; // clear of the piers: the place is free
        if (!t.legs.empty()) break;
        [[fallthrough]];
    case TradeTask::Sailing:
        if (t.next && t.voyage->done && !t.voyage->way.empty()) { // off to another village, or round something
            t.port = *t.next;
            t.inHarbour = false;
            t.legs.clear();
            for (const glm::vec2 p : t.voyage->way) t.legs.push_back({.kind = Leg::Kind::Sail, .to = p, .speed = cruise(type)});
            t.next.reset(), t.voyage.reset();
            begin(t, TradeTask::Sailing);
        } else if (t.next && t.voyage->done && trade.task == TradeTask::Sailing) t.next.reset(), t.voyage.reset(); // there is no way round
        if (!t.legs.empty()) break;
        t.ticket = m_nextTicket++; // arrived
        if (std::ranges::none_of(m_traders, [&](const Trader& o) { return o.port == t.port && o.boat.trading.task == TradeTask::Waiting; }) && !busy(t.port, t.boat.id))
            if (const auto berth = freeBerth(*h, t.boat.type, around, t.boat.id)) {
                enter(t, *h, *berth);
                break;
            }
        toRoads(t, *h);
        break;
    case TradeTask::Waiting: {
        if (!t.legs.empty()) {
            if (t.legs.size() == 1) t.inHarbour = false;
            t.clock = 0.0f;
            break;
        }
        if (t.next) { // had enough of it
            if (t.voyage->done && t.voyage->way.empty()) t.next.reset(), t.voyage.reset(), t.clock = 0.0f;
            else if (t.voyage->done && t.boat.cable <= 0.0f) begin(t, TradeTask::Sailing);
            break;
        }
        const bool first = std::ranges::none_of(m_traders, [&](const Trader& o) { return o.port == t.port && o.boat.trading.task == TradeTask::Waiting && !o.next && o.ticket < t.ticket; });
        const auto berth = first && !busy(t.port, t.boat.id) ? freeBerth(*h, t.boat.type, around, t.boat.id) : std::nullopt;
        if (berth) enter(t, *h, *berth);
        else if (t.clock > kPatience) {
            t.clock = 0.0f;
            chooseVoyage(t, t.at, around);
        }
        break;
    }
    case TradeTask::Entering:
        if (t.legs.empty()) { // alongside
            t.inHarbour = false;
            t.cargo = static_cast<int>(std::lround(trade.aboard));
            trade.side = glm::dot(h->berths[static_cast<size_t>(t.berth)].out, glm::vec2(std::cos(t.heading), -std::sin(t.heading))) < 0.0f ? 1.0f : -1.0f;
            begin(t, TradeTask::Unloading);
        } else if (!berthFree(*h, t.berth, t.boat.type, around, t.boat.id)) backOut(t, *h);
        break;
    case TradeTask::Count: break;
    }
    if (trade.alongside()) {
        trade.side = glm::dot(h->berths[static_cast<size_t>(t.berth)].out, glm::vec2(std::cos(t.heading), -std::sin(t.heading))) < 0.0f ? 1.0f : -1.0f;
        tieAlongside(t.boat, trade.side, *around.sim.colliders); // as soon as the bollards are known
    }
    trade.cellX = static_cast<int16_t>(t.next ? t.next->first : t.port.first);
    trade.cellZ = static_cast<int16_t>(t.next ? t.next->second : t.port.second);
}

// Somebody she would run into if she went on. Of two traders the one between the piers goes first, then the older.
const BoatState* TradeFleet::inTheWay(const Trader& t, const Surroundings& around) const {
    if (t.legs.empty() || t.legs.front().kind == Leg::Kind::Turn) return nullptr;
    const Leg& leg = t.legs.front();
    const bool hauled = leg.kind == Leg::Kind::Shift;
    const glm::vec2 left = leg.to - t.at;
    const float far = glm::length(left);
    if (far < 0.05f) return nullptr;
    const glm::vec2 way = hauled ? left / far : ahead(t.heading);
    const float look = hauled ? std::min(far, 8.0f) : 8.0f + 4.0f * t.speed, room = hauled ? 0.6f : 3.0f;
    const Outline here = outline(t.at, t.heading, t.boat.type);
    auto meets = [&](const Outline& other) {
        const float now = gap(here, other);
        if (now > look + 2.0f) return false;
        for (const float share : {0.15f, 0.4f, 0.7f, 1.0f}) {
            Outline there = here;
            there.a += way * (look * share), there.b += way * (look * share);
            if (const float then = gap(there, other); then < room && then < now - 0.02f) return true;
        }
        return false;
    };
    for (const BoatState& b : around.boats)
        if (meets(outline(b))) return &b;
    for (const Trader& o : m_traders) {
        if (&o == &t) continue;
        const bool mine = t.inHarbour != o.inHarbour ? t.inHarbour : t.boat.id < o.boat.id;
        const glm::vec2 to = o.at - t.at;
        const bool following = glm::dot(ahead(o.heading), way) > 0.5f && glm::dot(to, way) > 0.0f; // whoever overtakes keeps clear
        const Outline there = outline(o.at, o.heading, o.boat.type);
        if (!hauled && t.speed > 0.3f && o.speed > 0.3f) { // where will both be in a moment? Whoever goes first only looks as far as she needs to stop
            const float now = gap(here, there);
            const glm::vec2 mv = way * t.speed, ov = ahead(o.heading) * o.speed;
            for (const float s : {1.0f, 2.0f, 3.0f, 4.5f, 6.0f, 8.0f}) {
                if (mine && s > 0.8f * t.speed) break;
                const float then = gap({here.a + mv * s, here.b + mv * s, here.radius}, {there.a + ov * s, there.b + ov * s, there.radius});
                if (then < 2.0f && then < now - 0.02f) return &o.boat;
            }
        }
        if (mine && !following && std::abs(o.speed) > 0.3f && !(gap(here, there) < 6.0f + 0.6f * t.speed * t.speed && glm::dot(to, way) > 0.0f)) continue; // she will give way
        if (meets(there)) return &o.boat;
    }
    return nullptr;
}

// The rule of the road: she turns to starboard for a ship that comes towards her or from that side.
float TradeFleet::giveWay(const Trader& t, const Surroundings& around) const {
    const glm::vec2 way = ahead(t.heading), starboard{-way.y, way.x}, velocity = way * t.speed;
    const float length = boatModel(t.boat.type).halfLength;
    float turn = 0.0f;
    auto consider = [&](glm::vec2 at, glm::vec2 v, uint16_t type) {
        const glm::vec2 to = at - t.at, meeting = v - velocity;
        const float far = glm::length(to), closing = -glm::dot(to, meeting), safe = 0.7f * (length + boatModel(type).halfLength) + 12.0f;
        if (far > 200.0f || far < 1.0f || closing <= 0.0f || glm::dot(to, way) < 0.0f || glm::dot(to, starboard) < -0.35f * far) return;
        const float nearest = glm::length(to + meeting * std::min(closing / glm::dot(meeting, meeting), 45.0f));
        turn = std::max(turn, 0.7f * (1.0f - glm::smoothstep(0.8f * safe, 1.4f * safe, nearest)));
    };
    for (const BoatState& b : around.boats) consider(flat(b.position), flat(b.velocity), b.type);
    for (const Trader& o : m_traders)
        if (&o != &t) consider(o.at, ahead(o.heading) * o.speed, o.boat.type);
    if (turn <= 0.0f) return 0.0f;
    const glm::vec2 there = ahead(t.heading - turn);
    for (const float s : {30.0f, 60.0f, 90.0f})
        if (around.sim.world->height(t.at + there * s) > -8.0f) return 0.0f; // no room
    return turn;
}

// The last resort: whatever else goes wrong, no step brings two ships closer than this.
const BoatState* TradeFleet::touching(const Trader& t, glm::vec2 wasAt, float wasHeading, const Surroundings& around) const {
    constexpr float kClose = 1.0f;
    const Outline before = outline(wasAt, wasHeading, t.boat.type), now = outline(t.at, t.heading, t.boat.type);
    const auto closes = [&](const Outline& other) {
        const float left = gap(now, other);
        return left < kClose && left < gap(before, other);
    };
    for (const BoatState& b : around.boats)
        if (closes(outline(b))) return &b;
    for (const Trader& o : m_traders)
        if (&o != &t && closes(outline(o.at, o.heading, o.boat.type))) return &o.boat;
    return nullptr;
}

// Two ships that wait for each other would do so for ever: one of them is towed aside.
bool TradeFleet::haulOff(Trader& t, glm::vec2 from, const Surroundings& around) {
    if (t.legs.empty() || t.legs.front().kind == Leg::Kind::Shift || t.legs.front().kind == Leg::Kind::Line) return false; // no room between the piers
    const float half = boatModel(t.boat.type).halfLength, away = headingOf(t.at - from + glm::vec2(1e-3f, 0.0f));
    const auto roomy = [&](glm::vec2 at) {
        for (const float s : {-1.0f, 0.0f, 1.0f})
            if (around.sim.world->height(at + ahead(t.heading) * (s * half)) > -5.0f) return false;
        const Outline there = outline(at, t.heading, t.boat.type), here = outline(t.at, t.heading, t.boat.type);
        const auto clear = [&](const Outline& other) { return gap(there, other) > std::min(3.0f, gap(here, other) + 0.5f); };
        return std::ranges::all_of(around.boats, [&](const BoatState& b) { return clear(outline(b)); }) &&
               std::ranges::all_of(m_traders, [&](const Trader& o) { return &o == &t || clear(outline(o.at, o.heading, o.boat.type)); });
    };
    for (const float far : {28.0f, 14.0f})
        for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.7f, -1.7f}) {
            const glm::vec2 way = ahead(away + turn) * far;
            if (!roomy(t.at + 0.33f * way) || !roomy(t.at + 0.67f * way) || !roomy(t.at + way)) continue;
            t.legs.push_front({.kind = Leg::Kind::Shift, .to = t.at + way, .heading = t.heading, .speed = 1.2f});
            return true;
        }
    return false;
}

void TradeFleet::move(Trader& t, const Surroundings& around, float dt) {
    const BoatType& type = t.boat.spec();
    if (t.legs.empty() || (t.legs.front().kind != Leg::Kind::Turn && (t.boat.cable > 0.0f || t.boat.holding))) { // lies still, or weighs anchor first
        t.speed = 0.0f;
        t.turning = 0.0f;
        return;
    }
    const BoatState* other = inTheWay(t, around);
    const glm::vec2 wasAt = t.at;
    const float wasHeading = t.heading;
    t.stopped = other ? t.stopped + dt : 0.0f;
    if (other && t.stopped > kDocile && t.boat.trading.task == TradeTask::Sailing && !t.next) { // round her
        const Harbour* h = harbour(t.port);
        t.stopped = 0.0f;
        if (glm::length(t.at - h->mouth) < 60.0f) { // as good as there
            t.legs.clear();
            return;
        }
        t.next = t.port;
        t.voyage = plan(t.at, h->mouth, {{flat(other->position), 60.0f}}, around);
    }
    if (other && t.stopped > (t.inHarbour ? 45.0f : 20.0f)) { // the one between the piers waits longer for the other to make way
        t.stopped = 0.0f;
        haulOff(t, flat(other->position), around);
    }

    const Leg& leg = t.legs.front();
    const glm::vec2 left = leg.to - t.at;
    const float far = glm::length(left);
    bool done = false;
    if (leg.kind == Leg::Kind::Sail || leg.kind == Leg::Kind::Line) {
        // What is left until she has to have stopped: ships don't slow down for a corner
        float run = far;
        for (size_t i = 1; i < t.legs.size() && t.legs[i].kind != Leg::Kind::Shift && t.legs[i].kind != Leg::Kind::Turn; ++i) run += glm::length(t.legs[i].to - t.legs[i - 1].to);
        const bool last = t.legs.size() == 1;
        glm::vec2 aim = left;
        if (leg.kind == Leg::Kind::Line) {
            const float length = glm::length(leg.to - leg.from);
            const glm::vec2 d = (leg.to - leg.from) / length;
            const float along = glm::dot(t.at - leg.from, d);
            aim = leg.from + d * (along + 16.0f) - t.at;
            run = length - along;
            done = run < 0.4f;
        } else {
            done = far < (last ? 10.0f : 20.0f) || (!last && far < 45.0f && glm::dot(left, ahead(t.heading)) < 0.0f);
        }
        const float aside = t.boat.trading.task == TradeTask::Sailing ? giveWay(t, around) : 0.0f;
        const float off = wrap(headingOf(aim) - aside - t.heading), most = 0.55f * type.turnRate;
        t.turning = approach(t.turning, std::clamp(0.5f * off, -most, most), 0.08f * dt);
        const float straight = 1.0f - 0.7f * std::min(std::abs(off), 1.0f);
        // Slower against the wind, but she gets there
        const float wind = 0.5f + 0.5f * glm::dot(around.sim.sea->windDirection(), ahead(t.heading));
        const float want = other ? 0.0f : std::min(leg.speed * straight * (leg.speed > 4.0f ? 0.72f + 0.28f * wind : 1.0f), std::sqrt(0.5f * std::max(run, 0.0f)) + 0.25f);
        t.speed = std::max(t.speed, 0.0f);
        t.speed = approach(t.speed, want, (want > t.speed ? 0.3f : 0.9f) * dt);
        t.heading = wrap(t.heading + t.turning * dt);
        t.at += ahead(t.heading) * (t.speed * dt);
    } else {
        const float off = wrap(leg.heading - t.heading), most = leg.kind == Leg::Kind::Turn ? 0.13f : 0.05f;
        const float want = leg.kind == Leg::Kind::Turn || other ? 0.0f : std::min(leg.speed, std::sqrt(0.24f * far) + 0.03f);
        t.speed = approach(std::max(t.speed, 0.0f), want, (want > t.speed ? 0.2f : 0.4f) * dt);
        t.turning = approach(t.turning, std::clamp(0.4f * off, -most, most), 0.03f * dt);
        t.heading = wrap(t.heading + t.turning * dt);
        if (leg.kind == Leg::Kind::Shift && far > 1e-4f) t.at += left / far * std::min(t.speed * dt, far);
        done = std::abs(off) < 0.015f && (leg.kind == Leg::Kind::Turn || far < 0.03f);
    }
    if (const BoatState* close = touching(t, wasAt, wasHeading, around)) {
        t.at = wasAt, t.heading = wasHeading;
        t.speed = t.turning = 0.0f;
        t.held += dt;
        if (t.held > 6.0f) { // neither can go on as they are: she is hauled off a little
            t.held = 0.0f;
            haulOff(t, flat(close->position), around);
        }
        return;
    }
    t.held = 0.0f;
    if (done) t.legs.pop_front();
}

// On the waves, under sail, for everybody to see.
void TradeFleet::show(Trader& t, const Surroundings& around, float dt) {
    BoatState& b = t.boat;
    const BoatType& type = b.spec();
    const BoatModel& model = boatModel(b.type);
    const SeaSurface& sea = *around.sim.sea;
    const glm::vec2 bow = ahead(t.heading), port{bow.y, -bow.x}, wind = sea.windDirection();
    const TradeTask task = b.trading.task;

    // Anchor: down while she waits
    const bool waits = task == TradeTask::Waiting && t.legs.empty() && !t.next;
    if (waits && !b.holding) {
        const glm::vec3 hawse = b.toWorld(type.hawse);
        if (!b.dropping) b.anchor = {hawse.x, around.sim.world->height(flat(hawse)), hawse.z}, b.dropping = true;
        b.cable += type.cableSpeed * dt;
        if (b.cable >= type.hawse.y - b.anchor.y) b.cable = type.hawse.y - b.anchor.y + 1.5f, b.holding = true, b.dropping = false;
    } else if (!waits && (b.cable > 0.0f || b.holding)) {
        b.holding = b.dropping = false;
        b.cable = std::max(b.cable - 2.0f * type.raiseSpeed * dt, 0.0f);
    }

    // Sails: all of them at sea, one or two near land, none at a pier
    const Leg* leg = t.legs.empty() ? nullptr : &t.legs.front();
    const bool sailing = leg && (leg->kind == Leg::Kind::Sail || leg->kind == Leg::Kind::Line) && b.cable <= 0.0f;
    const float cloth = !sailing ? 0.0f : leg->kind == Leg::Kind::Line ? 0.15f : task == TradeTask::Sailing ? 1.0f : 0.5f;
    for (size_t i = 0; i < type.sails.size(); ++i) {
        b.sails[i].lowered = approach(b.sails[i].lowered, cloth, 0.5f * type.sails[i].hoistSpeed * dt);
        b.sails[i].angle = approach(b.sails[i].angle, sailing ? bestSailAngle(b, i, wind) : 0.0f, 0.4f * type.sails[i].turnSpeed * dt);
    }
    b.wheel = approach(b.wheel, std::clamp(-t.turning / (0.55f * type.turnRate), -1.0f, 1.0f), 0.5f * type.wheelSpeed * dt);

    // The sea under her matters only where somebody can see it
    glm::vec3 lie{0.0f};
    if (std::ranges::any_of(around.people, [&](glm::vec2 p) { return glm::length(p - t.at) < 700.0f; })) {
        const float smooth = 2.0f * model.halfBeam, l = 0.7f * model.halfLength;
        auto height = [&](glm::vec2 p) { return sea.sample(p, smooth).height; };
        const float fore = height(t.at + bow * l), aft = height(t.at - bow * l), left = height(t.at + port * model.halfBeam), right = height(t.at - port * model.halfBeam);
        lie = {0.25f * (fore + aft + left + right), -0.75f * std::atan2(fore - aft, 2.0f * l), 0.6f * std::atan2(left - right, 2.0f * model.halfBeam)};
        if (b.trading.alongside()) lie.y *= 0.5f, lie.z *= 0.35f; // the lines hold her
        const float press = b.sails[0].lowered * std::min(sea.windSpeed(t.at) / 10.0f, 1.5f);
        lie.z -= 0.07f * press * glm::dot(wind, port);
    }
    t.lie += (lie - t.lie) * (1.0f - std::exp(-2.2f * dt));

    const glm::vec3 before = b.position;
    const glm::quat was = b.rotation;
    b.position = {t.at.x, t.lie.x, t.at.y};
    b.rotation = glm::angleAxis(t.heading, glm::vec3(0, 1, 0)) * glm::angleAxis(t.lie.y, glm::vec3(1, 0, 0)) * glm::angleAxis(t.lie.z, glm::vec3(0, 0, 1));
    if (task != TradeTask::Sailing && glm::length(lie) > 0.0f) { // between the piers the bed is not far below: no wave drops her onto it
        float under = 1.0f;
        for (const glm::vec3& k : model.keelPoints) {
            const glm::vec3 p = b.toWorld(k);
            under = std::min(under, p.y - around.sim.world->height(flat(p)));
        }
        b.position.y += std::max(0.15f - under, 0.0f);
    }
    glm::quat turned = b.rotation * glm::conjugate(was);
    if (turned.w < 0.0f) turned = -turned;
    b.spin = 2.0f * glm::vec3(turned.x, turned.y, turned.z) / dt;
    b.velocity = (b.position - before) / dt + glm::cross(b.spin, b.rotation * model.centreOfMass); // of the centre of mass
}

void TradeFleet::step(int wanted, const Surroundings& around, float dt) {
    if (around.people.empty() || (wanted == 0 && m_traders.empty())) return; // the world only exists around people
    m_age += dt;
    m_sinceLook += dt;
    if (m_sinceLook > (m_age < kFirstSeconds ? 0.25f : 3.0f)) {
        m_sinceLook = 0.0f;
        lookAround(around);
    }
    m_sinceCount += dt;
    if (m_sinceCount > 0.5f) {
        m_sinceCount = 0.0f;
        keepNumbers(std::min(wanted, static_cast<int>(kMaxTraders)), around);
    }
    for (Trader& t : m_traders) think(t, around, dt);
    for (Trader& t : m_traders) move(t, around, dt);
    m_boats.clear();
    for (Trader& t : m_traders) {
        show(t, around, dt);
        m_boats.push_back(t.boat);
    }
}

} // namespace ocean
