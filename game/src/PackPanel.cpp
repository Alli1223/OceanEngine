#include "PackPanel.hpp"

#include "Belt.hpp"
#include "Icons.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <vector>

namespace game {

using namespace ocean;

namespace {
LandOrder about(Order what, size_t slot, const Pack& pack) { return {.order = orderFor(what, static_cast<uint8_t>(slot)), .extra = static_cast<uint16_t>(pack.slots[slot] - 1u)}; }
LandOrder move(size_t from, size_t to) { return {.order = orderFor(Order::PackMove, static_cast<uint8_t>(from)), .extra = static_cast<uint16_t>(to)}; }
std::string useOf(Tool gear) {
    switch (gear) {
    case Tool::Lantern: return "Shines as long as you hold it out. Hold the mouse button to lift it higher.";
    case Tool::Instrument: return "Click to play, T to choose a tune.";
    case Tool::Map: return "Take it in hand to read it. R turns to the next one.";
    case Tool::Spyglass: return "Hold the mouse button to look through it.";
    case Tool::Rod: return "Hold the mouse button to cast. Q / R change the bobber.";
    case Tool::Weapon: return "The crew shares its ammunition and upgrades.";
    default: return "";
    }
}
} // namespace

std::optional<LandOrder> PackPanel::draw(Ui& ui, const GameClient& client, int& chosen) {
    if (!m_open) return std::nullopt;
    const PlayerState& self = client.predicted();
    const Pack& pack = self.pack;
    const Ui::Scope scope(ui, "pack");
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    constexpr float kSlot = 68.0f, kGap = 8.0f, kRows = static_cast<float>(kPackSlots / kBeltSlots);
    const float wide = kBeltSlots * kSlot + (kBeltSlots - 1) * kGap;
    const Rect where = Rect::around(0.5f * ui.screen() - glm::vec2(0.0f, 14.0f), {wide + 76.0f, kRows * (kSlot + kGap) + 300.0f});
    Rect r = panel(ui, where, "What you have with you", 23.0f);
    const float left = r.centre().x - 0.5f * wide;
    const Rect head = r.cutTop(30.0f);
    draw.text({left, head.centre().y}, "Drag things where you want them, or out of the bag to drop them.", {.size = 18.0f, .color = kFaded});
    r.cutTop(6.0f);

    std::optional<size_t> over;
    const auto grid = [&](size_t first, size_t count, float top) {
        for (size_t i = first; i < first + count; ++i) {
            const Ui::Scope one(ui, i);
            const Rect slot = Rect::at({left + static_cast<float>((i - first) % kBeltSlots) * (kSlot + kGap), top + static_cast<float>((i - first) / kBeltSlots) * (kSlot + kGap)}, glm::vec2(kSlot));
            const ItemType* type = pack.at(i);
            const Ui::Dragged hold = ui.drag(ui.id("it"), slot);
            if (ui.mouse() && slot.contains(*ui.mouse())) over = i;
            if (hold.hovered && type && !m_from) m_shown = i;
            if (hold.dragging && type && !m_from) m_from = i, m_shown = i;
            if (hold.clicked && type) m_shown = i;
            packSlot(ui, client, slot, m_from == i ? nullptr : type, first == 0 ? beltKey(i) : nullptr, ui.ease(ui.id("lit"), static_cast<int>(i) == chosen ? 1.0f : 0.0f, 20.0f), ui.ease(ui.id("glow"), over == i || m_shown == i ? 1.0f : 0.0f, 18.0f));
        }
    };
    const auto heading = [&](const char* text) { draw.text({left, r.cutTop(26.0f).centre().y}, text, {.size = 21.0f, .color = kInk, .face = Face::Title}); };
    heading("In the bag");
    grid(kBeltSlots, kPackSlots - kBeltSlots, r.lo.y + 4.0f);
    r.cutTop((kRows - 1.0f) * (kSlot + kGap) + 10.0f);
    heading("On your belt");
    grid(0, kBeltSlots, r.lo.y + 4.0f);
    r.cutTop(kSlot + 18.0f);

    // What it is, and what to do with it
    Rect foot = r;
    rule(draw, left, left + wide, foot.lo.y);
    foot.cutTop(10.0f);
    const bool rodOut = self.lineOut;
    if (const ItemType* type = pack.at(m_shown)) {
        draw.text({left, foot.lo.y + 14.0f}, itemTitle(*type), {.size = 24.0f, .color = kInk});
        draw.text({left, foot.lo.y + 42.0f}, type->about, {.size = 18.0f, .color = kFaded});
        draw.text({left, foot.lo.y + 65.0f}, useOf(type->gear), {.size = 17.0f, .color = kFaded});
        const float right = left + wide;
        const bool locked = type->gear == Tool::Rod && rodOut, stands = self.mode == PlayerMode::Walk && !self.use;
        if (smallButton(ui, "drop", Rect::at({right - 104.0f, foot.lo.y}, {104.0f, 36.0f}), "Drop", !locked && stands)) order = about(Order::PackDrop, m_shown, pack);
        if (self.boat && !isTrader(self.boat) && smallButton(ui, "stow", Rect::at({right - 334.0f, foot.lo.y}, {220.0f, 36.0f}), type->gear == Tool::Rod ? "Back in the rack" : "Into the ship's store", !locked && stands)) order = about(Order::PackStow, m_shown, pack);
        if (smallButton(ui, "hold", Rect::at({right - 104.0f, foot.lo.y + 42.0f}, {104.0f, 36.0f}), "Hold", !locked && !self.carrying)) {
            if (m_shown >= kBeltSlots) { // onto the belt first: into a free place, or in exchange for what is in hand
                size_t to = chosen >= 0 ? static_cast<size_t>(chosen) : 0;
                for (size_t i = kBeltSlots; i-- > 0;)
                    if (!pack.slots[i]) to = i;
                order = move(m_shown, to), chosen = static_cast<int>(to);
            } else chosen = static_cast<int>(m_shown);
            m_open = false;
        }
    } else draw.text({left, foot.lo.y + 20.0f}, "Tools are sold in the main building of an island of your own, by harbour masters and by merchants.", {.size = 18.0f, .color = kFaded});

    if (m_from) { // hangs from the mouse
        const ItemType* type = pack.at(*m_from);
        const auto mouse = ui.mouse();
        if (!type || !mouse) m_from.reset();
        else if (ui.mouseDown()) itemIcon(draw, *type, *mouse, 0.40f * kSlot, 0.92f);
        else {
            if (over) {
                if (*over != *m_from) order = move(*m_from, *over), m_shown = *over;
            } else if (!where.contains(*mouse) && self.mode == PlayerMode::Walk && !self.use && !(type->gear == Tool::Rod && rodOut)) order = about(Order::PackDrop, *m_from, pack);
            m_from.reset();
        }
    }
    return order;
}

void GearCounter::draw(Ui& ui, const GameClient& client, Rect r, bool basics) {
    const Pack& pack = client.predicted().pack;
    const uint32_t gold = client.adventure().gold;
    Canvas& draw = ui.canvas;
    const Ui::Scope scope(ui, "gear");
    constexpr std::array<const char*, 6> kPages{"Tools", "Lanterns", "Music", "Rods", "Weapons", "Sell"};
    constexpr std::array<const char*, 4> kFew{"Tools", "Lanterns", "Music", "Sell"};
    Rect head = r.cutTop(36.0f);
    m_page = std::min(m_page, (basics ? kFew.size() : kPages.size()) - 1);
    if (basics) tabs(ui, "kinds", head, kFew, m_page);
    else tabs(ui, "kinds", head, kPages, m_page);
    const bool selling = m_page + 1 == (basics ? kFew.size() : kPages.size());
    r.cutTop(8.0f);
    const auto on = [&](const ItemType& t) {
        switch (m_page) {
        case 1: return t.gear == Tool::Lantern;
        case 2: return t.gear == Tool::Instrument;
        case 3: return t.gear == Tool::Rod;
        case 4: return t.gear == Tool::Weapon;
        default: return t.gear != Tool::Lantern && t.gear != Tool::Instrument && t.gear != Tool::Rod && t.gear != Tool::Weapon;
        }
    };
    struct Ware {
        uint8_t type;
        size_t slot; // selling: where it is in the pack
    };
    std::vector<Ware> wares;
    if (selling) {
        for (size_t i = 0; i < kPackSlots; ++i)
            if (pack.at(i)) wares.push_back({static_cast<uint8_t>(pack.slots[i] - 1u), i});
    } else {
        for (size_t t = 0; t < itemTypes().size(); ++t)
            if (const ItemType& type = itemTypes()[t]; type.packed() && type.cost > 0 && (!basics || type.market) && on(type)) wares.push_back({static_cast<uint8_t>(t), 0});
        std::ranges::stable_sort(wares, {}, [](const Ware& w) { return itemTypes()[w.type].cost; });
    }
    if (wares.empty()) return draw.text({r.lo.x + 8.0f, r.lo.y + 30.0f}, "You have nothing with you to sell.", {.size = 20.0f, .color = kInk});
    constexpr float kRow = 66.0f;
    const Scrolled list(ui, selling ? "sell" : kPages[m_page], r, kRow * static_cast<float>(wares.size()));
    Rect rows = list.rows;
    for (const Ware& w : wares) {
        const ItemType& type = itemTypes()[w.type];
        const Ui::Scope one(ui, selling ? w.slot + 1000 : w.type);
        const Rect row = rows.cutTop(kRow);
        const auto have = static_cast<int>(std::ranges::count(pack.slots, static_cast<uint8_t>(w.type + 1)));
        if (listRow(ui, r, row, itemTitle(type) + (have && !selling ? have > 1 ? std::format("  (you have {})", have) : "  (you have one)" : ""), type.about, 66.0f) || !m_shown) m_shown = w.type;
        itemIcon(draw, type, {row.lo.x + 33.0f, row.centre().y}, 21.0f);
        if (selling) {
            if (const uint16_t back = gearReturn(w.type); back == 0) draw.text(rowButton(row).centre(), "Worth nothing", {.size = 17.0f, .color = kFaded, .align = 0.5f});
            else if (smallButton(ui, "sell", rowButton(row), std::format("Sell {}", back), true, true)) m_wish = about(Order::SellGear, w.slot, pack);
        } else if (smallButton(ui, "buy", rowButton(row), std::format("Buy {}", type.cost), gold >= type.cost && (!pack.full() || type.gear == Tool::Rod), true)) m_wish = LandOrder{.order = orderFor(Order::BuyGear, w.type)};
    }
}

} // namespace game
