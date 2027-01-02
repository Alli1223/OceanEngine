#include "Belt.hpp"

#include "Icons.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace game {

using namespace ocean;

const char* beltKey(size_t slot) {
    constexpr std::array<const char*, kBeltSlots> kKeys{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
    return slot < kKeys.size() ? kKeys[slot] : "I";
}
std::string keyFor(const Pack& pack, Tool gear, uint8_t kind) {
    const auto slot = pack.find(gear, kind);
    return slot ? beltKey(*slot) : "";
}
std::string takePrompt(const Pack& pack, Tool gear, std::string_view what, std::string_view without) {
    const std::string key = keyFor(pack, gear);
    return key.empty() ? std::string(without) : std::format("{}  {}", key, what);
}

void packSlot(Ui& ui, const GameClient& client, const Rect& where, const ItemType* type, const char* key, float lit, float glow) {
    Canvas& draw = ui.canvas;
    const float size = where.width();
    const Color back = type ? Color(70, 50, 36) : Color(44, 32, 25);
    draw.surface(where, {.fill = ocean::ui::mix(ocean::ui::mix(back, {112, 80, 52}, glow), {250, 234, 198}, lit), .radius = 9.0f, .border = 1.5f + 1.7f * lit, .edge = ocean::ui::mix(type ? Color(128, 96, 64) : Color(78, 59, 45), {255, 190, 72}, lit), .lower = ocean::ui::mix(ocean::ui::mix({50, 35, 26}, back, 0.3f), {232, 200, 146}, lit), .alpha = type ? 1.0f : 0.75f + 0.25f * lit});
    if (type) itemIcon(draw, *type, where.centre() + glm::vec2(0.0f, 2.0f), 0.335f * size);
    if (key) draw.text(where.lo + glm::vec2(7.0f, 10.0f), key, {.size = 14.0f, .color = ocean::ui::mix(type ? kCream : Color(150, 128, 104), kInk, lit)});
    if (!type) return;
    const auto badge = [&](const std::string& text, Color color) {
        const glm::vec2 at = where.hi - glm::vec2(11.0f, 11.0f);
        const float half = std::max(8.5f, 0.5f * draw.measure(text, {.size = 13.0f}).x + 4.5f);
        draw.box({{at.x + 8.5f - 2.0f * half - 1.5f, at.y - 10.0f}, {at.x + 10.0f, at.y + 10.0f}}, kIron, 10.0f);
        draw.box({{at.x + 8.5f - 2.0f * half, at.y - 8.5f}, {at.x + 8.5f, at.y + 8.5f}}, color, 8.5f);
        draw.text({at.x + 8.5f - half, at.y}, text, {.size = 13.0f, .align = 0.5f});
    };
    const AdventureState& a = client.adventure();
    if (type->gear == Tool::Map) {
        if (const size_t maps = a.hunts.size() + a.deliveries.size()) badge(std::to_string(maps), {190, 52, 30});
    } else if (type->gear == Tool::Weapon) {
        if (const Ammo ammo = weapons()[type->kind].ammo; ammo != Ammo::None) badge(std::to_string(a.arsenal.left(ammo)), a.arsenal.left(ammo) ? Color(84, 104, 118) : Color(190, 52, 30));
    } else if (type->gear == Tool::WateringCan) { // how full it is
        if (const float full = static_cast<float>(client.predicted().canful) / kCanful; full > 0.0f) {
            const Rect bar{{where.lo.x + 8.0f, where.hi.y - 9.0f}, {where.hi.x - 8.0f, where.hi.y - 4.0f}};
            draw.box(bar.inset(-1.0f), kIron, 3.0f);
            draw.box({bar.lo, {bar.lo.x + full * bar.width(), bar.hi.y}}, {98, 196, 228}, 2.5f);
        }
    }
}

void Belt::draw(Ui& ui, const GameClient& client, int chosen) {
    constexpr float kSlot = 56.0f, kGap = 6.0f, kEdge = 7.0f;
    Canvas& draw = ui.canvas;
    const Pack& pack = client.predicted().pack;
    const ItemType* type = chosen >= 0 ? pack.at(static_cast<size_t>(chosen)) : nullptr;
    const uint8_t now = type ? pack.slots[static_cast<size_t>(chosen)] : uint8_t{0};
    m_since = chosen != m_chosen || now != m_type ? 0.0f : m_since + ui.dt();
    m_chosen = chosen, m_type = now;

    const Ui::Scope scope(ui, "belt");
    const float width = kBeltSlots * kSlot + (kBeltSlots - 1) * kGap + 2.0f * kEdge;
    const Rect strip = Rect::at({0.5f * (ui.screen().x - width), ui.screen().y - kSlot - 2.0f * kEdge - 8.0f}, {width, kSlot + 2.0f * kEdge});
    const bool busy = client.predicted().carrying > 0; // both arms full: nothing to be taken out
    draw.shadow(strip, 14.0f, 12.0f, 0.40f);
    draw.box(strip, {26, 17, 12, 205}, 14.0f, 1.4f, {112, 82, 52, 220});
    for (size_t i = 0; i < kBeltSlots; ++i) {
        const Ui::Scope one(ui, i);
        const float lit = ui.ease(ui.id("lit"), static_cast<int>(i) == chosen && !busy ? 1.0f : 0.0f, 20.0f);
        const Rect slot = Rect::at(strip.lo + glm::vec2(kEdge + static_cast<float>(i) * (kSlot + kGap), kEdge), glm::vec2(kSlot)).inset(-3.0f * lit).moved({0.0f, -4.0f * lit});
        packSlot(ui, client, slot, pack.at(i), beltKey(i), lit);
        if (lit > 0.5f && type && m_since < 2.6f) {
            const float alpha = std::min(2.0f * (2.6f - m_since), 1.0f);
            const std::string name = itemTitle(*type);
            const Rect tag = Rect::around({slot.centre().x, slot.lo.y - 17.0f}, {draw.measure(name, {.size = 17.0f}).x + 22.0f, 25.0f});
            draw.box(tag, fade({26, 17, 12, 225}, alpha), 8.0f);
            draw.text(tag.centre(), name, {.size = 17.0f, .color = fade(kGold, alpha), .align = 0.5f});
        }
    }
    if (busy) draw.box(strip, {26, 17, 12, 120}, 14.0f);
}

} // namespace game
