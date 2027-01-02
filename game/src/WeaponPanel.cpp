#include "WeaponPanel.hpp"

#include "Icons.hpp"
#include <engine/combat/Weapons.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {

constexpr float kRow = 62.0f;

// How good that is, 0..1, among weapons of its kind
struct Merit {
    const char* name;
    float share;
};
std::array<Merit, 4> merits(const WeaponType& type, const WeaponStats& s) {
    const bool blade = type.kind == WeaponKind::Blade;
    const float force = s.push * std::sqrt(static_cast<float>(type.pellets));
    return {{{"Force", force / 16.0f}, {blade ? "Reach" : "Range", blade ? s.speed / 3.2f : s.speed / 190.0f}, {"Aim", blade ? -1.0f : 1.0f - s.spread / 0.095f}, {"Quickness", 1.0f - s.ready / (blade ? 1.3f : 4.4f)}}};
}

} // namespace

void WeaponPanel::compare(Ui& ui, const Arsenal& own, Rect where) const {
    if (!m_shown) return;
    Canvas& draw = ui.canvas;
    const WeaponType& type = weapons()[*m_shown];
    Arsenal better = own;
    if (m_tried) better.weapons[*m_shown].upgrades = static_cast<uint8_t>(better.weapons[*m_shown].upgrades | 1u << *m_tried);
    const auto now = merits(type, own.stats(*m_shown)), then = merits(type, better.stats(*m_shown));
    rule(draw, where.lo.x, where.hi.x, where.lo.y);
    draw.text({where.lo.x + 10.0f, where.lo.y + 24.0f}, type.name, {.size = 23.0f, .color = kInk});
    const std::string needs = type.ammo == Ammo::None ? "Needs no ammunition" : std::format("Fires {}: {} left", ammoType(type.ammo).name, own.left(type.ammo));
    draw.text({where.hi.x - 10.0f, where.lo.y + 24.0f}, needs, {.size = 18.0f, .color = kFaded, .align = 1.0f});
    const float half = 0.5f * where.width();
    size_t place = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        if (now[i].share < 0.0f) continue;
        const float left = where.lo.x + 10.0f + static_cast<float>(place % 2) * half, y = where.lo.y + 56.0f + 28.0f * static_cast<float>(place / 2);
        ++place;
        draw.text({left, y}, now[i].name, {.size = 18.0f, .color = kInk});
        const glm::vec2 at{left + 98.0f + 0.5f * (half - 128.0f), y};
        const float long_ = 0.5f * (half - 128.0f), before = std::clamp(now[i].share, 0.04f, 1.0f), after = std::clamp(then[i].share, 0.04f, 1.0f);
        gauge(draw, at, long_, 0.0f, std::max(before, after), after > before + 0.005f ? Color(120, 175, 110) : Color(226, 164, 66));
        if (after > before + 0.005f) draw.box({{at.x - long_, y - 5.0f}, {at.x - long_ + 2.0f * long_ * before, y + 5.0f}}, Color(226, 164, 66), 4.0f);
    }
}

