#include "TacklePanel.hpp"

#include "FishingHud.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {

constexpr float kRow = 62.0f;
std::string capital(std::string s) {
    s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
std::string bareName(const char* name) { // without its article
    ItemType t;
    t.name = name;
    return itemTitle(t);
}
std::string rodFacts(const RodType& r) { return std::format("Holds {:.0f} kg     Winds {:.1f} m/s     {:.0f} m of line", static_cast<double>(r.strength / 9.81f), static_cast<double>(r.reel), static_cast<double>(r.line)); }

// Two lines of writing and room for a button on the right. True if the mouse is on it.
bool entry(Ui& ui, const Rect& list, const Rect& row, const std::string& title, const std::string& more, float indent = 10.0f, float room = 130.0f) {
    Canvas& draw = ui.canvas;
    const bool on = ui.mouse() && row.contains(*ui.mouse()) && list.contains(*ui.mouse());
    if (const float lit = ui.ease(ui.id("row"), on ? 1.0f : 0.0f, 18.0f); lit > 0.01f) draw.box(row.inset(0.0f, 1.0f), {190, 124, 44, static_cast<int>(95.0f * lit)}, 5.0f);
    draw.text({row.lo.x + indent, row.lo.y + 19.0f}, title, {.size = 21.0f, .color = kInk});
    draw.pushClip({row.lo, {row.hi.x - room, row.hi.y}});
    draw.text({row.lo.x + indent, row.lo.y + 43.0f}, more, {.size = 17.0f, .color = kFaded});
    draw.popClip();
    return on;
}
Rect button(const Rect& row) { return {{row.hi.x - 126.0f, row.lo.y + 13.0f}, {row.hi.x - 6.0f, row.hi.y - 13.0f}}; }

} // namespace

std::optional<uint16_t> TacklePanel::shop(Ui& ui, const GameClient& client, const Rect& where) {
    const TackleBox& box = client.tackle();
    const uint32_t gold = client.adventure().gold;
    std::optional<uint16_t> order;
    const Scrolled list(ui, "tackle", where, kRow * static_cast<float>(kRodCount + kBobberCount - 3));
    Rect rows = list.rows;
    for (size_t i = 0; i < kRodCount; ++i) {
        const RodType& r = rodType(static_cast<RodKind>(i));
        if (r.price == 0) continue;
        const Ui::Scope one(ui, i);
        const Rect row = rows.cutTop(kRow);
        entry(ui, where, row, bareName(r.name) + (box.rods[i] ? std::format("  (have {})", box.rods[i]) : ""), rodFacts(r) + "     " + r.remark);
        if (smallButton(ui, "buy", button(row), std::format("Buy {}", r.price), gold >= r.price && box.rods[i] < 9, true)) order = orderFor(Order::BuyRod, static_cast<uint8_t>(i));
    }
    for (size_t i = 0; i < kBobberCount; ++i) {
        const BobberType& b = bobberType(static_cast<BobberKind>(i));
        if (b.price == 0) continue;
        const Ui::Scope one(ui, 100 + i);
        const Rect row = rows.cutTop(kRow);
        const bool have = box.has(static_cast<BobberKind>(i));
        entry(ui, where, row, bareName(b.name) + " (bobber)", b.remark);
        if (have) ui.canvas.text(button(row).centre(), "Have it", {.size = 18.0f, .color = kFaded, .align = 0.5f});
        else if (smallButton(ui, "buy", button(row), std::format("Buy {}", b.price), gold >= b.price, true)) order = orderFor(Order::BuyBobber, static_cast<uint8_t>(i));
    }
    return order;
}

std::optional<uint16_t> TacklePanel::chest(Ui& ui, const GameClient& client, Rect r) {
    const TackleBox& box = client.tackle();
    const size_t count = m_chest ? stowedIn(box, m_chest) : 0;
    if (count == 0) {
        ui.canvas.text({r.lo.x, r.lo.y + 26.0f}, "There are no fish in it. Bring one here and press F to put it away.", {.size = 20.0f, .color = kInk, .wrap = r.width()});
        return std::nullopt;
    }
    std::optional<uint16_t> order;
    const Scrolled list(ui, "fish", r, kRow * static_cast<float>(count));
    Rect rows = list.rows;
    for (size_t i = 0; i < box.larder.size(); ++i) {
        const Stowed& s = box.larder[i];
        if (s.chest != m_chest || !itemTypes()[s.type].isFish()) continue;
        const Ui::Scope one(ui, i);
        const Rect row = rows.cutTop(kRow);
        const FishKind kind = itemTypes()[s.type].fishKind();
        if (entry(ui, r, row, capital(itemName(s.type, s.worth)), std::format("{}, worth {} gold", weightText(fishWeight(s.worth)), fishPrice(kind, s.worth)), 96.0f) || !m_shown) m_shown = Shown{fishMesh(kind, fishDone(s.worth)), 0.6f};
        fishPicture(ui.canvas, kind, {row.lo.x + 48.0f, row.centre().y + 2.0f}, 66.0f);
        if (smallButton(ui, "take", button(row), "Take out", client.predicted().carrying == 0)) order = orderFor(Order::TakeStowed, static_cast<uint8_t>(i)), m_view = View::Closed;
    }
    return order;
}

