#include "LivestockPanel.hpp"

#include "BuildMode.hpp"

#include <engine/homestead/Homestead.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {
std::string feeling(const Beast& b, double now) {
    if (b.fedAt(now) <= 0.0f) return "Hungry";
    if (b.young(now)) return "Still growing";
    return b.love >= 80 ? "Adores you" : b.love >= 55 ? "Likes it here" : b.love >= 35 ? "Getting used to you" : "A little shy";
}
std::string produce(const Beast& b, double now) {
    const std::string item = itemTitle(itemTypes()[itemType(b.spec().item)]);
    if (b.young(now)) return std::format("Grown up in {:.0f} min", std::max(std::ceil((static_cast<double>(kGrowsUp) - now + b.born) / 60.0), 1.0));
    if (b.ripeAt(now)) return std::format("{}: ready", item);
    if (b.fedAt(now) <= 0.0f) return std::format("{}: not until it has eaten", item);
    const float left = (1.0f - b.grownAt(now)) * b.spec().seconds / b.quickness();
    return std::format("{} in {:.0f} min", item, std::max(std::ceil(left / 60.0f), 1.0f));
}
} // namespace

std::optional<LandOrder> LivestockPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const Built* pen = land ? land->find(m_pen) : nullptr;
    const PenType* type = pen ? penOf(*pen) : nullptr;
    const PlayerState& self = client.predicted();
    if (!type || self.boat || glm::length(glm::vec2(pen->position.x - self.position.x, pen->position.z - self.position.z)) > kPenReach) return close(), std::nullopt;
    const Ui::Scope scope(ui, "livestock");
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const double now = client.viewTime();
    const uint32_t gold = client.adventure().gold;
    const auto there = beastsIn(*land, m_pen);
    std::vector<uint8_t> sold;
    for (size_t i = 0; i < livestock().size(); ++i)
        if (livestock()[i].pen == type->id) sold.push_back(static_cast<uint8_t>(i));

    constexpr float kRow = 62.0f, kShop = 56.0f;
    const float wanted = 262.0f + kRow * static_cast<float>(std::max<size_t>(there.size(), 1)) + kShop * static_cast<float>(sold.size());
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(800.0f, wanted), ui.screen() - glm::vec2(60.0f, 90.0f))), std::format("{}, {} of {}", capital(pen->spec().name), there.size(), type->holds), 41.0f);
    Rect head = r.cutTop(46.0f);
    goldTag(draw, {head.hi.x - 4.0f, head.centre().y}, gold, 24.0f, kInk);
    // The trough
    const auto food = feedFor(*land, *type);
    float fed = there.empty() ? 0.0f : 1.0f;
    for (const Beast* b : there) fed = std::min(fed, b->fedAt(now) / kFedSeconds);
    draw.text({head.lo.x + 4.0f, head.centre().y}, "Trough", {.size = 20.0f, .color = kInk});
    gauge(draw, {head.lo.x + 140.0f, head.centre().y}, 60.0f, 0.0f, fed, fed < 0.15f ? kRed : Color(72, 128, 60));
    Rect feed = head;
    feed.cutLeft(212.0f);
    std::string eats;
    for (const std::string_view id : type->eats) eats += (eats.empty() ? "" : ", ") + uncapital(itemTitle(itemTypes()[itemType(std::string(id))]));
    if (there.empty()) draw.text({feed.lo.x, feed.centre().y}, "Nobody is hungry yet", {.size = 17.5f, .color = kFaded});
    else if (!hungry(*land, m_pen, now)) draw.text({feed.lo.x, feed.centre().y}, "They have had enough for now", {.size = 17.5f, .color = kFaded});
    else if (food) {
        if (smallButton(ui, "feed", feed.cutLeft(300.0f).inset(0.0f, 5.0f), std::format("Feed: {}, {} in the yard", uncapital(itemTitle(itemTypes()[*food])), land->stocked(*food)))) order = LandOrder{.order = orderFor(Order::FeedPen, 0), .extra = m_pen};
    } else draw.text({feed.lo.x, feed.centre().y}, "The yard has nothing for them: " + eats, {.size = 17.0f, .color = kRed});

    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(6.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    draw.text({foot.lo.x + 4.0f, foot.centre().y}, "Fed and fond of you, they give more; and two of a kind may have a young one.", {.size = 17.0f, .color = kFaded});

    const bool room = there.size() < type->holds;
    const Scrolled list(ui, "all", r, kRow * static_cast<float>(std::max<size_t>(there.size(), 1)) + 34.0f + kShop * static_cast<float>(sold.size()));
    Rect rows = list.rows;
    if (there.empty()) draw.text(rows.cutTop(kRow).centre(), "Nobody lives here yet.", {.size = 20.0f, .color = kFaded, .align = 0.5f});
    for (size_t i = 0; i < there.size(); ++i) {
        const Beast& b = *there[i];
        const Ui::Scope one(ui, b.id);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        Rect button = row.cutRight(230.0f).inset(4.0f, 11.0f);
        if (m_sure == b.id) {
            if (smallButton(ui, "sure", button.cutLeft(122.0f).inset(2.0f, 0.0f), std::format("Yes, {} gold", worthOf(b, now)))) order = LandOrder{.order = orderFor(Order::SellBeast, 0), .extra = b.id}, m_sure = 0;
            if (smallButton(ui, "keep", button.inset(2.0f, 0.0f), "Keep")) m_sure = 0;
        } else if (smallButton(ui, "sell", button.cutRight(100.0f), "Sell")) m_sure = b.id;
        const std::string name = b.name();
        draw.text({row.lo.x + 12.0f, row.lo.y + 20.0f}, name, {.size = 22.0f, .color = kInk});
        draw.text({row.lo.x + 22.0f + draw.measure(name, {.size = 22.0f}).x, row.lo.y + 21.0f}, b.young(now) ? "young " + b.spec().name : b.spec().name, {.size = 17.0f, .color = kFaded});
        heart(draw, {row.lo.x + 22.0f, row.lo.y + 44.0f}, 8.0f, fade(kRed, 0.25f + 0.0075f * static_cast<float>(b.love)));
        draw.text({row.lo.x + 38.0f, row.lo.y + 44.0f}, feeling(b, now), {.size = 17.0f, .color = b.fedAt(now) <= 0.0f ? kRed : kFaded});
        const float x = row.lo.x + 0.46f * (row.width() + 230.0f) - 20.0f;
        draw.text({x, row.lo.y + 20.0f}, produce(b, now), {.size = 17.5f, .color = b.ripeAt(now) ? kInk : kFaded});
        gauge(draw, {x + 70.0f, row.lo.y + 44.0f}, 70.0f, 0.0f, b.grownAt(now), kGilt);
    }
    draw.text({rows.lo.x + 4.0f, rows.cutTop(34.0f).centre().y}, room ? "To be had from a trader" : "To be had from a trader, if there were room", {.size = 19.0f, .color = kInk});
    for (size_t i = 0; i < sold.size(); ++i) {
        const LivestockType& kind = livestock()[sold[i]];
        const Ui::Scope one(ui, 1000u + sold[i]);
        Rect row = rows.cutTop(kShop);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        if (smallButton(ui, "buy", row.cutRight(150.0f).inset(4.0f, 9.0f), std::format("Buy  {} gold", kind.price), room && gold >= kind.price)) order = LandOrder{.order = orderFor(Order::BuyBeast, sold[i]), .extra = m_pen};
        draw.text({row.lo.x + 12.0f, row.lo.y + 18.0f}, capital(kind.name), {.size = 21.0f, .color = kInk});
        draw.text({row.lo.x + 12.0f, row.lo.y + 40.0f}, kind.about, {.size = 16.5f, .color = kFaded});
    }
    return order;
}

} // namespace game
