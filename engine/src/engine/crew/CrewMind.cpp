#include "engine/crew/CrewMind.hpp"
#include "engine/crew/MindTools.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/core/JobSystem.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/traffic/Harbour.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/Undersea.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace ocean {

using namespace mind;

namespace {

// Water to anchor in, near a mark. On an island: on that side of it; if the mark is in its very middle,
// off the village, or off the shore they come from.
std::optional<vec2> roadstead(const WorldGenerator& world, vec2 from, vec2 mark, uint16_t type, bool anySide) {
    // She drifts on a little while the anchor goes down, swings round it, and the swell sets her down
    const BoatModel& ship = boatModel(type);
    const float room = ship.halfLength + (ship.halfLength > 38.0f ? 45.0f : 22.0f), deep = std::min(ship.lowest - 2.9f, -5.5f);
    const auto roomy = [&](vec2 p) {
        if (world.height(p) > deep - 1.0f) return false;
        for (int i = 0; i < 16; ++i) {
            const float a = 0.125f * static_cast<float>(i) * glm::pi<float>();
            for (const float share : {1.0f, 0.5f})
                if (world.height(p + share * room * vec2(std::cos(a), std::sin(a))) > deep) return false;
        }
        return true;
    };
    const auto island = world.nearestIsland(mark, 400.0f);
    if (roomy(mark) || !island) return mark;
    if (!anySide && glm::length(mark - island->center) > kHeart * island->radius) {
        for (float r = 10.0f; r < 1.2f * island->radius + 300.0f; r += 10.0f) {
            const int round = std::max(static_cast<int>(r / 3.0f), 10);
            for (int i = 0; i < round; ++i) {
                const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(round);
                if (const vec2 p = mark + r * vec2(std::cos(a), std::sin(a)); roomy(p)) return p;
            }
        }
        return std::nullopt;
    }
    const vec2 to = from - island->center;
    const vec2 start = island->village ? island->bay : island->center, way = island->village ? island->villageDir : to / std::max(glm::length(to), 1.0f);
    for (float r = 0.0f; r < 2.0f * island->radius + 400.0f; r += 8.0f)
        if (roomy(start + way * r)) return start + way * r;
    return std::nullopt;
}

} // namespace

// --- Who they are

Hand* CrewMind::hand(uint8_t id) {
    const auto it = std::ranges::find(m_book.hands, id, &Hand::id);
    return it != m_book.hands.end() ? &*it : nullptr;
}

void CrewMind::restore(CrewBook book) {
    m_book = std::move(book);
    m_minds.clear();
    m_voyage.reset();
    for (Hand& h : m_book.hands) h.doing = CrewDoing::Idle, h.mischief = Mischief::None, h.saying = {};
    for (const Hand& h : m_book.hands) {
        Mind& m = m_minds[h.id];
        m.rng = Rng(hashCombine(h.key, 5));
        m.mood = 0.01f * static_cast<float>(h.mood), m.hunger = 0.01f * static_cast<float>(h.hunger), m.tired = 0.01f * static_cast<float>(h.tired);
    }
    m_told.clear();
    ++m_book.revision;
}
void CrewMind::clear() {
    m_book.hands.clear(), m_book.gone.clear();
    ++m_book.revision;
    m_minds.clear();
    forgetShip();
}
void CrewMind::forgetShip() {
    m_voyage.reset();
    m_warping.reset(), m_tie.reset(), m_layover.reset();
    m_refused.reset();
    m_floor = m_nextFloor = nullptr;
    m_floorOf = nullptr;
    m_canvas = 0.0f, m_held = true, m_sailOrder.reset();
    for (auto& [id, m] : m_minds) m.way.clear(), m.goal = vec3(1e9f), m.stage = 0, m.piece.reset(), m.sail = -1, m.plank = false;
}

void CrewMind::hire(const Applicant& who, double time, std::optional<Temper> temper) {
    if (m_book.hands.size() >= kMostHands) return;
    Hand h;
    while (hand(h.id)) ++h.id;
    h.key = who.key, h.name = who.name, h.temper = temper.value_or(who.temper), h.look = who.look;
    h.practice.fill(who.practice);
    h.mood = static_cast<uint8_t>(100.0f * h.character().cheer);
    Mind& m = m_minds[h.id] = {};
    m.rng = Rng(hashCombine(who.key, 5));
    m.mood = h.character().cheer;
    m.tired = 0.04f * static_cast<float>(h.id - kFirstHand); // they don't all go to bed at once
    say(h, CrewTopic::Hired, time);
    m_book.hands.push_back(std::move(h));
    ++m_book.revision;
}

void CrewMind::remove(uint8_t id, bool gone) {
    if (const Hand* h = hand(id); h && gone) {
        m_book.gone.push_back(h->key);
        if (m_book.gone.size() > kMostGone) m_book.gone.erase(m_book.gone.begin());
    }
    std::erase_if(m_book.hands, [&](const Hand& h) { return h.id == id; });
    m_minds.erase(id);
    ++m_book.revision;
}

void CrewMind::take(Hand& h, CrewTask task, double time) {
    if (h.task == task) return;
    h.task = task;
    h.doing = CrewDoing::Idle;
    Mind& m = m_minds[h.id];
    m.stage = 0, m.clock = m.wait = m.pause = 0.0f, m.piece.reset(), m.sail = -1, m.way.clear();
    m.leak = m.gun = -1, m.pumping = false, m.partner = 0, m.batch = m.meal = false, m.box = 0;
    say(h, CrewTopic::Task, time, static_cast<uint8_t>(task));
}

void CrewMind::say(Hand& h, CrewTopic topic, double time, uint8_t about) {
    Mind& m = m_minds[h.id];
    h.saying = {topic, about, static_cast<uint8_t>(m.rng.rangeInt(0, 200)), time + kSayingSeconds};
    m.said = 0.0f;
}

void CrewMind::misbehaves(Hand& h, Mind& m, const Around& around, std::optional<Mischief> what) {
    h.mischief = what.value_or(static_cast<Mischief>(m.rng.rangeInt(1, static_cast<int>(Mischief::Count) - 1)));
    if (!what && h.temper == Temper::Glutton) h.mischief = Mischief::Raid;
    if (!what && h.mischief == Mischief::Raid && around.adventure.tackle().larder.empty()) h.mischief = h.temper == Temper::Rascal ? Mischief::Bell : Mischief::Nap;
    h.strikes = static_cast<uint8_t>(std::min(h.strikes + 1, 9));
    m.misled = kMischiefSeconds;
    m.stage = 0, m.clock = m.wait = 0.0f, m.piece.reset(), m.good = 0.0f, m.tries = 0, m.eating = false;
}
void CrewMind::provoke(uint8_t id, Mischief what, double) {
    if (Hand* h = hand(id)) {
        h->mischief = what, h->strikes = static_cast<uint8_t>(h->strikes + 1);
        Mind& m = m_minds[id];
        m.misled = kMischiefSeconds, m.stage = 0, m.clock = m.wait = 0.0f, m.piece.reset(), m.tries = 0;
    }
}

bool CrewMind::obey(uint8_t player, const PlayerState& p, uint16_t order, const Around& around) {
    const auto what = static_cast<Order>(order >> 8);
    const auto which = static_cast<uint8_t>(order & 0xff);
    if ((what < Order::HireHand || what > Order::Broadside) && what != Order::SetSails) return false;
    Adventure& a = around.adventure;
    if (what == Order::HireHand) {
        const auto island = atJobBoard(p, around.boats, around.sim);
        if (!island) return true;
        const auto board = onTheBoard(*island, dayOf(around.sim, around.time), m_book, around.time);
        if (which >= board.size()) return true;
        const Applicant& who = board[which];
        if (!available(who, m_book)) return true;
        if (m_book.hands.size() >= kMostHands) return a.announce(EventKind::CrewFull, 0, player), true;
        if (!a.pay(who.price)) return a.announce(EventKind::CannotAfford, 0, player), true;
        if (const auto back = std::ranges::find(m_book.castaways, who.key, [](const Castaway& c) { return c.hand.key; }); back != m_book.castaways.end()) takeBack(Castaway(*back), around.time);
        else hire(who, around.time);
        a.announce(EventKind::HandHired, m_book.hands.back().id, player);
        return true;
    }
    if (what == Order::TakeBack) { // from the beach
        const auto c = std::ranges::find(m_book.castaways, static_cast<uint8_t>(kFirstHand + which), [](const Castaway& o) { return o.hand.id; });
        if (c == m_book.castaways.end() || p.boat || glm::length(p.position - c->beach) > 12.0f) return true;
        if (m_book.hands.size() >= kMostHands) return a.announce(EventKind::CrewFull, 0, player), true;
        if (c->angry && !a.pay(c->price)) return a.announce(EventKind::CannotAfford, 0, player), true;
        takeBack(Castaway(*c), around.time);
        a.announce(EventKind::HandBack, m_book.hands.back().id, player);
        return true;
    }
    if (what == Order::ShareOut || what == Order::ChooseUniform || what == Order::Broadside) {
        const BoatState* ship = findBoat(around.boats, around.ship);
        if (!ship || p.boat != ship->id || m_book.hands.empty()) return true;
        if (what == Order::ChooseUniform) {
            const Uniform u{static_cast<uint8_t>(which >> 4), static_cast<uint8_t>(which & 15)};
            if (u.style < uniforms().size() && atCrewBoard(p, around.boats)) m_book.uniform = u, ++m_book.revision;
        } else if (what == Order::ShareOut) {
            const uint32_t due = m_book.mutiny ? demands(m_book) : m_book.owed;
            if (due == 0) return true;
            if (!a.pay(due)) return a.announce(EventKind::CannotAfford, 0, player), true;
            m_book.owed = 0, m_gold = a.state().gold, ++m_book.revision;
            for (Hand& o : m_book.hands) {
                Mind& n = m_minds[o.id];
                n.mood = std::min(n.mood + 0.18f, 1.0f), n.trouble -= 0.3f;
                if (n.said > 3.0f && n.rng.chance(0.5f)) say(o, CrewTopic::Paid, around.time);
            }
            a.announce(EventKind::SharesPaid, static_cast<uint16_t>(std::min(due, 65535u)), player);
            makePeace(around);
        } else if (!ship->spec().guns.empty()) { // where they look, on the water
            const vec3 look = ship->rotation * vec3(std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), std::cos(p.yaw) * std::cos(p.pitch)), eye = ship->toWorld(p.position + vec3(0.0f, kEyeHeight, 0.0f));
            const float reach = look.y < -0.01f ? std::clamp(-eye.y / look.y, 40.0f, 320.0f) : 320.0f;
            const vec2 at = flat(eye) + glm::normalize(flat(look) + vec2(1e-4f, 0.0f)) * reach;
            m_broadside = Broadside{ship->toLocal(vec3(at.x, 0.0f, at.y)).x > 0.0f ? 1.0f : -1.0f, at, around.time + 60.0};
        }
        return true;
    }
    if (what == Order::SetSails) { // from the helm
        const BoatState* ship = findBoat(around.boats, around.ship);
        if (!ship || p.boat != ship->id || p.station < 0 || ship->spec().stations[static_cast<size_t>(p.station)].kind != StationKind::Helm || which > kSailSteps || m_book.mutiny) return true;
        if (m_sailOrder == which) return true;
        m_sailOrder = which;
        if (Hand* h = sailHand()) say(*h, CrewTopic::Sails, around.time, which);
        return true;
    }
    const auto id = static_cast<uint8_t>(kFirstHand + (what == Order::AssignHand ? which >> 4 : which));
    Hand* h = hand(id);
    if (!h) return true;
    Mind& m = m_minds[id];
    if (what == Order::DismissHand) {
        if (!atJobBoard(p, around.boats, around.sim)) return true;
        a.announce(EventKind::HandDismissed, id, player);
        remove(id, true);
        return true;
    }
    const BoatState* boat = findBoat(around.boats, around.ship);
    if (m.plank || !boat || (p.boat != around.ship && !m.ashore)) return true;
    if (what == Order::AssignHand) {
        if (m_book.mutiny) say(*h, CrewTopic::Mutiny, around.time);
        else if ((which & 15u) < kCrewTasks) take(*h, static_cast<CrewTask>(which & 15u), around.time);
    } else if (what == Order::ScoldHand) {
        const bool caught = h->mischief != Mischief::None;
        h->mischief = Mischief::None;
        m.misled = 0.0f, m.stage = 0, m.piece.reset();
        m.trouble = caught ? -0.8f : std::min(m.trouble, 0.0f) - 0.2f; // it lasts, for a while
        m.mood = std::max(m.mood - (caught ? 0.05f : 0.15f), 0.0f);     // worse if they had done nothing
        say(*h, CrewTopic::Scolded, around.time);
    } else if (what == Order::PraiseHand) {
        if (m.praised < 120.0f) return true; // it wears off if one does it all the time
        m.praised = 0.0f, m.mood = std::min(m.mood + (m_book.mutiny ? 0.30f : 0.14f), 1.0f), m.trouble = std::min(m.trouble, 0.2f);
        say(*h, CrewTopic::Praised, around.time);
    } else if (what == Order::PlankHand && h->strikes > 0 && outAtSea(*boat, *around.sim.world) && plankOf(boat->type)) {
        m.plank = true;
        m.stage = 0, m.clock = 0.0f, m.eating = false;
        h->mischief = Mischief::None;
        say(*h, CrewTopic::PlankPlea, around.time);
    }
    return true;
}

