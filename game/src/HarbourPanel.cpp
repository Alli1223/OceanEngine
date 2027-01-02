#include "HarbourPanel.hpp"

#include <engine/boats/Shipyard.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {

constexpr float kRow = 62.0f, kChoice = 46.0f, kSwatch = 41.0f, kGap = 7.0f;

Color onScreen(glm::vec3 linear) {
    const auto channel = [](float v) { return static_cast<uint8_t>(std::lround(255.0f * std::pow(std::clamp(v, 0.0f, 1.0f), 1.0f / 2.2f))); };
    return Color(channel(linear.x), channel(linear.y), channel(linear.z));
}

// As shaders/mesh.frag dyes them
void sail(Canvas& draw, const Rect& where, const Shipyard& yard) {
    const Color cloth = onScreen(choices(LookPart::SailColour)[yard.chosen(LookPart::SailColour)].color), second = onScreen(choices(LookPart::PatternColour)[yard.chosen(LookPart::PatternColour)].color);
    const float w = where.width(), h = where.hi.y - where.lo.y, step = w / 7.0f;
    draw.box({where.lo - glm::vec2(8.0f, 7.0f), {where.hi.x + 8.0f, where.lo.y}}, kDarkWood, 3.0f); // the yard
    draw.pushClip(where);
    draw.rect(where.lo, where.hi, cloth);
    const auto pattern = yard.chosen(LookPart::SailPattern);
    const int rows = static_cast<int>(std::ceil(h / step));
    for (int i = 0; i < 7; ++i) {
        const float x = where.lo.x + static_cast<float>(i) * step;
        if (pattern == 1 && i % 2) draw.rect({x, where.lo.y}, {x + step, where.hi.y}, second);
        for (int k = 0; k < rows; ++k) {
            const glm::vec2 at{x, where.lo.y + static_cast<float>(k) * step};
            if ((pattern == 2 && k % 2) || (pattern == 4 && (i + k) % 2)) draw.rect(at, at + step, second);
            if (pattern == 5) draw.circle(at + 0.5f * step, 0.28f * step, second);
        }
    }
    if (pattern == 3)
        for (float x = -h; x < w; x += 2.8f * step) {
            const std::array<glm::vec2, 4> band{glm::vec2(where.lo.x + x, where.hi.y), glm::vec2(where.lo.x + x + 1.4f * step, where.hi.y), glm::vec2(where.lo.x + x + h + 1.4f * step, where.lo.y), glm::vec2(where.lo.x + x + h, where.lo.y)};
            draw.polygon(band, second);
        }
    draw.popClip();
}

} // namespace

