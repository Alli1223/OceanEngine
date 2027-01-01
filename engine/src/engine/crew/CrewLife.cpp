#include "engine/crew/MindTools.hpp"

#include "engine/items/Trade.hpp"
#include "engine/world/Scatter.hpp"

#include <array>

// How the hired hands get on with each other and with the captain: what they learn, talk about,
// sing and wish for, their share of the gold, mutiny, and what becomes of those who walked the plank.
namespace ocean {

using namespace mind;

namespace {

constexpr float kLessonSeconds = 36.0f; // at work, for one point of practice
constexpr float kMutinyMood = 0.30f, kMutinySeconds = 90.0f, kPeaceMood = 0.50f;
constexpr double kWishSeconds = 5400.0;

} // namespace

// --- Practice

void CrewMind::learn(Hand& h, Mind& m, const Around& around, float dt) {
    using enum CrewDoing;
    constexpr std::array kWork{CastingOff, Weighing, Setting, Steering, Anchoring, Trimming, Furling, Fishing, Cooking, Stowing, LookingOut, Patching, Bailing, Pumping, Loading, Firing, Following, Digging, Carrying, Gathering};
    if (h.task == CrewTask::Relax || !std::ranges::contains(kWork, h.doing) || (m.lesson += dt) < kLessonSeconds) return;
    m.lesson = 0.0f;
    practise(h, h.task, 1, around);
}
void CrewMind::practise(Hand& h, CrewTask task, int points, const Around& around) {
    uint8_t& skill = h.practice[static_cast<size_t>(task)];
    const int before = h.stars(task);
    skill = static_cast<uint8_t>(std::min(skill + points, 100));
    if (h.stars(task) == before) return;
    say(h, CrewTopic::Learned, around.time, static_cast<uint8_t>(task));
    around.adventure.announce(EventKind::HandLearned, static_cast<uint16_t>(h.id | static_cast<unsigned>(task) << 8));
    ++m_book.revision;
}

// --- Friends, and the others

float CrewMind::companyOf(const Hand& h) const {
    float sum = 0.0f;
    for (const Hand& o : m_book.hands)
        if (o.id != h.id) sum += 0.05f * static_cast<float>(bond(h.temper, o.temper));
    return std::clamp(sum, -0.12f, 0.12f);
}

// Somebody else with time off, to talk to
bool CrewMind::seekCompany(Act& a) {
    Mind& m = a.mind;
    std::vector<Hand*> all;
    for (Hand& o : m_book.hands)
        if (o.id != a.hand.id && o.task == CrewTask::Relax && o.doing == CrewDoing::Strolling && o.mischief == Mischief::None && !m_minds[o.id].plank && m_minds[o.id].spent == Mind::Spent::No && m_minds[o.id].partner == 0)
            for (int i = 0; i < 1 + 2 * std::abs(bond(a.hand.temper, o.temper)); ++i) all.push_back(&o); // friends and foes find each other
    if (all.empty()) return false;
    Hand& o = *all[static_cast<size_t>(m.rng.rangeInt(0, static_cast<int>(all.size()) - 1))];
    Mind& n = m_minds[o.id];
    m.partner = o.id, n.partner = a.hand.id;
    m.stage = n.stage = 4, m.clock = n.clock = 40.0f, m.talk = n.talk = 0.0f, m.piece.reset(), n.piece.reset();
    return true;
}

void CrewMind::converse(Act& a) {
    Mind& m = a.mind;
    const auto end = [&] { m.partner = 0, m.stage = 0, m.talk = 0.0f; };
    Hand* o = hand(m.partner);
    const auto body = std::ranges::find(a.around.hands, m.partner, &Person::id);
    if (!o || body == a.around.hands.end() || m_minds[o->id].partner != a.hand.id || body->state->boat != a.body.boat || o->mischief != Mischief::None) return end();
    const int on = bond(a.hand.temper, o->temper);
    const bool host = a.hand.id > o->id;
    a.hand.doing = on < 0 ? CrewDoing::Quarrelling : CrewDoing::Chatting;
    const vec3 there = body->state->position;
    if (glm::length(there - a.body.position) > 1.6f) {
        a.hand.doing = CrewDoing::Strolling;
        if (m.clock <= 0.0f) return end();
        if (host) free(a), lookAt(a, there + vec3(0.0f, 1.4f, 0.0f));
        else walk(a, there, 1.25f);
        return;
    }
    if (!free(a)) return;
    lookAt(a, there + vec3(0.0f, 1.4f, 0.0f));
    m.clock = std::max(m.clock, 1.0f);
    const float before = m.talk;
    m.talk += a.dt;
    const float turnOf = host ? 0.0f : 4.5f; // one after the other
    if (std::floor((m.talk - turnOf) / 9.0f) != std::floor((before - turnOf) / 9.0f)) say(a.hand, on < 0 ? CrewTopic::Quarrel : CrewTopic::Chat, a.around.time);
    if (m.talk < 26.0f) return;
    m.mood = std::clamp(m.mood + (on > 0 ? 0.08f : on < 0 ? -0.09f : 0.03f), 0.0f, 1.0f);
    end();
    if (on < 0) m.stage = 5, m.clock = 35.0f, m.spot = spotNear(m, {0.0f, a.boat.spec().spawns.front().y, (host ? 0.6f : 0.4f) * (host ? a.boat.spec().hull.zMax() : a.boat.spec().hull.zMin())}, 2.0f).value_or(a.body.position);
}

void CrewMind::sulk(Act& a) {
    a.hand.doing = CrewDoing::Sulking;
    if (walk(a, a.mind.spot, 0.5f)) face(a, a.body.position.x > 0.0f ? glm::half_pi<float>() : -glm::half_pi<float>(), -0.25f);
}

// --- An evening on deck

bool CrewMind::spare(const Hand& h) const {
    if (h.mischief != Mischief::None || h.doing == CrewDoing::Overboard || h.doing == CrewDoing::Plank) return false;
    const auto it = m_minds.find(h.id);
    if (it == m_minds.end() || it->second.ashore || it->second.spent != Mind::Spent::No || it->second.hunger > kHungry) return false;
    switch (h.task) {
    case CrewTask::Relax: return true;
    case CrewTask::Galley: return h.doing == CrewDoing::LarderFull || h.doing == CrewDoing::Playing || h.doing == CrewDoing::Dancing;
    case CrewTask::Navigate: return !m_voyage;
    case CrewTask::Sails: return m_held;
    case CrewTask::Lookout: return false;
    default: return !m_alarm;
    }
}

void CrewMind::gatherBand(const Around& around, const BoatState& boat) {
    const double hours = std::fmod(around.sim.clock.hoursAt(around.time), 24.0);
    const bool evening = hours > 19.0 && hours < 22.0 && !m_alarm && !m_book.mutiny && !m_broadside && around.sim.sea->weather(flat(boat.position)).x < 0.5f;
    if (!evening) return void(m_musician = 0);
    const Hand* best = nullptr;
    int in = 0;
    for (const Hand& h : m_book.hands) {
        if (!spare(h)) continue;
        ++in;
        if (h.id == m_musician) best = &h;
        else if (!best || (best->id != m_musician && h.stars(CrewTask::Relax) > best->stars(CrewTask::Relax))) best = &h;
    }
    m_musician = in >= 2 ? best->id : uint8_t{0};
}

void CrewMind::music(Act& a) {
    Mind& m = a.mind;
    const vec3 place = a.boat.spec().spawns.front();
    m.partner = 0, m.piece.reset(), m.stage = 0;
    m.mood = std::min(m.mood + 0.0012f * a.dt, 1.0f);
    if (a.hand.id == m_musician) {
        a.hand.doing = CrewDoing::Strolling;
        const auto stand = floor() ? floor()->nearest(place + vec3(0.0f, kLift, 0.0f), 1.5f) : std::nullopt;
        if (!walk(a, stand ? *stand - vec3(0.0f, kLift, 0.0f) : place, 0.4f)) return;
        a.hand.doing = CrewDoing::Playing;
        face(a, a.boat.spec().hull.zMax() > 10.0f ? 0.0f : glm::pi<float>());
    } else {
        const float angle = 2.4f * static_cast<float>(a.hand.id - kFirstHand);
        a.hand.doing = CrewDoing::Strolling;
        const auto stand = floor() ? floor()->nearest(place + 1.9f * ahead(angle) + vec3(0.0f, kLift, 0.0f), 1.0f) : std::nullopt;
        if (!walk(a, stand ? *stand - vec3(0.0f, kLift, 0.0f) : place, 0.4f) && m.retry <= 0.0f) return;
        a.hand.doing = CrewDoing::Dancing;
        lookAt(a, place + vec3(0.0f, 1.3f, 0.0f));
    }
    if (m.said > 11.0f && m.rng.chance(0.12f * a.dt)) say(a.hand, CrewTopic::Song, a.around.time);
}

// --- What they would love

void CrewMind::wishes(const Around& around, const BoatState& boat, float dt) {
    const vec2 here = flat(boat.position);
    if ((m_wishing += dt) > 300.0f) {
        m_wishing = 0.0f;
        const bool one = std::ranges::any_of(m_book.hands, [](const Hand& h) { return h.wish.kind != CrewWish::Kind::None; });
        Hand& h = m_book.hands[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(m_book.hands.size()) - 1))];
        if (!one && m_minds[h.id].mood > 0.45f && m_rng.chance(0.6f)) grantWish(h, static_cast<CrewWish::Kind>(m_rng.rangeInt(1, static_cast<int>(CrewWish::Kind::Count) - 1)), around);
    }
    if ((m_looking += dt) < 1.5f) return;
    m_looking = 0.0f;
    const auto& state = around.adventure.state();
    const bool dug = std::ranges::any_of(state.events, [&](const AdventureEvent& e) { return e.kind == EventKind::TreasureFound && static_cast<int16_t>(e.sequence - m_event) > 0; });
    if (!state.events.empty()) m_event = state.events.back().sequence;
    for (Hand& h : m_book.hands) {
        CrewWish& w = h.wish;
        if (w.kind == CrewWish::Kind::None) continue;
        Mind& m = m_minds[h.id];
        bool true_ = false;
        if (w.kind == CrewWish::Kind::Treasure) true_ = dug;
        else if (w.kind == CrewWish::Kind::Whales) true_ = std::ranges::any_of(state.sightings, [&](const Sighting& s) { return s.kind == SightKind::Whales && glm::length(s.position - here) < 1500.0f && s.until - kSightingSeconds > w.until - kWishSeconds; });
        else if (const auto island = around.sim.world->nearestIsland(here, 160.0f)) true_ = w.kind == CrewWish::Kind::Islands ? island->type == w.what : glm::length(island->center - w.at) < 1.0f;
        if (true_) {
            w = {};
            m.mood = 1.0f, m.trouble = -1.5f;
            around.adventure.earn(static_cast<uint32_t>(5 * m_rng.rangeInt(6, 14))), m_gold = state.gold; // a present, nobody's share
            around.adventure.announce(EventKind::HandWish, h.id);
            practise(h, h.task == CrewTask::Relax ? CrewTask::Sails : h.task, 25, around);
            say(h, CrewTopic::WishDone, around.time);
        } else if (around.time > w.until) w = {}, m.mood = std::max(m.mood - 0.15f, 0.0f);
    }
}

