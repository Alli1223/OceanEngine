#include "engine/homestead/Homesteads.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/homestead/Office.hpp"
#include "engine/homestead/Town.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/items/Uses.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

// The villagers of an island of one's own: who comes, what they do next and what comes of it; and
// the work at the benches, whoever does it.
namespace ocean {

namespace {
constexpr float kLook = 0.25f;            // seconds between two thoughts
constexpr float kMargin = 28.0f;          // metres round everything that has been built: as far as they go
constexpr float kFarthest = 85.0f;        // from the yard, all the same
constexpr double kFirstArrival = 30.0, kNextArrival = 110.0, kGuestArrival = 12.0; // seconds
constexpr int kPortions = 3;              // people who eat of one crate, or one pot
constexpr double kFedFor = 1100.0, kWellFedFor = 1700.0; // seconds
constexpr float kShy = 9.0f;              // what lies this near to a player is theirs
constexpr int kEnoughFish = 40;

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 turned(glm::vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}
glm::vec3 inSpaceOf(const Built& p, glm::vec3 local) { return p.position + turned(local, p.yaw); }
float facing(glm::vec3 from, glm::vec3 to) { return std::atan2(to.x - from.x, to.z - from.z); }
Errand standing(glm::vec3 at, float yaw, double now, float stay) { return {.chore = Chore::Idle, .start = now, .way = {at}, .stay = stay, .yaw = yaw}; }
uint8_t useOf(PropKind prop, int which = 0) {
    for (size_t i = 0; i < uses().size(); ++i)
        if (!uses()[i].kind && uses()[i].prop == prop && which-- == 0) return static_cast<uint8_t>(i);
    return 0;
}
constexpr uint8_t kTunesPlease = 60; // music alone makes an animal this fond of everybody
bool awake(const Settler& s, double hour) { return hour >= 6.0 + 0.13 * static_cast<double>(s.seed % 11u) && hour < 21.4 + 0.14 * static_cast<double>(s.seed % 9u); }
bool atWork(const Settler& s, double hour) { return hour >= 7.4 + 0.1 * static_cast<double>(s.seed % 7u) && hour < 18.2 + 0.1 * static_cast<double>(s.seed % 13u); }
} // namespace

// --- The way about

void Homesteads::chart(Homestead& h, Folk& f) {
    const double now = m_sim->sea->time();
    if (f.coming && f.coming->ready) f.grounds = std::exchange(f.coming, nullptr);
    const uint32_t version = yard(h).version;
    if (version == f.version) return;
    if (f.since > now) f.since = now;
    if (f.coming) return; // one at a time
    glm::vec2 lo{1e9f}, hi{-1e9f};
    for (const Built& p : h.pieces) lo = glm::min(lo, flat(p.position)), hi = glm::max(hi, flat(p.position));
    const glm::vec2 middle = flat(h.pieces[1].position);
    lo = glm::max(lo - kMargin, middle - kFarthest), hi = glm::min(hi + kMargin, middle + kFarthest);
    if (!m_sim->colliders->current(lo - 14.0f, hi + 14.0f)) return;
    auto grounds = std::make_shared<Grounds>();
    const glm::vec2 centre = 0.5f * (lo + hi);
    const float reach = 0.5f * glm::length(hi - lo);
    m_sim->colliders->gather(centre, reach, grounds->solids);
    m_sim->colliders->gatherRaw(centre, reach, grounds->raw);
    std::erase_if(grounds->raw, [&](const Felled& r) { return glm::any(glm::lessThan(r.at, lo + 2.0f)) || glm::any(glm::greaterThan(r.at, hi - 2.0f)); });
    std::vector<glm::vec3> paths, avoid;
    static const uint16_t path = buildableIndex("stone-path");
    for (const Built& p : h.pieces) {
        if (p.kind == path)
            for (const float z : {-1.1f, 0.0f, 1.1f}) { const glm::vec3 at = inSpaceOf(p, {0.0f, 0.0f, z}); paths.push_back({at.x, at.z, 0.7f}); }
        if (p.spec().field) for (const float x : {-1.0f, 1.0f}) { const glm::vec3 at = inSpaceOf(p, {x, 0.0f, 0.0f}); avoid.push_back({at.x, at.z, 1.35f}); }
    }
    static const uint16_t fire = buildableIndex("campfire"), bed = buildableIndex("flower-bed");
    for (const Built& p : h.pieces)
        if (p.kind == fire || p.kind == bed) avoid.push_back({p.position.x, p.position.z, 0.8f});
    const Built& yard = h.pieces[1];
    glm::vec3 from = inSpaceOf(yard, {0.0f, 0.0f, yard.spec().half.y + 1.2f});
    from.y = m_sim->world->height(flat(from));
    f.version = version;
    f.coming = grounds;
    f.workplaces = workplaces(h, *m_sim->world);
    f.beds = settlerBeds(h, *m_sim->world);
    m_sim->jobs.submit([grounds, world = m_sim->world, lo, hi, from, paths = std::move(paths), avoid = std::move(avoid)] {
        grounds->map = std::make_unique<WalkMap>(WalkMap::Site{.min = lo, .max = hi, .ground = [&](glm::vec2 p) { return world->height(p); }, .solids = grounds->solids, .paths = paths, .avoid = avoid, .centre = from, .knee = 0.6f, .toes = 0.14f}); // they live upstairs as well
        grounds->ready = true;
    });
}

// --- Work at the benches

void Homesteads::stepJobs(Homestead& h, Folk& f, std::span<const Person> people) {
    const double now = m_sim->sea->time();
    f.atWork.clear();
    for (const Person& w : people)
        if (const PlayerState& p = *w.state; p.use && !p.boat)
            if (const Workplace* at = workplaceOf(f.workplaces, static_cast<uint8_t>(p.use - 1), useOrigin(uses()[p.use - 1u], p.position, p.useYaw))) f.atWork[{at->piece, static_cast<uint8_t>(at->bench)}] = w.id;
    if (h.jobs.empty()) return;
    bool news = false;
    for (const Workplace& w : f.workplaces) {
        float rate = 0.0f;
        const auto player = f.atWork.find({w.piece, static_cast<uint8_t>(w.bench)});
        if (player != f.atWork.end()) rate = 1.0f;
        else
            for (const Settler& s : h.settlers)
                if (s.now.chore == Chore::Craft && s.now.piece == w.piece && s.now.use == w.use + 1 && s.there(now)) rate = std::max(rate, s.diligence() * (h.first("house:schoolhouse") ? 1.2f : 1.0f));
        double from = now;
        for (int guard = 0; guard < 64; ++guard) {
            const Job* next = jobAt(h, w.piece, w.bench);
            if (!next) break;
            Job& job = h.jobs[static_cast<size_t>(next - h.jobs.data())];
            if (!job.begun) {
                if (rate <= 0.0f || !canMake(h, job.spec())) break;
                for (const Material& m : job.spec().takes) addStock(h, m.type(), -m.count);
                job.begun = true, job.done = 0.0f, job.rate = rate, job.since = from;
                news = true;
            } else if (job.rate != rate) job.settle(now), job.rate = rate, news = true;
            if (job.rate <= 0.0f || job.doneAt(now) < 1.0f || h.stocked(job.spec().product()) >= kMostInYard) break;
            from = std::min(job.since + static_cast<double>((job.spec().seconds - job.done) / job.rate), now);
            addStock(h, job.spec().product(), 1);
            if (player != f.atWork.end()) m_adventure.announce(EventKind::Crafted, job.recipe, player->second);
            job.begun = false, job.done = job.rate = 0.0f, job.since = from;
            if (job.left != Job::kAlways && --job.left == 0) h.jobs.erase(h.jobs.begin() + (next - h.jobs.data()));
            news = true;
        }
    }
    if (news) changed(h);
}

bool Homesteads::sheet(uint8_t id, PlayerState& p, const PlayerInput& in, std::span<const BoatState> boats, Homestead& h) {
    const auto what = static_cast<Order>(in.target >> 8);
    const auto which = static_cast<uint8_t>(in.target & 0xff);
    const bool atYard = glm::length(flat(p.position) - flat(h.pieces[1].position)) < kYardReach || glm::length(flat(p.position) - flat(h.pieces[2].position)) < kStockBoardReach + 1.5f;
    if (what == Order::GiveTrade || what == Order::SendAway) {
        const auto s = std::ranges::find(h.settlers, in.extra, &Settler::id);
        if (s == h.settlers.end() || s->leaving || (!atYard && glm::length(s->position(m_sim->sea->time()) - p.position) > 6.0f)) return true;
        if (what == Order::SendAway) s->leaving = true, m_adventure.announce(EventKind::SettlerLeft, s->id, id);
        else if (which < kSettlerTrades && s->trade != static_cast<SettlerTrade>(which)) s->trade = static_cast<SettlerTrade>(which);
        else return true;
        // They put down what they are at, but not what they carry
        const double now = m_sim->sea->time();
        if (s->now.chore != Chore::Carry && s->now.chore != Chore::Haul && s->now.chore != Chore::Sleep) s->now = standing(s->position(now), s->now.yaw, now, 1.0f), m_folk[{h.cellX, h.cellZ}].minds[s->id].done = true, m_folk[{h.cellX, h.cellZ}].minds[s->id].route.reset();
        moved(h, *s);
        return true;
    }
    if (which >= recipes().size()) return true;
    const std::vector<Workplace> all = workplaces(h, *m_sim->world);
    const auto w = std::ranges::find_if(all, [&](const Workplace& o) { return o.piece == in.extra && o.bench == recipes()[which].bench; });
    if (w == all.end() || (!atYard && glm::length(w->stand - p.position) > 4.0f)) return true;
    const auto job = std::ranges::find_if(h.jobs, [&](const Job& j) { return j.piece == w->piece && j.recipe == which; });
    if (what == Order::StopCraft) {
        if (job == h.jobs.end()) return true;
        if (job->begun)
            for (const Material& m : job->spec().takes) addStock(h, m.type(), m.count);
        h.jobs.erase(job);
        return changed(h), true;
    }
    const auto count = static_cast<uint16_t>(in.height < 0.0f ? Job::kAlways : std::clamp(static_cast<int>(std::lround(in.height)), 0, 200));
    if (count) order(h.cellX, h.cellZ, w->piece, recipes()[which].id, count);
    if (!p.use && !p.carrying && glm::length(w->origin - p.position) < 2.6f) m_adventure.useHere(id, p, w->use, boats, *m_sim);
    return true;
}

bool Homesteads::order(int cellX, int cellZ, uint16_t piece, std::string_view recipe, uint16_t count) {
    Homestead* h = at(cellX, cellZ);
    const uint8_t which = recipeIndex(recipe);
    if (!h || which == kNoRecipe || !h->find(piece) || count == 0) return false;
    const auto job = std::ranges::find_if(h->jobs, [&](const Job& j) { return j.piece == piece && j.recipe == which; });
    if (job != h->jobs.end()) job->left = count == Job::kAlways || job->left == Job::kAlways ? Job::kAlways : static_cast<uint16_t>(std::min(job->left + count, 999));
    else {
        const auto there = std::ranges::count_if(h->jobs, [&](const Job& j) { return j.piece == piece && j.spec().bench == recipes()[which].bench; });
        if (h->jobs.size() >= kMostJobs || there >= static_cast<std::ptrdiff_t>(kJobsPerBench)) return false;
        h->jobs.push_back({.piece = piece, .recipe = which, .left = count, .since = m_sim->sea->time()});
    }
    changed(*h);
    return true;
}

// --- Who lives there

uint8_t Homesteads::newcomer(Homestead& h, glm::vec3 where, SettlerTrade trade, uint8_t story) {
    std::set<uint8_t> used;
    std::set<std::string> names;
    for (const Homestead& o : m_lands)
        for (const Settler& s : o.settlers) used.insert(s.id), names.insert(s.name);
    uint8_t id = kFirstSettler;
    while (used.contains(id)) ++id;
    if (!isSettler(id) || h.settlers.size() >= kMostSettlers) return 0;
    static constexpr std::array kNames{"Alma", "Bram", "Cora", "Dill", "Edda", "Finch", "Greta", "Hob", "Isla", "Juniper", "Knut", "Linnet", "Maude", "Nils", "Olive", "Pip", "Rowan", "Sorrel", "Tobias", "Ulla",
                                       "Vera", "Wren", "Yoshi", "Zelda", "Basil", "Clover", "Fenna", "Hazel", "Ivo", "Jasper", "Kasimir", "Lotte", "Mabel", "Oskar", "Poppy", "Robin", "Saffron", "Thyme", "Willa", "Aki"};
    Settler s{.id = id, .seed = hashCombine(static_cast<uint32_t>(m_sim->sea->time() * 7.0) + id, m_dice.next()), .trade = trade};
    for (size_t i = 0, first = s.seed % kNames.size(); i < kNames.size(); ++i)
        if (s.name = kNames[(first + i) % kNames.size()]; !names.contains(s.name)) break;
    s.temper = static_cast<Temper>(s.seed / 41u % static_cast<uint32_t>(Temper::Count));
    if (story) { // always the same
        const Story& who = stories()[story - 1u];
        s.story = story, s.name = who.name, s.temper = who.temper, s.trade = who.trade, s.seed = hashCombine(0x5707u, story);
    }
    const double now = m_sim->sea->time();
    s.fed = now + 500.0;
    s.now = standing(where, h.pieces.front().yaw, now, 1.0f);
    s.revision = ++m_revision;
    h.settlers.push_back(std::move(s));
    changed(h);
    return id;
}

// What there is most need of, and something to do for
static SettlerTrade neededTrade(const Homestead& h, std::span<const Workplace> benches) {
    const auto count = [&](SettlerTrade t) { return static_cast<float>(std::ranges::count(h.settlers, t, &Settler::trade)); };
    const auto pieces = [&](auto&& is) { return static_cast<float>(std::ranges::count_if(h.pieces, is)); };
    const auto have = [&](std::initializer_list<Bench> of) { return std::ranges::any_of(benches, [&](const Workplace& w) { return std::ranges::find(of, w.bench) != of.end(); }); };
    const float fields = pieces([](const Built& p) { return p.spec().field; });
    const bool pier = pieces([](const Built& p) { return p.spec().footing == Footing::Deck; }) > 3.0f;
    const std::array<std::pair<SettlerTrade, float>, 8> all{{{SettlerTrade::Farmer, fields / 6.0f}, {SettlerTrade::Woodcutter, 0.9f}, {SettlerTrade::Cook, have({Bench::Stove}) ? 0.95f : 0.0f}, {SettlerTrade::Crafter, have({Bench::Saw, Bench::Anvil, Bench::Loom}) ? 0.8f : 0.0f},
                                                            {SettlerTrade::Porter, 0.6f}, {SettlerTrade::Fisher, pier ? 0.7f : 0.0f}, {SettlerTrade::Quarryman, 0.65f}, {SettlerTrade::Herder, h.beasts.empty() ? 0.0f : 0.85f + 0.02f * static_cast<float>(h.beasts.size())}}};
    SettlerTrade best = SettlerTrade::Rest;
    float most = 0.0f;
    for (const auto& [trade, want] : all)
        if (const float need = want / (1.0f + 1.6f * count(trade)); need > most) most = need, best = trade;
    return best;
}

uint8_t Homesteads::welcome(int cellX, int cellZ, SettlerTrade trade) {
    Homestead* h = at(cellX, cellZ);
    if (!h || h->pieces.size() < 3) return 0;
    const float n = static_cast<float>(h->settlers.size());
    glm::vec3 p = inSpaceOf(h->pieces[1], {-3.0f + 1.1f * std::fmod(n, 6.0f), 0.0f, h->pieces[1].spec().half.y + 1.0f + std::floor(n / 6.0f)});
    p.y = m_sim->world->height(flat(p));
    return newcomer(*h, p, trade);
}
std::vector<std::string> Homesteads::outOfReach(int cellX, int cellZ) const {
    std::vector<std::string> all;
    const Homestead* h = homesteadAt(m_lands, cellX, cellZ);
    const auto f = m_folk.find({cellX, cellZ});
    if (!h || f == m_folk.end() || !f->second.grounds) return {"everything"};
    const WalkMap& map = *f->second.grounds->map;
    glm::vec3 yard = inSpaceOf(h->pieces[1], {0.0f, 0.0f, h->pieces[1].spec().half.y + 0.45f});
    yard.y = m_sim->world->height(flat(yard));
    const auto from = map.nearest(yard, 1.1f);
    if (!from) return {"the yard"};
    const auto ask = [&](glm::vec3 p, uint16_t piece, const std::string& what) {
        const auto to = map.nearest(p, 1.1f);
        if (!to || map.route(*from, *to).empty()) all.push_back(what + " in the " + h->find(piece)->spec().name + (to ? "" : ", no floor"));
    };
    for (const Workplace& w : f->second.workplaces) ask(w.stand, w.piece, benchInfo(w.bench).name);
    for (const SettlerBed& b : f->second.beds) ask(b.side, b.piece, "bed " + std::to_string(b.number));
    return all;
}
void Homesteads::setMind(uint8_t id, uint8_t mood, float fedFor) {
    for (Homestead& h : m_lands)
        for (Settler& s : h.settlers)
            if (s.id == id) s.mood = mood, s.fed = m_sim->sea->time() + static_cast<double>(fedFor), moved(h, s);
}

void Homesteads::receive(Homestead& h, Folk& f) {
    const double now = m_sim->sea->time();
    // A bed for everybody, as far as there are any
    const auto sleeper = [&](const SettlerBed& b) { return std::ranges::any_of(h.settlers, [&](const Settler& s) { return s.home == b.piece && s.bed == b.number; }); };
    for (Settler& s : h.settlers) {
        if (s.home && std::ranges::none_of(f.beds, [&](const SettlerBed& b) { return b.piece == s.home && b.number == s.bed; })) s.home = 0, moved(h, s);
        if (s.home) continue;
        const auto bed = std::ranges::find_if(f.beds, [&](const SettlerBed& b) { return !sleeper(b); });
        if (bed != f.beds.end()) s.home = bed->piece, s.bed = bed->number, moved(h, s);
    }
    const bool room = h.settlers.size() < std::min(f.beds.size(), stageInfo(h.stage).room);
    if (!room) return void(f.nextArrival = -1.0);
    if (f.nextArrival < 0.0) f.nextArrival = now + (f.guests ? kGuestArrival : h.settlers.empty() ? kFirstArrival : kNextArrival);
    const double hour = std::fmod(m_sim->clock.hoursAt(now), 24.0);
    if (now < f.nextArrival || (!f.guests && (hour < 6.5 || hour > 20.0))) return;
    f.nextArrival = -1.0;
    f.guests = std::max(f.guests - 1, 0);
    // From the end of the pier, or else from the beach: anywhere at the edge of what they know
    const Built* pier = nullptr;
    const glm::vec2 yard = flat(h.pieces[1].position);
    for (const Built& p : h.pieces)
        if (p.spec().footing == Footing::Deck && (!pier || glm::length(flat(p.position) - yard) > glm::length(flat(pier->position) - yard))) pier = &p;
    std::optional<glm::vec3> from = pier ? f.grounds->map->nearest(glm::vec3(pier->position.x, kPierDeck, pier->position.z), 2.0f) : std::nullopt;
    for (float out = 40.0f; !from && out > 3.0f; out -= 9.0f) {
        const glm::vec2 p = yard + out * glm::vec2(std::sin(h.pieces.front().yaw), std::cos(h.pieces.front().yaw));
        from = f.grounds->map->nearest({p.x, m_sim->world->height(p), p.y}, 3.0f);
    }
    if (!from) return;
    for (uint8_t i = 0; i < stories().size(); ++i) { // somebody they will have heard of?
        const Story& who = stories()[i];
        if (h.stage < who.since || (who.rescued && !m_treasures) || !who.drawn(h) || std::ranges::any_of(m_lands, [&](const Homestead& o) { return std::ranges::contains(o.settlers, static_cast<uint8_t>(i + 1), &Settler::story); })) continue;
        if (const uint8_t id = newcomer(h, *from, who.trade, static_cast<uint8_t>(i + 1))) return m_adventure.announce(EventKind::StoryCame, id);
    }
    if (const uint8_t id = newcomer(h, *from, neededTrade(h, f.workplaces))) m_adventure.announce(EventKind::SettlerCame, id);
}

HomesteadSave Homesteads::save() const {
    HomesteadSave save{m_lands, m_felled, landSave(), m_nextPiece, m_plans, m_treasures};
    if (!m_sim) return save;
    const double now = m_sim->sea->time();
    for (Homestead& h : save.lands) {
        for (Job& j : h.jobs) j.settle(now), j.rate = 0.0f;
        const auto folk = m_folk.find({h.cellX, h.cellZ});
        for (Settler& s : h.settlers) { // what they are at they will think of again; what they carry has got to the yard
            const Mind* mind = nullptr;
            if (folk != m_folk.end())
                if (const auto m = folk->second.minds.find(s.id); m != folk->second.minds.end()) mind = &m->second;
            if (s.now.load && mind && !mind->wagon) addStock(h, static_cast<uint8_t>(s.now.load - 1), std::max(mind->count, 1));
            const glm::vec3 at = s.position(now);
            s.now = {.start = now, .way = {at}};
        }
    }
    return save;
}

// --- A larger town

void Homesteads::grow(Homestead& h, Folk& f, uint8_t player) {
    const double now = m_sim->sea->time();
    layTable(h);
    h.stage = after(h.stage), h.feast = now + kFeastSeconds;
    f.guests = 3, f.nextArrival = -1.0;
    for (Settler& s : h.settlers) { // all of them leave their work for it, but nobody throws down what they carry
        s.fed = std::max(s.fed, now + kWellFedFor), s.mood = static_cast<uint8_t>(std::min(s.mood + 20, 100));
        if (const Mind& m = f.minds[s.id]; !s.leaving && !s.now.load && !m.wagon) s.now = standing(s.position(now), s.now.yaw, now, 0.5f), f.minds[s.id].done = true, f.minds[s.id].route.reset();
        moved(h, s);
    }
    m_adventure.announce(EventKind::TownGrew, static_cast<uint16_t>(h.stage), player);
    changed(h);
}
bool Homesteads::feast(int cellX, int cellZ) {
    Homestead* h = at(cellX, cellZ);
    return h && readyToGrow(*h, berthsOf(*h, *m_sim->world)) && (grow(*h, m_folk[{cellX, cellZ}], 0), true);
}
void Homesteads::stage(int cellX, int cellZ, TownStage stage) {
    if (Homestead* h = at(cellX, cellZ)) h->stage = stage, changed(*h);
}

// --- What next?

bool Homesteads::set(Homestead& h, Folk& f, Settler& s, Mind& m, Wanted w) {
    const double now = m_sim->sea->time();
    if (const auto it = m.avoid.find(w.key); w.key && it != m.avoid.end() && it->second > now) return false;
    m.next = std::move(w.errand), m.nextAbout = w.about, m.nextCount = w.count;
    m.next.pace = temperInfo(s.temper).pace * (m.next.chore == Chore::Haul ? 0.9f : 1.15f);
    auto route = std::make_shared<Route>();
    m.route = route;
    m_sim->jobs.submit([grounds = f.grounds, route, from = s.position(now), to = w.foot] {
        const auto a = grounds->map->nearest(from, 3.0f), b = grounds->map->nearest(to, 1.1f);
        if (a && b) {
            if (glm::length(*a - *b) < 0.4f) route->way = {from};
            else {
                route->way = thinned(grounds->map->route(*a, *b));
                if (!route->way.empty() && glm::length(from - route->way.front()) > 0.15f) route->way.insert(route->way.begin(), from);
            }
        }
        route->ready = true;
    });
    (void)h;
    return true;
}

std::optional<Homesteads::Wanted> Homesteads::benchWork(Homestead& h, Folk& f, Settler& s, std::initializer_list<Bench> benches) {
    for (const Workplace& w : f.workplaces) {
        if (std::ranges::find(benches, w.bench) == benches.end() || f.atWork.contains({w.piece, static_cast<uint8_t>(w.bench)})) continue;
        const Job* job = jobAt(h, w.piece, w.bench);
        if (!job || (!job->begun && !canMake(h, job->spec()))) continue;
        const auto theirs = [&](const Errand& e) { return e.chore == Chore::Craft && e.piece == w.piece && e.use == w.use + 1; };
        if (std::ranges::any_of(h.settlers, [&](const Settler& o) { return o.id != s.id && (theirs(o.now) || (f.minds[o.id].route && theirs(f.minds[o.id].next))); })) continue;
        const uint64_t key = uint64_t{w.piece} << 8 | static_cast<uint64_t>(w.bench);
        if (const auto it = f.minds[s.id].avoid.find(key); it != f.minds[s.id].avoid.end() && it->second > m_sim->sea->time()) continue;
        return Wanted{.errand = {.chore = Chore::Craft, .stay = 40.0f, .yaw = w.yaw, .at = w.stand, .use = static_cast<uint8_t>(w.use + 1), .piece = w.piece}, .foot = w.stand, .key = key};
    }
    return std::nullopt;
}

std::optional<Homesteads::Wanted> Homesteads::choreFor(Homestead& h, Folk& f, Settler& s, Mind& m, std::span<const Person> people) {
    const double now = m_sim->sea->time();
    const glm::vec3 here = s.position(now);
    const float quick = (h.first("house:schoolhouse") ? 0.85f : 1.0f) / (0.5f + 0.7f * s.diligence());
    const auto far = [&](glm::vec3 p) { return glm::length(flat(p) - flat(here)); };
    const auto shunned = [&](uint64_t key) { const auto it = m.avoid.find(key); return it != m.avoid.end() && it->second > now; };
    // Somebody else's already?
    const auto taken = [&](uint16_t piece, uint32_t about) {
        return std::ranges::any_of(h.settlers, [&](const Settler& o) {
            if (o.id == s.id) return false;
            const Mind& other = f.minds[o.id];
            return piece ? (o.now.piece == piece && now < o.now.ends()) || (other.route && other.next.piece == piece) : (other.about == about && !other.done) || (other.route && other.nextAbout == about);
        });
    };
    const auto nearPlayer = [&](glm::vec3 p) { return std::ranges::any_of(people, [&](const Person& w) { return !w.state->boat && glm::length(w.state->position - p) < kShy; }); };

    switch (s.trade) {
    case SettlerTrade::Farmer: {
        const auto beside = [&](const Built& field, Chore chore, float stay) { // on the nearer of its long sides
            const float out = field.spec().half.y + 0.30f, side = far(inSpaceOf(field, {0.0f, 0.0f, out})) < far(inSpaceOf(field, {0.0f, 0.0f, -out})) ? 1.0f : -1.0f;
            const glm::vec3 foot = inSpaceOf(field, {0.0f, 0.2f, side * out});
            return Wanted{.errand = {.chore = chore, .stay = stay * quick, .yaw = facing(foot, field.position), .piece = field.id}, .foot = foot, .key = field.id};
        };
        const Built *ripe = nullptr, *dry = nullptr, *empty = nullptr, *well = nullptr;
        const auto nearer = [&](const Built*& best, const Built& p) { if (!best || far(p.position) < far(best->position)) best = &p; };
        for (const Built& p : h.pieces) {
            if (p.spec().water) nearer(well, p);
            if (!p.spec().field || shunned(p.id) || taken(p.id, 0)) continue;
            const Plot* plot = h.plot(p.id);
            if (plot && plot->ripeAt(now) && h.stocked(itemType(plot->spec().item)) < kMostInYard - 10) nearer(ripe, p);
            else if (plot && !plot->ripeAt(now) && plot->wetAt(now) <= 0.0f) nearer(dry, p);
            else if (const auto last = h.sown.find(p.id); !plot && last != h.sown.end() && m_adventure.state().gold >= crops()[last->second].seed + 10u) nearer(empty, p);
        }
        if (ripe) return beside(*ripe, Chore::Harvest, 3.6f);
        if (empty) return beside(*empty, Chore::Sow, 3.0f);
        if (dry && m.can) return beside(*dry, Chore::Water, 1.3f);
        if (dry && well && !shunned(well->id)) {
            const float out = std::max(well->spec().half.x, well->spec().half.y) + 0.45f;
            const glm::vec3 foot = well->position + out * glm::normalize(glm::vec3(here.x - well->position.x, 0.0f, here.z - well->position.z) + glm::vec3(1e-3f, 0.0f, 0.0f));
            return Wanted{.errand = {.chore = Chore::FillCan, .stay = 1.8f, .yaw = facing(foot, well->position), .piece = well->id}, .foot = foot, .key = well->id};
        }
        return std::nullopt;
    }
    case SettlerTrade::Woodcutter:
    case SettlerTrade::Quarryman: {
        const bool wood = s.trade == SettlerTrade::Woodcutter;
        if (h.stocked(itemType(wood ? "timber" : "stone")) >= kPlentyRaw) return std::nullopt;
        const auto gone = m_sim->world->edits().felled();
        const Felled* best = nullptr;
        float least = 1e9f;
        const glm::vec2 yard = flat(h.pieces[1].position);
        for (const Felled& r : f.grounds->raw) {
            if (rawOf(r.kind) != (wood ? Raw::Timber : Raw::Stone) || r.kind == PropKind::Log || gone->contains(r.key()) || m_sim->world->height(r.at) < 0.4f) continue;
            const float d = glm::length(r.at - yard) + 0.4f * glm::length(r.at - flat(here)) + 14.0f * static_cast<float>((r.key() ^ s.seed) % 7u) / 7.0f;
            if (d >= least || shunned(uint64_t{r.key()} << 16) || taken(0, r.key())) continue;
            if (std::ranges::any_of(h.pieces, [&](const Built& p) { return glm::length(flat(p.position) - r.at) < 0.1f; })) continue; // somebody has planted that
            least = d, best = &r;
        }
        if (!best) return std::nullopt;
        const glm::vec2 way = glm::normalize(yard - best->at + glm::vec2(1e-3f, 0.0f)), stand = best->at + (wood ? 0.95f + 0.3f * best->scale : 0.7f + 1.1f * best->scale) * way;
        const glm::vec3 foot{stand.x, m_sim->world->height(stand), stand.y};
        return Wanted{.errand = {.chore = wood ? Chore::Chop : Chore::Quarry, .stay = kChopSeconds * std::ceil(1.6f * quick * static_cast<float>(blowsFor(*best))), .yaw = std::atan2(-way.x, -way.y)}, .foot = foot, .key = uint64_t{best->key()} << 16, .about = best->key()};
    }
    case SettlerTrade::Fisher: {
        if (h.stocked(itemType("fish-barrel")) >= kEnoughFish) return std::nullopt;
        std::vector<Wanted> spots;
        for (const Built& p : h.pieces) {
            if (p.spec().footing != Footing::Deck || taken(p.id, 0)) continue;
            for (const float side : {-1.0f, 1.0f}) {
                const glm::vec3 foot = inSpaceOf(p, {side * (p.spec().half.x - 0.42f), 0.0f, 0.8f}), out = inSpaceOf(p, {side * (p.spec().half.x + 1.4f), 0.0f, 0.8f});
                if (m_sim->world->height(flat(out)) > -1.6f || shunned(uint64_t{p.id} << 1 | (side > 0.0f))) continue;
                if (std::ranges::any_of(h.pieces, [&](const Built& o) { return o.id != p.id && o.spec().footing == Footing::Deck && glm::length(flat(o.position) - flat(out)) < 1.6f; })) continue;
                spots.push_back({.errand = {.chore = Chore::Fish, .stay = 75.0f * quick, .yaw = facing(foot, out), .piece = p.id}, .foot = {foot.x, kPierDeck, foot.z}, .key = uint64_t{p.id} << 1 | (side > 0.0f)});
            }
        }
        return spots.empty() ? std::nullopt : std::optional(spots[static_cast<size_t>(m_dice.rangeInt(0, static_cast<int>(spots.size()) - 1))]);
    }
    case SettlerTrade::Porter: {
        const ItemState* best = nullptr;
        const glm::vec2 yard = flat(h.pieces[1].position);
        for (const ItemState& i : m_adventure.state().items) {
            const bool wagon = i.spec().wagon;
            if (i.boat || i.holder || (wagon ? i.load.empty() || std::ranges::none_of(i.load, [](const Loaded& l) { return storable(l.type); }) : !i.spec().goods() || !storable(i.type))) continue;
            if (glm::length(flat(i.position) - yard) > kFarthest || (!wagon && h.stocked(i.type) >= kMostInYard) || std::abs(i.position.y - m_sim->world->height(flat(i.position))) > 0.6f) continue; // what stands on a pier waits for a ship
            if (homesteadNear(m_lands, *m_sim->world, flat(i.position)) != &h || shunned(uint64_t{i.id} << 40) || taken(0, i.id) || nearPlayer(i.position)) continue;
            if (!best || far(i.position) < far(best->position)) best = &i;
        }
        if (!best) return std::nullopt;
        const bool wagon = best->spec().wagon;
        const glm::vec3 to = wagon ? best->position - best->spec().wagon->ahead() * glm::vec3(std::sin(best->yaw), 0.0f, std::cos(best->yaw)) : best->position + 0.65f * glm::normalize(here - best->position + glm::vec3(1e-3f, 0.0f, 0.0f));
        const glm::vec3 foot{to.x, m_sim->world->height(flat(to)), to.z};
        return Wanted{.errand = {.chore = wagon ? Chore::TakeWagon : Chore::Fetch, .stay = 1.2f, .yaw = facing(foot, best->position)}, .foot = foot, .key = uint64_t{best->id} << 40, .about = best->id};
    }
    case SettlerTrade::Cook: {
        if (auto work = benchWork(h, f, s, {Bench::Stove, Bench::Mill})) return work;
        // Nothing has been ordered: something for everybody, then
        int meals = f.cooked ? f.portions : 0;
        for (const StockLine& l : h.stock) meals += itemTypes()[l.type].meal > 0.0f ? kPortions * l.count : 0;
        if (meals >= 2 * static_cast<int>(h.settlers.size())) return std::nullopt;
        const auto have = [&](Bench b) { return std::ranges::find(f.workplaces, b, &Workplace::bench); };
        const Recipe* best = nullptr;
        for (const Recipe& r : recipes())
            if (itemTypes()[r.product()].meal > 0.0f && have(r.bench) != f.workplaces.end() && canMake(h, r) && (!best || itemTypes()[r.product()].price < itemTypes()[best->product()].price)) best = &r;
        if (!best && h.stocked(itemType("flour-sack")) == 0)
            if (const Recipe& flour = recipes()[recipeIndex("flour")]; have(flour.bench) != f.workplaces.end() && canMake(h, flour)) best = &flour;
        if (best && order(h.cellX, h.cellZ, have(best->bench)->piece, best->id, 1)) return benchWork(h, f, s, {Bench::Stove, Bench::Mill});
        return std::nullopt;
    }
    case SettlerTrade::Herder: {
        const auto job = [&](const Built& pen, Chore chore, glm::vec3 foot, glm::vec3 to, float stay) { return Wanted{.errand = {.chore = chore, .stay = stay * quick, .yaw = facing(foot, to), .piece = pen.id}, .foot = foot, .key = pen.id}; };
        for (const Built& pen : h.pieces) {
            const PenType* type = penOf(pen);
            if (!type || shunned(pen.id) || taken(pen.id, 0)) continue;
            if (std::ranges::any_of(h.beasts, [&](const Beast& b) { return b.pen == pen.id && b.ripeAt(now) && h.stocked(itemType(b.spec().item)) < kMostInYard - 20; })) return job(pen, Chore::Tend, inPen(pen, type->inside), pen.position, 4.5f);
            if (hungry(h, pen.id, now, 0.3f) && feedFor(h, *type)) {
                const Built& yard = h.pieces[1];
                glm::vec3 front = inSpaceOf(yard, {std::clamp(turned(here - yard.position, -yard.yaw).x, -2.7f, 2.7f), 0.0f, yard.spec().half.y + 0.45f});
                front.y = m_sim->world->height(flat(front));
                return job(pen, Chore::TakeFeed, front, yard.position, 1.6f);
            }
        }
        return std::nullopt;
    }
    case SettlerTrade::Crafter: return benchWork(h, f, s, {Bench::Saw, Bench::Anvil, Bench::Loom});
    default: return std::nullopt;
    }
}

std::optional<Homesteads::Wanted> Homesteads::pastime(Homestead& h, Folk& f, Settler& s, Mind&) {
    const double now = m_sim->sea->time();
    const glm::vec3 here = s.position(now);
    static const uint16_t bench = buildableIndex("bench"), fire = buildableIndex("campfire");
    static const std::array<uint8_t, 2> seats{useOf(PropKind::TownBench, 0), useOf(PropKind::TownBench, 1)};
    const auto busy = [&](glm::vec3 at) { return std::ranges::any_of(h.settlers, [&](const Settler& o) { const Mind& m = f.minds[o.id]; return o.id != s.id && ((o.now.use && glm::length(o.now.at - at) < 0.6f) || (m.route && m.next.use && glm::length(m.next.at - at) < 0.6f)); }); };
    if (m_dice.chance(0.35f)) // a word with somebody who has time as well
        for (Settler& o : h.settlers)
            if (o.id != s.id && !o.now.use && (o.now.chore == Chore::Stroll || o.now.chore == Chore::Chat || o.now.chore == Chore::Idle) && o.there(now) && o.now.ends() - now > 9.0) {
                const glm::vec3 there = o.position(now);
                const glm::vec3 foot = there + 1.15f * glm::normalize(glm::vec3(here.x - there.x, 0.0f, here.z - there.z) + glm::vec3(1e-3f, 0.0f, 0.0f));
                return Wanted{.errand = {.chore = Chore::Chat, .stay = m_dice.range(9.0f, 18.0f), .yaw = facing(foot, there)}, .foot = foot, .key = 1, .about = o.id};
            }
    std::vector<Wanted> all;
    for (const Built& p : h.pieces) {
        const Buildable& b = p.spec();
        const float d = glm::length(flat(p.position) - flat(here));
        if (d > 60.0f) continue;
        const glm::vec3 ground{p.position.x, b.footing == Footing::Deck || b.footing == Footing::Level ? p.position.y : floorAt(h, *m_sim->world, flat(p.position)), p.position.z};
        if (p.kind == bench)
            for (const uint8_t use : seats) {
                const FurnitureUse& u = uses()[use];
                const glm::vec3 at = ground + turned(u.at, p.yaw);
                if (!busy(at)) all.push_back({.errand = {.chore = Chore::Sit, .stay = m_dice.range(25.0f, 60.0f), .yaw = p.yaw + u.yaw, .at = at, .use = static_cast<uint8_t>(use + 1), .piece = p.id}, .foot = ground + turned({u.at.x, 0.0f, 0.7f}, p.yaw), .key = p.id});
            }
        else if (p.kind == fire) {
            const uint8_t use = useOf(PropKind::Campfire);
            const float a = m_dice.range(0.0f, glm::two_pi<float>());
            const glm::vec3 at = ground + turned(uses()[use].at, a);
            if (!busy(at)) all.push_back({.errand = {.chore = Chore::Warm, .stay = m_dice.range(15.0f, 35.0f), .yaw = a + uses()[use].yaw, .at = at, .use = static_cast<uint8_t>(use + 1), .piece = p.id}, .foot = at, .key = p.id});
        } else if ((b.group == BuildGroup::Garden || b.group == BuildGroup::Harbour) && !b.plan && b.footing != Footing::Deck) {
            const glm::vec3 to = p.position + (std::max(b.half.x, b.half.y) + 0.9f) * glm::normalize(glm::vec3(here.x - p.position.x, 0.0f, here.z - p.position.z) + glm::vec3(1e-3f, 0.0f, 0.0f));
            const glm::vec3 foot{to.x, m_sim->world->height(flat(to)), to.z};
            all.push_back({.errand = {.chore = Chore::Stroll, .stay = m_dice.range(8.0f, 22.0f), .yaw = facing(foot, p.position), .piece = p.id}, .foot = foot, .key = p.id});
        } else if (b.footing == Footing::Deck && p.id % 5u == 0) all.push_back({.errand = {.chore = Chore::Stroll, .stay = m_dice.range(10.0f, 25.0f), .yaw = p.yaw, .piece = p.id}, .foot = {p.position.x, kPierDeck, p.position.z}, .key = p.id});
    }
    if (all.empty() || m_dice.chance(0.2f)) { // just somewhere
        const float a = m_dice.range(0.0f, glm::two_pi<float>()), out = m_dice.range(4.0f, 16.0f);
        const glm::vec2 p = flat(h.pieces.front().position) + out * glm::vec2(std::sin(a), std::cos(a));
        return Wanted{.errand = {.chore = Chore::Stroll, .stay = m_dice.range(8.0f, 20.0f), .yaw = a}, .foot = {p.x, m_sim->world->height(p), p.y}, .key = 0};
    }
    return all[static_cast<size_t>(m_dice.rangeInt(0, static_cast<int>(all.size()) - 1))];
}

// In the evening, at the bandstand: a few of them play, the others dance in front of it
std::optional<Homesteads::Wanted> Homesteads::dance(const Homestead& h, const Folk& f, const Settler& s) {
    static const uint16_t kind = buildableIndex("bandstand");
    const double now = m_sim->sea->time(), hour = std::fmod(m_sim->clock.hoursAt(now), 24.0);
    const Built* stage = nullptr;
    for (const Built& p : h.pieces)
        if (p.kind == kind && (!stage || glm::length(p.position - s.position(now)) < glm::length(stage->position - s.position(now)))) stage = &p;
    const bool feast = feasting(h, now), ground = feast && !stage; // without a bandstand they play around the fire, or by the yard
    if (ground) {
        stage = h.first("campfire");
        if (!stage) stage = &h.pieces[2];
    }
    if (!stage || (!feast && (hour < kDanceFrom || hour > kDanceUntil || m_sim->sea->weather(flat(stage->position)).x > 0.5f))) return std::nullopt;
    if (const auto m = f.minds.find(s.id); m != f.minds.end())
        if (const auto it = m->second.avoid.find(stage->id); it != m->second.avoid.end() && it->second > now) return std::nullopt;
    const float left = feast ? static_cast<float>(h.feast - now) : m_sim->clock.paused ? 120.0f : static_cast<float>((kDanceUntil - hour) * m_sim->clock.secondsPerHour());
    const size_t band = std::min<size_t>((h.settlers.size() + 1) / 2, 3);
    std::array<bool, 4> taken{};
    size_t play = 0;
    for (const Settler& o : h.settlers)
        if (const auto m = f.minds.find(o.id); o.id != s.id) {
            const Errand& e = m != f.minds.end() && m->second.route ? m->second.next : o.now;
            if (e.chore == Chore::Perform && instrumentOf(e.load) >= 0) ++play, taken[static_cast<size_t>(instrumentOf(e.load))] = true;
        }
    if (play < band && left > 20.0f) {
        size_t with = s.seed % taken.size();
        while (taken[with]) with = (with + 1) % taken.size();
        constexpr std::array<glm::vec2, 4> kPlaces{{{-0.95f, 0.2f}, {0.0f, -0.7f}, {0.95f, 0.2f}, {0.0f, 0.5f}}};
        const glm::vec2 at = kPlaces[with];
        if (ground) { // close round it, in a half circle
            glm::vec3 foot = inSpaceOf(*stage, {1.8f * std::sin(1.9f * at.x), 0.0f, -1.8f * std::cos(1.9f * at.x) - at.y});
            foot.y = m_sim->world->height(flat(foot));
            return Wanted{.errand = {.chore = Chore::Perform, .stay = left, .yaw = facing(stage->position, foot) + glm::pi<float>(), .load = static_cast<uint8_t>(itemType(std::string(instruments()[with].id)) + 1), .piece = stage->id}, .foot = foot, .key = stage->id};
        }
        return Wanted{.errand = {.chore = Chore::Perform, .stay = left, .yaw = stage->yaw + 0.5f * at.x, .load = static_cast<uint8_t>(itemType(std::string(instruments()[with].id)) + 1), .piece = stage->id}, .foot = inSpaceOf(*stage, {at.x, kStageFloor, at.y}), .key = stage->id};
    }
    if (!play || m_dice.chance(0.15f)) return std::nullopt;
    const float a = (ground ? 4.6f : 2.2f) * (static_cast<float>(s.id % 8u) / 7.0f - 0.5f) + m_dice.range(-0.1f, 0.1f), out = s.id % 3 == 0 ? 3.5f : s.id % 3 == 1 ? 4.6f : 5.7f;
    glm::vec3 foot = inSpaceOf(*stage, {out * std::sin(a), 0.0f, out * std::cos(a)});
    foot.y = m_sim->world->height(flat(foot));
    return Wanted{.errand = {.chore = Chore::Revel, .stay = std::min(m_dice.range(30.0f, 70.0f), std::max(left, 2.0f)), .yaw = facing(foot, stage->position), .piece = stage->id}, .foot = foot, .key = stage->id};
}

std::optional<Homesteads::Wanted> Homesteads::errandFor(Homestead& h, Folk& f, Settler& s, Mind& m, std::span<const Person> people) {
    const double now = m_sim->sea->time(), hour = std::fmod(m_sim->clock.hoursAt(now), 24.0);
    const glm::vec3 here = s.position(now);
    const Built& yard = h.pieces[1];
    const float side = std::clamp(turned(here - yard.position, -yard.yaw).x, -2.7f, 2.7f);
    glm::vec3 front = inSpaceOf(yard, {side, 0.0f, yard.spec().half.y + 0.45f});
    front.y = m_sim->world->height(flat(front));
    if (s.now.load && itemTypes()[s.now.load - 1u].instrument) s.now.load = 0; // their own, and back in the pocket
    if (m.wagon) {
        glm::vec3 to = inSpaceOf(yard, {side, 0.0f, yard.spec().half.y + 2.6f});
        to.y = m_sim->world->height(flat(to));
        return Wanted{.errand = {.chore = Chore::Haul, .stay = 2.5f, .yaw = yard.yaw + glm::pi<float>(), .load = s.now.load}, .foot = to, .about = m.wagon};
    }
    if (s.now.load && s.trade == SettlerTrade::Herder && !s.leaving) // that is for the animals
        for (const Built& pen : h.pieces) {
            const PenType* type = penOf(pen);
            if (!type || !hungry(h, pen.id, now) || std::ranges::find(type->eats, itemTypes()[s.now.load - 1u].id) == type->eats.end()) continue;
            if (const auto it = m.avoid.find(pen.id); it != m.avoid.end() && it->second > now) continue;
            const glm::vec3 foot = inPen(pen, {type->trough.x, 0.0f, type->half.y + 0.45f});
            return Wanted{.errand = {.chore = Chore::Feed, .stay = 3.0f, .yaw = facing(foot, inPen(pen, type->trough)), .load = s.now.load, .piece = pen.id}, .foot = foot, .key = pen.id, .count = m.count};
        }
    if (s.now.load) return Wanted{.errand = {.chore = Chore::Carry, .stay = 0.8f, .yaw = yard.yaw + glm::pi<float>(), .load = s.now.load}, .foot = front, .count = m.count};
    if (s.leaving) {
        const Built* pier = nullptr;
        for (const Built& p : h.pieces)
            if (p.spec().footing == Footing::Deck && (!pier || glm::length(flat(p.position) - flat(yard.position)) > glm::length(flat(pier->position) - flat(yard.position)))) pier = &p;
        return Wanted{.errand = {.chore = Chore::Leave, .stay = 4.0f, .yaw = yard.yaw + glm::pi<float>()}, .foot = pier ? glm::vec3(pier->position.x, kPierDeck, pier->position.z) : front};
    }
    if (feasting(h, now))
        if (auto party = dance(h, f, s)) return party;
    if (!awake(s, hour)) {
        const auto bed = std::ranges::find_if(f.beds, [&](const SettlerBed& b) { return b.piece == s.home && b.number == s.bed; });
        if (s.home && bed != f.beds.end()) {
            const double until = std::fmod(6.0 + 0.13 * static_cast<double>(s.seed % 11u) - hour + 24.0, 24.0) * m_sim->clock.secondsPerHour();
            return Wanted{.errand = {.chore = Chore::Sleep, .stay = m_sim->clock.paused ? 60.0f : static_cast<float>(std::max(until, 4.0)), .yaw = bed->yaw, .at = bed->at, .use = static_cast<uint8_t>(bed->use + 1), .piece = bed->piece}, .foot = bed->side, .key = bed->piece};
        }
        return pastime(h, f, s, m); // nobody can sleep on their feet
    }
    if (now > s.fed) {
        const bool food = f.portions > 0 || std::ranges::any_of(h.stock, [](const StockLine& l) { return l.count > 0 && (itemTypes()[l.type].food || itemTypes()[l.type].meal > 0.0f); });
        if (food) return Wanted{.errand = {.chore = Chore::Eat, .stay = 7.0f, .yaw = yard.yaw + glm::pi<float>()}, .foot = front, .key = 2};
    }
    if (auto evening = dance(h, f, s)) return evening;
    if (s.trade != SettlerTrade::Rest && atWork(s, hour) && (m.tired < 4 || !m_dice.chance(0.4f))) {
        if (auto chore = choreFor(h, f, s, m, people)) return m.tired = static_cast<uint8_t>(std::min(m.tired + 1, 100)), chore;
    }
    m.tired = 0;
    return pastime(h, f, s, m);
}

// --- What comes of it

void Homesteads::finish(Homestead& h, Folk& f, Settler& s, Mind& m) {
    const double now = m_sim->sea->time();
    const Errand e = s.now;
    const auto carry = [&](std::string_view item, int count) { // from now on, to the yard
        s.now = standing(s.position(now), e.yaw, now, 0.0f);
        s.now.load = static_cast<uint8_t>(itemType(std::string(item)) + 1), m.count = count;
        moved(h, s);
    };
    switch (e.chore) {
    case Chore::Harvest: {
        const auto plot = std::ranges::find(h.plots, e.piece, &Plot::piece);
        const Built* field = h.find(e.piece);
        if (!field || plot == h.plots.end() || !plot->ripeAt(now)) return;
        const CropType& crop = plot->spec();
        const uint8_t type = itemType(crop.item);
        const bool cart = cartFor(h, *field);
        h.sown[e.piece] = plot->crop;
        plot->settle(now);
        if (crop.stays()) plot->grown = crop.again * crop.seconds;
        else h.plots.erase(plot);
        if (cart) addStock(h, type, std::min(crop.yield, kMostInYard - h.stocked(type)));
        else carry(crop.item, crop.yield);
        return changed(h);
    }
    case Chore::Sow: {
        const auto last = h.sown.find(e.piece);
        if (last == h.sown.end() || h.plot(e.piece) || !h.find(e.piece) || !m_adventure.pay(crops()[last->second].seed)) return;
        h.plots.push_back({.piece = e.piece, .crop = last->second, .since = now});
        return changed(h);
    }
    case Chore::FillCan: m.can = kCanful; return;
    case Chore::Water: {
        const auto plot = std::ranges::find(h.plots, e.piece, &Plot::piece);
        if (plot == h.plots.end() || !m.can) return;
        --m.can;
        plot->settle(now), plot->wet = kWetSeconds;
        return changed(h);
    }
    case Chore::TakeFeed: {
        const Built* pen = h.find(e.piece);
        const auto food = pen && penOf(*pen) ? feedFor(h, *penOf(*pen)) : std::nullopt;
        if (!food) return;
        addStock(h, *food, -1);
        carry(itemTypes()[*food].id, 1);
        return changed(h);
    }
    case Chore::Feed:
        s.now.load = 0, m.count = 0;
        moved(h, s);
        feed(h, e.piece);
        return changed(h);
    case Chore::Tend: { // all that give the same: more than that nobody can carry
        const Built* pen = h.find(e.piece);
        std::string item;
        int count = 0;
        const std::vector<Beast> all = h.beasts;
        for (const Beast& b : all)
            if (pen && b.pen == e.piece && b.ripeAt(now) && (item.empty() || b.spec().item == item)) item = b.spec().item, count += produceOf(h, b.id).second;
        if (!count) return;
        if (cartFor(h, *pen)) addStock(h, itemType(item), std::min(count, kMostInYard - h.stocked(itemType(item))));
        else carry(item, count);
        return changed(h);
    }
    case Chore::Chop:
    case Chore::Quarry: {
        const auto raw = std::ranges::find(f.grounds->raw, m.about, [](const Felled& r) { return r.key(); });
        if (raw == f.grounds->raw.end() || m_sim->world->edits().felled()->contains(m.about)) return;
        const Felled what = *raw;
        fell(what, false); // they plant another one, and know where there are more rocks
        const bool stone = e.chore == Chore::Quarry;
        if (stone && m_dice.chance(what.kind == PropKind::Basalt ? 0.45f : 0.15f)) addStock(h, itemType("iron"), 1), changed(h);
        return carry(stone ? "stone" : "timber", yieldOf(what));
    }
    case Chore::Fish: return carry("fish-barrel", 1);
    case Chore::Fetch: {
        const auto& items = m_adventure.state().items;
        const auto it = std::ranges::find(items, static_cast<uint16_t>(m.about), &ItemState::id);
        if (it == items.end() || it->holder || it->boat || !storable(it->type) || glm::length(flat(it->position) - flat(s.position(now))) > 2.0f) return;
        const std::string item = it->spec().id;
        if (m_adventure.clearAway(it->id)) carry(item, 1);
        return;
    }
    case Chore::Carry: {
        const auto type = static_cast<uint8_t>(e.load - 1);
        addStock(h, type, std::min(std::max(m.count, 1), kMostInYard - h.stocked(type)));
        s.now.load = 0, m.count = 0;
        moved(h, s);
        return changed(h);
    }
    case Chore::TakeWagon: {
        const auto& items = m_adventure.state().items;
        const auto it = std::ranges::find(items, static_cast<uint16_t>(m.about), &ItemState::id);
        if (it == items.end() || it->boat || !it->spec().wagon || it->holder || glm::length(flat(it->position) - flat(s.position(now))) > 3.0f) return;
        const auto load = static_cast<uint8_t>(it->type + 1);
        if (!m_adventure.grip(it->id, s.id)) return;
        m.wagon = static_cast<uint16_t>(m.about);
        s.now = standing(s.position(now), e.yaw, now, 0.0f), s.now.load = load;
        return moved(h, s);
    }
    case Chore::Haul:
        if (m_adventure.unloadWagon(s.id, [&](const Loaded& l) { return storable(l.type) && h.stocked(l.type) < kMostInYard && (addStock(h, l.type, 1), true); })) changed(h);
        m_adventure.grip(m.wagon, 0);
        m.wagon = 0, s.now.load = 0;
        return moved(h, s);
    case Chore::Eat: {
        if (f.portions == 0) {
            const StockLine* best = nullptr; // a proper meal before anything raw, and of these the cheapest
            const auto rank = [](const StockLine& l) { return (itemTypes()[l.type].meal > 0.0f ? 0 : 1000) + itemTypes()[l.type].price; };
            for (const StockLine& l : h.stock)
                if (l.count > 0 && (itemTypes()[l.type].food || itemTypes()[l.type].meal > 0.0f) && (!best || rank(l) < rank(*best))) best = &l;
            if (!best) return;
            f.portions = blessed(h, "cook") ? kPortions + 2 : kPortions, f.cooked = itemTypes()[best->type].meal > 0.0f;
            addStock(h, best->type, -1);
            changed(h);
        }
        --f.portions;
        s.fed = now + (f.cooked ? kWellFedFor : kFedFor);
        s.mood = static_cast<uint8_t>(std::min(s.mood + (f.cooked ? 10 : 3), 100));
        return moved(h, s);
    }
    default: return;
    }
}

void Homesteads::live(Homestead& h, Folk& f, Settler& s, std::span<const Person> people) {
    const double now = m_sim->sea->time();
    Mind& m = f.minds[s.id];
    if (m.route) {
        if (!m.route->ready) return;
        const auto route = std::exchange(m.route, nullptr);
        if (route->way.empty()) { // no way there
            uint64_t key = m.next.piece;
            if (m.next.chore == Chore::Chop || m.next.chore == Chore::Quarry) key = uint64_t{m.nextAbout} << 16;
            else if (m.next.chore == Chore::Fetch || m.next.chore == Chore::TakeWagon) key = uint64_t{m.nextAbout} << 40;
            else if (m.next.chore == Chore::Fish) key = uint64_t{m.next.piece} << 1, m.avoid[key | 1] = now + 120.0;
            else if (m.next.chore == Chore::Craft) key = uint64_t{m.next.piece} << 8 | static_cast<uint64_t>(benchFor(uses()[m.next.use - 1u]).value_or(Bench::Stove));
            m.avoid[key] = now + 120.0;
            std::erase_if(m.avoid, [&](const auto& a) { return a.second < now; });
            if (m.next.chore == Chore::Carry || m.next.chore == Chore::Haul || m.next.chore == Chore::Leave) m.next.way = {s.position(now)}; // it has to be done all the same
            else {
                glm::vec3 at = s.position(now);
                // Walled in? Then somebody helps them out
                if (!f.grounds->map->nearest(at, 2.5f))
                    if (const auto out = f.grounds->map->nearest(inSpaceOf(h.pieces[1], {0.0f, 0.0f, h.pieces[1].spec().half.y + 1.2f}), 4.0f)) at = *out;
                s.now = standing(at, s.now.yaw, now, m_dice.range(1.0f, 3.0f)), m.done = true;
                return moved(h, s);
            }
        } else m.next.way = std::move(route->way);
        s.now = std::move(m.next), m.next = {};
        s.now.start = now, m.about = m.nextAbout, m.count = std::max(m.nextCount, m.count), m.done = false;
        if (s.now.chore == Chore::Chat && now + static_cast<double>(s.now.length() / s.now.pace) > 0.0) // the other one turns round
            for (Settler& o : h.settlers)
                if (o.id == m.about && !o.now.use && !o.now.load && o.there(now) && !choreInfo(o.now.chore).work) {
                    const glm::vec3 at = o.position(now);
                    o.now = {.chore = Chore::Chat, .start = now, .way = {at}, .stay = static_cast<float>(s.now.ends() - now), .yaw = facing(at, s.now.way.back())};
                    f.minds[o.id].route.reset(), f.minds[o.id].done = true;
                    moved(h, o);
                }
        return moved(h, s);
    }
    // Something about it has changed?
    const double hour = std::fmod(m_sim->clock.hoursAt(now), 24.0);
    bool over = now >= s.now.ends();
    if (!over && s.now.chore == Chore::Sleep && (awake(s, hour) || feasting(h, now))) over = m.done = true;
    if (!over && s.now.piece && !h.find(s.now.piece)) over = m.done = true;
    if (!over && s.now.chore == Chore::Craft && s.there(now)) {
        const auto w = std::ranges::find_if(f.workplaces, [&](const Workplace& o) { return o.piece == s.now.piece && o.use + 1 == s.now.use; });
        const Job* job = w == f.workplaces.end() ? nullptr : jobAt(h, w->piece, w->bench);
        if (!job || (!job->begun && !canMake(h, job->spec())) || f.atWork.contains({w->piece, static_cast<uint8_t>(w->bench)}) || glm::length(w->stand - s.now.at) > 0.1f) over = m.done = true;
    }
    if (!over) return;
    if (!m.done) {
        m.done = true;
        finish(h, f, s, m);
    }
    if (s.now.chore == Chore::Leave) return; // stepPeople() sees them off
    if (auto next = errandFor(h, f, s, m, people)) set(h, f, s, m, std::move(*next));
}

std::span<const Homesteads::Person> Homesteads::pushers() {
    m_pushing.clear(), m_pushers.clear();
    if (!m_sim) return {};
    const double now = m_sim->sea->time();
    m_pushing.reserve(kSettlerIds);
    for (const Homestead& h : m_lands)
        if (const auto f = m_folk.find({h.cellX, h.cellZ}); f != m_folk.end())
            for (const Settler& s : h.settlers)
                if (const auto m = f->second.minds.find(s.id); m != f->second.minds.end() && m->second.wagon) m_pushing.push_back(bodyOf(s, now).state), m_pushers.push_back({s.id, &m_pushing.back()});
    return m_pushers;
}

void Homesteads::stepPeople(std::span<const Person> people, float dt) {
    m_sincePeople += dt;
    if (m_sincePeople < kLook) return;
    m_sincePeople = 0.0f;
    const double now = m_sim->sea->time();
    for (Homestead& h : m_lands) {
        if (h.pieces.size() < 3) continue;
        Folk& f = m_folk[{h.cellX, h.cellZ}];
        chart(h, f);
        stepJobs(h, f, people);
        if (!f.grounds) continue;
        receive(h, f);
        // How they feel about it all: a little closer to what it should be, now and then
        const auto pretty = static_cast<int>(std::ranges::count_if(h.pieces, [](const Built& p) { return p.spec().group == BuildGroup::Garden || p.spec().group == BuildGroup::Lights; })) + static_cast<int>(h.beasts.size());
        for (Settler& s : h.settlers)
            if (m_dice.chance(kLook / 24.0f)) {
                const int want = std::clamp(48 + (now < s.fed ? 14 : -34) + (s.home ? 8 : -16) + std::min(pretty, 16) + wishesMood(h) + (s.fed - now > kFedFor ? 12 : 0) + (s.now.chore == Chore::Revel || s.now.chore == Chore::Perform || musicNear(m_adventure.music(), s.position(now)) ? 14 : 0), 0, 100);
                const int next = s.mood + std::clamp(want - s.mood, -3, 3);
                if (next / 10 != s.mood / 10) s.mood = static_cast<uint8_t>(next), moved(h, s);
                else s.mood = static_cast<uint8_t>(next);
            }
        for (Beast& b : h.beasts) // they come to the fence for it
            if (const Built* pen = b.love < kTunesPlease ? h.find(b.pen) : nullptr; pen && musicNear(m_adventure.music(), pen->position) && m_dice.chance(kLook / 15.0f)) b.settle(now), ++b.love, changed(h);
        for (size_t i = 0; i < h.settlers.size(); ++i) live(h, f, h.settlers[i], people);
        if (std::erase_if(h.settlers, [&](const Settler& s) { return s.now.chore == Chore::Leave && now >= s.now.ends(); })) changed(h);
        std::erase_if(f.minds, [&](const auto& m) { return !h.settler(m.first); });
    }
}

} // namespace ocean