std::optional<uint16_t> HarbourPanel::draw(Ui& ui, const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    if (!nearTownsperson(client.predicted(), TownRole::HarbourMaster, client.boats(), *client.simulation())) return close(), std::nullopt; // walked away
    const Shipyard& yard = client.adventure().yard;
    const uint32_t gold = client.adventure().gold;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "harbour");
    const float high = std::min(700.0f, screen.y - 150.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 22.0f}, {std::min(680.0f, 0.56f * screen.x), high}), "The harbour master", 31.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close");
    goldTag(draw, {foot.hi.x - 12.0f, foot.centre().y}, gold, 24.0f, kInk);
    draw.text({foot.lo.x, foot.centre().y}, m_page == 3 ? "It goes into your bag (I). Used things fetch half." : "The whole crew shares what you buy.", {.size = 18.0f, .color = kFaded});
    constexpr std::array<const char*, 4> kPages{"Rowing boats", "Sails", "Ship", "Tools and things"};
    tabs(ui, "pages", r.cutTop(36.0f), kPages, m_page);
    r.cutTop(12.0f);
    m_wheel.reset();
    std::optional<uint16_t> order;
    gear.begin();
    if (m_page == 3) {
        gear.draw(ui, client, r, false);
        if (shut) close();
        return std::nullopt;
    }
    const auto have = [&](const Rect& row, const char* words) { draw.text(rowButton(row).centre(), words, {.size = 18.0f, .color = kFaded, .align = 0.5f}); };

    // One part of the ship: its name, what is chosen, and a patch of colour for every choice
    const auto colours = [&](Rect& from, LookPart part) {
        const auto all = choices(part);
        const Ui::Scope one(ui, static_cast<int>(part));
        const Rect head = from.cutTop(28.0f);
        size_t told = yard.chosen(part);
        const int across = std::max(static_cast<int>((head.width() + kGap) / (kSwatch + kGap)), 1), rows = (static_cast<int>(all.size()) + across - 1) / across;
        const Rect field = from.cutTop(static_cast<float>(rows) * (kSwatch + kGap) + 8.0f);
        for (size_t i = 0; i < all.size(); ++i) {
            const Ui::Scope each(ui, i);
            const glm::vec2 at = field.lo + (kSwatch + kGap) * glm::vec2(static_cast<float>(static_cast<int>(i) % across), static_cast<float>(static_cast<int>(i) / across));
            const Rect patch = Rect::at(at, {kSwatch, kSwatch});
            const auto press = ui.button(ui.id("patch"), patch);
            if (press.hovered) told = i;
            const bool on = yard.chosen(part) == i, own = yard.has(part, i);
            if (on) draw.box({patch.lo - 3.5f, patch.hi + 3.5f}, kRed, 9.0f);
            draw.box(patch, onScreen(all[i].color), 7.0f, 2.0f, press.hovered ? kCream : kDarkWood);
            if (!own) coin(draw, patch.hi - 9.0f, 7.0f);
            if (press.clicked && !on && (own || gold >= all[i].price)) order = orderFor(Order::ChooseLook, lookOf(part, i));
        }
        draw.text({head.lo.x, head.centre().y}, partName(part), {.size = 21.0f, .color = kInk});
        const LookChoice& c = all[told];
        draw.text({head.hi.x, head.centre().y}, yard.has(part, told) ? std::string(c.name) : std::format("{}, {} gold", c.name, c.price), {.size = 18.0f, .color = gold >= c.price || yard.has(part, told) ? kFaded : kRed, .align = 1.0f});
    };
    // ... or a row with a button
    const auto rowsOf = [&](Rect& from, LookPart part) {
        const auto all = choices(part);
        const Ui::Scope one(ui, static_cast<int>(part));
        for (size_t i = 0; i < all.size(); ++i) {
            const Ui::Scope each(ui, i);
            const Rect row = from.cutTop(kChoice);
            const bool hot = listRow(ui, r, row, all[i].name, "", 10.0f);
            if (part == LookPart::Wheel && (hot || (!m_wheel && yard.chosen(part) == i))) m_wheel = std::array{PropKind::ShipWheel, PropKind::WheelBrass, PropKind::WheelIron, PropKind::WheelGilded}[i];
            if (yard.chosen(part) == i) have(row, "Fitted");
            else if (yard.has(part, i)) {
                if (smallButton(ui, "fit", rowButton(row), "Fit")) order = orderFor(Order::ChooseLook, lookOf(part, i));
            } else if (smallButton(ui, "buy", rowButton(row), std::format("Buy {}", all[i].price), gold >= all[i].price, true)) order = orderFor(Order::ChooseLook, lookOf(part, i));
        }
    };

    if (m_page == 0) {
        const Scrolled list(ui, "boats", r, kRow * static_cast<float>(1 + kRefitCount) + 170.0f);
        Rect rows = list.rows;
        const Rect first = rows.cutTop(kRow);
        listRow(ui, r, first, "Another rowing boat", yard.boats ? std::format("You have bought {} of {}", yard.boats, kMostExtraBoats) : "In your davits, or on a rope astern", 10.0f);
        if (yard.boats >= kMostExtraBoats) have(first, "No more room");
        else if (smallButton(ui, "boat", rowButton(first), std::format("Buy {}", kBoatPrice), gold >= kBoatPrice, true)) order = orderFor(Order::BuyBoat, 0);
        for (size_t i = 0; i < kRefitCount; ++i) {
            const RefitType& t = refitType(static_cast<Refit>(i));
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kRow);
            listRow(ui, r, row, t.name, t.words, 10.0f);
            if (yard.has(static_cast<Refit>(i))) have(row, "Fitted");
            else if (smallButton(ui, "refit", rowButton(row), std::format("Buy {}", t.price), gold >= t.price, true)) order = orderFor(Order::BuyRefit, static_cast<uint8_t>(i));
        }
        rows.cutTop(12.0f);
        colours(rows, LookPart::BoatPaint);
    } else if (m_page == 1) {
        Rect picture = r.cutTop(std::min(190.0f, 0.36f * high)).inset(0.0f, 10.0f);
        const glm::vec2 middle = picture.centre();
        const float half = 0.5f * (picture.hi.y - picture.lo.y);
        sail(draw, {{middle.x - 1.35f * half, picture.lo.y}, {middle.x + 1.35f * half, picture.hi.y}}, yard);
        const Scrolled list(ui, "sails", r, 2.0f * (28.0f + 2.0f * (kSwatch + kGap) + 8.0f) + kChoice * static_cast<float>(choices(LookPart::SailPattern).size()));
        Rect rows = list.rows;
        colours(rows, LookPart::SailColour);
        rowsOf(rows, LookPart::SailPattern);
        colours(rows, LookPart::PatternColour);
    } else {
        const Scrolled list(ui, "ship", r, kChoice * static_cast<float>(choices(LookPart::Wheel).size()) + 40.0f + 2.0f * (28.0f + 2.0f * (kSwatch + kGap) + 8.0f));
        Rect rows = list.rows;
        draw.text({rows.lo.x, rows.cutTop(28.0f).centre().y}, partName(LookPart::Wheel), {.size = 21.0f, .color = kInk});
        rowsOf(rows, LookPart::Wheel);
        rows.cutTop(12.0f);
        colours(rows, LookPart::Flag);
        colours(rows, LookPart::Lanterns);
    }
    if (shut) close();
    return order;
}

} // namespace game
