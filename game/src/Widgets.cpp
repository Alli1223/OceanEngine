#include "Widgets.hpp"

#include <engine/characters/Appearance.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <vector>

namespace game {

using ocean::ui::mix;
using ocean::ui::Surface;

namespace {

constexpr Color kClear{0, 0, 0, 0};

glm::vec2 turned(glm::vec2 v, float angle) { return {std::cos(angle) * v.x - std::sin(angle) * v.y, std::sin(angle) * v.x + std::cos(angle) * v.y}; }

void stroke(Canvas& draw, glm::vec2 a, glm::vec2 b, float width, Color color) { // with round ends
    const glm::vec2 d = b - a;
    const float length = glm::length(d) + width;
    draw.surface(Rect::around(0.5f * (a + b), {length, width}), {.fill = color, .radius = 0.5f * width, .angle = std::atan2(d.y, d.x)});
}

// Around what the keyboard has chosen
void focusRing(Canvas& draw, const Rect& where, const Ui::Response& r, float radius) {
    if (r.focused) draw.box(where.inset(-4.0f), kClear, radius + 4.0f, 2.0f, kGold);
}

} // namespace

// -------------------------------------------------------------------------------------------------
// Boards and papers

void nail(Canvas& draw, glm::vec2 at, float radius) {
    draw.circle(at + glm::vec2(0.0f, 0.35f * radius), 1.25f * radius, {0, 0, 0, 110});
    draw.circle(at, radius, {58, 48, 42});
    draw.circle(at - glm::vec2(0.25f * radius), 0.45f * radius, {150, 136, 120});
}

void board(Canvas& draw, const Rect& where, float seed, float glow, float angle, Color wood) {
    draw.surface(where.moved({0.0f, 5.0f}), {.material = Material::Shadow, .fill = {0, 0, 0}, .radius = 6.0f, .soft = 9.0f, .alpha = 0.55f, .angle = angle});
    draw.surface(where, {.material = Material::Wood, .fill = wood, .radius = 6.0f, .border = 2.0f, .edge = kIron, .seed = seed, .glow = glow, .angle = angle});
}

void sheet(Canvas& draw, const Rect& where, float seed, float rough, float alpha) {
    draw.shadow(where, 3.0f, 9.0f, 0.5f * alpha, {2.0f, 4.0f});
    draw.surface(where, {.material = Material::Paper, .fill = kPaper, .radius = 3.0f, .border = 1.3f, .edge = {112, 72, 34}, .soft = rough, .seed = seed, .alpha = alpha});
}

void plate(Canvas& draw, const Rect& where, float strength) {
    draw.surface(where, {.material = Material::Shadow, .fill = {22, 12, 5}, .radius = 0.5f * std::min(where.height(), 26.0f), .soft = 9.0f, .alpha = 0.62f * strength});
}

Rect panel(Ui& ui, const Rect& where, std::string_view title, float seed) {
    Canvas& draw = ui.canvas;
    ui.claimMouse();
    draw.shadow(where, 12.0f, 34.0f, 0.65f, {0.0f, 10.0f});
    draw.surface(where, {.material = Material::Wood, .fill = kDarkWood, .radius = 11.0f, .border = 2.5f, .edge = kIron, .seed = seed, .plank = 44.0f});
    const Rect inner = where.inset(17.0f);
    draw.box(inner.inset(-3.0f), {20, 11, 5, 190}, 5.0f); // the paper lies in a hollow
    draw.surface(inner, {.material = Material::Paper, .fill = kPaper, .radius = 3.0f, .border = 1.3f, .edge = {112, 72, 34}, .soft = 2.5f, .seed = seed});
    for (const glm::vec2 corner : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(0, 1), glm::vec2(1, 1)}) { // brass corners
        const glm::vec2 in = 1.0f - 2.0f * corner, p = glm::mix(where.lo, where.hi, corner);
        const auto arm = [&](glm::vec2 size) {
            const Rect r{glm::min(p - 3.0f * in, p - 3.0f * in + size * in), glm::max(p - 3.0f * in, p - 3.0f * in + size * in)};
            draw.surface(r, {.material = Material::Brass, .fill = kBrass, .radius = 5.0f, .border = 1.5f, .edge = {70, 42, 12}, .seed = seed + corner.x});
        };
        arm({58.0f, 19.0f});
        arm({19.0f, 58.0f});
        nail(draw, p + 6.5f * in, 2.8f);
        nail(draw, p + glm::vec2(45.0f, 6.5f) * in, 2.8f);
        nail(draw, p + glm::vec2(6.5f, 45.0f) * in, 2.8f);
    }
    Rect content = inner.inset(20.0f, 14.0f);
    if (!title.empty()) {
        const TextStyle style{.size = 34.0f, .color = kCream, .face = Face::Title, .align = 0.5f, .outline = 1.6f, .outlineColor = kIron, .shadow = 0.6f};
        const float width = draw.measure(title, style).x + 96.0f;
        const Rect sign = Rect::around({where.centre().x, where.lo.y + 7.0f}, {width, 56.0f});
        board(draw, sign, seed + 0.5f, 0.10f);
        nail(draw, {sign.lo.x + 16.0f, sign.centre().y});
        nail(draw, {sign.hi.x - 16.0f, sign.centre().y});
        draw.text(sign.centre(), title, style);
        content.lo.y += 16.0f;
    }
    return content;
}

void rule(Canvas& draw, float left, float right, float y) {
    draw.line({left, y}, {right, y}, fade(kInk, 0.35f), 1.5f);
    const float x = 0.5f * (left + right);
    const std::array<glm::vec2, 4> diamond{glm::vec2(x - 7.0f, y), {x, y - 4.0f}, {x + 7.0f, y}, {x, y + 4.0f}};
    draw.polygon(diamond, mix(kPaper, kInk, 0.6f));
}