// --- All of them together

CrewMind::Report CrewMind::report() const {
    return {m_voyage.has_value(), m_voyage && !m_voyage->way.empty(), m_voyage ? m_voyage->way.size() : 0, m_voyage && !m_voyage->way.empty() ? glm::length(m_voyage->way.back() - m_voyage->way.front()) : 0.0f, m_canvas, m_warping.has_value(), m_shoves, floor() != nullptr};
}

void CrewMind::layFloor(const BoatState& boat) {
    if (m_nextFloor && m_nextFloor->done) m_floor = std::exchange(m_nextFloor, nullptr);
    if (!boat.fitted || boat.fitted == m_floorOf || m_nextFloor) return;
    m_floorOf = boat.fitted;
    m_nextFloor = std::make_shared<Floor>();
    m_jobs.submit([floor = m_nextFloor, solids = boat.fitted, type = &boat.spec()] {
        std::vector<Solid> lifted(*solids);
        for (Solid& s : lifted) s.center.y += kLift;
        float half = 0.0f;
        for (const HullSection& s : type->hull.sections) half = std::max(half, s.halfBeam);
        floor->map = std::make_unique<const WalkMap>(WalkMap::Site{{-half, type->hull.zMin()}, {half, type->hull.zMax()}, [](vec2) { return 0.0f; }, lifted, {}, {}, type->spawns.front() + vec3(0.0f, kLift, 0.0f), 0.17f, 0.54f, 0.0f, BodyShape{}.step});
        floor->done = true;
    });
}

// Who sees to the sails when the captain calls from the helm
Hand* CrewMind::sailHand() {
    for (const CrewTask task : {CrewTask::Sails, CrewTask::Navigate})
        if (onDuty(task))
            for (Hand& h : m_book.hands)
                if (h.task == task && h.mischief == Mischief::None && m_minds[h.id].spent == Mind::Spent::No) return &h;
    return nullptr;
}

bool CrewMind::onDuty(CrewTask task) const {
    return std::ranges::any_of(m_book.hands, [&](const Hand& h) { const auto m = m_minds.find(h.id);
        return h.task == task && h.mischief == Mischief::None && h.doing != CrewDoing::Overboard && h.doing != CrewDoing::Plank && h.doing != CrewDoing::Eating && (m == m_minds.end() || m->second.spent == Mind::Spent::No); });
}

// Nobody works for ever, or on an empty stomach. Only whoever fishes and cooks goes on: the others depend on it.
void CrewMind::wearOut(Hand& h, Mind& m, const Around& around, float dt) {
    using Spent = Mind::Spent;
    const bool asleep = h.doing == CrewDoing::Sleeping, work = h.task != CrewTask::Relax && m.spent == Spent::No;
    m.tired = std::clamp(m.tired + (asleep ? -dt / kSleepSeconds : dt * (work ? 1.0f : 0.5f) / kAwakeSeconds), 0.0f, 1.0f);
    m.starved = m.hunger > 0.98f ? m.starved + dt : 0.0f;
    const double hours = std::fmod(around.sim.clock.hoursAt(around.time), 24.0);
    const bool bedtime = m_held && !m_voyage && (hours > 22.0 || hours < 6.0);
    Spent now = m.spent;
    if (h.task == CrewTask::Galley || m.plank || m_book.mutiny) now = Spent::No;
    else if (m.dining && m.spent != Spent::Hungry) return; // after dinner
    else if (h.task == CrewTask::Navigate && m_voyage && m_voyage->warp != Voyage::Warp::None) return; // not between the piers
    else if (m.spent == Spent::No) now = m.tired > (bedtime ? kSleepy : kTired) ? Spent::Tired : m.starved > kStarvingSeconds ? Spent::Hungry : Spent::No;
    else if (m.spent == Spent::Tired ? m.tired < 0.03f : m.hunger < kHungry) now = Spent::No;
    if (now == m.spent) return;
    m.spent = now;
    m.stage = 0, m.clock = m.wait = m.pause = 0.0f, m.piece.reset(), m.tries = 0, m.sail = m.post = m.leak = m.gun = -1, m.pumping = false, m.partner = 0, m.way.clear();
    if (now != Spent::No) say(h, now == Spent::Tired ? CrewTopic::Tired : CrewTopic::Starving, around.time);
}

void CrewMind::feel(Hand& h, Mind& m, const Around& around, float dt) {
    const TemperInfo& who = h.character();
    m.said += dt, m.good += dt, m.praised += dt;
    learn(h, m, around, dt);
    m.hunger = std::min(m.hunger + dt * who.appetite / kHungerSeconds, 1.0f);
    wearOut(h, m, around, dt);
    const bool resting = h.task == CrewTask::Relax || h.doing == CrewDoing::Sleeping;
    const float wants = who.cheer + (m.hunger < 0.35f ? 0.12f : m.hunger > 0.9f ? -0.45f : m.hunger > kHungry ? -0.12f : 0.0f) + (resting ? 0.10f : 0.0f) + companyOf(h) - grudge() + (around.adventure.musicAboard(around.ship) ? 0.16f : 0.0f) + (std::ranges::any_of(around.adventure.state().items, [&](const ItemState& i) { return i.spec().pet && i.boat == around.ship; }) ? 0.08f : 0.0f); // a pet aboard
    m.mood += (std::clamp(wants, 0.0f, 1.0f) - m.mood) * (1.0f - std::exp(-dt / 150.0f));
    if (m.good > 600.0f && h.strikes > 0) --h.strikes, m.good = 0.0f; // forgiven and forgotten
    if (h.mischief != Mischief::None) {
        if ((m.misled -= dt) <= 0.0f) h.mischief = Mischief::None, m.stage = 0, m.piece.reset(), m.trouble = -0.2f;
    } else if (!m.plank && m.spent == Mind::Spent::No && h.doing != CrewDoing::Overboard && !m_book.mutiny && !m_alarm && !m.ashore) {
        // It builds up in them, quicker the less they like it here
        m.trouble += dt * who.mischief * std::max(1.75f - 1.5f * m.mood, 0.1f) * m.rng.range(0.0f, 2.0f) / 900.0f;
        const bool busy = h.doing == CrewDoing::Steering || h.doing == CrewDoing::Climbing; // even they would not let go of the wheel
        if (m.trouble > 1.0f && !busy) m.trouble = 0.0f, misbehaves(h, m, around), say(h, CrewTopic::Mischief, around.time, static_cast<uint8_t>(h.mischief));
    }
    // With nothing to do but hold on, people talk
    const BoatState* boat = findBoat(around.boats, around.ship);
    if (boat && m.said > 25.0f && m.rng.chance(0.02f * dt)) {
        const bool storm = around.sim.sea->weather(flat(boat->position)).x > 0.6f;
        const bool wishes = h.wish.kind != CrewWish::Kind::None && m.rng.chance(0.35f);
        const CrewTopic topic = m_book.mutiny ? CrewTopic::Mutiny : m_alarm ? CrewTopic::Leak : m.hunger > kHungry ? foodAboard(around.adventure) ? CrewTopic::Hungry : CrewTopic::NoFood : storm ? CrewTopic::Storm : grudge() > 0.0f && m.rng.chance(0.5f) ? CrewTopic::Unpaid : wishes ? CrewTopic::Wish : CrewTopic::Idle;
        say(h, topic, around.time, topic == CrewTopic::Wish ? static_cast<uint8_t>(h.wish.kind) : uint8_t{0});
    }
    h.mood = static_cast<uint8_t>(std::lround(100.0f * m.mood));
    h.hunger = static_cast<uint8_t>(std::lround(100.0f * m.hunger));
    h.tired = static_cast<uint8_t>(std::lround(100.0f * m.tired));
    if (h.saying.until < around.time) h.saying = {};
}

std::shared_ptr<CrewMind::Plan> CrewMind::plan(const BoatState& boat, const CourseMark& mark, const Around& around) {
    auto plan = std::make_shared<Plan>();
    const WorldColliders& land = *around.sim.colliders;
    std::optional<Island> here, there;
    std::shared_ptr<const IslandLayout> hereLies, thereLies;
    if (linesTied(boat) > 0 && (here = around.sim.world->nearestIsland(flat(boat.position), 200.0f))) hereLies = land.layoutSoon(*here);
    if (mark.port && (there = around.sim.world->nearestIsland(mark.at, 150.0f))) thereLies = land.layoutSoon(*there), plan->blind = !thereLies;
    const std::optional<Harbour> still = m_voyage ? m_voyage->home : std::nullopt; // on her way out already
    m_jobs.submit([plan, world = around.sim.world, from = flat(boat.position), mark, type = boat.type, half = boatModel(boat.type).halfLength, here, there, hereLies, thereLies, still] {
        plan->home = hereLies ? surveyHarbour(*world, *here, *hereLies) : still;
        if (thereLies) plan->port = surveyHarbour(*world, *there, *thereLies);
        const vec2 start = plan->home ? plan->home->mouth : from;
        if (plan->port) plan->way = planRoute(*world, start, plan->port->mouth, {}, half);
        for (const bool anySide : {false, true})
            if (plan->way.empty())
                if (const auto to = roadstead(*world, start, mark.at, type, anySide)) plan->port.reset(), plan->way = planRoute(*world, start, *to, {}, half);
        plan->done = true;
    });
    return plan;
}

void CrewMind::setOut(const BoatState& boat, const CourseMark& mark, const Around& around) {
    auto way = plan(boat, mark, around);
    if (!m_voyage) m_voyage.emplace();
    m_voyage->mark = mark, m_voyage->plan = std::move(way), m_voyage->planned = 0.0f, m_voyage->blind = false;
}

// --- In and out of harbour, step by step. The sails are furled, and the crew hauls her along.

bool CrewMind::findBerth(const BoatState& boat, const Around& around) {
    Voyage& v = *m_voyage;
    std::vector<Berth> berths = v.port->berths;
    if (v.port->head) berths.insert(berths.begin(), *v.port->head);
    const vec2 mouth = v.port->mouth;
    for (const BoatState& o : around.boats) // one at a time
        if (isTrader(o.id) && (o.trading.task == TradeTask::Entering || o.trading.task == TradeTask::Leaving) && glm::length(flat(o.position) - mouth) < 400.0f) return false;
    for (const Berth& b : berths) {
        const auto in = approachTo(*around.sim.world, *v.port, b, boat.type, boat.heading());
        if (!in) continue;
        const bool taken = std::ranges::any_of(around.boats, [&](const BoatState& o) {
            if (o.id == boat.id || o.spec().tender) return false;
            if (gap(in->lies, outline(o)) < 2.0f) return true;
            for (size_t i = 2; i + 1 < in->legs.size(); ++i) // and the way there
                if (gap({in->legs[i].to, in->legs[i + 1].to, boatModel(boat.type).halfBeam}, outline(o)) < 1.5f) return true;
            return false;
        });
        if (taken) continue;
        v.legs.assign(in->legs.begin() + 1, in->legs.end());
        v.side = in->side, v.lies = in->lies;
        return true;
    }
    return false;
}