void CrewMind::grantWish(Hand& h, CrewWish::Kind kind, const Around& around) {
    const BoatState* boat = findBoat(around.boats, around.ship);
    if (!boat) return;
    CrewWish w{.kind = kind, .until = around.time + kWishSeconds};
    if (kind == CrewWish::Kind::Islands || kind == CrewWish::Kind::Village) {
        const vec2 here = flat(boat->position);
        const auto near = around.sim.world->nearestIsland(here, 400.0f);
        std::vector<Island> all = villagesAround(*around.sim.world, here);
        std::erase_if(all, [&](const Island& i) { return (near && i.id() == near->id()) || (kind == CrewWish::Kind::Islands && near && i.type == near->type); });
        if (all.empty()) return;
        const Island& to = all[static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(std::min<size_t>(all.size(), 5)) - 1))];
        w.what = static_cast<uint8_t>(to.type), w.at = to.center;
    }
    h.wish = w;
    say(h, CrewTopic::Wish, around.time, static_cast<uint8_t>(kind));
}

// --- Gold

void CrewMind::shares(const Around& around) {
    const uint32_t gold = around.adventure.state().gold;
    if (m_gold && gold > *m_gold) {
        m_share += static_cast<float>(gold - *m_gold) * std::min(0.04f * static_cast<float>(m_book.hands.size()), 0.25f);
        if (const auto whole = static_cast<uint32_t>(m_share); whole > 0) m_book.owed += whole, m_share -= static_cast<float>(whole), ++m_book.revision;
    }
    m_gold = gold;
}
float CrewMind::grudge() const { // about the gold they have not seen yet
    const float each = static_cast<float>(m_book.owed) / static_cast<float>(std::max<size_t>(m_book.hands.size(), 1));
    return each > 90.0f ? 0.25f : each > 35.0f ? 0.10f : 0.0f;
}