std::optional<uint16_t> TacklePanel::draw(Ui& ui, const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    const PlayerState& self = client.predicted();
    if (m_view == View::Chest && !chestInReach(self, client.ships(), m_chest)) return close(), std::nullopt; // walked away
    const TackleBox& box = client.tackle();
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "tackle box");
    const float high = std::min(700.0f, screen.y - 150.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 22.0f}, {std::min(680.0f, 0.56f * screen.x), high}), m_view == View::Chest ? "The fish chest" : "Fishing tackle", 19.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close");
    const auto say = [&](const std::string& text) { draw.text({foot.lo.x, foot.centre().y}, text, {.size = 18.0f, .color = kFaded}); };
    std::optional<uint16_t> order;
    if (m_view == View::Chest) {
        say(std::format("{} of {} places taken", m_chest ? stowedIn(box, m_chest) : 0, kChestRoom));
        order = chest(ui, client, r);
        if (shut || !isOpen()) close();
        return order;
    }
    constexpr std::array<const char*, 3> kPages{"Rods", "Bobbers", "Catch book"};
    const size_t before = m_page;
    tabs(ui, "pages", r.cutTop(36.0f), kPages, m_page);
    if (before != m_page) m_shown.reset();
    r.cutTop(10.0f);
    if (m_page == 0) {
        const bool here = rackInReach(self, client.ships()) != nullptr;
        const auto rack = client.rack();
        say(here ? "The merchant in a village sells better ones." : "Go to the rack aboard to change your rod.");
        const auto known = static_cast<size_t>(std::ranges::count_if(box.rods, [](uint8_t n) { return n > 0; }));
        const Scrolled list(ui, "rods", r, kRow * static_cast<float>(known));
        Rect rows = list.rows;
        for (size_t i = 0; i < kRodCount; ++i) {
            if (!box.rods[i]) continue;
            const Ui::Scope one(ui, i);
            const RodType& rod = rodType(static_cast<RodKind>(i));
            const bool mine = self.rod == i + 1;
            const Rect row = rows.cutTop(kRow);
            if (entry(ui, r, row, std::format("{}  {}", bareName(rod.name), mine ? "(yours)" : std::format("x{}", rack[i])), rodFacts(rod)) || !m_shown) m_shown = Shown{rodMesh(static_cast<RodKind>(i)), 0.62f * rod.length};
            if (mine) continue;
            if (smallButton(ui, "take", button(row), rack[i] ? "Take it" : "All out", here && rack[i] > 0 && !self.carrying)) order = orderFor(Order::TakeRod, static_cast<uint8_t>(i)), m_view = View::Closed;
        }
    } else if (m_page == 1) {
        say("With the rod in hand, Q and R change the bobber too.");
        const Scrolled list(ui, "bobbers", r, kRow * static_cast<float>(kBobberCount));
        Rect rows = list.rows;
        for (size_t i = 0; i < kBobberCount; ++i) {
            const auto kind = static_cast<BobberKind>(i);
            const Ui::Scope one(ui, i);
            const BobberType& b = bobberType(kind);
            const Rect row = rows.cutTop(kRow);
            if (entry(ui, r, row, bareName(b.name), b.remark) || !m_shown) m_shown = Shown{bobberMesh(kind), 0.12f};
            if (self.bobber == i) draw.text(button(row).centre(), "On the line", {.size = 18.0f, .color = kGilt, .align = 0.5f});
            else if (box.has(kind)) { if (smallButton(ui, "use", button(row), "Tie it on", !self.lineOut)) order = orderFor(Order::ChooseBobber, static_cast<uint8_t>(i)); }
            else draw.text(button(row).centre(), std::format("{} gold", b.price), {.size = 18.0f, .color = kFaded, .align = 0.5f});
        }
    } else {
        const auto found = std::ranges::count_if(box.book, [](const CatchRecord& c) { return c.count > 0; });
        say(std::format("{} of {} kinds caught", found, kFishKindCount));
        const Scrolled list(ui, "book", r, kRow * static_cast<float>(kFishKindCount));
        Rect rows = list.rows;
        for (size_t i = 0; i < kFishKindCount; ++i) {
            const auto kind = static_cast<FishKind>(i);
            const CatchRecord& c = box.book[i];
            const FishType& f = fishType(kind);
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kRow);
            const bool on = entry(ui, r, row, c.count ? bareName(f.name) : "???", c.count ? f.remark : f.where, 96.0f, c.count ? 140.0f : 0.0f);
            if (c.count && (on || !m_shown)) m_shown = Shown{fishMesh(kind, Doneness::Raw), 0.6f};
            fishPicture(draw, kind, {row.lo.x + 48.0f, row.centre().y + 2.0f}, 66.0f, c.count > 0);
            if (!c.count) continue;
            draw.text({row.hi.x - 10.0f, row.lo.y + 19.0f}, std::format("x{}", c.count), {.size = 19.0f, .color = kInk, .align = 1.0f});
            draw.text({row.hi.x - 10.0f, row.lo.y + 43.0f}, "best " + weightText(fishWeight(c.best)), {.size = 17.0f, .color = kGilt, .align = 1.0f});
        }
    }
    if (shut || !isOpen()) close();
    return order;
}

} // namespace game
