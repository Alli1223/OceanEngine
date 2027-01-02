#include "EstatePanel.hpp"

#include "Crews.hpp"
#include "DockView.hpp"

#include "BuildMode.hpp"
#include "VillagerPanel.hpp"

#include <engine/homestead/Homesteads.hpp>
#include <engine/homestead/Town.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/WorldColliders.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <map>
#include <tuple>

namespace game {

using namespace ocean;

namespace {
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
constexpr float kRow = 48.0f;
const TextStyle kPlain{.size = 21.0f, .color = kInk}, kQuiet{.size = 17.5f, .color = kFaded};
} // namespace

std::optional<LandOrder> EstatePanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const PlayerState& self = client.predicted();
    if (!land || land->pieces.size() < 3 || self.boat || glm::length(flat(self.position) - flat(land->pieces[2].position)) > kStockBoardReach + 1.5f) return close(), std::nullopt; // walked away
    const Ui::Scope scope(ui, "estate");
    Canvas& draw = ui.canvas;
    const auto where = client.world()->islandInCell(land->cellX, land->cellZ);
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(940.0f, 660.0f), ui.screen() - glm::vec2(60.0f, 90.0f))), where ? islandName(*client.world(), *where) : "The yard", 41.0f);
    Rect head = r.cutTop(44.0f);
    goldTag(draw, {head.hi.x - 4.0f, head.centre().y}, client.adventure().gold, 25.0f, kInk);
    constexpr std::array<const char*, 7> kPages{"In the yard", "Trading ships", "Workshops", "Villagers", "The town", "The island", "Residents"};
    tabs(ui, "pages", head, kPages, m_page);
    r.cutTop(8.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    std::optional<LandOrder> order;
    if (m_page == 0) {
        // The ship, if she is near enough to be unloaded
        const BoatState* ship = shipToUnload(self.ship, client.boats(), flat(land->pieces[1].position));
        const bool near = ship != nullptr;
        const auto& a = client.adventure();
        int aboard = 0;
        if (near) {
            for (const Stored& s : a.store)
                if (itemTypes()[s.type].goods()) aboard += s.count;
            for (const ItemState& i : a.items) aboard += i.boat == ship->id && i.holder == 0 && i.spec().goods();
            for (const ItemState& i : a.items)
                if (i.boat == ship->id && !i.holder) aboard += std::ranges::count_if(i.load, [](const Loaded& l) { return l.spec().goods(); });
        }
        if (smallButton(ui, "unload", foot.cutLeft(230.0f).inset(0.0f, 3.0f), "Unload the ship", aboard > 0)) order = LandOrder{.order = orderFor(Order::UnloadShip, 0)};
        draw.text({foot.lo.x + 14.0f, foot.centre().y}, !near ? std::string("She is too far away: bring her to the pier") : aboard ? std::format("{} bundles and crates aboard", aboard) : std::string("There are no goods aboard"), kQuiet);
        if (auto more = yard(ui, client, *land, r)) order = more;
    } else if (m_page == 1) {
        draw.text({foot.lo.x + 4.0f, foot.centre().y}, "Ships that call here follow these rules. Their people do the carrying.", kQuiet);
        order = trade(ui, client, *land, r);
    } else if (m_page == 2) {
        draw.text({foot.lo.x + 4.0f, foot.centre().y}, "Work there yourself, or have a cook or a crafter in the village.", kQuiet);
        workshops(ui, client, *land, r);
    } else if (m_page == 3) {
        const size_t beds = settlerBeds(*land, *client.world()).size();
        draw.text({foot.lo.x + 4.0f, foot.centre().y}, std::format("{} {}, {} {} in the houses", land->settlers.size(), land->settlers.size() == 1 ? "villager" : "villagers", beds, beds == 1 ? "bed" : "beds"), kQuiet);
        order = villagers(ui, client, *land, r);
    } else if (m_page == 4) order = town(ui, client, *land, r, foot);
    else if (m_page == 5) island(ui, client, *land, r);
    else order = residents(ui, client, *land, r, foot);
    return order;
}