void coin(Canvas& draw, glm::vec2 at, float r) {
    draw.circle(at + glm::vec2(0.0f, 0.12f * r), 1.06f * r, {70, 40, 6, 200});
    draw.surface(Rect::around(at, glm::vec2(2.0f * r)), {.fill = {255, 212, 92}, .radius = r, .border = 0.16f * r, .edge = {168, 104, 18}, .lower = {226, 158, 44}});
    draw.ring(at, 0.60f * r, {190, 122, 26}, 0.12f * r);
    const float s = 0.34f * r;
    const std::array<glm::vec2, 4> star{at + glm::vec2(0.0f, -s), at + glm::vec2(0.7f * s, 0.0f), at + glm::vec2(0.0f, s), at + glm::vec2(-0.7f * s, 0.0f)};
    draw.polygon(star, {190, 122, 26});
}

void heart(Canvas& draw, glm::vec2 at, float radius, Color color) {
    std::array<glm::vec2, 24> points{};
    for (size_t i = 0; i < points.size(); ++i) {
        const float t = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(points.size()), s = std::sin(t);
        points[i] = at + radius / 16.0f * glm::vec2(16.0f * s * s * s, -13.0f * std::cos(t) + 5.0f * std::cos(2.0f * t) + 2.0f * std::cos(3.0f * t) + std::cos(4.0f * t));
    }
    draw.polygon(points, color);
}
void goldTag(Canvas& draw, glm::vec2 at, uint32_t gold, float size, Color color) {
    const std::string text = std::to_string(gold);
    const TextStyle style{.size = size, .color = color, .align = 1.0f, .shadow = color == kGold ? 0.8f : 0.0f};
    draw.text(at, text, style);
    coin(draw, {at.x - draw.measure(text, style).x - 0.75f * size, at.y}, 0.5f * size);
}

void gauge(Canvas& draw, glm::vec2 centre, float half, float from, float to, Color color) {
    const Rect all = Rect::around(centre, {2.0f * half, 10.0f});
    draw.surface(all.inset(-3.0f), {.material = Material::Brass, .fill = kBrass, .radius = 8.0f, .border = 1.2f, .edge = {60, 36, 10}});
    draw.box(all, {24, 14, 8}, 5.0f);
    const float lo = all.lo.x + 2.0f * half * std::clamp(std::min(from, to), 0.0f, 1.0f), hi = all.lo.x + 2.0f * half * std::clamp(std::max(from, to), 0.0f, 1.0f);
    if (hi - lo > 1.0f) draw.surface({{lo, all.lo.y}, {hi, all.hi.y}}, {.fill = mix(color, kCream, 0.25f), .radius = 5.0f, .lower = mix(color, {0, 0, 0}, 0.25f)});
}

void weaponIcon(Canvas& draw, ocean::WeaponHold hold, glm::vec2 at, float s, float alpha) {
    const auto p = [&](float x, float y) { return at + s * glm::vec2(x, y); };
    const auto c = [&](int r, int g, int b) { return Color(r, g, b, static_cast<int>(255.0f * alpha)); };
    const Color wood = c(168, 108, 58), dark = c(52, 30, 16), steel = c(196, 204, 206), brass = c(224, 170, 74);
    const auto shape = [&](std::initializer_list<glm::vec2> points, Color fill) {
        const std::span<const glm::vec2> all(points.begin(), points.size());
        draw.polygon(all, fill);
        draw.polyline(all, dark, 0.09f * s, true);
    };
    const auto bar = [&](glm::vec2 a, glm::vec2 b, float w, Color fill) {
        stroke(draw, a, b, (w + 0.16f) * s, dark);
        stroke(draw, a, b, w * s, fill);
    };
    switch (hold) {
    case ocean::WeaponHold::Sword: // broad and curved
        shape({p(-0.44f, 0.28f), p(-0.26f, 0.46f), p(0.40f, 0.10f), p(0.84f, -0.84f), p(0.24f, -0.34f)}, steel);
        bar(p(-0.40f, 0.42f), p(-0.76f, 0.78f), 0.15f, wood);
        bar(p(-0.62f, 0.12f), p(-0.12f, 0.62f), 0.13f, brass);
        break;
    case ocean::WeaponHold::Rapier:
        bar(p(-0.40f, 0.40f), p(0.86f, -0.86f), 0.05f, steel);
        bar(p(-0.46f, 0.46f), p(-0.80f, 0.80f), 0.13f, wood);
        draw.circle(p(-0.36f, 0.36f), 0.29f * s, dark), draw.circle(p(-0.36f, 0.36f), 0.21f * s, brass);
        break;
    case ocean::WeaponHold::Greatsword:
        shape({p(-0.42f, 0.24f), p(-0.24f, 0.42f), p(0.76f, -0.58f), p(0.88f, -0.88f), p(0.58f, -0.76f)}, steel);
        bar(p(-0.34f, 0.34f), p(-0.84f, 0.84f), 0.16f, wood);
        bar(p(-0.70f, -0.02f), p(0.02f, 0.70f), 0.15f, brass);
        break;
    case ocean::WeaponHold::Pistol:
        shape({p(-0.74f, -0.34f), p(-0.16f, -0.34f), p(0.10f, -0.10f), p(-0.24f, 0.06f), p(-0.52f, 0.78f), p(-0.86f, 0.66f), p(-0.66f, 0.10f)}, wood);
        bar(p(-0.40f, -0.32f), p(0.84f, -0.32f), 0.20f, steel);
        bar(p(-0.46f, -0.46f), p(-0.62f, -0.70f), 0.09f, brass);
        break;
    case ocean::WeaponHold::Long:
        shape({p(-0.96f, 0.36f), p(-0.34f, 0.02f), p(-0.08f, -0.02f), p(-0.14f, 0.20f), p(-0.80f, 0.78f)}, wood);
        bar(p(-0.26f, 0.06f), p(0.62f, -0.40f), 0.18f, wood);
        bar(p(-0.22f, -0.06f), p(0.92f, -0.66f), 0.12f, steel);
        bar(p(-0.26f, -0.12f), p(-0.40f, -0.34f), 0.08f, brass);
        break;
    case ocean::WeaponHold::Bow: {
        std::array<glm::vec2, 13> limbs;
        for (size_t i = 0; i < limbs.size(); ++i) {
            const float a = glm::pi<float>() * (static_cast<float>(i) / 12.0f - 0.5f);
            limbs[i] = p(-0.30f + 0.72f * std::cos(a), 0.92f * std::sin(a));
        }
        draw.line(limbs.front(), limbs.back(), dark, 0.09f * s);
        draw.polyline(limbs, dark, 0.28f * s), draw.polyline(limbs, wood, 0.14f * s);
        bar(p(-0.62f, 0.0f), p(0.62f, 0.0f), 0.05f, brass);
        shape({p(0.58f, -0.20f), p(0.96f, 0.0f), p(0.58f, 0.20f)}, steel);
        break;
    }
    case ocean::WeaponHold::Count: break;
    }
}