bool CrewMind::warp(const BoatState& boat, const Around& around, float dt) {
    using Warp = Voyage::Warp;
    Voyage& v = *m_voyage;
    if (v.warp == Warp::None) return false;
    const vec2 p = flat(boat.position);
    const float speed = glm::length(flat(boat.velocity));
    m_canvas = 0.0f;
    const bool furled = std::ranges::all_of(std::span(boat.sails).first(boat.spec().sails.size()), [](const SailState& s) { return s.lowered < 0.12f; });
    if (v.warp == Warp::In && v.legs.empty()) { // off the harbour: which berth?
        m_warping = Warping{v.port->mouth, boat.heading(), 2.0f};
        v.waited += dt, v.tying += dt;
        if (furled && v.tying > 1.0f) {
            v.tying = 0.0f;
            if (findBerth(boat, around)) v.waited = 0.0f;
        }
        std::vector<Berth> berths = v.port->berths;
        if (v.port->head) berths.push_back(*v.port->head);
        const bool none = furled && v.legs.empty() && std::ranges::none_of(berths, [&](const Berth& b) { return approachTo(*around.sim.world, *v.port, b, boat.type, 0.0f).has_value(); });
        if (v.waited > 200.0f || none) {
            for (Hand& h : m_book.hands)
                if (h.task == CrewTask::Navigate) say(h, none ? CrewTopic::PierTooSmall : CrewTopic::HarbourFull, around.time);
            if (const auto& course = around.adventure.chart().course; !course.empty() && course.front() == v.mark) around.adventure.strikeMark();
            v.warp = Warp::None, v.stopping = true, v.port.reset(), m_warping.reset(); // she anchors out here
        }
        return true;
    }
    if (v.legs.empty()) return v.warp = Warp::None, m_warping.reset(), false;
    const WarpLeg& leg = v.legs.front();
    const vec2 to = leg.to - p;
    const float far = glm::length(to), heading = leg.heading.value_or(far > 6.0f ? std::atan2(to.x, to.y) : boat.heading()), off = std::abs(turn(boat.heading(), heading));
    const bool last = v.legs.size() == 1;
    // Nobody is run down
    const Outline lane{p, far > 1.0f ? p + to / far * std::min(far, boatModel(boat.type).halfLength + 12.0f) : p, boatModel(boat.type).halfBeam};
    const bool blocked = std::ranges::any_of(around.boats, [&](const BoatState& o) { return o.id != boat.id && !o.spec().tender && linesTied(o) == 0 && gap(lane, outline(o)) < 3.0f; });
    v.waited = blocked ? v.waited + dt : 0.0f;
    const float pace = (blocked && v.waited < 60.0f) || (!furled && v.warp != Warp::Off) ? 0.0f : leg.heading ? leg.speed : leg.speed * std::max(1.0f - 1.6f * off, 0.04f);
    m_warping = Warping{leg.to, heading, pace};
    const bool there = last && v.warp == Warp::In ? far < 0.7f && off < 0.06f && speed < 0.4f : leg.heading ? far < 1.5f && off < 0.08f : far < (v.warp == Warp::In ? 6.0f : 14.0f);
    if (last && v.warp == Warp::In) {
        if (linesTied(boat) > 0) { // that's it
            for (Hand& h : m_book.hands)
                if (h.task == CrewTask::Navigate && h.doing == CrewDoing::Mooring) say(h, CrewTopic::Docked, around.time);
            if (!around.adventure.chart().course.empty() && around.adventure.chart().course.front() == v.mark) around.adventure.strikeMark();
            if (const auto& course = around.adventure.chart().course; !course.empty()) m_layover = {course.front(), around.time + kLayover};
            m_warping.reset(), m_voyage.reset();
            return true;
        }
        if (there) {
            m_tie = v.side;
            if ((v.tying += dt) > 8.0f) v.warp = Warp::None, v.stopping = true, m_warping.reset(); // not a bollard in reach
        }
        return true;
    }
    if (there) v.legs.pop_front(), v.waited = 0.0f, v.tying = 0.0f;
    if (v.legs.empty()) {
        if (v.warp == Warp::Out) v.home.reset();
        v.warp = Warp::None, m_warping.reset();
        m_canvas = 1.0f, v.trimmed = 1e9f, v.slow = 0.0f;
        if (!v.way.empty()) v.way.front() = p;
    }
    return true;
}

// Blown far off her course, or fast on a shoal: another way from where she is
void CrewMind::watchTheWay(const BoatState& boat, const Around& around, float dt) {
    Voyage& v = *m_voyage;
    v.planned += dt;
    if (v.stopping || v.plan || v.way.size() < 2 || m_held || v.home) return void(v.slow = 0.0f);
    if (v.mark.port && v.blind && !v.ending && v.planned > 3.0f) {
        v.planned = 0.0f;
        if (const auto there = around.sim.world->nearestIsland(v.mark.at, 150.0f); there && around.sim.colliders->layoutSoon(*there)) return setOut(boat, v.mark, around);
    }
    if (v.ending) return;
    const vec2 p = flat(boat.position), a = v.way[0], d = v.way[1] - a;
    const float length = std::max(glm::length(d), 0.1f), along = std::clamp(glm::dot(p - a, d) / length, 0.0f, length);
    if (glm::length(p - a - d / length * along) > 110.0f && v.planned > 30.0f) return setOut(boat, v.mark, around);
    const bool sails = std::ranges::any_of(std::span(boat.sails).first(boat.spec().sails.size()), [](const SailState& s) { return s.lowered > 0.5f; });
    v.slow = sails && glm::length(flat(boat.velocity)) < 0.35f ? v.slow + dt : 0.0f;
    if (v.slow < 30.0f) return;
    v.slow = 0.0f;
    // Towards the deepest water around
    const float reach = boatModel(boat.type).halfLength + 30.0f;
    std::optional<vec2> best;
    float deepest = 1e9f;
    for (int i = 0; i < 16; ++i) {
        const vec2 way = vec2(std::cos(static_cast<float>(i) * glm::pi<float>() / 8.0f), std::sin(static_cast<float>(i) * glm::pi<float>() / 8.0f));
        float bed = -1e9f;
        for (const float s : {0.35f, 0.7f, 1.0f}) bed = std::max(bed, around.sim.world->height(p + way * (reach * s)));
        if (bed < deepest) deepest = bed, best = p + way * reach;
    }
    v.warp = Voyage::Warp::Off;
    v.legs = {{.to = *best, .heading = boat.heading(), .speed = 1.6f}};
    setOut(boat, v.mark, around);
}

void CrewMind::step(const Around& around, float dt) {
    for (const Castaway& c : m_book.castaways) // off to a harbour, and in the end somewhere else altogether
        if (around.time > c.until + kTalkSeconds) {
            m_book.gone.push_back(c.hand.key), m_minds.erase(c.hand.id);
            std::erase_if(m_book.castaways, [key = c.hand.key](const Castaway& o) { return o.hand.key == key; });
            ++m_book.revision;
            break;
        }
    if (m_book.hands.empty()) return m_gold.reset(), void(m_book.mutiny = false);
    shares(around);
    for (Hand& h : m_book.hands) feel(h, m_minds[h.id], around, dt);
    const BoatState* boat = findBoat(around.boats, around.ship);
    if (!boat) return;
    layFloor(*boat);
    const bool alarm = boat->water < 1.0f && (openLeaks(*boat) > 0 || boat->water > 0.03f);
    if (alarm && !m_alarm)
        if (Hand& h = m_book.hands[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(m_book.hands.size()) - 1))]; !m_minds[h.id].plank) say(h, CrewTopic::Leak, around.time);
    m_alarm = alarm || (m_alarm && boat->water > 0.0f && boat->water < 1.0f);
    if (m_broadside && around.time > m_broadside->until) m_broadside.reset();
    const double hours = std::fmod(around.sim.clock.hoursAt(around.time), 24.0);
    const bool dinner = hours > kDinnerFrom && hours < kDinnerTo && !m_alarm && !m_book.mutiny && !m_broadside;
    if (dinner && !std::exchange(m_dinner, dinner)) { // whoever cooks calls them
        const auto cook = std::ranges::find(m_book.hands, CrewTask::Galley, &Hand::task);
        say(cook != m_book.hands.end() ? *cook : m_book.hands.front(), CrewTopic::Dinner, around.time);
        for (auto& [id, m] : m_minds) m.served = false;
    }
    m_dinner = dinner;
    if (!dinner) m_plates = 0;
    gatherBand(around, *boat);
    wishes(around, *boat, dt);
    brew(around, *boat, dt);
    if (const auto captain = landed(around, *boat)) {
        const vec3 at = captain->state->position;
        if (m_trail.empty() ? captain->state->grounded : captain->state->grounded && glm::length(m_trail.back() - at) > 1.0f) {
            if (!m_trail.empty() && glm::length(m_trail.back() - at) > 25.0f) m_trail.clear(); // that was somebody else
            m_trail.push_back(at);
            if (m_trail.size() > 1500) m_trail.erase(m_trail.begin(), m_trail.begin() + 300);
        }
    } else if (std::ranges::none_of(m_minds, [](const auto& e) { return e.second.ashore; })) m_trail.clear();

    // Who of the players has their hands on what
    m_helmTaken = m_atRopes = false;
    const auto& stations = boat->spec().stations;
    for (const Person& p : around.players) {
        if (p.state->boat != boat->id || p.state->station < 0 || p.state->station >= static_cast<int>(stations.size())) continue;
        const StationSpec& s = stations[static_cast<size_t>(p.state->station)];
        if (m_book.mutiny && s.kind == StationKind::Helm) {
            p.state->station = -1; // not any more
            continue;
        }
        m_helmTaken = m_helmTaken || s.kind == StationKind::Helm;
        if (s.kind == StationKind::Sail) m_atRopes = true, m_sailOrder.reset(), m_canvas = boat->sails[s.index].lowered; // as the captain has set them
    }
    const bool held = heldFast(*boat);
    if (std::exchange(m_held, held) && !held && !m_voyage) m_canvas = 1.0f;
    if (m_voyage && !m_helmTaken) m_sailOrder.reset(); // the navigator knows what she needs
    else if (m_sailOrder && !m_atRopes) m_canvas = static_cast<float>(*m_sailOrder) / static_cast<float>(kSailSteps);
    if (held && (!m_voyage || m_voyage->stopping)) m_canvas = 0.0f;

    // Where to?
    static const std::vector<CourseMark> kNowhere;
    if (!m_voyage || m_helmTaken) m_warping.reset();
    const std::vector<CourseMark>& course = m_book.mutiny ? kNowhere : around.adventure.chart().course;
    const bool nobody = std::ranges::none_of(m_book.hands, [](const Hand& h) { return h.task == CrewTask::Navigate; });
    if (m_voyage && !m_helmTaken && !nobody && warp(*boat, around, dt) && !m_voyage) return; // made fast
    if (!m_book.mutiny && (!onDuty(CrewTask::Navigate) || m_helmTaken)) {
        if (m_voyage && !m_helmTaken && !onDuty(CrewTask::Navigate) && nobody) m_voyage.reset(), m_warping.reset();
        else if (m_helmTaken) m_voyage.reset(), m_warping.reset();
        return;
    }
    const bool captain = std::ranges::any_of(around.players, [&](const Person& p) { return p.state->boat == boat->id; });
    if (m_refused && (course.empty() || course.front() != *m_refused)) m_refused.reset();
    if (m_layover && (course.empty() || course.front() != m_layover->first || around.time > m_layover->second)) m_layover.reset();
    if (!m_voyage) {
        if (course.empty() || m_refused || m_layover || (held && !captain)) return;
        return setOut(*boat, course.front(), around);
    }
    Voyage& v = *m_voyage;
    v.trimmed += dt;
    const bool between = v.warp == Voyage::Warp::In && !v.legs.empty() && v.legs.size() < 3; // the piers: she goes on in, whatever they want now
    if (between) return;
    if (!v.stopping && !v.ending && (course.empty() || course.front() != v.mark)) {
        if (v.warp == Voyage::Warp::In) v.warp = Voyage::Warp::None, v.legs.clear(), m_warping.reset(), m_canvas = 1.0f;
        std::vector<CourseMark> mark{v.mark};
        if (!course.empty()) setOut(*boat, course.front(), around); // on to the next
        else if (reachMarks(mark, flat(boat->position), *around.sim.world, false) > 0 && !v.way.empty()) v.ending = true;
        else v.stopping = true; // somebody has rubbed it out
    } else if (v.ending && !course.empty()) {
        setOut(*boat, course.front(), around), v.ending = false;
    }
    if (v.plan && v.plan->done) {
        std::vector<vec2> way = std::move(v.plan->way);
        v.home = std::move(v.plan->home), v.port = std::move(v.plan->port), v.blind = v.plan->blind;
        v.plan = nullptr;
        if (way.empty()) {
            m_refused = v.mark;
            for (Hand& h : m_book.hands)
                if (h.task == CrewTask::Navigate) say(h, CrewTopic::NoWay, around.time);
            if (v.way.empty()) return m_voyage.reset();
            v.stopping = true;
        } else {
            way.insert(way.begin(), flat(boat->position));
            v.way = std::move(way);
        }
    }
    // Out of the harbour she lies in, once the lines are off
    if (v.home && v.warp == Voyage::Warp::None && !held && !v.way.empty() && !v.stopping) {
        const auto out = wayOut(*v.home, *boat);
        v.legs.assign(out.begin(), out.end());
        if (v.legs.empty()) v.home.reset();
        else v.warp = Voyage::Warp::Out;
    }
    if (v.warp != Voyage::Warp::None) return;
    watchTheWay(*boat, around, dt);
    // Legs that lie behind us
    while (v.way.size() > 2) {
        const vec2 a = v.way[0], b = v.way[1], d = b - a, p = flat(boat->position);
        const float length = std::max(glm::length(d), 0.1f), along = glm::dot(p - a, d) / length;
        if (along < length - 12.0f && glm::length(b - p) > 25.0f) break;
        v.way.erase(v.way.begin());
    }
    if (v.way.empty()) return;
    const float speed = glm::length(flat(boat->velocity));
    const auto straightIn = [&] { // she has lain off the harbour: no need to set sail for that
        const vec2 p = flat(boat->position), d = v.port->mouth - p;
        if (speed > 2.5f || glm::length(d) > 200.0f) return false;
        for (int i = 0; i <= 10; ++i)
            if (around.sim.world->height(p + d * (0.1f * static_cast<float>(i))) > -5.5f) return false;
        return true;
    };
    if (!v.stopping && v.port && !held && (left(*boat) < std::max(9.0f * speed, 32.0f) || straightIn())) return v.warp = Voyage::Warp::In, v.legs.clear(), void(v.waited = v.tying = 0.0f);
    if (v.mark.port && v.blind && !v.stopping && !v.ending && left(*boat) < 150.0f) return void(m_canvas = 0.0f); // nobody knows the harbour yet: a moment
    if (!v.stopping && left(*boat) < std::max(9.0f * speed, 32.0f)) {
        if (!v.ending && !course.empty()) around.adventure.strikeMark(); // this is as near as she can go
        if (course.empty()) v.stopping = true;
    }
}

