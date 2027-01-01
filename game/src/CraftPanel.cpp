#include "CraftPanel.hpp"

#include "BuildMode.hpp"

#include <engine/homestead/Homestead.hpp>
#include <engine/homestead/Office.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <format>
#include <vector>

namespace game {

using namespace ocean;

void CraftPanel::openAt(const GameClient& client, uint8_t use, glm::vec3 stand) {
    const Homestead* land = client.homestead();
    if (!land) return;
    const Workplace* best = nullptr;
    const std::vector<Workplace> all = workplaces(*land, *client.world());
    for (const Workplace& w : all)
        if (w.use == use && (!best || glm::length(w.origin - stand) < glm::length(best->origin - stand))) best = &w;
    if (best) open(best->piece, best->bench);
}

std::optional<LandOrder> CraftPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const PlayerState& self = client.predicted();
    if (!land || land->pieces.size() < 3 || self.boat) return close(), std::nullopt;
    const std::vector<Workplace> all = workplaces(*land, *client.world());
    const auto place = std::ranges::find_if(all, [&](const Workplace& w) { return w.piece == m_piece && w.bench == m_bench; });
    const bool atBoard = glm::length(self.position - land->pieces[2].position) < kStockBoardReach + 1.5f;
    if (place == all.end() || (!atBoard && glm::length(place->origin - self.position) > 4.0f)) return close(), std::nullopt; // walked away
    const Ui::Scope scope(ui, "craft");
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const double now = client.viewTime();
    std::vector<uint8_t> can;
    for (size_t i = 0; i < recipes().size(); ++i)
        if (recipes()[i].bench == m_bench) can.push_back(static_cast<uint8_t>(i));
    std::vector<const Job*> jobs;
    for (const Job& j : land->jobs)
        if (j.piece == m_piece && j.spec().bench == m_bench) jobs.push_back(&j);
    const auto ask = [&](Order what, uint8_t recipe, float count) { return LandOrder{.order = orderFor(what, recipe), .height = count, .extra = m_piece}; };
    const bool here = self.use && glm::length(place->origin - self.position) < 2.2f;

    constexpr float kRow = 72.0f, kJobRow = 40.0f;
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(860.0f, 690.0f), ui.screen() - glm::vec2(60.0f, 90.0f))), capital(benchInfo(m_bench).name), 38.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(6.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    draw.text({foot.lo.x + 4.0f, foot.centre().y}, here ? "You are at work. It goes on until you walk away." : "It takes somebody to work here: you, or a villager.", {.size = 17.5f, .color = kFaded});
    if (!here && !atBoard && !jobs.empty() && smallButton(ui, "work", foot.cutRight(150.0f).inset(4.0f, 3.0f), "Get to work", !self.carrying)) order = ask(Order::Craft, jobs.front()->recipe, 0.0f);

    // What has been ordered
    Rect queue = r.cutTop(26.0f + kJobRow * static_cast<float>(std::max<size_t>(jobs.size(), 1)));
    const Job* current = jobAt(*land, m_piece, m_bench);
    draw.text({queue.lo.x + 4.0f, queue.cutTop(26.0f).centre().y}, "Ordered", {.size = 18.0f, .color = kFaded});
    if (jobs.empty()) draw.text({queue.lo.x + 10.0f, queue.centre().y}, "Nothing yet. What will it be?", {.size = 19.0f, .color = kInk});
    for (const Job* j : jobs) {
        const Ui::Scope one(ui, 1000u + j->recipe);
        Rect row = queue.cutTop(kJobRow);
        if (j == current) draw.box(row, fade(kGilt, 0.16f), 4.0f);
        if (smallButton(ui, "stop", row.cutRight(100.0f).inset(4.0f, 4.0f), "Stop")) order = ask(Order::StopCraft, j->recipe, 0.0f);
        const bool stuck = !j->begun && !canMake(*land, j->spec());
        draw.text({row.lo.x + 10.0f, row.centre().y}, j->left == Job::kAlways ? std::format("{}, as many as there can be", capital(j->spec().name)) : std::format("{} {}", j->left, j->spec().name), {.size = 20.0f, .color = kInk});
        if (j->begun) gauge(draw, {row.hi.x - 110.0f, row.centre().y}, 96.0f, 0.0f, j->doneAt(now), Color(72, 128, 60));
        else draw.text({row.hi.x - 12.0f, row.centre().y}, stuck ? "Something is missing in the yard" : "Ready to begin", {.size = 17.0f, .color = stuck ? kRed : kFaded, .align = 1.0f});
    }
    r.cutTop(4.0f);
    rule(draw, r.lo.x, r.hi.x, r.lo.y);
    r.cutTop(6.0f);

    if (can.size() > 7 || !m_search.empty()) searchField(ui, "search", r, m_search);
    std::erase_if(can, [&](size_t i) { return !matches(m_search, {recipes()[i].name}); });
    const Scrolled list(ui, "recipes", r, kRow * static_cast<float>(can.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < can.size(); ++i) {
        const Recipe& recipe = recipes()[can[i]];
        const Ui::Scope one(ui, i);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        const bool ordered = std::ranges::any_of(jobs, [&](const Job* j) { return j->recipe == can[i]; }), room = ordered || jobs.size() < kJobsPerBench;
        Rect buttons = row.cutRight(250.0f).inset(4.0f, 16.0f);
        if (smallButton(ui, "one", buttons.cutLeft(84.0f).inset(2.0f, 0.0f), "Make 1", room)) order = ask(Order::Craft, can[i], 1.0f);
        if (smallButton(ui, "five", buttons.cutLeft(62.0f).inset(2.0f, 0.0f), "+5", room)) order = ask(Order::Craft, can[i], 5.0f);
        if (smallButton(ui, "always", buttons.inset(2.0f, 0.0f), "Always", room)) order = ask(Order::Craft, can[i], -1.0f);
        draw.text({row.lo.x + 10.0f, row.lo.y + 17.0f}, capital(recipe.name), {.size = 21.0f, .color = kInk});
        const ItemType& made = itemTypes()[recipe.product()];
        std::string worth = std::format("{:.0f} seconds", static_cast<double>(recipe.seconds));
        worth += made.furniture() ? ", for a house" : std::format(", sells for about {} gold", traderPays(recipe.product()));
        draw.text({row.hi.x - 10.0f, row.lo.y + 18.0f}, worth, {.size = 16.0f, .color = kFaded, .align = 1.0f});
        float x = row.lo.x + 10.0f;
        for (const ocean::Material& m : recipe.takes) { // red: there is not enough of it
            const int have = land->stocked(m.type());
            const std::string text = std::format("{} {}  ({} here)", m.count, uncapital(itemTitle(itemTypes()[m.type()])), have);
            const TextStyle style{.size = 17.5f, .color = have >= m.count ? kGilt : kRed};
            draw.text({x, row.lo.y + 38.0f}, text, style);
            x += draw.measure(text, style).x + 18.0f;
        }
        draw.text({row.lo.x + 10.0f, row.lo.y + 57.0f}, recipe.about, {.size = 16.0f, .color = kFaded});
    }
    return order;
}

} // namespace game