void toolIcon(Canvas& draw, ocean::Tool tool, glm::vec2 at, float s, float alpha) {
    const auto p = [&](float x, float y) { return at + s * glm::vec2(x, y); };
    const auto c = [&](int r, int g, int b) { return Color(r, g, b, static_cast<int>(255.0f * alpha)); };
    const Color wood = c(168, 108, 58), dark = c(52, 30, 16), steel = c(176, 184, 186), brass = c(224, 170, 74), paper = c(232, 206, 154);
    const auto shape = [&](std::initializer_list<glm::vec2> points, Color fill) {
        const std::span<const glm::vec2> all(points.begin(), points.size());
        draw.polygon(all, fill);
        draw.polyline(all, dark, 0.09f * s, true);
    };
    const auto bar = [&](glm::vec2 a, glm::vec2 b, float w, Color fill) {
        stroke(draw, a, b, (w + 0.16f) * s, dark);
        stroke(draw, a, b, w * s, fill);
    };
    switch (tool) {
    case ocean::Tool::Hands: {
        const Color skin = c(236, 186, 140);
        const std::array<std::pair<glm::vec2, glm::vec2>, 5> fingers{{{p(-0.42f, 0.1f), p(-0.46f, -0.52f)}, {p(-0.14f, 0.0f), p(-0.15f, -0.78f)}, {p(0.14f, 0.0f), p(0.16f, -0.72f)}, {p(0.40f, 0.1f), p(0.46f, -0.44f)}, {p(-0.30f, 0.42f), p(-0.80f, 0.06f)}}};
        for (const auto& [a, b] : fingers) stroke(draw, a, b, 0.40f * s, dark);
        draw.box(Rect::around(p(0.0f, 0.32f), glm::vec2(1.16f, 1.0f) * s), dark, 0.38f * s);
        for (const auto& [a, b] : fingers) stroke(draw, a, b, 0.24f * s, skin);
        draw.box(Rect::around(p(0.0f, 0.32f), glm::vec2(1.0f, 0.84f) * s), skin, 0.32f * s);
        break;
    }
    case ocean::Tool::Shovel:
        bar(p(0.62f, -0.72f), p(-0.12f, 0.14f), 0.15f, wood);
        bar(p(0.42f, -0.90f), p(0.82f, -0.54f), 0.15f, wood);
        shape({p(0.10f, 0.26f), p(-0.24f, -0.06f), p(-0.72f, 0.36f), p(-0.80f, 0.86f), p(-0.32f, 0.76f)}, steel);
        break;
    case ocean::Tool::Map:
        shape({p(-0.86f, -0.52f), p(-0.28f, -0.70f), p(0.28f, -0.52f), p(0.86f, -0.70f), p(0.86f, 0.52f), p(0.28f, 0.70f), p(-0.28f, 0.52f), p(-0.86f, 0.70f)}, paper);
        for (const float x : {-0.28f, 0.28f}) draw.line(p(x, x < 0.0f ? -0.66f : -0.5f), p(x, x < 0.0f ? 0.5f : 0.66f), fade(dark, 0.35f), 0.06f * s);
        for (const glm::vec2 dot : {glm::vec2(-0.62f, 0.28f), glm::vec2(-0.40f, 0.10f), glm::vec2(-0.12f, 0.10f), glm::vec2(0.10f, 0.0f)}) draw.circle(p(dot.x, dot.y), 0.065f * s, dark);
        stroke(draw, p(0.38f, -0.30f), p(0.66f, 0.02f), 0.12f * s, c(190, 40, 26));
        stroke(draw, p(0.66f, -0.30f), p(0.38f, 0.02f), 0.12f * s, c(190, 40, 26));
        break;
    case ocean::Tool::Hammer:
        bar(p(0.10f, -0.22f), p(-0.62f, 0.76f), 0.17f, wood);
        shape({p(-0.42f, -0.66f), p(-0.18f, -0.94f), p(0.66f, -0.30f), p(0.80f, 0.16f), p(0.36f, 0.02f)}, steel);
        break;
    case ocean::Tool::Bucket: {
        std::array<glm::vec2, 13> handle;
        for (size_t i = 0; i < handle.size(); ++i) {
            const float a = glm::pi<float>() * static_cast<float>(i) / 12.0f;
            handle[i] = p(0.62f * std::cos(a), -0.28f - 0.58f * std::sin(a));
        }
        draw.polyline(handle, dark, 0.20f * s);
        draw.polyline(handle, steel, 0.08f * s);
        shape({p(-0.70f, -0.30f), p(0.70f, -0.30f), p(0.50f, 0.84f), p(-0.50f, 0.84f)}, wood);
        draw.line(p(-0.23f, -0.26f), p(-0.17f, 0.80f), fade(dark, 0.6f), 0.06f * s);
        draw.line(p(0.23f, -0.26f), p(0.17f, 0.80f), fade(dark, 0.6f), 0.06f * s);
        shape({p(-0.70f, -0.32f), p(0.70f, -0.32f), p(0.67f, -0.12f), p(-0.67f, -0.12f)}, steel);
        shape({p(-0.57f, 0.44f), p(0.57f, 0.44f), p(0.54f, 0.62f), p(-0.54f, 0.62f)}, steel);
        break;
    }
    case ocean::Tool::Spyglass:
        bar(p(-0.72f, 0.56f), p(-0.40f, 0.31f), 0.24f, brass);
        bar(p(-0.36f, 0.28f), p(0.12f, -0.10f), 0.34f, wood);
        bar(p(0.16f, -0.13f), p(0.66f, -0.52f), 0.48f, brass);
        stroke(draw, p(0.24f, -0.33f), p(0.62f, -0.63f), 0.09f * s, c(255, 226, 150));
        break;
    case ocean::Tool::Rod: {
        bar(p(-0.80f, 0.80f), p(-0.34f, 0.30f), 0.18f, wood);
        bar(p(-0.34f, 0.30f), p(0.56f, -0.82f), 0.09f, wood);
        draw.circle(p(-0.32f, 0.52f), 0.21f * s, dark), draw.circle(p(-0.32f, 0.52f), 0.13f * s, brass);
        draw.line(p(0.56f, -0.82f), p(0.62f, 0.30f), paper, 0.05f * s);
        draw.circle(p(0.62f, 0.44f), 0.22f * s, dark), draw.circle(p(0.62f, 0.44f), 0.15f * s, c(196, 52, 34));
        break;
    }
    case ocean::Tool::Weapon: weaponIcon(draw, ocean::WeaponHold::Sword, at, s, alpha); break;
    case ocean::Tool::Net: {
        bar(p(-0.80f, 0.84f), p(0.10f, -0.10f), 0.16f, wood);
        shape({p(0.06f, -0.52f), p(0.72f, 0.02f), p(0.70f, 0.52f), p(0.44f, 0.72f), p(0.14f, 0.50f), p(-0.02f, 0.02f)}, c(226, 234, 222));
        for (const float t : {0.3f, 0.62f}) draw.line(p(0.06f + 0.66f * t, -0.52f + 0.54f * t), p(0.05f + 0.55f * t, 0.30f + 0.36f * t), fade(dark, 0.4f), 0.05f * s);
        draw.line(p(0.02f, 0.02f), p(0.70f, 0.34f), fade(dark, 0.4f), 0.05f * s);
        std::array<glm::vec2, 18> hoop;
        for (size_t i = 0; i < hoop.size(); ++i) {
            const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(hoop.size()), x = 0.50f * std::cos(a), y = 0.26f * std::sin(a);
            hoop[i] = p(0.40f + 0.77f * x - 0.64f * y, -0.26f + 0.64f * x + 0.77f * y);
        }
        draw.polyline(hoop, dark, 0.24f * s, true), draw.polyline(hoop, wood, 0.11f * s, true);
        break;
    }
    case ocean::Tool::Axe:
        bar(p(-0.62f, 0.86f), p(0.34f, -0.62f), 0.17f, wood);
        shape({p(0.10f, -0.56f), p(0.30f, -0.86f), p(0.92f, -0.62f), p(0.86f, 0.12f), p(0.46f, -0.26f)}, steel);
        draw.line(p(0.90f, -0.56f), p(0.85f, 0.06f), c(232, 238, 240), 0.10f * s);
        break;
    case ocean::Tool::Pickaxe:
        bar(p(-0.62f, 0.86f), p(0.30f, -0.52f), 0.17f, wood);
        shape({p(-0.62f, -0.58f), p(-0.10f, -0.86f), p(0.44f, -0.72f), p(0.78f, -0.26f), p(0.86f, 0.36f), p(0.52f, -0.08f), p(0.18f, -0.42f), p(-0.16f, -0.58f)}, steel);
        break;
    case ocean::Tool::WateringCan:
        bar(p(0.10f, 0.30f), p(0.78f, -0.42f), 0.15f, steel);
        draw.line(p(0.62f, -0.56f), p(0.94f, -0.26f), steel, 0.22f * s);
        shape({p(-0.68f, -0.16f), p(0.26f, -0.16f), p(0.34f, 0.72f), p(-0.76f, 0.72f)}, steel);
        draw.line(p(-0.60f, -0.22f), p(-0.40f, -0.70f), steel, 0.12f * s), draw.line(p(-0.40f, -0.70f), p(0.02f, -0.70f), steel, 0.12f * s), draw.line(p(0.02f, -0.70f), p(0.18f, -0.22f), steel, 0.12f * s);
        break;
    case ocean::Tool::Count: break;
    }
}