void CrewMind::publish() {
    if (const auto canvas = static_cast<uint8_t>(std::lround(m_canvas * static_cast<float>(kSailSteps))); canvas != m_book.canvas) m_book.canvas = canvas, ++m_book.revision;
    if (m_told.size() == m_book.hands.size() && std::ranges::equal(m_told, m_book.hands, [](const Hand& a, const Hand& b) {
            return a.id == b.id && a.task == b.task && a.doing == b.doing && a.mischief == b.mischief && a.mood / 5 == b.mood / 5 && a.hunger / 5 == b.hunger / 5 && a.tired / 5 == b.tired / 5 && a.strikes == b.strikes && a.saying.until == b.saying.until && a.practice == b.practice && a.wish.kind == b.wish.kind;
        })) return;
    m_told = m_book.hands;
    ++m_book.revision;
}

// --- Getting about

void CrewMind::face(Act& a, float yaw, float pitch) {
    const float most = 7.0f * a.dt;
    a.in.yaw = a.body.yaw + std::clamp(turn(a.body.yaw, yaw), -most, most);
    a.in.pitch = a.body.pitch + std::clamp(pitch - a.body.pitch, -most, most);
}
void CrewMind::lookAt(Act& a, vec3 local) {
    const vec3 to = local - a.body.position - vec3(0.0f, kEyeHeight, 0.0f);
    face(a, std::atan2(to.x, to.z), std::atan2(to.y, std::max(glm::length(flat(to)), 1e-3f)));
}

// On their feet, on deck, with nothing in their hands but what they carry
bool CrewMind::free(Act& a) {
    PlayerState& p = a.body;
    const auto press = [&](Gear gear) { a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(gear); };
    if (p.lineOut || p.use || p.station >= 0) return press(Gear::Station), false;
    const auto& ladders = a.boat.spec().ladders;
    if (p.mode == PlayerMode::Climb) {
        if (ladders[p.ladder % ladders.size()].rigging) a.in.moveY = -1.0f;
        else a.in.moveY = 1.0f;
        return false;
    }
    for (const CrowsNest& n : a.boat.spec().nests) { // aloft: over the edge and down
        if (p.position.y < n.floor.y - 1.0f) continue;
        const LadderSpec* down = nullptr;
        for (const LadderSpec& l : ladders)
            if (l.rigging && std::abs(l.top - n.floor.y) < 1.0f && (!down || apart(l.at(l.top), p.position) < apart(down->at(down->top), p.position))) down = &l;
        if (!down || p.mode != PlayerMode::Walk) return false;
        const vec3 edge = down->at(down->top);
        const float yaw = std::atan2(edge.x - p.position.x, edge.z - p.position.z);
        face(a, yaw);
        if (std::abs(turn(p.yaw, yaw)) > 0.3f) return false;
        if (reachableRigging(p, a.boat) >= 0) press(Gear::Rigging);
        else a.in.moveY = 0.5f;
        return false;
    }
    return p.mode == PlayerMode::Walk;
}

bool CrewMind::walk(Act& a, vec3 to, float near, bool run) {
    if (!free(a)) return a.mind.way.clear(), false;
    const WalkMap* map = floor();
    PlayerState& p = a.body;
    Mind& m = a.mind;
    if (!map) return false;
    if (apart(p.position, to) < near && std::abs(p.position.y - to.y) < 0.9f) return m.way.clear(), m.stuck = 0.0f, true;
    m.retry -= a.dt;
    if (m.way.empty() || glm::length(m.goal - to) > 0.3f) {
        if (m.retry > 0.0f) return false;
        m.goal = to, m.at = 0, m.stuck = 0.0f, m.ahead = 1e9f;
        vec3 from = p.position + vec3(0.0f, kLift, 0.0f);
        if (!map->nearest(from, 0.9f)) from.y -= 0.95f; // up on a chest, or on the bulwark
        m.way = map->route(from, to + vec3(0.0f, kLift, 0.0f));
        for (vec3& w : m.way) w.y -= kLift;
        if (m.way.empty()) { // they stand where nobody can stand: back to where they can
            m.retry = 1.0f;
            if (const auto place = map->nearest(from, 3.0f); place && ++m.tries % 4 == 0) p.position = *place - vec3(0.0f, kLift - 0.02f, 0.0f), ++m_shoves;
            return false;
        }
    }
    // Not round the corner at the foot of the stairs: what comes next is out of reach but from the step before it
    while (m.at + 1 < m.way.size() && apart(m.way[m.at], p.position) < (m.way[m.at + 1].y - p.position.y > 0.4f ? 0.15f : 0.3f)) ++m.at;
    const vec3 next = m.at + 1 < m.way.size() ? m.way[m.at] : apart(m.way.back(), to) < 0.7f ? to : m.way.back();
    if (m.at + 1 >= m.way.size() && apart(p.position, m.way.back()) < 0.32f && next == m.way.back()) return m.way.clear(), true; // as near as one can get
    const vec3 d = next - p.position;
    const float yaw = std::atan2(d.x, d.z), off = std::abs(turn(p.yaw, yaw)), away = apart(p.position, m.way.back());
    face(a, yaw);
    a.in.moveY = (off > 1.0f ? 0.15f : 1.0f) * a.hand.character().pace * (run ? 1.15f : 0.85f) * std::clamp(away / 0.8f, 0.35f, 1.0f);
    if (run && off < 0.5f && away > 3.0f) a.in.buttons |= buttons::Run;
    // Something in the way that is not on the map: other people, a chest somebody has put down
    // Who only jumps about on the spot is stuck as well: what counts is the way they have left.
    const float left = apart(p.position, next) + WalkMap::kStride * static_cast<float>(m.way.size() - m.at);
    if (left < m.ahead - 0.15f) m.ahead = left, m.stuck = 0.0f;
    else m.stuck += a.dt;
    if (m.stuck > 0.9f) a.in.moveX = m.stuck < 1.8f || m.stuck > 3.8f ? -0.8f : 0.8f, a.in.buttons |= p.grounded && std::fmod(m.stuck, 0.5f) < a.dt ? buttons::Jump : uint16_t{0};
    if (m.stuck > 5.0f) {
        m.at = std::min(m.at + 3, m.way.size() - 1);
        p.position = m.way[m.at] + vec3(0.0f, 0.03f, 0.0f), p.velocity = vec3(0.0f);
        m.stuck = 0.0f, m.ahead = 1e9f, ++m_shoves;
    }
    return false;
}

bool CrewMind::man(Act& a, StationKind kind, uint32_t index) {
    const auto& stations = a.boat.spec().stations;
    const auto suits = [&](const StationSpec& s) { return s.kind == kind && ((kind != StationKind::Sail && kind != StationKind::Cannon) || s.index == index); };
    PlayerState& p = a.body;
    if (p.station >= 0 && p.station < static_cast<int>(stations.size()) && suits(stations[static_cast<size_t>(p.station)])) {
        if (std::ranges::any_of(a.around.players, [&](const Person& q) { return q.state->boat == a.boat.id && q.state->station == p.station; })) // make room
            return a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Station), false;
        face(a, stations[static_cast<size_t>(p.station)].facing);
        return true;
    }
    const auto taken = [&](size_t i) {
        const auto by = [&](const Person& q) { return q.id != a.hand.id && q.state->boat == a.boat.id && q.state->station == static_cast<int>(i); };
        return std::ranges::any_of(a.around.players, by) || std::ranges::any_of(a.around.hands, by);
    };
    int& best = a.mind.post;
    if (best < 0 || best >= static_cast<int>(stations.size()) || !suits(stations[static_cast<size_t>(best)]) || taken(static_cast<size_t>(best))) best = -1;
    float nearest = best < 0 ? 1e9f : -1.0f; // on their way to one: that stays
    for (size_t i = 0; i < stations.size(); ++i)
        if (suits(stations[i]) && !taken(i))
            if (const float d = apart(stations[i].stand, p.position) + 4.0f * std::abs(stations[i].stand.y - p.position.y); d < nearest) nearest = d, best = static_cast<int>(i);
    if (best < 0) return idle(a, p.position, 2.0f), false;
    if (!walk(a, stations[static_cast<size_t>(best)].stand, 0.3f, true)) return false;
    if (reachableStation(p, a.boat) == best) a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Station);
    else p.position = stations[static_cast<size_t>(best)].stand; // another one is nearer to where they stand
    return false;
}

const Fitting* CrewMind::fitting(const Act& a, uint16_t id) const { return findFitting(a.around.adventure, a.boat.id, id); }

// At a piece of furniture. True while they are.
bool CrewMind::settle(Act& a, uint16_t id, uint8_t use) {
    PlayerState& p = a.body;
    if (p.use == use + 1) return true;
    const Fitting* f = fitting(a, id);
    const WalkMap* map = floor();
    if (!f || !map || !pieceOf(*f)) return a.mind.piece.reset(), false;
    const FurnitureUse& u = uses()[use];
    const FurniturePiece& piece = *pieceOf(*f);
    const vec3 focus = f->position + turned(useFocus(u, furnitureExtent(piece.kind, piece.variant)), f->yaw);
    if (a.mind.tries == 0) { // the side of it one can get to
        std::optional<vec3> best;
        for (int i = 0; i < 8; ++i) {
            const float angle = f->yaw + 0.25f * glm::pi<float>() * static_cast<float>(i);
            if (const auto q = map->nearest(focus + 1.15f * ahead(angle) + vec3(0.0f, kLift + f->position.y - focus.y, 0.0f), 0.6f)) {
                const vec3 at = *q - vec3(0.0f, kLift, 0.0f);
                if (std::abs(at.y - f->position.y) < 0.9f && (!best || glm::length(at - (f->position + turned(u.at, f->yaw))) < glm::length(*best - (f->position + turned(u.at, f->yaw))) - 0.05f)) best = at;
            }
        }
        if (!best) return a.mind.tries = 99, false;
        a.mind.spot = *best;
        a.mind.tries = 1;
    }
    if (a.mind.tries >= 99) return false;
    if (!walk(a, a.mind.spot, 0.35f)) return false;
    lookAt(a, focus);
    if ((a.mind.pause -= a.dt) < 0.0f) {
        a.mind.pause = 0.5f;
        if (a.mind.tries > 1) a.in.buttons |= buttons::Grab, a.in.target = static_cast<uint16_t>(kUsable | use);
        if (++a.mind.tries > 7) a.mind.tries = 99; // somebody has it, or it cannot be got at from here
    }
    return false;
}

bool CrewMind::company(const Act& a, float reach) const {
    const auto near = [&](const Person& p) { return p.id != a.hand.id && p.state->boat == a.boat.id && glm::length(p.state->position - a.body.position) < reach; };
    return std::ranges::any_of(a.around.players, near) || std::ranges::any_of(a.around.hands, near);
}

std::optional<vec3> CrewMind::spotNear(Mind& m, vec3 near, float reach) const {
    const WalkMap* map = floor();
    if (!map) return std::nullopt;
    const float angle = m.rng.range(0.0f, glm::two_pi<float>()), away = reach * std::sqrt(m.rng.uniform());
    const auto p = map->nearest(near + vec3(away * std::sin(angle), kLift, away * std::cos(angle)), 1.0f);
    return p ? std::optional(*p - vec3(0.0f, kLift, 0.0f)) : std::nullopt;
}

// Hangs about, a few steps this way and that
void CrewMind::idle(Act& a, vec3 near, float reach) {
    Mind& m = a.mind;
    if (!free(a)) return;
    if (m.wait > 0.0f) {
        m.wait -= a.dt;
        face(a, m.look, -0.05f);
        if (m.wait <= 0.0f || (apart(a.body.position, near) > reach + 2.5f && m.wait > 1.0f)) m.wait = 0.0f, m.spot = spotNear(m, near, reach).value_or(a.body.position);
        return;
    }
    if (apart(m.spot, near) > reach + 2.0f || std::abs(m.spot.y - near.y) > 1.5f) m.spot = spotNear(m, near, reach).value_or(near);
    if (!walk(a, m.spot, 0.4f) && m.retry <= 0.0f) return;
    m.wait = m.rng.range(4.0f, 14.0f);
    // Outwards, over the sea, or at whoever is there
    m.look = std::atan2(a.body.position.x, 0.4f * a.body.position.z) + m.rng.range(-0.8f, 0.8f);
    for (const Person& q : a.around.hands)
        if (q.id != a.hand.id && q.state->boat == a.boat.id && glm::length(q.state->position - a.body.position) < 3.5f && m.rng.chance(0.6f)) m.look = std::atan2(q.state->position.x - a.body.position.x, q.state->position.z - a.body.position.z);
}

// --- Sails