// --- Enough is enough

void CrewMind::brew(const Around& around, const BoatState& boat, float dt) {
    if (m_book.hands.empty()) return;
    float sum = 0.0f;
    size_t aboard = 0;
    for (const Hand& h : m_book.hands)
        if (h.doing != CrewDoing::Overboard && !m_minds[h.id].plank) sum += m_minds[h.id].mood, ++aboard;
    const float mean = aboard ? sum / static_cast<float>(aboard) : 1.0f;
    if (m_book.mutiny) {
        if (mean > kPeaceMood || aboard < 2) makePeace(around);
        return;
    }
    m_sour = mean < kMutinyMood && aboard >= 3 && !m_held ? m_sour + dt : std::max(m_sour - 2.0f * dt, 0.0f);
    if (m_sour > kMutinySeconds) rise(around, boat);
}

void CrewMind::rise(const Around& around, const BoatState& boat) {
    m_sour = 0.0f;
    m_book.mutiny = true, ++m_book.revision;
    m_ringleader = std::ranges::min_element(m_book.hands, {}, [&](const Hand& h) { return m_minds[h.id].mood; })->id;
    for (Hand& h : m_book.hands) h.mischief = Mischief::None, m_minds[h.id].stage = 0, m_minds[h.id].piece.reset(), m_minds[h.id].way.clear();
    say(*hand(m_ringleader), CrewTopic::Mutiny, around.time);
    around.adventure.announce(EventKind::Mutiny, m_ringleader);
    // To the nearest harbour, where one can find a better captain
    m_voyage.reset();
    const auto villages = villagesAround(*around.sim.world, flat(boat.position));
    if (!villages.empty()) m_voyage = Voyage{.mark = villages.front().center, .plan = plan(boat, villages.front().center, around), .way = {}, .ending = true};
    m_canvas = 1.0f;
}