// -------------------------------------------------------------------------------------------------
// Things to press

bool boardButton(Ui& ui, std::string_view name, const Rect& where, std::string_view label, float size, bool enabled, float angle) {
    const ocean::ui::Id id = ui.id(name);
    const Ui::Response r = ui.button(id, where, enabled);
    Canvas& draw = ui.canvas;
    const float press = ui.ease(id ^ 1, r.held ? 1.0f : 0.0f, 30.0f);
    const Rect at = where.moved({0.0f, 2.5f * press}).inset(-3.0f * r.glow + 3.0f * press, -1.5f * r.glow + 1.5f * press);
    board(draw, at, static_cast<float>(id % 97) * 0.37f, 0.75f * r.glow, angle, enabled ? kWood : mix(kWood, {96, 84, 74}, 0.7f));
    const float side = 0.5f * at.width() - 17.0f;
    for (const float x : {-side, side}) nail(draw, at.centre() + turned({x, 0.0f}, angle));
    const TextStyle style{.size = size, .color = fade(mix(kCream, {255, 226, 150}, r.glow), enabled ? 1.0f : 0.45f), .face = Face::Title, .align = 0.5f, .outline = 1.5f, .outlineColor = kIron, .shadow = 0.5f, .angle = angle};
    draw.text(at.centre(), label, style);
    if (r.glow > 0.02f) // a compass needle to either side
        for (const float d : {-1.0f, 1.0f}) {
            const glm::vec2 c = at.centre() + turned({d * (0.5f * draw.measure(label, style).x + 30.0f - 8.0f * r.glow), 0.0f}, angle);
            const std::array<glm::vec2, 4> needle{c + turned({-11.0f, 0.0f}, angle), c + turned({0.0f, -4.5f}, angle), c + turned({11.0f, 0.0f}, angle), c + turned({0.0f, 4.5f}, angle)};
            draw.polygon(needle, fade(kGold, r.glow));
        }
    return r.clicked;
}