bool CrewMind::workSails(Act& a, float canvas, bool finely) {
    const BoatType& type = a.boat.spec();
    const vec2 wind = a.around.sim.sea->windDirection();
    Mind& m = a.mind;
    const auto needs = [&](size_t i, bool now) -> float { // now: they have it in their hands, and do it properly
        const SailState& s = a.boat.sails[i];
        const float hoist = std::abs(s.lowered - canvas), trim = canvas > 0.1f && s.lowered > 0.1f ? std::abs(bestSailAngle(a.boat, i, wind) - s.angle) : 0.0f;
        return (hoist > (now ? 0.02f : 0.06f) ? 1.0f + hoist : 0.0f) + (trim > (now ? 0.04f : finely ? 0.16f : 0.4f) ? trim : 0.0f);
    };
    if (m.sail >= static_cast<int>(type.sails.size()) || (m.sail >= 0 && needs(static_cast<size_t>(m.sail), true) <= 0.0f)) m.sail = -1;
    if (m.sail < 0) {
        float most = 0.0f;
        for (size_t i = 0; i < type.sails.size(); ++i) {
            const bool other = std::ranges::any_of(m_minds, [&](const auto& e) { return &e.second != &m && e.second.sail == static_cast<int>(i); });
            float far = 1e9f;
            for (const StationSpec& s : type.stations)
                if (s.kind == StationKind::Sail && s.index == i) far = std::min(far, glm::length(s.stand - a.body.position));
            if (const float need = needs(i, false); !other && need > 0.0f && need + 3.0f / (3.0f + far) > most) most = need + 3.0f / (3.0f + far), m.sail = static_cast<int>(i);
        }
    }
    if (m.sail < 0) return true;
    const auto index = static_cast<uint32_t>(m.sail);
    if (!man(a, StationKind::Sail, index)) return false;
    const SailState& s = a.boat.sails[index];
    a.in.moveY = std::clamp((s.lowered - canvas) * 12.0f, -1.0f, 1.0f);
    if (canvas > 0.1f) a.in.moveX = std::clamp((s.angle - bestSailAngle(a.boat, index, wind)) * 10.0f, -1.0f, 1.0f);
    return false;
}

void CrewMind::sails(Act& a) {
    const BoatType& type = a.boat.spec();
    const vec3 mast{type.sails.empty() ? 0.0f : type.sails.front().mast.x, type.spawns.front().y, type.sails.empty() ? 0.0f : type.sails.front().mast.z};
    if (m_atRopes || type.sails.empty()) return a.hand.doing = CrewDoing::Idle, a.mind.sail = -1, idle(a, type.spawns.front(), 4.0f); // the captain does it
    const float storm = a.around.sim.sea->weather(flat(a.boat.position)).x;
    const float canvas = m_held ? 0.0f : storm > 0.65f ? std::min(m_canvas, 0.55f) : m_canvas;
    const bool careful = a.hand.stars(CrewTask::Sails) > 1;
    if (!workSails(a, canvas, careful)) {
        const float lowered = a.mind.sail >= 0 ? a.boat.sails[static_cast<size_t>(a.mind.sail)].lowered : canvas;
        a.hand.doing = lowered > canvas + 0.06f ? CrewDoing::Furling : lowered < canvas - 0.06f ? CrewDoing::Setting : CrewDoing::Trimming;
        return;
    }
    a.hand.doing = CrewDoing::Idle;
    idle(a, {0.0f, mast.y, mast.z}, 4.5f);
}

// --- The helm

float CrewMind::left(const BoatState& boat) const {
    if (!m_voyage || m_voyage->way.size() < 2) return 0.0f;
    const std::vector<vec2>& w = m_voyage->way;
    float sum = glm::length(w[1] - flat(boat.position));
    for (size_t i = 1; i + 1 < w.size(); ++i) sum += glm::length(w[i + 1] - w[i]);
    return sum;
}

float CrewMind::headingError(const BoatState& boat, const Around& around) const {
    const std::vector<vec2>& w = m_voyage->way;
    const vec2 p = flat(boat.position);
    float reach = std::max(5.0f * glm::length(flat(boat.velocity)), 34.0f);
    // The point so far ahead of her along the way
    vec2 at = w.back();
    for (size_t i = 0; i + 1 < w.size(); ++i) {
        const vec2 d = w[i + 1] - w[i];
        const float length = std::max(glm::length(d), 0.1f), from = i == 0 ? std::clamp(glm::dot(p - w[0], d) / length, 0.0f, length) : 0.0f;
        if (from + reach <= length) {
            at = w[i] + d * ((from + reach) / length);
            break;
        }
        reach -= length - from;
    }
    const vec2 to = at - p;
    float off = turn(boat.heading(), std::atan2(to.x, to.y));
    for (const BoatState& o : around.boats) { // the rule of the road: everybody turns to starboard
        if (o.id == boat.id || o.spec().tender || o.awash()) continue;
        const vec2 d = flat(o.position) - p;
        const float away = glm::length(d) - boatModel(o.type).halfLength - boatModel(boat.type).halfLength, bearing = turn(boat.heading(), std::atan2(d.x, d.y));
        if (away > 90.0f || std::abs(bearing) > 0.75f) continue;
        off = std::min(off, bearing - 0.55f);
    }
    return off;
}

bool CrewMind::clearAhead(const BoatState& boat, const Around& around, float reach) const {
    const vec2 bow{std::sin(boat.heading()), std::cos(boat.heading())};
    for (float s = boatModel(boat.type).halfLength; s < reach; s += 12.0f)
        for (const float side : {-9.0f, 9.0f})
            if (around.sim.world->height(flat(boat.position) + bow * s + vec2(-bow.y, bow.x) * side) > -4.5f) return false;
    return true;
}

void CrewMind::steer(Act& a) {
    const float off = headingError(a.boat, a.around), rate = a.boat.spin.y, speed = glm::length(flat(a.boat.velocity));
    const float bite = std::clamp(speed / (0.55f * a.boat.spec().topSpeed), 0.15f, 1.0f);
    const float wheel = std::clamp(-(0.55f * off - 0.8f * rate) / (a.boat.spec().turnRate * bite), -1.0f, 1.0f);
    a.in.moveX = std::clamp((wheel - a.boat.wheel) * 7.0f, -1.0f, 1.0f);
}

void CrewMind::navigate(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    const BoatType& type = a.boat.spec();
    const vec3 wheel = type.stations.front().stand;
    if (m_helmTaken) {
        if (h.doing != CrewDoing::HelmTaken && h.doing != CrewDoing::Idle) say(h, CrewTopic::HelmTaken, a.around.time);
        if (!m_atRopes && m_sailOrder && !onDuty(CrewTask::Sails)) return sails(a); // nobody else to do it
        h.doing = CrewDoing::HelmTaken;
        return idle(a, wheel, 2.5f);
    }
    // Two of them: the second one stands by
    const bool first = m_book.mutiny ? h.id == m_ringleader : std::ranges::find_if(m_book.hands, [&](const Hand& o) { return o.id == h.id || (o.task == CrewTask::Navigate && o.mischief == Mischief::None && o.doing != CrewDoing::Overboard && o.doing != CrewDoing::Plank && m_minds[o.id].spent == Mind::Spent::No); })->id == h.id;
    if (!m_voyage || !first) {
        const bool marked = !a.around.adventure.chart().course.empty() && !m_refused;
        h.doing = first ? marked ? CrewDoing::WaitingForCaptain : CrewDoing::WaitingForMark : CrewDoing::Idle;
        if (first && !marked && m.said > 45.0f && company(a, 7.0f)) say(h, CrewTopic::NoMark, a.around.time);
        return idle(a, wheel, 2.5f);
    }
    Voyage& v = *m_voyage;
    const bool help = onDuty(CrewTask::Sails) && !m_atRopes; // somebody else sees to the sails
    if (v.stopping && v.warp == Voyage::Warp::None) {
        m_canvas = 0.0f;
        const bool shallow = a.around.sim.world->height(flat(a.boat.toWorld(type.hawse))) > -kAnchorDepth;
        if (!v.anchored && shallow && !m_held) {
            h.doing = CrewDoing::Anchoring;
            if (a.body.station >= 0 && type.stations[static_cast<size_t>(a.body.station)].kind == StationKind::Helm && std::abs(a.boat.wheel) > 0.06f) return void(a.in.moveX = std::clamp(-7.0f * a.boat.wheel, -1.0f, 1.0f));
            if (man(a, StationKind::Anchor, 0)) a.in.moveY = -1.0f;
            return;
        }
        v.anchored = true;
        if (!help) {
            h.doing = CrewDoing::Furling;
            if (!workSails(a, 0.0f, false)) return;
        }
        m.sail = -1;
        say(h, CrewTopic::Arrived, a.around.time);
        m_voyage.reset();
        return;
    }
    if (v.way.empty()) return h.doing = CrewDoing::Idle, idle(a, wheel, 1.5f); // bent over the chart

    // Let go of the pier
    for (size_t i = 0; i < std::min(type.cleats.size(), a.boat.lines.size()); ++i) {
        if (!a.boat.lines[i].tied) continue;
        h.doing = CrewDoing::CastingOff;
        const vec3 cleat = type.cleats[i];
        const WalkMap* map = floor();
        if (!map) return;
        const float side = cleat.x > 0.0f ? 1.0f : -1.0f;
        std::optional<vec3> inside;
        for (const float down : {0.7f, 1.1f, 1.5f})
            if (const auto q = map->nearest(cleat + vec3(-0.7f * side, kLift - down, 0.0f), 1.2f); q && !inside) inside = *q - vec3(0.0f, kLift, 0.0f);
        m.clock += a.dt;
        if (!inside || m.clock > 14.0f) return m_castOff.push_back(static_cast<uint8_t>(i)), void(m.clock = 0.0f);
        if (!walk(a, *inside, 0.45f, true)) return;
        lookAt(a, cleat);
        const auto line = reachableMooring(a.body, a.around.boats, *a.around.sim.colliders, true);
        if (line && line->castOff) a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Mooring), m.clock = 0.0f;
        else m_castOff.push_back(static_cast<uint8_t>(i));
        return;
    }
    if (a.boat.cable > 0.0f || a.boat.dropping) {
        h.doing = CrewDoing::Weighing;
        if (man(a, StationKind::Anchor, 0)) a.in.moveY = 1.0f;
        return;
    }
    if (m_canvas <= 0.0f && v.warp == Voyage::Warp::None && !v.home && !(v.mark.port && v.blind && left(a.boat) < 150.0f)) m_canvas = 1.0f, say(h, CrewTopic::SettingOff, a.around.time), m.under = false, v.trimmed = 1e9f;

    if (v.warp != Voyage::Warp::None || v.home) { // hauled along: sails furled, and an eye on everything
        h.doing = CrewDoing::Mooring;
        if (!help && !workSails(a, 0.0f, false)) return;
        m.sail = -1;
        if (man(a, StationKind::Helm, 0)) a.in.moveX = std::clamp(-7.0f * a.boat.wheel, -1.0f, 1.0f);
        return;
    }
    // On their own they set one sail to begin with, and leave the helm for the others when she goes where she should
    const float off = headingError(a.boat, a.around);
    if (!help && !m_atRopes && !type.sails.empty()) {
        const bool any = std::ranges::any_of(std::span(a.boat.sails).first(type.sails.size()), [&](const SailState& s) { return s.lowered > 0.9f; });
        const bool steady = std::abs(off) < 0.16f && std::abs(a.boat.spin.y) < 0.05f && clearAhead(a.boat, a.around, 200.0f) && glm::length(v.way[std::min<size_t>(1, v.way.size() - 1)] - flat(a.boat.position)) > 110.0f;
        if (!any || m.sail >= 0 || (steady && v.trimmed > 40.0f)) {
            const bool danger = any && (std::abs(off) > 0.5f || !clearAhead(a.boat, a.around, 110.0f));
            const bool centred = std::abs(a.boat.wheel) < 0.06f || a.body.station < 0;
            if (!danger && centred) {
                const int before = m.sail;
                if (!workSails(a, 1.0f, false) && (!any || before < 0 || m.sail == before)) return void(h.doing = CrewDoing::Setting);
                m.sail = -1;
                if (std::ranges::all_of(std::span(a.boat.sails).first(type.sails.size()), [&](const SailState& s) { return s.lowered > 0.9f; })) v.trimmed = 0.0f;
                else v.trimmed = 30.0f;
                a.in.moveX = a.in.moveY = 0.0f, a.in.buttons = 0;
            } else if (danger) m.sail = -1, v.trimmed = 25.0f;
            else return void(a.in.moveX = std::clamp(-7.0f * a.boat.wheel, -1.0f, 1.0f));
        }
    }
    h.doing = CrewDoing::Steering;
    if (man(a, StationKind::Helm, 0)) steer(a);
}

// --- The galley

