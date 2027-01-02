#include "engine/homestead/Town.hpp"

#include "engine/homestead/Berths.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>
#include <set>

namespace ocean {

namespace {
bool edible(const ItemType& t) { return t.food || t.meal > 0.0f; }
bool has(const Homestead& h, std::string_view buildable) { return h.first(buildable) != nullptr; }
int kinds(const Homestead& h, bool (*of)(const ItemType&)) { // in the yard
    return static_cast<int>(std::ranges::count_if(h.stock, [&](const StockLine& l) { return l.count > 0 && of(itemTypes()[l.type]); }));
}
std::string capital(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
} // namespace

const StageInfo& stageInfo(TownStage stage) {
    using G = GoalKind;
    static const std::array<StageInfo, static_cast<size_t>(TownStage::Count)> all{{
        {.id = "camp", .name = "Camp", .about = "A roof, a fire, and everything still to do.", .room = 5},
        {.id = "hamlet", .name = "Hamlet", .about = "Smoke from more than one chimney.", .room = 9,
         .asks = {{G::People, 3}, {G::Water}, {G::Food, 6}}},
        {.id = "village", .name = "Village", .about = "Bread in the morning, and ships at the pier.", .room = 14,
         .asks = {{G::People, 6}, {G::Mood, 50}, {G::Berths}, {G::Goods, 3, "bread-basket"}, {G::Food, 6}}},
        {.id = "harbour-town", .name = "Harbour town", .about = "People have heard of it, two islands away.", .room = 20,
         .asks = {{G::People, 10}, {G::Mood, 58}, {G::Building, 1, "house:tavern"}, {G::Building, 1, "bandstand"}, {G::Meals, 2}, {G::Goods, 3, "bread-basket"}, {G::Goods, 2, "clothes-crate"}, {G::Earned, 300}}},
        {.id = "port", .name = "Port", .about = "On every chart, and in every song.", .room = kMostSettlers,
         .asks = {{G::People, 16}, {G::Mood, 65}, {G::Berths, 2}, {G::Building, 1, "lighthouse"}, {G::Meals, 4}, {G::Goods, 4, "honey-cakes"}, {G::Goods, 4, "pie-tray"}, {G::Goods, 4, "clothes-crate"}, {G::Earned, 2000}}},
    }};
    return all[std::min(static_cast<size_t>(stage), all.size() - 1)];
}

std::vector<Goal> goalsFor(const Homestead& h, TownStage stage, size_t berths) {
    std::vector<Goal> all;
    if (stage >= TownStage::Count) return all;
    for (const Ask& a : stageInfo(stage).asks) {
        Goal g{.want = a.count};
        switch (a.kind) {
        case GoalKind::People:
            g.text = std::format("{} villagers", a.count), g.hint = "They come when there is a bed for them";
            g.have = static_cast<int>(std::ranges::count(h.settlers, false, &Settler::leaving));
            break;
        case GoalKind::Mood:
            g.text = a.count >= 60 ? "Everybody is happy" : "People like it here", g.hint = "Good food, flowers, and what they wish for";
            g.have = h.settlers.empty() ? 0 : std::accumulate(h.settlers.begin(), h.settlers.end(), 0, [](int sum, const Settler& s) { return sum + s.mood; }) / static_cast<int>(h.settlers.size());
            break;
        case GoalKind::Water:
            g.text = "Water to drink", g.hint = "A well or a rain barrel";
            g.have = std::ranges::any_of(h.pieces, [](const Built& p) { return p.spec().water; });
            break;
        case GoalKind::Berths:
            g.text = a.count == 1 ? "A place for a ship" : std::format("Places for {} ships", a.count), g.hint = "A pier out into deep water";
            g.have = static_cast<int>(berths);
            break;
        case GoalKind::Food:
            g.text = std::format("{} crates of food", a.count), g.hint = "Anything from the fields, or the sea", g.used = true;
            for (const StockLine& l : h.stock)
                if (itemTypes()[l.type].food) g.have += l.count;
            break;
        case GoalKind::Meals:
            g.text = std::format("{} different meals in the yard", a.count), g.hint = "A cook makes them at a stove";
            g.have = kinds(h, [](const ItemType& t) { return t.meal > 0.0f; });
            break;
        case GoalKind::Goods: {
            const uint8_t type = itemType(std::string(a.what));
            g.text = capital(itemTypes()[type].name), g.used = true;
            const auto made = std::ranges::find(recipes(), a.what, &Recipe::gives);
            g.hint = made != recipes().end() ? std::format("Made at the {}", benchInfo(made->bench).name) : "Traders bring it";
            g.have = h.stocked(type);
            break;
        }
        case GoalKind::Building:
            if (const uint16_t kind = buildableIndex(a.what); kind != kNoBuildable) g.text = "A " + buildables()[kind].name;
            g.hint = "From the plans in the main building", g.have = has(h, a.what);
            break;
        case GoalKind::Earned:
            g.text = std::format("{} gold from trading ships", a.count), g.hint = "Let them buy what is over, on the page beside this";
            g.have = static_cast<int>(std::min<uint32_t>(h.earned, 1'000'000));
            break;
        }
        all.push_back(std::move(g));
    }
    return all;
}

bool readyToGrow(const Homestead& h, size_t berths) {
    const TownStage next = after(h.stage);
    return next < TownStage::Count && std::ranges::all_of(goalsFor(h, next, berths), &Goal::met);
}

void layTable(Homestead& h) {
    const TownStage next = after(h.stage);
    if (next >= TownStage::Count) return;
    for (const Ask& a : stageInfo(next).asks)
        if (a.kind == GoalKind::Goods) addStock(h, itemType(std::string(a.what)), -a.count);
        else if (a.kind == GoalKind::Food)
            for (int left = a.count; left > 0; --left) { // of what there is most
                const StockLine* most = nullptr;
                for (const StockLine& l : h.stock)
                    if (l.count > 0 && itemTypes()[l.type].food && (!most || l.count > most->count)) most = &l;
                if (!most) break;
                addStock(h, most->type, -1);
            }
}

TownStage earnedStage(const Homestead& h, size_t berths) {
    TownStage s = TownStage::Camp;
    for (TownStage next = after(s); next < TownStage::Count; next = after(next)) {
        const auto& asks = stageInfo(next).asks;
        const std::vector<Goal> goals = goalsFor(h, next, berths);
        for (size_t i = 0; i < asks.size(); ++i)
            if (const GoalKind k = asks[i].kind; !goals[i].met() && k != GoalKind::Food && k != GoalKind::Goods && k != GoalKind::Meals && k != GoalKind::Mood) return s;
        s = next;
    }
    return s;
}

size_t berthsOf(const Homestead& h, const WorldGenerator& world) {
    const auto island = world.islandInCell(h.cellX, h.cellZ);
    const auto layout = island ? world.edits().built(island->id()) : nullptr;
    return layout ? static_cast<size_t>(std::ranges::count_if(layout->berths, [](const Berth& b) { return sizeOf(b) != BerthSize::Small; })) : 0; // ships of trade are larger than a sloop
}

bool opened(const Homestead& h, const Buildable& b) { return h.freely || (h.stage >= b.stage && planKnown(h, b)); }
std::vector<const Buildable*> newAt(TownStage stage) {
    std::vector<const Buildable*> all;
    for (const Buildable& b : buildables())
        if (b.stage == stage && stage != TownStage::Camp && !b.plan && b.rare < 0) all.push_back(&b);
    return all;
}

std::span<const WishInfo> wishes() {
    static constexpr std::array<WishInfo, 5> all{{
        {"Something else for a change", "Two kinds of food or meals in the yard", "The same again for supper? I dream of something else on my plate.", TownStage::Hamlet,
         [](const Homestead& h) { return kinds(h, edible) >= 2; }},
        {"Warm clothes", "A crate in the yard for every eight", "My coat has more holes than cloth. A crate of warm clothes would do for many of us.", TownStage::Village,
         [](const Homestead& h) { return static_cast<size_t>(h.stocked(itemType("clothes-crate"))) * 8 >= h.settlers.size(); }},
        {"Music in the evening", "A bandstand", "I have a fiddle, and nowhere to play it. If only there were a bandstand!", TownStage::Village,
         [](const Homestead& h) { return has(h, "bandstand"); }},
        {"Somewhere to sit together", "A tavern", "After a day's work one should be able to sit down in a tavern.", TownStage::Village,
         [](const Homestead& h) { return has(h, "house:tavern"); }},
        {"A school", "For large and small: everybody works quicker", "I never learned to read. There ought to be a school here!", TownStage::Harbour,
         [](const Homestead& h) { return has(h, "house:schoolhouse"); }},
    }};
    return all;
}
int wishesMood(const Homestead& h) {
    int sum = 0;
    for (const WishInfo& w : wishes())
        if (h.stage >= w.since) sum += w.granted(h) ? 5 : -5;
    return sum + (blessed(h, "fiddler") ? 8 : 0) + (workDone(h, "cathedral") ? 10 : 0);
}
const WishInfo* missing(const Homestead& h, uint32_t dice) {
    std::vector<const WishInfo*> all;
    for (const WishInfo& w : wishes())
        if (h.stage >= w.since && !w.granted(h)) all.push_back(&w);
    return all.empty() ? nullptr : all[dice % all.size()];
}

// --- Fame

Fame fameOf(const Homestead& h) {
    Fame f;
    for (const Sold& s : h.sold)
        if (s.count > f.sold) f = {.type = s.type, .sold = s.count};
    if (h.stage >= TownStage::Village) f.level = static_cast<int>(std::ranges::count_if(kFameFrom, [&](int from) { return f.sold >= from; }));
    return f;
}
uint16_t paysHere(const Homestead& h, uint8_t type) { // never as much as they ask for it
    const Fame f = fameOf(h);
    return f.level && f.type == type ? static_cast<uint16_t>(std::lround(static_cast<float>(traderPays(type)) * (1.0f + 0.1f * static_cast<float>(f.level)))) : traderPays(type);
}

// --- People with a story

const std::vector<Story>& stories() {
    using T = SettlerTrade;
    using S = TownStage;
    static const std::vector<Story> all{
        {.id = "cook", .name = "Bastian", .title = "the cook", .trade = T::Cook, .temper = Temper::Glutton, .since = S::Hamlet,
         .drawn = [](const Homestead& h) { return has(h, "house:bakery"); }, .rescued = false,
         .asks = "I cooked for an admiral once! Bring me honey and eggs, and I'll show you what I can do.", .wants = {{"honey-crate", 2}, {"egg-basket", 2}},
         .thanks = "With me at the stove, one pot feeds five. That is the secret: taste it only twice."},
        {.id = "gardener", .name = "Tomo", .title = "the gardener", .trade = T::Farmer, .temper = Temper::Dreamer, .since = S::Hamlet,
         .drawn = [](const Homestead& h) { return std::ranges::count_if(h.pieces, [](const Built& p) { return p.spec().group == BuildGroup::Garden; }) >= 12; }, .rescued = false,
         .asks = "So many flowers... I had a garden like this. Could I have some sunflowers, to begin again?", .wants = {{"sunflower-pail", 3}, {"timber", 6}},
         .thanks = "In my old garden stood a tower. Take the plan: it should stand somewhere again.", .plan = "pagoda"},
        {.id = "fiddler", .name = "Josephine", .title = "the fiddler", .trade = T::Rest, .temper = Temper::Sunny, .since = S::Village,
         .drawn = [](const Homestead& h) { return has(h, "bandstand"); }, .rescued = false,
         .asks = "A stage of your own! My throat is dry, though, and a fiddler plays on cake.", .wants = {{"rum-keg", 1}, {"honey-cakes", 1}},
         .thanks = "Listen to them hum my tunes at work. Everybody is happier with a song in the head."},
        {.id = "cartographer", .name = "Ines", .title = "the castaway", .trade = T::Rest, .temper = Temper::OldSalt, .since = S::Hamlet,
         .drawn = [](const Homestead&) { return true; }, .rescued = true,
         .asks = "I had sat beside that treasure for a year when you dug it up! I draw charts. All I need is tea, and cloth to draw on.", .wants = {{"tea-chest", 1}, {"sailcloth", 1}},
         .thanks = "When you hear a rumour in the tavern, show me the map first. I know which ones are worth it."},
        {.id = "shipwright", .name = "Ebba", .title = "the shipwright", .trade = T::Crafter, .temper = Temper::Grump, .since = S::Harbour,
         .drawn = [](const Homestead& h) { return hasShipyard(h); }, .rescued = false,
         .asks = "A shipyard without a slipway is a shed. Give me planks, tools and sailcloth, and I'll draw you one.", .wants = {{"planks", 8}, {"tool-crate", 2}, {"sailcloth", 2}},
         .thanks = "There is your slipway, on paper. Ships at your pier will be sound again in half the time.", .plan = "slipway"},
    };
    return all;
}
const Story* storyOf(const Settler& s) { return s.story && s.story <= stories().size() ? &stories()[s.story - 1u] : nullptr; }
bool blessed(const Homestead& h, std::string_view story) {
    return std::ranges::any_of(h.settlers, [&](const Settler& s) { const Story* of = storyOf(s); return of && s.granted && !s.leaving && of->id == story; });
}
bool canGrant(const Homestead& h, const Settler& s) {
    const Story* story = storyOf(s);
    return story && !s.granted && !s.leaving && std::ranges::all_of(story->wants, [&](const Material& m) { return h.stocked(m.type()) >= m.count; });
}

// --- Rare plans

bool planKnown(const Homestead& h, const Buildable& b) { return b.rare < 0 || (h.plans >> b.rare & 1u); }
std::vector<uint16_t> plansToFind(uint32_t known) {
    std::vector<uint16_t> all;
    for (size_t i = 0; i < buildables().size(); ++i)
        if (const Buildable& b = buildables()[i]; b.rare >= 0 && !(known >> b.rare & 1u) && std::ranges::none_of(stories(), [&](const Story& s) { return s.plan == b.id; })) all.push_back(static_cast<uint16_t>(i));
    return all;
}

// --- Great works

bool workDone(const Homestead& h, std::string_view buildable) {
    return std::ranges::any_of(h.works, [&](const Work& w) { const Built* p = h.find(w.piece); return p && p->spec().id == buildable && w.step >= p->spec().work.size(); });
}
int missingFor(const Homestead& h, const Work& w, size_t material) {
    const Built* p = h.find(w.piece);
    if (!p || w.step >= p->spec().work.size() || material >= p->spec().work[w.step].size()) return 0;
    return std::max(p->spec().work[w.step][material].count - w.brought[material], 0);
}

// --- Visitors

int visitorsGold(const Homestead& h, int finds) {
    if (h.stage < TownStage::Village) return 0;
    const auto stalls = static_cast<int>(std::ranges::count_if(h.pieces, [](const Built& p) { return p.spec().id == "market-stall"; }));
    const int goods = std::min(kinds(h, [](const ItemType& t) { return t.goods() && t.price > 0; }), 6);
    const int market = std::min(stalls, 4) * (3 + 2 * goods), museum = has(h, "house:museum") ? 10 + std::min(finds, 60) : 0;
    const float more = (h.stage == TownStage::Village ? 1.0f : h.stage == TownStage::Harbour ? 1.25f : 1.5f) + 0.1f * static_cast<float>(fameOf(h).level);
    return static_cast<int>(std::lround(static_cast<float>(market + museum) * more));
}
bool hasShipyard(const Homestead& h) { return has(h, "house:harbour master's office"); }
float callsOn(const Homestead& h) { return 1.0f + (has(h, "lighthouse") ? 0.6f : 0.0f) + (workDone(h, "great-lighthouse") ? 1.0f : 0.0f) + 0.2f * static_cast<float>(fameOf(h).level); }
uint32_t roundPrice(const Homestead& h) { return 10 + 2 * static_cast<uint32_t>(h.settlers.size()); }

} // namespace ocean