bool smallButton(Ui& ui, std::string_view name, const Rect& where, std::string_view label, bool enabled, bool priced) {
    const ocean::ui::Id id = ui.id(name);
    const Ui::Response r = ui.button(id, where, enabled);
    Canvas& draw = ui.canvas;
    const float push = r.held ? 1.5f : 0.0f;
    const Rect at = where.moved({0.0f, push});
    if (enabled) draw.shadow(at, 5.0f, 4.0f, 0.45f, {0.0f, 3.0f - push});
    draw.surface(at, {.material = Material::Wood, .fill = kWood, .radius = 5.0f, .border = 1.6f, .edge = kIron, .seed = static_cast<float>(id % 89) * 0.41f, .glow = 0.8f * r.glow, .alpha = enabled ? 1.0f : 0.42f});
    TextStyle style{.size = std::min(0.62f * where.height(), 20.0f), .color = enabled ? mix(kCream, {255, 226, 150}, r.glow) : fade(kCream, 0.75f), .align = 0.5f, .shadow = enabled ? 0.7f : 0.0f};
    const float room = priced ? 1.35f * style.size : 0.0f;
    draw.text(at.centre() - glm::vec2(0.5f * room, 0.0f), label, style);
    if (priced) coin(draw, {at.centre().x + 0.5f * draw.measure(label, style).x + 0.15f * style.size, at.centre().y}, 0.46f * style.size);
    focusRing(draw, where, r, 5.0f);
    return r.clicked;
}

bool crossButton(Ui& ui, std::string_view name, glm::vec2 centre) {
    const Rect where = Rect::around(centre, glm::vec2(30.0f));
    const Ui::Response r = ui.button(ui.id(name), where);
    const Color ink = mix(kFaded, kRed, r.glow);
    const float s = 7.0f + 1.5f * r.glow;
    stroke(ui.canvas, centre - glm::vec2(s), centre + glm::vec2(s), 3.0f, ink);
    stroke(ui.canvas, centre + glm::vec2(-s, s), centre + glm::vec2(s, -s), 3.0f, ink);
    focusRing(ui.canvas, where.inset(3.0f), r, 5.0f);
    return r.clicked;
}

void tabs(Ui& ui, std::string_view name, const Rect& where, std::span<const char* const> labels, size_t& chosen) {
    const Ui::Scope scope(ui, name);
    Canvas& draw = ui.canvas;
    chosen = std::min(chosen, labels.size() - 1);
    TextStyle style{.size = 19.0f, .align = 0.5f};
    float words = 0.0f;
    for (const char* label : labels) words += draw.measure(label, style).x;
    const auto n = static_cast<float>(labels.size());
    if (const float room = where.width() - 13.0f * n + 5.0f; words > room) style.size *= room / words, words = room; // smaller rather than over the edge
    const float pad = std::clamp((where.width() - words - 5.0f * (n - 1.0f)) / n, 8.0f, 34.0f); // closer together if there are many
    float x = where.lo.x;
    for (size_t i = 0; i < labels.size(); ++i) {
        const float width = draw.measure(labels[i], style).x + pad;
        const Rect tab{{x, where.lo.y}, {x + width, where.hi.y}};
        const Ui::Response r = ui.button(ui.id(std::to_string(i)), tab);
        if (r.clicked) chosen = i;
        const bool on = chosen == i;
        const float raise = ui.ease(ui.id(labels[i]), on ? 1.0f : 0.0f, 18.0f);
        const Rect at{{tab.lo.x, tab.lo.y + 5.0f - 5.0f * raise}, tab.hi};
        draw.surface(at, {.material = Material::Wood, .fill = on ? kWood : mix(kWood, kPaper, 0.45f), .radius = 5.0f, .border = 1.6f, .edge = on ? kIron : fade(kIron, 0.6f), .seed = static_cast<float>(i), .glow = 0.6f * r.glow});
        TextStyle label = style;
        label.color = on ? kCream : mix(Color{84, 51, 29}, kCream, 0.5f * r.glow);
        label.shadow = on ? 0.6f : 0.0f;
        draw.text(at.centre(), labels[i], label);
        focusRing(draw, at, r, 5.0f);
        x += width + 5.0f;
    }
    draw.line({where.lo.x, where.hi.y}, where.hi, kIron, 2.0f);
}