// Where a fish belongs: raw into the fish chest, done into the ice box. Otherwise wherever there is room.
const Fitting* CrewMind::larderFor(const Act& a, bool raw) const {
    const Adventure& adventure = a.around.adventure;
    const auto boat = std::ranges::find(adventure.ships(), a.boat.id, &FittedBoat::boat);
    if (boat == adventure.ships().end()) return nullptr;
    const auto rank = [&](Furniture kind) { return kind == Furniture::SeaChest ? 2 : (kind == Furniture::FishChest) == raw ? 0 : 1; };
    const Fitting* best = nullptr;
    float least = 1e9f;
    for (const Fitting& f : boat->fittings) {
        const FurniturePiece* piece = pieceOf(f);
        if (!piece || !holdsFish(piece->kind) || (f.worth && stowedIn(adventure.tackle(), f.worth) >= kChestRoom)) continue;
        if (const float d = 1000.0f * static_cast<float>(rank(piece->kind)) + glm::length(f.position - a.body.position); d < least) least = d, best = &f;
    }
    return best;
}
// The nearest fire to cook on that they have not given up lately
std::optional<std::pair<uint16_t, uint8_t>> CrewMind::fireNear(const Act& a) const {
    const auto boat = std::ranges::find(a.around.adventure.ships(), a.boat.id, &FittedBoat::boat);
    std::optional<std::pair<uint16_t, uint8_t>> best;
    if (boat == a.around.adventure.ships().end()) return best;
    float nearest = 1e9f;
    for (const Fitting& f : boat->fittings)
        if (const FurniturePiece* piece = pieceOf(f))
            for (size_t i = 0; i < uses().size(); ++i)
                if (uses()[i].kind == piece->kind && cooksOn(uses()[i]) && std::ranges::none_of(a.mind.remembered, [&](const Memory& r) { return r.key == f.id; }))
                    if (const float d = glm::length(f.position - a.body.position); d < nearest) nearest = d, best = {f.id, static_cast<uint8_t>(i)};
    return best;
}
bool CrewMind::before(Act& a, const Fitting& chest) {
    const WalkMap* map = floor();
    if (!map) return false;
    const auto by = map->nearest(chest.position + 0.95f * ahead(chest.yaw) + vec3(0.0f, kLift, 0.0f), 1.1f);
    if (by && !walk(a, *by - vec3(0.0f, kLift, 0.0f), 0.35f)) return false;
    lookAt(a, chest.position + vec3(0.0f, 0.35f, 0.0f));
    return true;
}

// Whoever catches a fish puts it into the fish chest. Once a few have come together somebody takes them out
// again, one by one, cooks them, and puts them into the ice box, where the crew finds its meals.
void CrewMind::galley(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    const BoatType& type = a.boat.spec();
    Adventure& adventure = a.around.adventure;
    const int knack = h.stars(CrewTask::Galley);
    const auto boat = std::ranges::find(adventure.ships(), a.boat.id, &FittedBoat::boat);
    if (boat == adventure.ships().end()) return;

    if (p.carrying && itemTypes()[p.carrying - 1u].isFish()) {
        const auto fish = std::ranges::find(adventure.state().items, h.id, &ItemState::holder);
        if (fish == adventure.state().items.end()) return;
        const bool raw = fishDone(fish->worth) == Doneness::Raw;
        if (raw && m.batch) {
            h.doing = CrewDoing::Cooking;
            if (!m.piece) {
                m.piece = fireNear(a), m.tries = 0;
                if (!m.piece) return void(m.batch = false); // no fire: back into the chest
            }
            if (settle(a, m.piece->first, m.piece->second)) {
                if (p.charge < 0.03f) m.look = knack >= 3 ? 1.0f : knack == 2 ? 1.15f : m.rng.range(1.0f, 1.8f); // a poor cook dreams over the pan
                if (p.charge > m.look) {
                    a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Station);
                    m.piece.reset();
                }
            } else if (m.tries >= 99 && m.piece) m.remembered.push_back({m.piece->first, a.around.time + 300.0}), m.piece.reset(), m.tries = 0;
            return;
        }
        if (p.use) return void(free(a));
        h.doing = CrewDoing::Stowing;
        if (fishDone(fish->worth) == Doneness::Burnt) return void(adventure.takeFrom(h.id, p)); // nobody eats that: into the fire with it
        const Fitting* chest = fitting(a, m.box);
        if (!chest || !pieceOf(*chest) || !holdsFish(pieceOf(*chest)->kind) || (chest->worth && stowedIn(adventure.tackle(), chest->worth) >= kChestRoom)) { // chosen once, not anew at every step
            chest = larderFor(a, raw);
            if (!chest && raw) return void(adventure.takeFrom(h.id, p)); // no room anywhere: it may swim
            if (!chest) return void((a.in.buttons |= buttons::Order, a.in.target = orderFor(Order::Eat, 0)));
            m.box = chest->id, m.tries = 0, m.pause = 0.0f;
        }
        if (!before(a, *chest) || (m.pause -= a.dt) > 0.0f) return;
        m.pause = 0.4f;
        if (++m.tries < 8) a.in.buttons |= buttons::Grab, a.in.target = chest->id;
        else m.tries = 0, adventure.putBy(h.id, p, chest->id); // too many things in the way to see it
        if (!raw && m.said > 20.0f) say(h, CrewTopic::FoodReady, a.around.time);
        return;
    }
    m.eating = m.meal = false, m.piece.reset(), m.box = 0;
    if (p.use) return void(free(a));
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < a.around.time; });

    // --- From the fish chest onto the fire
    const std::vector<Stowed>& larder = adventure.tackle().larder;
    const auto keeper = [&](const Stowed& s) { return std::ranges::find_if(boat->fittings, [&](const Fitting& f) { return f.worth == s.chest && pieceOf(f) && pieceOf(f)->kind == Furniture::FishChest; }); };
    const auto waits = [&](const Stowed& s) { return fishDone(s.worth) == Doneness::Raw && keeper(s) != boat->fittings.end(); };
    const auto waiting = std::ranges::count_if(larder, waits);
    const bool enough = cookedIn(adventure.tackle()) >= kEnoughFood;
    const bool cook = waiting > 0 && !enough && !p.lineOut && fireNear(a) && std::ranges::none_of(m_book.hands, [&](const Hand& o) { return o.id != h.id && o.task == CrewTask::Galley && m_minds[o.id].batch; });
    if (!cook) m.batch = false;
    else if (waiting >= kBatch) m.batch = true;
    if (m.batch) {
        h.doing = CrewDoing::Cooking;
        m.stage = 0;
        const auto next = std::ranges::find_if(larder, waits);
        if (!before(a, *keeper(*next)) || (m.pause -= a.dt) > 0.0f) return;
        m.pause = 0.4f;
        a.in.buttons |= buttons::Order, a.in.target = orderFor(Order::TakeStowed, static_cast<uint8_t>(next - larder.begin()));
        return;
    }
    if (!p.lineOut && (enough || larder.size() >= kMaxStowed || !larderFor(a, true))) {
        h.doing = CrewDoing::LarderFull;
        return idle(a, type.spawns.front(), 5.0f);
    }

    // --- With the rod: over the stern or over the side, wherever there is water
    h.doing = CrewDoing::Fishing;
    const auto line = std::ranges::find(adventure.state().lines, h.id, &FishingLine::player);
    if (p.lineOut && line != adventure.state().lines.end()) {
        a.in.tool = static_cast<uint8_t>(Tool::Rod);
        m.clock = line->phase == LinePhase::Adrift ? m.clock + a.dt : 0.0f;
        const vec3 to = a.boat.toLocal(line->hasFish() ? line->fish : line->bobber) - p.position;
        face(a, std::atan2(to.x, to.z), -0.12f);
        if (line->phase == LinePhase::Bite) {
            if ((m.pause += a.dt) > (knack >= 3 ? 0.12f : 0.25f)) a.in.buttons |= buttons::Act;
        } else m.pause = 0.0f;
        if (line->phase == LinePhase::Fight && line->tension < 0.72f) a.in.buttons |= buttons::Act;
        if (line->phase == LinePhase::Landing && m.said > 3.0f) say(h, CrewTopic::Caught, a.around.time);
        if (m.clock > 75.0f) a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Station), m.clock = 0.0f, m.stage = 0; // nothing bites here
        return;
    }
    if (m.stage == 0) {
        const float helm = type.stations.front().stand.y;
        const WalkMap* map = floor();
        if (!map) return;
        struct Place {
            vec3 at;
            float yaw;
        };
        std::vector<Place> places{{{0.0f, helm, type.hull.zMin() + 1.4f}, glm::pi<float>()}};
        const float z = type.spawns.front().z;
        for (const float along : {z, z + 3.0f, z - 3.0f, z + 6.0f})
            for (const float side : {-1.0f, 1.0f}) places.push_back({{side * (type.hull.halfWidth(along, type.hull.at(along).rim - 0.05f) - 0.9f), type.spawns.front().y, along}, side * glm::half_pi<float>()});
        std::vector<Solid> piers;
        for (size_t i = 0; i < places.size(); ++i) {
            const Place& q = places[(i + static_cast<size_t>(m.tries)) % places.size()];
            const vec3 water = a.boat.toWorld(q.at + 8.0f * ahead(q.yaw));
            piers.clear();
            a.around.sim.colliders->gather(flat(water), 3.0f, piers);
            const auto stand = map->nearest(q.at + vec3(0.0f, kLift, 0.0f), 1.2f);
            if (!stand || a.around.sim.world->height(flat(water)) > -2.0f || std::ranges::any_of(piers, [](const Solid& s) { return s.top() > -0.6f; })) continue;
            const vec3 there = *stand - vec3(0.0f, kLift, 0.0f);
            if (std::ranges::any_of(m_book.hands, [&](const Hand& o) { return o.id != h.id && o.doing == CrewDoing::Fishing && glm::length(m_minds[o.id].spot - there) < 1.6f; })) continue; // elbow room
            m.spot = there, m.look = q.yaw, m.stage = 1;
            ++m.tries;
            break;
        }
        if (m.stage == 0) { // no water to fish in: what has been caught can be cooked meanwhile
            m.batch = cook;
            return idle(a, type.spawns.front(), 5.0f);
        }
    }
    if (m.stage == 1) {
        if (!walk(a, m.spot, 0.35f)) return;
        m.stage = 2, m.wait = 0.8f;
    }
    if (apart(p.position, m.spot) > 1.2f) return void(m.stage = 1);
    p.rod = static_cast<uint8_t>(RodKind::Ash) + 1; // their own: the ship's stay in the rack
    a.in.tool = static_cast<uint8_t>(Tool::Rod);
    face(a, m.look, -0.12f);
    if ((m.wait -= a.dt) > 0.0f) return;
    if (p.charge >= 0.0f && p.charge < 0.5f) a.in.buttons |= buttons::Act; // and lets go beyond that
    else m.wait = 1.0f;
}

// --- The crow's nest

void CrewMind::lookout(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    const BoatType& type = a.boat.spec();
    if (type.nests.empty()) return h.doing = CrewDoing::Idle, idle(a, type.spawns.front(), 5.0f);
    const CrowsNest& nest = type.nests.front();
    if (p.mode == PlayerMode::Climb) {
        h.doing = CrewDoing::Climbing;
        a.in.moveY = 1.0f;
        const LadderSpec& l = type.ladders[p.ladder % type.ladders.size()];
        return face(a, std::atan2(l.inward.x, l.inward.y), 0.4f);
    }
    if (p.position.y < nest.floor.y - 1.0f) {
        h.doing = CrewDoing::Climbing;
        const WalkMap* map = floor();
        if (!free(a) || !map) return;
        const LadderSpec* up = nullptr;
        std::optional<vec3> foot;
        if (m.stage != 7) m.stage = 7, m.post = -1;
        for (const LadderSpec& l : type.ladders) {
            const auto which = static_cast<int>(&l - type.ladders.data());
            if (!l.rigging || (m.post >= 0 && m.post != which)) continue;
            for (const vec2 off : {vec2(0.8f, 0.0f), vec2(1.1f, 0.0f), vec2(0.5f, 0.0f), vec2(0.8f, 0.6f), vec2(0.8f, -0.6f), vec2(0.6f, 0.95f), vec2(0.6f, -0.95f)}) { // on the deck, not on top of the bulwark
                const auto q = map->nearest(l.foot + vec3(off.x * l.inward.x, kLift - 1.2f, off.x * l.inward.y + off.y), 0.5f);
                if (!q || q->y - kLift > l.foot.y - 0.6f || apart(*q, l.foot) > 1.3f) continue;
                if (!up || apart(l.foot, p.position) < apart(up->foot, p.position)) up = &l, foot = *q - vec3(0.0f, kLift, 0.0f);
                break;
            }
        }
        if (up) m.post = static_cast<int>(up - type.ladders.data());
        if (!up || !walk(a, *foot, 0.35f)) return;
        const float yaw = std::atan2(up->foot.x - p.position.x, up->foot.z - p.position.z);
        face(a, yaw, 0.3f);
        if (std::abs(turn(p.yaw, yaw)) < 0.4f) a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Rigging);
        m.wait = 2.0f, m.sight.reset();
        return;
    }
    h.doing = CrewDoing::LookingOut;
    const int knack = h.stars(CrewTask::Lookout);
    const double now = a.around.time;
    const vec3 eye = a.boat.toWorld(p.position + vec3(0.0f, kEyeHeight, 0.0f));
    if (m.sight) { // points it out, with the glass at the eye
        const vec2 to = m.sight->position - flat(eye);
        face(a, turn(a.boat.heading(), std::atan2(to.x, to.y)), -0.02f);
        a.in.tool = static_cast<uint8_t>(Tool::Spyglass);
        a.in.buttons |= buttons::Act;
        if ((m.clock += a.dt) > 1.1f && m.clock - a.dt <= 1.1f) a.around.adventure.report(h.id, *m.sight, now), say(h, CrewTopic::Sight, now, static_cast<uint8_t>(m.sight->kind));
        if (m.clock > 3.6f) m.sight.reset(), m.wait = knack >= 3 ? 5.0f : knack == 2 ? 11.0f : 22.0f;
        return;
    }
    // Slowly round and round
    face(a, p.yaw + 0.25f * a.dt * 7.0f, -0.03f);
    a.in.yaw = p.yaw + 0.3f * a.dt;
    if ((m.wait -= a.dt) > 0.0f || ++m.sweep % 5 != 0) return;
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < now; });
    const auto news = [&](uint64_t key, double seconds) {
        if (std::ranges::any_of(m.remembered, [&](const Memory& r) { return r.key == key; })) return false;
        m.remembered.push_back({key, now + seconds});
        return true;
    };
    const SimulationWorld& sim = a.around.sim;
    const int step = m.sweep / 5;
    if (step % 37 == 0) { // straight down as well: what lies on the bottom
        const auto island = sim.world->nearestIsland(flat(eye), 260.0f);
        const auto layout = island ? sim.colliders->layoutIfReady(*island) : nullptr;
        if (!layout) return;
        for (const SunkenSite& s : layout->sunken)
            if (const float away = glm::length(flat(s.position) - flat(eye)); s.kind == SunkenSite::Kind::Wreck && away < 260.0f && !std::ranges::contains(sim.salvaged, s.key) && news(0x7000'0000'0000ull | s.key, 900.0)) {
                m.sight = Sight{.kind = SightKind::Wreck, .position = flat(s.position), .distance = away, .clear = true, .island = {}, .pod = {}}, m.clock = 0.0f;
                return;
            }
        return;
    }
    const float angle = glm::two_pi<float>() * static_cast<float>(step * 7 % 36) / 36.0f;
    const Sight seen = lookOut(eye, ahead(angle), true, a.boat.id, a.around.boats, *sim.world, *sim.sea);
    if (seen.kind == SightKind::Spot || seen.distance < 110.0f || seen.distance > (knack >= 3 ? 2400.0f : 1700.0f)) return;
    if (seen.boat && findBoat(a.around.boats, seen.boat)->spec().tender) return;
    const auto cell = [](vec2 p) { return static_cast<uint64_t>(static_cast<uint32_t>(std::floor(p.x / 900.0f)) & 0xffffu) << 16 | (static_cast<uint32_t>(std::floor(p.y / 900.0f)) & 0xffffu); };
    const uint64_t key = static_cast<uint64_t>(seen.kind) << 60 | (seen.island ? hash32(static_cast<uint32_t>(seen.island->id()) ^ static_cast<uint32_t>(seen.island->id() >> 32)) : seen.boat ? seen.boat : cell(seen.position));
    if (news(key, seen.kind == SightKind::Land ? 1500.0 : seen.kind == SightKind::Whales ? 240.0 : 600.0)) m.sight = seen, m.clock = 0.0f;
}