std::optional<LandOrder> EstatePanel::yard(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    std::vector<StockLine> lines;
    for (const StockLine& l : land.stock)
        if (l.count > 0) lines.push_back(l);
    std::ranges::stable_sort(lines, {}, [](const StockLine& l) { return itemTypes()[l.type].furniture() ? 1 : 0; });
    if (lines.empty()) {
        draw.text({r.lo.x + 6.0f, r.lo.y + 24.0f}, "The yard is empty. Fell trees (key 0) and break up rocks (key -) on other islands, stow what you get aboard, and bring it here.", {.size = 20.0f, .color = kInk, .wrap = r.width() - 12.0f});
        return order;
    }
    searchField(ui, "search", r, m_search);
    std::erase_if(lines, [&](const StockLine& l) { return !matches(m_search, {itemTypes()[l.type].name}); });
    const Scrolled list(ui, "stock", r, kRow * static_cast<float>(lines.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < lines.size(); ++i) {
        const ItemType& type = itemTypes()[lines[i].type];
        const Ui::Scope one(ui, lines[i].type);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        const float y = row.centre().y;
        draw.text({row.lo.x + 66.0f, y}, std::to_string(lines[i].count), {.size = 25.0f, .color = kInk, .align = 1.0f});
        draw.text({row.lo.x + 86.0f, y}, itemTitle(type), kPlain);
        draw.text({row.lo.x + 0.46f * row.width(), y}, type.furniture() ? "Put it up from the plans in the office" : lines[i].type == itemType("timber") || lines[i].type == itemType("stone") || lines[i].type == itemType("iron") ? "To build with" : "For the market", kQuiet);
        if (type.goods() && smallButton(ui, "take", row.cutRight(130.0f).inset(4.0f, 6.0f), "Take one", client.predicted().carrying == 0)) {
            order = LandOrder{.order = orderFor(Order::Collect, lines[i].type)};
            m_open = false;
        }
    }
    return order;
}

std::optional<LandOrder> EstatePanel::trade(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const auto where = client.world()->islandInCell(land.cellX, land.cellZ);
    const auto layout = where ? client.world()->edits().built(where->id()) : nullptr;
    if (!layout || !layout->berth) { // a sloop's place is not enough for them
        const Rect warning = r.cutTop(58.0f);
        draw.box(warning.inset(2.0f), {168, 32, 20, 34}, 6.0f, 1.4f, fade(kRed, 0.6f));
        draw.text({warning.lo.x + 14.0f, warning.lo.y + 19.0f}, "No trader can come alongside yet. Build a pier out into deep water: six sections of it need five metres on one side. Dig a harbour if the sea is too shallow.", {.size = 17.5f, .color = kRed, .wrap = warning.width() - 28.0f});
        r.cutTop(6.0f);
    }
    std::vector<uint8_t> goods;
    for (const char* id : {"timber", "stone", "iron"}) goods.push_back(itemType(id));
    for (size_t t = 0; t < itemTypes().size(); ++t)
        if (const auto type = static_cast<uint8_t>(t); itemTypes()[t].goods() && itemTypes()[t].price > 0 && storable(type) && !std::ranges::contains(goods, type)) goods.push_back(type);
    searchField(ui, "search", r, m_search);
    std::erase_if(goods, [&](uint8_t type) { return !matches(m_search, {itemTypes()[type].name}); });
    const float have = r.lo.x + 0.34f * r.width(), pays = r.lo.x + 0.45f * r.width(), asks = r.lo.x + 0.55f * r.width();
    const float top = r.cutTop(28.0f).centre().y;
    for (const auto& [x, text] : {std::pair(have, "Here"), std::pair(pays, "They pay"), std::pair(asks, "They ask")}) draw.text({x, top}, text, {.size = kQuiet.size, .color = kQuiet.color, .align = 1.0f});
    const Scrolled list(ui, "rules", r, kRow * static_cast<float>(goods.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < goods.size(); ++i) {
        const uint8_t type = goods[i];
        const Ui::Scope one(ui, type);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        const float y = row.centre().y;
        const StockLine* line = land.line(type);
        const StockRule rule = line ? line->rule : StockRule::Keep;
        const int level = line ? line->level : 0;
        const auto set = [&](StockRule to, int amount) {
            order = LandOrder{.order = orderFor(Order::SetRule, type), .extra = static_cast<uint16_t>(static_cast<int>(to) << 14 | std::clamp(amount, 0, static_cast<int>(kMostInYard)))};
        };
        draw.text({row.lo.x + 10.0f, y}, itemTitle(itemTypes()[type]), kPlain);
        draw.text({have, y}, std::to_string(land.stocked(type)), {.size = 21.0f, .color = kInk, .align = 1.0f});
        goldTag(draw, {pays, y}, paysHere(land, type), 19.0f, paysHere(land, type) > traderPays(type) ? Color(72, 128, 60) : kInk);
        goldTag(draw, {asks, y}, traderAsks(type), 19.0f, kInk);
        // What they may do, and up to where
        constexpr std::array<const char*, static_cast<size_t>(StockRule::Count)> kRules{"Leave it", "Sell", "Buy"};
        Rect right{{asks + 16.0f, row.lo.y}, row.hi};
        if (smallButton(ui, "rule", right.cutLeft(104.0f).inset(3.0f, 6.0f), kRules[static_cast<size_t>(rule)])) {
            const auto next = static_cast<StockRule>((static_cast<int>(rule) + 1) % static_cast<int>(StockRule::Count));
            set(next, next == StockRule::Buy ? std::max(level, 10) : next == StockRule::Sell ? 0 : 0);
        }
        if (rule == StockRule::Keep) continue;
        const int by = 5;
        if (smallButton(ui, "less", right.cutLeft(40.0f).inset(3.0f, 6.0f), "-", level > 0)) set(rule, level - by);
        const Rect words = right.cutLeft(104.0f);
        draw.text(words.centre(), rule == StockRule::Sell ? (level ? std::format("all but {}", level) : std::string("all of it")) : std::format("until {}", level), {.size = 18.0f, .color = kInk, .align = 0.5f});
        if (smallButton(ui, "more", right.cutLeft(40.0f).inset(3.0f, 6.0f), "+")) set(rule, level + by);
    }
    return order;
}

void EstatePanel::workshops(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    constexpr float kPlace = 58.0f;
    const std::vector<Workplace> places = workplaces(land, *client.world());
    if (places.empty()) {
        for (size_t b = 0; b < static_cast<size_t>(Bench::Count); ++b) {
            const Rect row = r.cutTop(kPlace);
            draw.text({row.lo.x + 8.0f, row.lo.y + 18.0f}, capital(benchInfo(static_cast<Bench>(b)).name), kPlain);
            draw.text({row.lo.x + 8.0f, row.lo.y + 41.0f}, benchInfo(static_cast<Bench>(b)).where, kQuiet);
        }
        return;
    }
    const double now = client.viewTime();
    const Scrolled list(ui, "places", r, kPlace * static_cast<float>(places.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < places.size(); ++i) {
        const Workplace& w = places[i];
        const Ui::Scope one(ui, i);
        Rect row = rows.cutTop(kPlace);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        if (smallButton(ui, "orders", row.cutRight(130.0f).inset(4.0f, 10.0f), "Orders")) m_bench = {w.piece, w.bench};
        const Built* where = land.find(w.piece);
        const std::string home = where ? where->spec().name : "";
        const Job* job = jobAt(land, w.piece, w.bench);
        const auto queued = std::ranges::count_if(land.jobs, [&](const Job& j) { return j.piece == w.piece && j.spec().bench == w.bench; });
        draw.text({row.lo.x + 10.0f, row.lo.y + 18.0f}, where && where->spec().house ? std::format("{} in the {}", capital(benchInfo(w.bench).name), home) : capital(home), kPlain);
        std::string text = "Nothing to do";
        if (job) {
            const bool stuck = !job->begun && !canMake(land, job->spec());
            text = stuck ? std::format("Waiting for what it takes to make {}", job->spec().name) : job->rate > 0.0f ? std::format("Making {}", job->spec().name) : std::format("{} to be made, but nobody is there", capital(job->spec().name));
            if (queued > 1) text += std::format(", and {} more {}", queued - 1, queued == 2 ? "order" : "orders");
            if (job->rate > 0.0f) gauge(draw, {row.hi.x - 90.0f, row.centre().y}, 60.0f, 0.0f, job->doneAt(now), Color(72, 128, 60));
        }
        draw.text({row.lo.x + 10.0f, row.lo.y + 41.0f}, text, kQuiet);
    }
}

std::optional<LandOrder> EstatePanel::villagers(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    if (land.settlers.empty()) {
        draw.text({r.lo.x + 6.0f, r.lo.y + 24.0f}, settlerBeds(land, *client.world()).empty() ? "Nobody lives here yet. Build a house with a bed in it, and somebody will come over the sea to live in it. They work for you: in the fields, the woods, at the stove and in the workshops. All they ask for is a bed, and something to eat in the yard." : "There is a bed ready. Somebody will come before long: people travel by day.",
                  {.size = 20.0f, .color = kInk, .wrap = r.width() - 12.0f});
        return order;
    }
    const Scrolled list(ui, "people", r, kVillagerRow * static_cast<float>(land.settlers.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < land.settlers.size(); ++i) {
        const Ui::Scope one(ui, land.settlers[i].id);
        const Rect row = rows.cutTop(kVillagerRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        if (const auto wish = villagerRow(ui, client, land.settlers[i], row.inset(6.0f, 4.0f))) order = wish;
    }
    return order;
}

// What it has become, and what it takes to go on
std::optional<LandOrder> EstatePanel::town(Ui& ui, const GameClient& client, const Homestead& land, Rect r, Rect foot) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const Color good(72, 128, 60);
    // The stages in a row, as far as they have come
    Rect road = r.cutTop(54.0f);
    constexpr size_t kStages = static_cast<size_t>(TownStage::Count);
    const float apart = road.width() / static_cast<float>(kStages);
    const auto now = static_cast<size_t>(land.stage);
    for (size_t i = 0; i < kStages; ++i) {
        const glm::vec2 at{road.lo.x + (static_cast<float>(i) + 0.5f) * apart, road.lo.y + 14.0f};
        if (i + 1 < kStages) draw.rect(at + glm::vec2(13.0f, -1.5f), at + glm::vec2(apart - 13.0f, 1.5f), fade(i < now ? kGilt : kInk, i < now ? 0.9f : 0.25f));
        draw.circle(at, i == now ? 11.0f : 8.0f, i <= now ? kGilt : fade(kInk, 0.25f));
        draw.text(at + glm::vec2(0.0f, 27.0f), stageInfo(static_cast<TownStage>(i)).name, {.size = i == now ? 21.0f : 18.0f, .color = i <= now ? kInk : kFaded, .align = 0.5f});
    }
    r.cutTop(8.0f);
    draw.text({r.lo.x + 8.0f, r.cutTop(26.0f).centre().y}, std::format("{}  Room for {} people.", stageInfo(land.stage).about, stageInfo(land.stage).room), {.size = 18.5f, .color = kFaded});
    r.cutTop(4.0f);

    Rect right = r.cutRight(0.41f * r.width());
    right.cutLeft(22.0f);
    const TownStage next = after(land.stage);
    const auto goals = goalsFor(land, next, berthsOf(land, *client.world()));
    const auto tick = [&](glm::vec2 at, bool done) {
        draw.circle(at, 10.0f, done ? good : fade(kInk, 0.18f));
        if (done) draw.polyline(std::array{at + glm::vec2(-4.5f, 0.5f), at + glm::vec2(-1.2f, 4.0f), at + glm::vec2(5.0f, -4.0f)}, kCream, 2.4f);
    };
    draw.text({r.lo.x + 8.0f, r.cutTop(30.0f).centre().y}, next < TownStage::Count ? std::format("To become a {}", uncapital(stageInfo(next).name)) : std::string("There is no larger one anywhere on these seas."), {.size = 23.0f, .color = kInk});
    if (!goals.empty()) {
        const float high = std::min(44.0f, r.height() / static_cast<float>(goals.size()));
        const bool tight = high < 41.0f; // what is done already needs no more words
        for (const Goal& g : goals) {
            const Rect row = r.cutTop(high);
            tick({row.lo.x + 18.0f, row.centre().y}, g.met());
            const bool two = !tight || !g.met();
            const float apartBy = tight ? 0.22f * high : 9.0f;
            draw.text({row.lo.x + 40.0f, row.centre().y - (two ? apartBy : 0.0f)}, g.text, {.size = tight ? 17.5f : 19.5f, .color = kInk});
            if (two) draw.text({row.lo.x + 40.0f, row.centre().y + 1.1f * apartBy}, g.hint + (g.used ? ". For the feast" : ""), {.size = tight ? 13.5f : 15.5f, .color = kFaded});
            if (g.want > 1) draw.text({row.hi.x - 6.0f, row.centre().y}, std::format("{} / {}", std::min(g.have, g.want), g.want), {.size = 19.0f, .color = g.met() ? good : kFaded, .align = 1.0f});
            if (!tight) rule(draw, row.lo.x, row.hi.x, row.hi.y);
            else draw.rect({row.lo.x, row.hi.y - 0.5f}, {row.hi.x, row.hi.y + 0.5f}, fade(kInk, 0.14f));
        }
    }

    draw.text({right.lo.x, right.cutTop(30.0f).centre().y}, "What they wish for", {.size = 23.0f, .color = kInk});
    bool any = false;
    for (const WishInfo& w : wishes()) {
        if (land.stage < w.since) continue;
        any = true;
        const Rect row = right.cutTop(42.0f);
        tick({row.lo.x + 12.0f, row.centre().y}, w.granted(land));
        draw.text({row.lo.x + 32.0f, row.centre().y - 9.0f}, w.name, {.size = 18.5f, .color = kInk});
        draw.text({row.lo.x + 32.0f, row.centre().y + 10.0f}, w.about, {.size = 15.0f, .color = kFaded});
    }
    if (!any) draw.text({right.lo.x, right.cutTop(26.0f).centre().y}, "Something to eat, and a bed.", kQuiet);
    for (const Work& w : land.works) { // what they are building together
        const Built* p = land.find(w.piece);
        if (!p || w.step >= p->spec().work.size()) continue;
        const Ui::Scope one(ui, w.piece);
        right.cutTop(6.0f);
        const Rect title = right.cutTop(32.0f);
        draw.text({title.lo.x, title.centre().y}, std::format("{}, step {} of {}", capital(p->spec().name), w.step + 1, p->spec().work.size()), {.size = 19.5f, .color = kInk});
        std::string left;
        bool any = false;
        const auto& takes = p->spec().work[w.step];
        for (size_t i = 0; i < takes.size(); ++i)
            if (const int n = missingFor(land, w, i)) left += std::format("{}{} {}", left.empty() ? "Still wanted: " : ", ", n, itemTypes()[takes[i].type()].name), any = any || land.stocked(takes[i].type()) > 0;
        const Rect text = right.cutTop(52.0f);
        draw.text({text.lo.x, text.lo.y + 10.0f}, left, {.size = 15.5f, .color = kFaded, .wrap = text.width()});
        if (smallButton(ui, "give", right.cutTop(36.0f).cutLeft(210.0f).inset(0.0f, 2.0f), "Give what there is", any, true)) order = LandOrder{.order = orderFor(Order::GiveToWork, 0), .extra = w.piece};
    }
    if (const auto open = newAt(next); land.works.empty() && !open.empty() && next < TownStage::Count) {
        right.cutTop(10.0f);
        draw.text({right.lo.x, right.cutTop(30.0f).centre().y}, "And then in the plans", {.size = 21.0f, .color = kInk});
        std::string names;
        for (const Buildable* b : open) names += (names.empty() ? "" : ", ") + b->name;
        draw.text({right.lo.x, right.lo.y + 10.0f}, capital(names), {.size = 17.0f, .color = kFaded, .wrap = right.width()});
    }

    if (feasting(land, client.viewTime())) draw.text({foot.lo.x + 4.0f, foot.centre().y}, "They are celebrating!", {.size = 21.0f, .color = kGilt});
    else if (next < TownStage::Count && smallButton(ui, "feast", foot.cutLeft(190.0f).inset(0.0f, 3.0f), "Hold the feast", readyToGrow(land, berthsOf(land, *client.world())), true)) order = LandOrder{.order = orderFor(Order::HoldFeast, 0)};
    if (smallButton(ui, "freely", foot.cutRight(250.0f).inset(6.0f, 3.0f), land.freely ? "Plans: everything" : "Plans: as the town grows")) order = LandOrder{.order = orderFor(Order::BuildFreely, land.freely ? 0 : 1)};
    return order;
}

// The players whose home it is, and what everybody has done for it
std::optional<LandOrder> EstatePanel::residents(Ui& ui, const GameClient& client, const Homestead& land, Rect r, Rect foot) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const Resident* me = land.resident(client.name());
    const bool member = me && me->member;
    draw.text({r.lo.x + 8.0f, r.cutTop(30.0f).centre().y}, land.founder.empty() ? "Nobody has written down who founded this town: everybody may build here." : land.founder == client.name() ? "You founded this town. Other players can make it their home too, and build here with you." : std::format("{} founded this town. Everybody whose home it is may build here; anybody can bring things to the yard.", land.founder), {.size = 18.0f, .color = kFaded});
    r.cutTop(6.0f);
    std::vector<Resident> all = land.residents;
    std::ranges::stable_sort(all, std::greater{}, [&](const Resident& p) { return std::tuple(p.name == land.founder, p.member, p.given); });
    uint32_t most = 1;
    for (const Resident& p : all) most = std::max(most, p.given);
    constexpr float kHigh = 58.0f;
    {
        const Scrolled list(ui, "residents", r, kHigh * static_cast<float>(all.size()));
        Rect rows = list.rows;
        for (size_t i = 0; i < all.size(); ++i) {
            const Resident& p = all[i];
            const Rect row = rows.cutTop(kHigh);
            if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
            const bool self = p.name == client.name(), here = self || std::ranges::any_of(client.others(), [&](const PlayerSnapshot& o) { return o.name == p.name; });
            draw.circle({row.lo.x + 18.0f, row.centre().y}, 6.0f, here ? Color(72, 128, 60) : fade(kInk, 0.22f));
            draw.text({row.lo.x + 36.0f, row.lo.y + 19.0f}, self ? p.name + " (you)" : p.name, {.size = 22.0f, .color = kInk});
            draw.text({row.lo.x + 36.0f, row.lo.y + 42.0f}, std::string(p.name == land.founder ? "Founder" : p.member ? "Lives here" : "Has lent a hand") + (p.member && !p.home ? ", but their home is elsewhere" : "") + (here ? "" : ". Not in the game now"), kQuiet);
            const float middle = row.lo.x + 0.58f * row.width();
            draw.text({middle, row.centre().y}, p.built == 1 ? "1 thing built" : std::format("{} things built", p.built), {.size = 18.5f, .color = kInk});
            gauge(draw, {row.hi.x - 150.0f, row.centre().y}, 46.0f, 0.0f, static_cast<float>(p.given) / static_cast<float>(most), kGilt);
            goldTag(draw, {row.hi.x - 10.0f, row.centre().y}, p.given, 20.0f, kInk);
        }
    }
    if (!member || !me->home) {
        if (smallButton(ui, "join", foot.cutLeft(260.0f).inset(0.0f, 3.0f), "Make this your home")) order = LandOrder{.order = orderFor(Order::JoinTown, 0)};
    } else draw.text({foot.lo.x + 4.0f, foot.centre().y}, "Your home: you can start here when you join the game.", kQuiet);
    if (member && smallButton(ui, "leave", foot.cutRight(190.0f).inset(6.0f, 3.0f), "Leave this town")) order = LandOrder{.order = orderFor(Order::LeaveTown, 0)};
    return order;
}

void EstatePanel::island(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    const auto where = client.world()->islandInCell(land.cellX, land.cellZ);
    const auto layout = where ? client.world()->edits().built(where->id()) : nullptr;
    const auto line = [&](const std::string& name, const std::string& value) {
        const Rect row = r.cutTop(38.0f);
        draw.text({row.lo.x + 8.0f, row.centre().y}, name, kPlain);
        draw.text({row.lo.x + 0.42f * row.width(), row.centre().y}, value, {.size = 20.0f, .color = kFaded});
        rule(draw, row.lo.x, row.hi.x, row.hi.y);
    };
    std::array<int, static_cast<size_t>(BuildGroup::Count)> groups{};
    std::map<uint16_t, int> makers;
    for (const Built& b : land.pieces) {
        ++groups[static_cast<size_t>(b.spec().group)];
        if (b.spec().produce) ++makers[b.kind];
    }
    line("Harbour", DockView::summary(layout ? moorages(layout->berths) : std::vector<Moorage>{}));
    line("Houses", std::to_string(groups[static_cast<size_t>(BuildGroup::Homes)] + std::ranges::count_if(land.pieces, [](const Built& b) { return b.spec().house && b.spec().group == BuildGroup::Workshops; })));
    line("Furniture", std::to_string(groups[static_cast<size_t>(BuildGroup::Furniture)]));
    const Fame fame = fameOf(land);
    const int next = fame.level < 3 ? kFameFrom[static_cast<size_t>(fame.level)] : 0;
    line(fame.level ? kFameWords[static_cast<size_t>(fame.level)] : "Known for", !fame.sold ? std::string("Nothing yet: let trading ships buy what you make") : land.stage < TownStage::Village ? std::string("Nothing yet: nobody has heard of so small a place") : std::format("{}{}", itemTypes()[fame.type].name, fame.level ? std::format(": traders pay {} in a hundred more{}", 10 * fame.level, next ? std::format(" ({} of {} sold)", fame.sold, next) : "") : std::format(", soon: {} of {} sold", fame.sold, next)));
    line("Visitors every morning", std::format("{} gold", visitorsGold(land, static_cast<int>(std::ranges::count_if(client.forage().book, [](uint16_t n) { return n > 0; })))));
    line("Earned with trading ships", std::format("{} gold", land.earned));
    line("Spent on what they brought", std::format("{} gold", land.spent));
    for (const auto& [kind, count] : makers) {
        const Buildable& b = buildables()[kind];
        const double minutes = static_cast<double>(b.produce->seconds) / 60.0 / count;
        std::string name = b.name;
        name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        line(count > 1 ? std::format("{} (x{})", name, count) : name, std::format("{} every {:.0f} minutes", itemTypes()[b.produce->item.empty() ? 0 : itemType(std::string(b.produce->item))].name, std::max(minutes, 1.0)));
    }
    r.cutTop(14.0f);
    draw.text({r.lo.x + 8.0f, r.lo.y + 12.0f}, "The plans on the table in the main building are for everything that is to be built, moved or dug. In the book beside them are wagons, and what the building itself could be.", {.size = 18.0f, .color = kFaded, .wrap = r.width() - 16.0f});
}

} // namespace game