std::optional<uint16_t> WeaponPanel::draw(Ui& ui, const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    if (!nearTownsperson(client.predicted(), TownRole::Weaponsmith, client.boats(), *client.simulation())) return close(), std::nullopt; // walked away
    const Arsenal& own = client.adventure().arsenal;
    const uint32_t gold = client.adventure().gold;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "weaponsmith");
    const float high = std::min(720.0f, screen.y - 150.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 22.0f}, {std::min(680.0f, 0.56f * screen.x), high}), "The weaponsmith", 23.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close");
    goldTag(draw, {foot.hi.x - 12.0f, foot.centre().y}, gold, 24.0f, kInk);
    draw.text({foot.lo.x, foot.centre().y}, "Ammunition and upgrades are for the whole crew.", {.size = 18.0f, .color = kFaded});
    constexpr std::array<const char*, 3> kPages{"Weapons", "Upgrades", "Ammunition"};
    const size_t before = m_page;
    tabs(ui, "pages", r.cutTop(36.0f), kPages, m_page);
    if (before != m_page) m_shown.reset();
    r.cutTop(10.0f);
    m_tried.reset();
    std::optional<uint16_t> order;
    const auto have = [&](const Rect& row, const char* words) { draw.text(rowButton(row).centre(), words, {.size = 18.0f, .color = kFaded, .align = 0.5f}); };

    if (m_page == 0) {
        const Rect facts = r.cutBottom(118.0f);
        r.cutBottom(6.0f);
        {
            const Scrolled list(ui, "weapons", r, kRow * static_cast<float>(weapons().size()));
            Rect rows = list.rows;
            for (uint8_t i = 0; i < weapons().size(); ++i) {
                const WeaponType& w = weapons()[i];
                const Ui::Scope one(ui, i);
                const Rect row = rows.cutTop(kRow);
                if (listRow(ui, r, row, w.name + (client.predicted().pack.find(Tool::Weapon, i) ? "  (you have one)" : ""), w.words, 62.0f) || !m_shown) m_shown = i;
                weaponIcon(draw, w.hold, {row.lo.x + 30.0f, row.centre().y}, 19.0f);
                if (smallButton(ui, "buy", rowButton(row), std::format("Buy {}", w.price), gold >= w.price && !client.predicted().pack.full(), true)) order = orderFor(Order::BuyWeapon, i);
            }
        }
        compare(ui, own, facts);
    } else if (m_page == 1) {
        struct Offer {
            uint8_t weapon;
            size_t which;
        };
        std::vector<Offer> offers;
        for (uint8_t w = 0; w < weapons().size(); ++w)
            for (size_t k = 0; own.owns(w) && k < upgradesFor(w).size(); ++k) offers.push_back({w, k});
        if (offers.empty()) {
            draw.text({r.lo.x, r.lo.y + 26.0f}, "Upgrades are for weapons that you have. Buy one first.", {.size = 20.0f, .color = kInk, .wrap = r.width()});
        } else {
            const Rect facts = r.cutBottom(118.0f);
            r.cutBottom(6.0f);
            {
                const Scrolled list(ui, "upgrades", r, kRow * static_cast<float>(offers.size()));
                Rect rows = list.rows;
                for (const Offer& o : offers) {
                    const WeaponType& w = weapons()[o.weapon];
                    const UpgradeType& u = *upgradesFor(o.weapon)[o.which];
                    const Ui::Scope one(ui, upgradeOf(o.weapon, o.which));
                    const Rect row = rows.cutTop(kRow);
                    const bool fitted = own.weapons[o.weapon].upgrades >> o.which & 1, on = listRow(ui, r, row, u.name, std::format("{}.  {}", w.name, u.words), 62.0f);
                    if (on || !m_shown) m_shown = o.weapon;
                    if (on && !fitted) m_tried = o.which;
                    weaponIcon(draw, w.hold, {row.lo.x + 30.0f, row.centre().y}, 19.0f);
                    const uint16_t price = upgradePrice(o.weapon, o.which);
                    if (fitted) have(row, "Fitted");
                    else if (smallButton(ui, "buy", rowButton(row), std::format("Buy {}", price), gold >= price, true)) order = orderFor(Order::BuyUpgrade, upgradeOf(o.weapon, o.which));
                }
            }
            compare(ui, own, facts);
        }
    } else {
        const Scrolled list(ui, "ammunition", r, kRow * static_cast<float>(static_cast<size_t>(Ammo::Count) - 1));
        Rect rows = list.rows;
        for (size_t i = 1; i < static_cast<size_t>(Ammo::Count); ++i) {
            const auto kind = static_cast<Ammo>(i);
            const AmmoType& a = ammoType(kind);
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kRow);
            std::string users;
            std::optional<uint8_t> first;
            for (uint8_t w = 0; w < weapons().size(); ++w)
                if (weapons()[w].ammo == kind) users += (users.empty() ? "For the " : " and the ") + uncapital(weapons()[w].name), first = first ? first : w;
            if ((listRow(ui, r, row, std::format("{} {}", a.bundle, a.name), std::format("{}.  You have {}", users, own.left(kind)), 62.0f) || !m_shown) && first) m_shown = first;
            if (first) weaponIcon(draw, weapons()[*first].hold, {row.lo.x + 30.0f, row.centre().y}, 19.0f);
            if (own.left(kind) >= kMostAmmo) have(row, "Chest is full");
            else if (smallButton(ui, "buy", rowButton(row), std::format("Buy {}", a.price), gold >= a.price, true)) order = orderFor(Order::BuyAmmo, static_cast<uint8_t>(i));
        }
    }
    if (shut) close();
    return order;
}

} // namespace game