bool slider(Ui& ui, std::string_view name, const Rect& where, float& value, float lo, float hi, bool* held) {
    Canvas& draw = ui.canvas;
    const Rect track = where.inset(12.0f, 0.0f);
    float share = std::clamp((value - lo) / (hi - lo), 0.0f, 1.0f);
    Ui::Response r;
    const bool changed = ui.slide(ui.id(name), track, share, 0.05f, r);
    if (changed) value = lo + share * (hi - lo);
    if (held) *held = r.held;
    const float y = where.centre().y;
    const Rect groove = Rect::around({track.centre().x, y}, {track.width(), 9.0f});
    draw.box(groove, {52, 30, 14}, 4.5f, 1.3f, {92, 58, 28});
    const float x = glm::mix(track.lo.x, track.hi.x, share);
    if (x > groove.lo.x + 4.0f) draw.surface({groove.lo + 1.5f, {x, groove.hi.y - 1.5f}}, {.fill = {232, 178, 84}, .radius = 3.0f, .lower = {186, 124, 40}});
    // The handle is a brass knob
    const float size = 12.0f + 1.5f * r.glow;
    draw.shadow(Rect::around({x, y}, glm::vec2(2.0f * size)), size, 5.0f, 0.5f, {0.0f, 3.0f});
    draw.surface(Rect::around({x, y}, glm::vec2(2.0f * size)), {.material = Material::Brass, .fill = kBrass, .radius = size, .border = 1.6f, .edge = {70, 42, 12}, .glow = 0.4f * r.glow});
    draw.circle({x, y}, 3.5f, {112, 70, 20});
    if (r.focused) draw.ring({x, y}, size + 4.0f, kRed, 2.0f);
    return changed;
}

bool tick(Ui& ui, std::string_view name, const Rect& row, std::string_view label, bool& on) {
    Canvas& draw = ui.canvas;
    const Ui::Response r = ui.button(ui.id(name), row);
    if (r.clicked) on = !on;
    const Rect square = Rect::around({row.lo.x + 14.0f, row.centre().y}, glm::vec2(25.0f));
    draw.surface(square, {.material = Material::Wood, .fill = kDarkWood, .radius = 5.0f, .border = 1.6f, .edge = kIron, .glow = 0.8f * r.glow});
    if (const float t = ui.ease(ui.id(name) ^ 1, on ? 1.0f : 0.0f, 22.0f); t > 0.01f) {
        const glm::vec2 c = square.centre();
        const std::array<glm::vec2, 3> mark{c + t * glm::vec2(-7.0f, 0.0f), c + t * glm::vec2(-2.0f, 6.0f), c + t * glm::vec2(8.0f, -7.0f)};
        draw.polyline(mark, kGold, 4.0f);
    }
    draw.text({square.hi.x + 12.0f, row.centre().y}, label, {.size = 20.0f, .color = mix(kInk, kGilt, r.glow)});
    focusRing(draw, square, r, 5.0f);
    return r.clicked;
}

Typed textField(Ui& ui, std::string_view name, const Rect& where, std::string& text, size_t room, std::string_view hint) {
    Canvas& draw = ui.canvas;
    const TextStyle style{.size = 21.0f, .color = kInk};
    const Rect line = where.inset(12.0f, 0.0f);
    const Ui::Editing e = ui.edit(ui.id(name), line, text, room, style);
    draw.box(where, {255, 243, 212, 150 + static_cast<int>(60.0f * e.response.glow)}, 5.0f, e.active ? 2.2f : 1.5f, e.active ? kGilt : fade(kInk, 0.6f));
    const float y = where.centre().y;
    draw.pushClip(line.inset(-2.0f, 0.0f));
    const auto x = [&](size_t i) { return line.lo.x - e.scroll + draw.measure(std::string_view(text).substr(0, i), style).x; };
    if (e.active && e.to > e.from) draw.box({{x(e.from), y - 13.0f}, {x(e.to), y + 13.0f}}, {214, 150, 62, 150}, 3.0f);
    if (text.empty() && !e.active) draw.text({line.lo.x, y}, hint, {.size = style.size, .color = fade(kFaded, 0.75f)});
    draw.text({line.lo.x - e.scroll, y}, text, style);
    if (e.active && std::fmod(ui.time(), 1.0) < 0.6) draw.rect({x(e.cursor) - 0.5f, y - 13.0f}, {x(e.cursor) + 1.5f, y + 13.0f}, kInk);
    draw.popClip();
    return {e.active, e.submitted};
}

void searchField(Ui& ui, std::string_view name, Rect& r, std::string& text, std::string_view hint) {
    Rect line = r.cutTop(36.0f);
    r.cutTop(7.0f);
    const Ui::Scope scope(ui, name);
    const glm::vec2 glass{line.lo.x + 16.0f, line.centre().y - 2.0f};
    textField(ui, "text", {{line.lo.x + 32.0f, line.lo.y}, {line.hi.x - (text.empty() ? 0.0f : 38.0f), line.hi.y}}, text, 40, hint);
    std::vector<glm::vec2> ring;
    for (int i = 0; i <= 20; ++i) ring.push_back(glass + 7.5f * glm::vec2(std::cos(0.314159f * static_cast<float>(i)), std::sin(0.314159f * static_cast<float>(i))));
    ui.canvas.polyline(ring, fade(kInk, 0.8f), 2.2f);
    ui.canvas.polyline(std::vector<glm::vec2>{glass + 5.5f, glass + 12.0f}, fade(kInk, 0.8f), 3.2f);
    if (!text.empty() && crossButton(ui, "clear", {line.hi.x - 17.0f, line.centre().y})) text.clear();
}

bool matches(std::string_view search, std::initializer_list<std::string_view> in) {
    const auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    const auto occurs = [&](std::string_view word, std::string_view text) { return !std::ranges::search(text, word, {}, lower, lower).empty(); };
    while (!search.empty()) {
        const size_t end = std::min(search.find(' '), search.size());
        const std::string_view word = search.substr(0, end);
        search.remove_prefix(std::min(end + 1, search.size()));
        if (!word.empty() && std::ranges::none_of(in, [&](std::string_view text) { return occurs(word, text); })) return false;
    }
    return true;
}