void CrewMind::makePeace(const Around& around) {
    if (!m_book.mutiny) return;
    m_book.mutiny = false, ++m_book.revision;
    m_voyage.reset();
    for (Hand& h : m_book.hands) m_minds[h.id].mood = std::max(m_minds[h.id].mood, 0.6f), m_minds[h.id].stage = 0, m_minds[h.id].trouble = -0.5f, m_minds[h.id].way.clear();
    around.adventure.announce(EventKind::Peace);
    if (Hand* h = hand(m_ringleader)) say(*h, CrewTopic::Peace, around.time);
}

void CrewMind::strike(Act& a) { // arms folded, round the one who has the wheel
    if (a.hand.id == m_ringleader) return navigate(a);
    if (a.hand.task == CrewTask::Sails && m_voyage) return sails(a);
    a.hand.doing = CrewDoing::Striking;
    const vec3 wheel = a.boat.spec().stations.front().stand;
    const auto stand = floor() ? floor()->nearest(wheel + 2.0f * ahead(1.3f * static_cast<float>(a.hand.id - kFirstHand)) + vec3(0.0f, kLift, 0.0f), 1.5f) : std::nullopt;
    if (!stand || !walk(a, *stand - vec3(0.0f, kLift, 0.0f), 0.5f)) return;
    for (const Person& p : a.around.players)
        if (p.state->boat == a.boat.id) return lookAt(a, p.state->position + vec3(0.0f, 1.4f, 0.0f));
}

// --- After the plank