// --- Time off

std::optional<std::pair<uint16_t, uint8_t>> CrewMind::bedOf(const Act& a) const {
    const auto boat = std::ranges::find(a.around.adventure.ships(), a.boat.id, &FittedBoat::boat);
    if (boat == a.around.adventure.ships().end()) return std::nullopt;
    std::vector<uint16_t> known; // those they could not get at
    for (const Memory& r : a.mind.remembered) known.push_back(static_cast<uint16_t>(r.key));
    const auto bed = ocean::bedOf(a.boat.spec(), boat->fittings, a.hand.id, known);
    return bed ? std::optional(std::pair(bed->fitting, bed->use)) : std::nullopt;
}

// Too tired, or too hungry: to their room, to sleep, or to sit there until there is something to eat
void CrewMind::retire(Act& a) {
    Mind& m = a.mind;
    const bool tired = m.spent == Mind::Spent::Tired;
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < a.around.time; });
    a.hand.doing = tired ? CrewDoing::Retiring : CrewDoing::Starving;
    if (m.stage == 0) m.piece = tired ? bedOf(a) : cabinOf(a.boat.spec(), a.hand.id) ? choosePiece(a, false) : std::nullopt, m.tries = 0, m.stage = 1, m.way.clear();
    if (m.piece) {
        if (settle(a, m.piece->first, m.piece->second)) {
            if (tired) a.hand.doing = CrewDoing::Sleeping;
            return face(a, a.body.useYaw, 0.0f);
        }
        if (m.tries >= 99 && m.piece) m.remembered.push_back({m.piece->first, a.around.time + 240.0}), m.stage = 0;
        else if (!m.piece) m.stage = 0; // somebody has carried it off
        return;
    }
    // Nothing to lie or sit on: then they stand about there, or by the bunks
    vec3 near = a.boat.spec().spawns.front();
    if (const Cabin* own = cabinOf(a.boat.spec(), a.hand.id)) near = own->middle() + vec3(0.0f, 0.3f, 0.0f);
    else if (const auto bed = bedOf(a))
        if (const Fitting* f = fitting(a, bed->first)) near = f->position;
    if (tired && apart(a.body.position, near) < 3.0f && a.body.grounded) a.hand.doing = CrewDoing::Sleeping; // on their feet
    idle(a, near, 1.2f);
}

// --- Dinner: everybody to the table, but for whoever steers. They are brought a plate.

void CrewMind::serve(Hand& h, Mind& m, const Around& around) {
    m.served = true;
    if (m_plates == 0 && around.adventure.dishUp()) m_plates = kPlates;
    const bool warm = m_plates > 0;
    if (!warm && !around.adventure.ration()) return say(h, CrewTopic::NoFood, around.time);
    if (warm) --m_plates;
    m.hunger = 0.0f, m.mood = std::min(m.mood + (warm ? 0.08f : 0.03f), 1.0f); // it tastes better in company, and from the stove
    say(h, h.doing == CrewDoing::Steering ? CrewTopic::Plate : CrewTopic::Meal, around.time);
}

bool CrewMind::dine(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    const bool steers = h.task == CrewTask::Navigate && m_voyage;
    if (m_dinner && steers && !m.served && h.doing == CrewDoing::Steering && m.said > 20.0f) serve(h, m, a.around);
    const bool comes = m_dinner && !steers && !m.meal && (m.dining || !a.body.carrying); // a line in the water is drawn in
    if (comes != m.dining) {
        m.dining = comes;
        m.stage = 0, m.clock = m.wait = m.pause = 0.0f, m.piece.reset(), m.tries = 0, m.sail = m.post = m.leak = m.gun = -1, m.pumping = m.batch = false, m.partner = 0, m.way.clear();
        if (!comes) h.doing = CrewDoing::Idle;
    }
    if (!comes) return false;
    h.doing = CrewDoing::Dining;
    a.body.rod = 0;
    const auto boat = std::ranges::find(a.around.adventure.ships(), a.boat.id, &FittedBoat::boat);
    if (boat == a.around.adventure.ships().end()) return true;
    const auto eats = [&] {
        if (!m.served && (m.clock += a.dt) > 5.0f) serve(h, m, a.around);
    };
    if (m.stage == 0) {
        m.stage = 2, m.spot = a.boat.spec().spawns.front(); // no table, or no room at it
        if (const auto mess = messOf(boat->fittings)) {
            m.spot = mess->table;
            for (const Bunk& seat : mess->seats) {
                const std::pair place(seat.fitting, seat.use);
                const uint64_t key = uint64_t{seat.fitting} << 8 | seat.use;
                if (std::ranges::any_of(m.remembered, [&](const Memory& r) { return r.key == key && r.until > a.around.time; }) || std::ranges::any_of(m_book.hands, [&](const Hand& o) { return o.id != h.id && m_minds[o.id].dining && m_minds[o.id].piece == place; })) continue;
                m.piece = place, m.tries = 0, m.stage = 1, m.way.clear();
                break;
            }
        }
    }
    if (m.stage == 1) {
        if (!m.piece) return m.stage = 0, true;
        if (settle(a, m.piece->first, m.piece->second)) return face(a, a.body.useYaw, 0.0f), eats(), true;
        if (m.tries >= 99 && m.piece) m.remembered.push_back({uint64_t{m.piece->first} << 8 | m.piece->second, a.around.time + 240.0}), m.piece.reset(), m.stage = 0;
        return true;
    }
    vec3 near = a.boat.spec().spawns.front();
    if (const auto mess = messOf(boat->fittings)) near = mess->table;
    idle(a, near, 1.8f);
    if (apart(a.body.position, near) < 4.0f && std::abs(a.body.position.y - near.y) < 1.0f) eats();
    return true;
}

// Nobody else at the wheel: a good navigator takes in the sails before going below
bool CrewMind::heaveTo(Act& a) {
    if (a.hand.task != CrewTask::Navigate || !m_voyage || m_held || m_helmTaken || m_atRopes || onDuty(CrewTask::Navigate)) return true;
    const auto& stations = a.boat.spec().stations;
    if (a.body.station >= 0 && stations[static_cast<size_t>(a.body.station)].kind == StationKind::Helm && std::abs(a.boat.wheel) > 0.06f) return a.in.moveX = std::clamp(-7.0f * a.boat.wheel, -1.0f, 1.0f), false;
    m_canvas = 0.0f;
    if (onDuty(CrewTask::Sails) || std::ranges::all_of(std::span(a.boat.sails).first(a.boat.spec().sails.size()), [](const SailState& s) { return s.lowered < 0.1f; })) return true;
    a.hand.doing = CrewDoing::Furling;
    return workSails(a, 0.0f, false);
}

std::optional<std::pair<uint16_t, uint8_t>> CrewMind::choosePiece(Act& a, bool bed) {
    const auto boat = std::ranges::find(a.around.adventure.ships(), a.boat.id, &FittedBoat::boat);
    if (boat == a.around.adventure.ships().end()) return std::nullopt;
    std::vector<std::pair<uint16_t, uint8_t>> all;
    const auto known = [&](uint16_t id) { return std::ranges::any_of(a.mind.remembered, [&](const Memory& r) { return r.key == id; }); };
    if (bed) return bedOf(a);
    // Now and then they sit down in their own room, and never in anybody else's
    const Cabin* own = cabinOf(a.boat.spec(), a.hand.id);
    const bool home = own && (a.mind.spent != Mind::Spent::No || a.mind.rng.chance(0.35f));
    const auto strange = [&](vec3 at) { return std::ranges::any_of(m_book.hands, [&](const Hand& o) { const Cabin* c = cabinOf(a.boat.spec(), o.id); return c && c != own && c->holds(at); }); };
    for (const Fitting& f : boat->fittings) {
        const FurniturePiece* piece = pieceOf(f);
        if (!piece || known(f.id) || (home ? !own->holds(f.position) : strange(f.position))) continue;
        for (size_t i = 0; i < uses().size(); ++i) {
            const FurnitureUse& u = uses()[i];
            if (u.kind != piece->kind || (u.variant >= 0 && u.variant != piece->variant) || cooksOn(u) || u.stance == Stance::Lie || u.stance == Stance::Soak || u.hands == Motion::Privy) continue;
            all.emplace_back(f.id, static_cast<uint8_t>(i));
        }
    }
    if (all.empty()) return std::nullopt;
    return all[static_cast<size_t>(a.mind.rng.rangeInt(0, static_cast<int>(all.size()) - 1))]; // as it comes
}

void CrewMind::relax(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    const double hours = std::fmod(a.around.sim.clock.hoursAt(a.around.time), 24.0);
    const bool night = hours > 22.0 || hours < 6.0;
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < a.around.time; });
    m.clock -= a.dt;
    if (m.stage == 4) return converse(a);
    if (m.stage == 5 && m.clock > 0.0f) return sulk(a);
    if (m.stage == 0 || (m.clock <= 0.0f && !(night && m.stage == 1))) { // something else
        m.stage = night ? 1 : m.rng.chance(h.temper == Temper::Dreamer || h.temper == Temper::Peacock ? 0.3f : 0.1f) ? 1 : m.rng.chance(0.55f) ? 2 : 3;
        m.clock = m.rng.range(45.0f, 110.0f), m.piece.reset(), m.tries = 0, m.partner = 0;
        if (!night && m.rng.chance(0.4f) && seekCompany(a)) return converse(a);
        if (m.stage < 3) m.piece = choosePiece(a, m.stage == 1);
        if (!m.piece) m.stage = 3;
        if (m.stage == 3 && !a.boat.spec().spawns.empty()) {
            const auto& spawns = a.boat.spec().spawns;
            const float bow = a.boat.spec().hull.zMax(), stern = a.boat.spec().hull.zMin();
            m.goal = vec3(1e9f), m.wait = 0.0f;
            m.spot = spotNear(m, {0.0f, spawns.front().y, m.rng.range(0.7f * stern, 0.7f * bow)}, 3.0f).value_or(spawns[static_cast<size_t>(h.id) % spawns.size()]);
        }
    }
    if (m.stage == 3) {
        h.doing = CrewDoing::Strolling;
        const vec3 there = m.spot;
        return idle(a, there, 3.0f);
    }
    h.doing = m.stage == 1 ? CrewDoing::Sleeping : CrewDoing::Resting;
    if (!m.piece) return void(m.stage = 0);
    if (settle(a, m.piece->first, m.piece->second)) return face(a, a.body.useYaw, 0.0f);
    if (h.doing == CrewDoing::Sleeping) h.doing = CrewDoing::Strolling;
    if (m.tries >= 99) m.remembered.push_back({m.piece->first, a.around.time + 240.0}), m.stage = 0, m.tries = 0;
}