Scrolled::Scrolled(Ui& ui, std::string_view name, const Rect& where, float contentHeight) : m_ui(ui) {
    Rect view = where, bar{{where.hi.x - 9.0f, where.lo.y + 3.0f}, {where.hi.x, where.hi.y - 3.0f}};
    const Rect groove = bar;
    const bool needed = contentHeight > where.height();
    const float up = ui.beginScroll(ui.id(name), view, contentHeight, &bar);
    if (needed) {
        ui.canvas.box(groove, fade(kInk, 0.18f), 4.5f);
        ui.canvas.surface(bar, {.material = Material::Wood, .fill = kWood, .radius = 4.5f, .border = 1.2f, .edge = kIron});
        view.hi.x -= 18.0f;
    }
    rows = {{view.lo.x, view.lo.y - up}, {view.hi.x, view.lo.y - up + std::max(contentHeight, where.height())}};
}

// -------------------------------------------------------------------------------------------------
// Keys

namespace {

enum class KeyKind : uint8_t { Label, Key, LeftButton, RightButton, Wheel, Move };
struct KeyPart {
    KeyKind kind = KeyKind::Label;
    std::string_view text;
};

std::string_view trim(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
}

void addKeys(std::vector<KeyPart>& parts, std::string_view keys) { // "Hold W", "Wheel, Q / R"
    if (keys.starts_with("Hold ")) {
        parts.push_back({KeyKind::Label, "Hold"});
        keys.remove_prefix(5);
    }
    while (!keys.empty()) {
        const size_t cut = keys.find_first_of("/,");
        const std::string_view key = trim(keys.substr(0, cut));
        if (key == "Click" || key == "click") parts.push_back({KeyKind::LeftButton, {}});
        else if (key == "Right click") parts.push_back({KeyKind::RightButton, {}});
        else if (key == "Wheel") parts.push_back({KeyKind::Wheel, {}});
        else if (key == "Drag") parts.push_back({KeyKind::Move, {}});
        else if (!key.empty()) parts.push_back({KeyKind::Key, key});
        keys = cut == std::string_view::npos ? std::string_view{} : keys.substr(cut + 1);
    }
}

void mouseIcon(Canvas& draw, glm::vec2 at, float h, KeyKind kind, float alpha) {
    const float w = 0.70f * h, r = 0.5f * w;
    const Rect body = Rect::around(at, {w, h});
    draw.surface(body, {.fill = {250, 236, 204}, .radius = r, .border = 0.07f * h, .edge = kIron, .lower = {212, 184, 136}, .alpha = alpha});
    const Color lit = fade({206, 72, 36}, alpha), dark = fade(kIron, alpha);
    if (kind == KeyKind::LeftButton || kind == KeyKind::RightButton) {
        const float d = kind == KeyKind::LeftButton ? -1.0f : 1.0f;
        const Rect half = d < 0.0f ? Rect{body.lo, {at.x, at.y - 0.04f * h}} : Rect{{at.x, body.lo.y}, {body.hi.x, at.y - 0.04f * h}};
        draw.pushClip(half);
        draw.box(body.inset(0.07f * h), lit, r);
        draw.popClip();
        draw.line({at.x, body.lo.y + 1.0f}, {at.x, at.y - 0.04f * h}, dark, 0.06f * h);
    }
    draw.line({body.lo.x + 1.0f, at.y - 0.04f * h}, {body.hi.x - 1.0f, at.y - 0.04f * h}, dark, 0.06f * h);
    if (kind == KeyKind::Wheel) draw.box(Rect::around({at.x, at.y - 0.24f * h}, {0.20f * h, 0.32f * h}), lit, 0.1f * h, 0.04f * h, dark);
    if (kind == KeyKind::Move)
        for (const float d : {-1.0f, 1.0f}) draw.triangle({at.x + d * (0.5f * w + 0.30f * h), at.y}, {at.x + d * (0.5f * w + 0.10f * h), at.y - 0.18f * h}, {at.x + d * (0.5f * w + 0.10f * h), at.y + 0.18f * h}, lit);
}

} // namespace

void prompt(Ui& ui, glm::vec2 at, std::string_view text, const PromptLook& look) {
    if (text.empty()) return;
    Canvas& draw = ui.canvas;
    std::vector<KeyPart> parts;
    std::vector<size_t> starts; // of a group
    while (!text.empty()) {
        const size_t gap = text.find("   ");
        const std::string_view group = trim(text.substr(0, gap));
        text = gap == std::string_view::npos ? std::string_view{} : trim(text.substr(gap));
        if (group.empty()) continue;
        starts.push_back(parts.size());
        if (const size_t two = group.find("  "); two != std::string_view::npos) {
            addKeys(parts, group.substr(0, two));
            parts.push_back({KeyKind::Label, trim(group.substr(two))});
        } else parts.push_back({KeyKind::Label, group});
    }
    const float size = look.size, high = 1.32f * size, between = 0.38f * size, apart = 1.3f * size;
    const TextStyle label{.size = size, .color = look.color, .shadow = look.backed ? 0.8f : 0.0f}, letter{.size = 0.86f * size, .color = fade(kInk, static_cast<float>(look.color.a) / 255.0f), .align = 0.5f};
    const auto widthOf = [&](const KeyPart& p) {
        switch (p.kind) {
        case KeyKind::Label: return draw.measure(p.text, label).x;
        case KeyKind::Key: return std::max(draw.measure(p.text, letter).x + 0.72f * size, high);
        case KeyKind::Move: return 1.5f * high;
        default: return 0.72f * high;
        }
    };
    const auto isStart = [&](size_t i) { return i > 0 && std::ranges::find(starts, i) != starts.end(); };
    float all = 0.0f;
    for (size_t i = 0; i < parts.size(); ++i) all += widthOf(parts[i]) + (i == 0 ? 0.0f : isStart(i) ? apart : between);
    const float alpha = static_cast<float>(look.color.a) / 255.0f;
    float x = at.x - look.align * all;
    if (look.backed) plate(draw, {{x - 16.0f, at.y - 0.5f * high - 4.0f}, {x + all + 16.0f, at.y + 0.5f * high + 4.0f}}, alpha);
    for (size_t i = 0; i < parts.size(); ++i) {
        const KeyPart& p = parts[i];
        if (i > 0) x += isStart(i) ? apart : between;
        const float w = widthOf(p);
        if (p.kind == KeyKind::Label) draw.text({x, at.y}, p.text, label);
        else if (p.kind == KeyKind::Key) {
            const Rect cap = Rect::at({x, at.y - 0.5f * high}, {w, high});
            draw.surface(cap.moved({0.0f, 2.0f}), {.fill = kIron, .radius = 0.24f * high, .alpha = alpha});
            draw.surface(cap, {.fill = {252, 238, 206}, .radius = 0.24f * high, .border = 1.4f, .edge = {92, 58, 28}, .lower = {218, 188, 138}, .alpha = alpha});
            draw.text(cap.centre(), p.text, letter);
        } else mouseIcon(draw, {x + 0.5f * w, at.y}, high, p.kind, alpha);
        x += w;
    }
}

