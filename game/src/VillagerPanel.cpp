#include "VillagerPanel.hpp"

#include "BuildMode.hpp"

#include <engine/homestead/Homestead.hpp>
#include <engine/homestead/Town.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <format>

namespace game {

using namespace ocean;

namespace {
LandOrder tradeFor(const Settler& s, SettlerTrade trade) { return {.order = orderFor(Order::GiveTrade, static_cast<uint8_t>(trade)), .extra = s.id}; }
Color moodColor(const Settler& s) { return s.mood < 35 ? kRed : Color(72, 128, 60); }
} // namespace

std::optional<LandOrder> villagerRow(Ui& ui, const GameClient& client, const Settler& s, Rect row) {
    Canvas& draw = ui.canvas;
    const double now = client.viewTime();
    portrait(draw, {row.lo.x + 32.0f, row.centre().y}, 27.0f, s.look(), 0.01f * static_cast<float>(s.mood));
    row.cutLeft(74.0f);
    std::optional<LandOrder> order;
    Rect right = row.cutRight(262.0f);
    if (s.leaving) draw.text({right.lo.x, right.centre().y}, "Leaving the island", {.size = 18.0f, .color = kFaded});
    else {
        const auto step = [&](int by) { return static_cast<SettlerTrade>((static_cast<int>(s.trade) + by + static_cast<int>(kSettlerTrades)) % static_cast<int>(kSettlerTrades)); };
        if (smallButton(ui, "before", right.cutLeft(42.0f).inset(2.0f, 17.0f), "<")) order = tradeFor(s, step(-1));
        if (smallButton(ui, "next", right.cutRight(42.0f).inset(2.0f, 17.0f), ">")) order = tradeFor(s, step(1));
        draw.text(right.centre(), capital(settlerTrade(s.trade).name), {.size = 21.0f, .color = kInk, .align = 0.5f});
    }
    const float y = row.lo.y;
    draw.text({row.lo.x, y + 15.0f}, s.name, {.size = 22.0f, .color = kInk});
    const Story* story = storyOf(s);
    draw.text({row.lo.x + draw.measure(s.name, {.size = 22.0f}).x + 10.0f, y + 16.0f}, story ? story->title : uncapital(temperInfo(s.temper).name), {.size = 17.0f, .color = story ? kGilt : kFaded});
    draw.text({row.lo.x, y + 37.0f}, capital(settlerDoing(s, now)), {.size = 17.0f, .color = kFaded});
    gauge(draw, {row.lo.x + 42.0f, y + 57.0f}, 42.0f, 0.0f, 0.01f * static_cast<float>(s.mood), moodColor(s));
    draw.text({row.lo.x + 96.0f, y + 57.0f}, settlerMood(s, now), {.size = 16.0f, .color = now > s.fed || !s.home ? kRed : kFaded});
    return order;
}

std::optional<LandOrder> VillagerPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const Settler* s = land ? land->settler(m_who) : nullptr;
    const PlayerState& self = client.predicted();
    const double now = client.viewTime();
    if (!s || self.boat || glm::length(s->position(now) - self.position) > 5.5f) return close(), std::nullopt; // they have work to do
    const Ui::Scope scope(ui, "villager");
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    constexpr float kRow = 52.0f;
    const Story* story = storyOf(*s);
    const float height = 262.0f + kRow * static_cast<float>(kSettlerTrades);
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(760.0f, height), ui.screen() - glm::vec2(60.0f, 90.0f))), story ? std::format("{} {}", s->name, story->title) : std::format("{}, {}", s->name, settlerTrade(s->trade).name), 37.0f);
    Rect head = r.cutTop(86.0f);
    portrait(draw, {head.lo.x + 42.0f, head.centre().y}, 34.0f, s->look(), 0.01f * static_cast<float>(s->mood));
    head.cutLeft(92.0f);
    draw.text({head.lo.x, head.lo.y + 20.0f}, "\"" + settlerThought(*land, *s, now) + "\"", {.size = 20.0f, .color = kInk, .wrap = head.width() - 8.0f});
    draw.text({head.lo.x, head.lo.y + 70.0f}, std::format("{}.  {}", settlerMood(*s, now), temperInfo(s->temper).name), {.size = 17.0f, .color = kFaded});
    r.cutTop(6.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(6.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    if (s->leaving) draw.text({foot.lo.x + 4.0f, foot.centre().y}, "They are on their way to the pier.", {.size = 17.5f, .color = kFaded});
    else if (!m_sure) {
        if (smallButton(ui, "away", foot.cutLeft(200.0f).inset(0.0f, 3.0f), "Ask them to leave")) m_sure = true;
    } else {
        if (smallButton(ui, "sure", foot.cutLeft(200.0f).inset(0.0f, 3.0f), "Yes, for good")) order = LandOrder{.order = orderFor(Order::SendAway, 0), .extra = s->id}, m_sure = false;
        if (smallButton(ui, "stay", foot.cutLeft(130.0f).inset(4.0f, 3.0f), "No, stay")) m_sure = false;
    }
    if (story && !s->granted && !s->leaving) { // what they have come for
        Rect row = r.cutTop(54.0f);
        draw.box(row.inset(0.0f, 3.0f), fade(kGilt, 0.18f), 6.0f, 1.3f, kGilt);
        std::string wants;
        for (const ocean::Material& m : story->wants) wants += std::format("{}{} {} ({})", wants.empty() ? "" : ",  ", m.count, itemTypes()[m.type()].name, land->stocked(m.type()));
        if (smallButton(ui, "grant", row.cutRight(150.0f).inset(8.0f, 10.0f), "Here you are", canGrant(*land, *s), true)) order = LandOrder{.order = orderFor(Order::GrantStory, 0), .extra = s->id};
        draw.text({row.lo.x + 12.0f, row.lo.y + 15.0f}, "Out of the yard, and how many there are:", {.size = 15.5f, .color = kFaded});
        draw.text({row.lo.x + 12.0f, row.lo.y + 36.0f}, wants, {.size = 17.5f, .color = kInk});
        r.cutTop(6.0f);
    }
    const Scrolled list(ui, "trades", r, kRow * static_cast<float>(kSettlerTrades));
    Rect rows = list.rows;
    for (size_t i = 0; i < kSettlerTrades; ++i) {
        const auto trade = static_cast<SettlerTrade>(i);
        const SettlerTradeInfo& info = settlerTrade(trade);
        const Ui::Scope one(ui, i);
        Rect row = rows.cutTop(kRow);
        if (trade == s->trade) draw.box(row, fade(kGilt, 0.20f), 4.0f);
        else if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        const Rect button = row.cutRight(130.0f).inset(4.0f, 8.0f);
        if (trade == s->trade) draw.text(button.centre(), "Their trade", {.size = 17.0f, .color = kGilt, .align = 0.5f});
        else if (smallButton(ui, "give", button, "Do this", !s->leaving)) order = tradeFor(*s, trade);
        draw.text({row.lo.x + 10.0f, row.lo.y + 16.0f}, capital(info.name), {.size = 20.0f, .color = kInk});
        if (const std::string needs = info.needs; !needs.empty()) draw.text({row.lo.x + 150.0f, row.lo.y + 17.0f}, "Needs: " + uncapital(needs), {.size = 16.0f, .color = kFaded});
        draw.text({row.lo.x + 10.0f, row.lo.y + 37.0f}, info.about, {.size = 16.5f, .color = kFaded});
    }
    return order;
}

} // namespace game