bool CrewMind::eat(Act& a) {
    Adventure& adventure = a.around.adventure;
    PlayerState& p = a.body;
    Mind& m = a.mind;
    if (p.carrying) {
        const auto fish = std::ranges::find(adventure.state().items, a.hand.id, &ItemState::holder);
        if (fish == adventure.state().items.end() || !cooked(fish->worth)) return false;
        a.hand.doing = CrewDoing::Eating;
        if (!free(a)) return true;
        if ((m.clock += a.dt) < 1.0f) return true; // smells good
        a.in.buttons |= buttons::Order, a.in.target = orderFor(Order::Eat, 0);
        m.hunger = 0.0f, m.clock = 0.0f, m.eating = false, m.stage = 0, ++m.tries;
        say(a.hand, CrewTopic::Meal, a.around.time);
        return true;
    }
    const std::vector<Stowed>& larder = adventure.tackle().larder;
    const auto boat = std::ranges::find(adventure.ships(), a.boat.id, &FittedBoat::boat);
    const WalkMap* map = floor();
    if (boat == adventure.ships().end() || !map) return false;
    for (size_t i = 0; i < larder.size(); ++i) {
        if (!cooked(larder[i].worth)) continue;
        const auto chest = std::ranges::find_if(boat->fittings, [&](const Fitting& f) { return f.worth == larder[i].chest && pieceOf(f) && holdsFish(pieceOf(f)->kind); });
        if (chest == boat->fittings.end()) continue;
        const auto by = map->nearest(chest->position + 0.95f * ahead(chest->yaw) + vec3(0.0f, kLift, 0.0f), 1.2f);
        if (!by) continue;
        a.hand.doing = CrewDoing::Eating;
        if (!walk(a, *by - vec3(0.0f, kLift, 0.0f), 0.5f)) return true;
        lookAt(a, chest->position + vec3(0.0f, 0.35f, 0.0f));
        a.in.buttons |= buttons::Order, a.in.target = orderFor(Order::TakeStowed, static_cast<uint8_t>(i));
        m.clock = 0.0f;
        m.meal = true; // even a cook does not put this one back
        return true;
    }
    // Nothing from the stove: then out of the ship's stores
    if (adventure.state().stores.of(Provision::Food) == 0) return false;
    const Fitting* shelf = nullptr;
    std::optional<vec3> by;
    for (const Fitting& f : boat->fittings) {
        if (!pieceOf(f) || !keeps(pieceOf(f)->kind, Provision::Food) || (shelf && apart(f.position, p.position) >= apart(shelf->position, p.position))) continue;
        if (const auto q = map->nearest(f.position + 0.95f * ahead(f.yaw) + vec3(0.0f, kLift, 0.0f), 1.2f)) shelf = &f, by = *q - vec3(0.0f, kLift, 0.0f);
    }
    a.hand.doing = CrewDoing::Eating;
    if (shelf) {
        if (!walk(a, *by, 0.5f)) return m.clock = 0.0f, true;
        lookAt(a, shelf->position + vec3(0.0f, 0.6f, 0.0f));
    }
    if ((m.clock += a.dt) < 1.0f) return true;
    m.clock = 0.0f, m.stage = 0;
    if (adventure.ration()) m.hunger = 0.0f, say(a.hand, CrewTopic::Meal, a.around.time);
    return true;
}

// --- No good

void CrewMind::misbehave(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    const BoatType& type = a.boat.spec();
    h.doing = CrewDoing::Misbehaving;
    m.clock += a.dt;
    if (m.said > 12.0f) say(h, CrewTopic::Mischief, a.around.time, static_cast<uint8_t>(h.mischief));
    switch (h.mischief) {
    case Mischief::Bell: {
        if (!type.bell) break;
        const WalkMap* map = floor();
        if (!map) return;
        std::optional<vec3> by;
        for (const float z : {-1.0f, 1.0f})
            if (const auto q = map->nearest(*type.bell + vec3(0.0f, kLift - 1.52f, z), 0.6f); q && !by) by = *q - vec3(0.0f, kLift, 0.0f);
        if (!by) break;
        if (!walk(a, *by, 0.4f, true)) return;
        lookAt(a, *type.bell);
        if ((m.pause -= a.dt) < 0.0f && reachableBell(a.body, a.boat)) m.pause = m.rng.range(0.5f, 1.1f), a.in.buttons |= buttons::Use, a.in.target = static_cast<uint16_t>(Gear::Bell);
        return;
    }
    case Mischief::Raid: {
        if (m.tries < 2 && eat(a)) return;
        if (m.stage < 2) { // raw will do, too
            ++m.stage;
            return;
        }
        break;
    }
    case Mischief::Alarm: {
        const auto bow = m.stage == 0 ? spotNear(m, {0.0f, type.spawns.front().y, 0.55f * type.hull.zMax()}, 1.5f) : std::nullopt;
        if (bow) m.spot = *bow, m.stage = 1;
        if (m.stage == 1 && !walk(a, m.spot, 0.6f, true)) return;
        m.stage = 2;
        if (!free(a)) return;
        face(a, 0.8f * std::sin(1.7f * m.clock), 0.1f);
        if (a.body.grounded && std::fmod(m.clock, 1.3f) < a.dt) a.in.buttons |= buttons::Jump;
        return;
    }
    default: break;
    }
    if (!m.piece) m.piece = choosePiece(a, true), m.tries = 0;
    if (!m.piece) m.piece = choosePiece(a, false), m.tries = 0;
    if (!m.piece) return idle(a, type.spawns.front(), 5.0f);
    if (settle(a, m.piece->first, m.piece->second)) return;
    if (m.tries >= 99) m.remembered.push_back({m.piece->first, a.around.time + 240.0}), m.piece.reset(), m.tries = 0;
}

// Up the steps, out over the side, a last word, and in. They can swim. True while they are moved from here.
bool CrewMind::walkPlank(Act& a) {
    Mind& m = a.mind;
    PlayerState& p = a.body;
    const auto& plank = plankOf(a.boat.type);
    a.hand.doing = CrewDoing::Plank;
    if (!plank) return m.plank = false, false;
    if (m.stage == 0) {
        if ((m.clock += a.dt) > 25.0f && free(a)) p.position = plank->deck, ++m_shoves;
        if (!walk(a, plank->deck, 0.35f)) return false;
        m.stage = 1, m.clock = 0.0f;
        if (p.carrying) a.around.adventure.drop(a.hand.id, p, a.around.boats, a.around.sim);
    }
    m.clock += a.dt;
    const vec3 out = plank->tip - plank->rail;
    const float side = out.x > 0.0f ? 1.0f : -1.0f;
    const std::array<vec3, 3> way{plank->deck, plank->rail, plank->tip};
    p.yaw += std::clamp(turn(p.yaw, side * glm::half_pi<float>()), -4.0f * a.dt, 4.0f * a.dt);
    p.pitch = -0.2f, p.mode = PlayerMode::Walk, p.grounded = true, p.tool = Tool::Hands, p.use = 0, p.station = -1, p.acting = false;
    if (m.stage <= 2) {
        const vec3 to = way[static_cast<size_t>(m.stage)] - p.position;
        const float away = glm::length(to), pace = m.stage == 1 ? 1.0f : 0.75f;
        const vec3 step = to / std::max(away, 1e-3f) * std::min(pace * a.dt, away);
        p.position += step;
        p.velocity = m.stage == 2 && std::fmod(m.clock, 1.9f) > 1.3f ? vec3(0.0f) : pace * to / std::max(away, 1e-3f); // step by step
        if (p.velocity == vec3(0.0f)) p.position -= step;
        if (away < 0.03f) ++m.stage, m.clock = 0.0f;
        if (m.stage == 3) say(a.hand, CrewTopic::LastWords, a.around.time);
        return true;
    }
    p.velocity = vec3(0.0f);
    if (m.clock < 3.6f) return true;
    changeFrame(p, 0, a.around.boats);
    p.velocity += a.boat.rotation * vec3(2.4f * side, 0.0f, 0.0f) + vec3(0.0f, 4.2f, 0.0f);
    p.grounded = false;
    m.stage = 4, m.clock = 0.0f;
    a.around.adventure.announce(EventKind::HandPlanked, a.hand.id, a.hand.id);
    for (Hand& o : m_book.hands) // the others have seen it
        if (o.id != a.hand.id && !m_minds[o.id].plank) {
            m_minds[o.id].trouble = -0.7f;
            if (m_minds[o.id].said > 3.0f) say(o, CrewTopic::Shocked, a.around.time);
        }
    return true;
}

std::optional<PlayerInput> CrewMind::think(uint8_t id, PlayerState& p, const Around& around, float dt) {
    Hand* h = hand(id);
    const BoatState* boat = findBoat(around.boats, around.ship);
    Mind& m = m_minds[id];
    PlayerInput in{.sequence = ++m.sequence, .viewTime = around.time, .frame = p.boat, .yaw = p.yaw, .pitch = 0.9f * p.pitch};
    if (isCastaway(id)) {
        const auto c = std::ranges::find(m_book.castaways, id, [](const Castaway& o) { return o.hand.id; });
        if (c != m_book.castaways.end()) stranded(c->hand, m, p, around, in, dt);
        return in;
    }
    if (!h || !boat) return in;
    Act a{*h, m, p, *boat, around, in, around.adventure.musicAboard(around.ship) ? 1.25f * dt : dt}; // work goes quicker to a shanty: no dawdling in between
    if (m.plank && m.stage >= 4) { // in the water: away from the ship, and that was that
        const vec2 off = flat(p.position) - flat(boat->position);
        in.yaw = std::atan2(off.x, off.y), in.moveY = 1.0f;
        if ((m.clock += dt) > 14.0f) washUp(id, p, around);
        return in;
    }
    const bool away = h->task == CrewTask::Shore || h->task == CrewTask::Mate;
    if (m.ashore && !p.boat && (p.mode != PlayerMode::Swim || away)) { // on purpose
        if (away && !m_book.mutiny) return (h->task == CrewTask::Shore ? shore(a) : mate(a)) ? std::optional(in) : std::nullopt;
        if (p.carrying) around.adventure.drop(h->id, p, around.boats, around.sim);
        in.buttons |= buttons::Return, m.ashore = false; // called back
        return in;
    }
    if (p.boat == boat->id) m.ashore = false;
    if (p.boat != boat->id) { // back aboard: somebody throws them a rope
        h->doing = CrewDoing::Overboard;
        m.way.clear(), m.piece.reset(), m.stage = 0;
        const vec2 to = flat(boat->position) - flat(worldPose(p, around.boats).position);
        in.frame = 0, in.yaw = std::atan2(to.x, to.y), in.moveY = 1.0f;
        if ((m.adrift += dt) > 4.0f) in.buttons |= buttons::Return, m.adrift = 2.0f;
        return in;
    }
    m.adrift = 0.0f;
    if (h->doing == CrewDoing::Overboard) h->doing = CrewDoing::Idle;
    if (m.plank) return walkPlank(a) ? std::nullopt : std::optional(in);
    if (std::exchange(m.fed, p.fed) + 1.0f < p.fed) m.hunger = std::min(m.hunger, 0.1f); // somebody has shared a meal
    if (h->task != CrewTask::Galley || m.eating) p.rod = p.lineOut ? p.rod : uint8_t{0};
    if (h->mischief != Mischief::None) return misbehave(a), in;
    if (h->doing == CrewDoing::Misbehaving) h->doing = CrewDoing::Idle, m.stage = 0;
    if (m_book.mutiny) return strike(a), in;
    if (m_alarm && (h->task == CrewTask::Relax || h->task == CrewTask::Gunner || h->task == CrewTask::Shore || h->task == CrewTask::Mate) && !p.carrying && repair(a)) return in; // all hands
    if (h->task != CrewTask::Carpenter) m.pumping = false, m.leak = -1;
    if (h->task != CrewTask::Gunner) m.gun = -1;
    if ((m.spent != Mind::Spent::Tired || m.dining) && dine(a)) return in;
    const bool busy = (h->task == CrewTask::Navigate && m_voyage && m.spent == Mind::Spent::No) || (h->task == CrewTask::Galley && p.carrying && !m.meal) || p.lineOut;
    if (m.hunger > kHungry && !busy && eat(a)) return in;
    if (h->doing == CrewDoing::Eating) h->doing = CrewDoing::Idle, m.stage = 0;
    if (m.spent != Mind::Spent::No && !p.carrying) {
        if (m_alarm && repair(a)) return in; // but nobody sleeps while she sinks
        if (heaveTo(a)) retire(a);
        return in;
    }
    if (m_musician && spare(*h)) return music(a), in;
    switch (h->task) {
    case CrewTask::Carpenter: carpenter(a); break;
    case CrewTask::Gunner: gunner(a); break;
    case CrewTask::Shore: return shore(a) ? std::optional(in) : std::nullopt;
    case CrewTask::Mate: return mate(a) ? std::optional(in) : std::nullopt;
    case CrewTask::Navigate: navigate(a); break;
    case CrewTask::Sails: sails(a); break;
    case CrewTask::Galley: galley(a); break;
    case CrewTask::Lookout: lookout(a); break;
    default: relax(a); break;
    }
    return in;
}

} // namespace ocean