bool listRow(Ui& ui, const Rect& list, const Rect& row, const std::string& title, const std::string& more, float indent, float room) {
    Canvas& draw = ui.canvas;
    const bool on = ui.mouse() && row.contains(*ui.mouse()) && list.contains(*ui.mouse());
    if (const float lit = ui.ease(ui.id("row"), on ? 1.0f : 0.0f, 18.0f); lit > 0.01f) draw.box(row.inset(0.0f, 1.0f), {190, 124, 44, static_cast<int>(95.0f * lit)}, 5.0f);
    draw.text({row.lo.x + indent, row.lo.y + 19.0f}, title, {.size = 21.0f, .color = kInk});
    draw.pushClip({row.lo, {row.hi.x - room, row.hi.y}});
    draw.text({row.lo.x + indent, row.lo.y + 43.0f}, more, {.size = 17.0f, .color = kFaded});
    draw.popClip();
    return on;
}
Rect rowButton(const Rect& row) { return {{row.hi.x - 126.0f, row.lo.y + 13.0f}, {row.hi.x - 6.0f, row.hi.y - 13.0f}}; }

std::string uncapital(std::string words) {
    if (!words.empty()) words[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(words[0])));
    return words;
}
std::string itemTitle(const ocean::ItemType& type) { // "a deep sofa" -> "Deep sofa"
    std::string s = type.name;
    for (const char* article : {"a ", "an ", "the ", "some "})
        if (s.starts_with(article)) {
            s.erase(0, std::char_traits<char>::length(article));
            break;
        }
    s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}

Color onScreen(glm::vec4 linear) {
    const auto channel = [](float v) { return static_cast<uint8_t>(std::lround(255.0f * std::pow(std::clamp(v, 0.0f, 1.0f), 1.0f / 2.2f))); };
    return Color(channel(linear.x), channel(linear.y), channel(linear.z));
}
void portrait(Canvas& draw, glm::vec2 at, float r, const ocean::Appearance& look, float mood) {
    using namespace ocean;
    const auto paints = paintsOf(look);
    const auto of = [&](Paint p) { return onScreen(paints[static_cast<size_t>(p)]); };
    const Rect frame = Rect::around(at, {2.0f * r, 2.0f * r});
    draw.circle(at, r + 3.0f, kDarkWood);
    draw.circle(at, r, Color(150, 186, 190));
    draw.pushClip(frame);
    draw.box(Rect::around(at + glm::vec2(0.0f, 0.98f * r), {1.36f * r, 0.80f * r}), of(Paint::Top), 0.3f * r);
    const glm::vec2 head = at + glm::vec2(0.0f, 0.02f * r);
    const bool hat = look[Feature::Hat] != 0;
    if (look[Feature::Hair] != 0) draw.circle(head - glm::vec2(0.0f, 0.10f * r), 0.56f * r, of(Paint::Hair));
    draw.circle(head + glm::vec2(0.0f, 0.06f * r), 0.47f * r, of(Paint::Skin));
    if (look[Feature::Beard] != 0) draw.box(Rect::around(head + glm::vec2(0.0f, 0.40f * r), {0.62f * r, 0.32f * r}), of(Paint::Hair), 0.15f * r);
    if (hat) {
        draw.box(Rect::around(head - glm::vec2(0.0f, 0.55f * r), {0.80f * r, 0.42f * r}), of(Paint::Hat), 0.18f * r);
        draw.box(Rect::around(head - glm::vec2(0.0f, 0.36f * r), {1.24f * r, 0.13f * r}), of(Paint::Hat), 0.06f * r);
    }
    for (const float side : {-1.0f, 1.0f}) draw.circle(head + glm::vec2(side * 0.18f * r, 0.02f * r), 0.055f * r, kIron);
    const float curve = 0.16f * r * (std::clamp(mood, 0.0f, 1.0f) - 0.45f); // of the mouth
    glm::vec2 last{};
    for (int i = 0; i <= 6; ++i) {
        const float x = static_cast<float>(i) / 3.0f - 1.0f;
        const glm::vec2 p = head + glm::vec2(0.17f * r * x, 0.26f * r + 2.0f * curve * (0.5f - x * x));
        if (i) draw.line(last, p, kIron, 2.0f);
        last = p;
    }
    draw.popClip();
}

std::string capital(std::string words) {
    if (!words.empty()) words[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(words[0])));
    return words;
}


} // namespace game