void CrewMind::washUp(uint8_t id, const PlayerState& body, const Around& around) {
    const Hand* h = hand(id);
    if (!h) return;
    Castaway c{.hand = *h};
    const bool proud = h->temper == Temper::Grump || h->temper == Temper::Peacock || h->temper == Temper::Rascal;
    c.angry = proud || h->mood < 30;
    c.price = static_cast<uint16_t>(5 * std::lround(static_cast<float>(h->character().price) * (c.angry ? 1.5f : 0.5f) / 5.0f));
    c.until = around.time + kBeachSeconds;
    remove(id, false);
    const WorldGenerator& world = *around.sim.world;
    const vec2 from = flat(worldPose(body, around.boats).position);
    std::optional<Island> island = world.nearestIsland(from, 1500.0f);
    if (!island) {
        const auto villages = villagesAround(world, from);
        if (!villages.empty()) island = villages.front();
    }
    if (island) { // from the sea towards the middle of it, until there is dry sand
        const vec2 in = glm::normalize(island->center - from + vec2(0.01f, 0.0f));
        vec2 at = island->center - in * (1.6f * island->radius + 60.0f);
        while (glm::length(at - island->center) > 5.0f && world.height(at) < 0.9f) at += 1.5f * in;
        c.beach = {at.x, world.height(at), at.y};
    } else c.until = around.time; // nobody knows how, but they get to a harbour
    if (m_book.castaways.size() >= kMostCastaways) {
        m_book.gone.push_back(m_book.castaways.front().hand.key);
        m_book.castaways.erase(m_book.castaways.begin());
    }
    c.hand.id = kFirstCastaway;
    while (std::ranges::any_of(m_book.castaways, [&](const Castaway& o) { return o.hand.id == c.hand.id; })) ++c.hand.id;
    c.hand.mood = c.angry ? 0 : 45; // for how they stand there
    c.hand.doing = CrewDoing::Castaway, c.hand.mischief = Mischief::None, c.hand.saying = {}, c.hand.wish = {};
    m_minds[c.hand.id] = {};
    m_minds[c.hand.id].rng = Rng(c.hand.key);
    m_book.castaways.push_back(std::move(c));
    if (m_book.gone.size() > kMostGone) m_book.gone.erase(m_book.gone.begin());
    ++m_book.revision;
}

void CrewMind::maroon(uint8_t id, vec3 beach, bool angry, double stay, const Around& around) {
    PlayerState there;
    there.position = beach;
    washUp(id, there, around);
    if (m_book.castaways.empty()) return;
    Castaway& c = m_book.castaways.back();
    c.beach = beach, c.angry = angry, c.hand.mood = angry ? 0 : 45, c.until = around.time + stay;
}

void CrewMind::takeBack(const Castaway& who, double time) {
    if (m_book.hands.size() >= kMostHands) return;
    Hand h = who.hand;
    const uint8_t slot = h.id;
    h.id = kFirstHand;
    while (hand(h.id)) ++h.id;
    h.strikes = 0, h.task = CrewTask::Relax, h.doing = CrewDoing::ComingAboard, h.hunger = 40;
    Mind& m = m_minds[h.id] = {};
    m.rng = Rng(hashCombine(h.key, 5));
    m.mood = who.angry ? 0.5f : 0.75f, m.hunger = 0.4f, m.trouble = -1.0f;
    say(h, CrewTopic::Hired, time);
    std::erase_if(m_book.castaways, [&](const Castaway& c) { return c.hand.key == h.key; });
    m_minds.erase(slot);
    m_book.hands.push_back(std::move(h));
    ++m_book.revision;
}

void CrewMind::stranded(Hand& h, Mind& m, PlayerState& p, const Around& around, PlayerInput& in, float dt) {
    const auto c = std::ranges::find(m_book.castaways, h.id, [](const Castaway& o) { return o.hand.id; });
    h.doing = CrewDoing::Castaway;
    if (h.saying.until < around.time && h.saying.until > 0.0) h.saying = {}, ++m_book.revision;
    m.said += dt;
    const PlayerState* near = nullptr;
    for (const Person& q : around.players)
        if (const auto at = worldPose(*q.state, around.boats).position; glm::length(at - p.position) < 90.0f && (!near || glm::length(at - p.position) < glm::length(worldPose(*near, around.boats).position - p.position))) near = q.state;
    if (p.mode == PlayerMode::Swim || apart(p.position, c->beach) > 6.0f) p.position = c->beach + vec3(0.0f, 0.1f, 0.0f), p.velocity = vec3(0.0f), p.mode = PlayerMode::Walk;
    const vec3 to = (near ? worldPose(*near, around.boats).position : c->beach + vec3(c->beach.x, 0.0f, c->beach.z)) - p.position;
    in.yaw = p.yaw + std::clamp(turn(p.yaw, std::atan2(to.x, to.z)), -5.0f * dt, 5.0f * dt), in.pitch = 0.0f;
    if (near && glm::length(to) < 12.0f && m.said > 9.0f) say(h, c->angry ? CrewTopic::Angry : CrewTopic::Sorry, around.time), ++m_book.revision;
}

} // namespace ocean
