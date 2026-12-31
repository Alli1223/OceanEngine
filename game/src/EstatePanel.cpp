#include "EstatePanel.hpp"

#include "BuildMode.hpp"
#include "VillagerPanel.hpp"

#include <engine/homestead/Homestead.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/WorldColliders.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <map>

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
    constexpr std::array<const char*, 5> kPages{"In the yard", "Trading ships", "Workshops", "Villagers", "The island"};
    tabs(ui, "pages", head, kPages, m_page);
    r.cutTop(8.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    std::optional<LandOrder> order;
    if (m_page == 0) {
        // The ship, if she is near enough to be unloaded
        const bool near = !client.boats().empty() && glm::length(flat(client.boats().front().position) - flat(land->pieces[1].position)) < kUnloadReach;
        const auto& a = client.adventure();
        int aboard = 0;
        if (near) {
            for (const Stored& s : a.store)
                if (itemTypes()[s.type].goods()) aboard += s.count;
            for (const ItemState& i : a.items) aboard += i.boat == client.boats().front().id && i.holder == 0 && i.spec().goods();
            for (const ItemState& i : a.items)
                if (i.boat == client.boats().front().id && !i.holder) aboard += std::ranges::count_if(i.load, [](const Loaded& l) { return l.spec().goods(); });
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
    } else island(ui, client, *land, r);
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
    if (!layout || layout->berths.empty()) {
        const Rect warning = r.cutTop(58.0f);
        draw.box(warning.inset(2.0f), {168, 32, 20, 34}, 6.0f, 1.4f, fade(kRed, 0.6f));
        draw.text({warning.lo.x + 14.0f, warning.lo.y + 19.0f}, "No ship can come alongside yet. Build a pier out into deep water: six sections of it need five metres on one side. Dig a harbour if the sea is too shallow.", {.size = 17.5f, .color = kRed, .wrap = warning.width() - 28.0f});
        r.cutTop(6.0f);
    }
    std::vector<uint8_t> goods;
    for (const char* id : {"timber", "stone", "iron"}) goods.push_back(itemType(id));
    for (size_t t = 0; t < itemTypes().size(); ++t)
        if (const auto type = static_cast<uint8_t>(t); itemTypes()[t].goods() && itemTypes()[t].price > 0 && storable(type) && !std::ranges::contains(goods, type)) goods.push_back(type);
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
        goldTag(draw, {pays, y}, traderPays(type), 19.0f, kInk);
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
    const size_t berths = layout ? layout->berths.size() : 0;
    line("Harbour", berths ? std::format("Room for {} {}", berths, berths == 1 ? "ship" : "ships") : std::string("No room for ships yet"));
    line("Houses", std::to_string(groups[static_cast<size_t>(BuildGroup::Homes)] + std::ranges::count_if(land.pieces, [](const Built& b) { return b.spec().house && b.spec().group == BuildGroup::Workshops; })));
    line("Furniture", std::to_string(groups[static_cast<size_t>(BuildGroup::Furniture)]));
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
