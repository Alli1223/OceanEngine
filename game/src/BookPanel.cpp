#include "BookPanel.hpp"

#include "FishingHud.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace game {

using namespace ocean;

namespace {
constexpr float kRow = 66.0f;
constexpr float kTau = glm::two_pi<float>();
std::string bareName(const std::string& name) {
    ItemType t;
    t.name = name;
    return itemTitle(t);
}
TacklePanel::Shown model(FindKind kind) { return {findMesh(kind), std::max(1.1f * findType(kind).size, 0.15f)}; }
} // namespace

std::string findTitle(FindKind kind) { return bareName(findType(kind).name); }

void findPicture(Canvas& draw, FindKind kind, glm::vec2 c, float size, bool known, float alpha) {
    const Color shade(92, 66, 40), dark = fade(kInk, alpha);
    const float s = 0.5f * size, pen = std::max(0.028f * size, 1.3f);
    const auto tone = [&](Color color) { return fade(known ? color : shade, alpha); };
    const auto p = [&](float x, float y) { return c + s * glm::vec2(x, y); };
    const auto blob = [&](float x, float y, float rx, float ry, Color color, float turn = 0.0f) {
        std::array<glm::vec2, 20> line;
        for (size_t i = 0; i < line.size(); ++i) {
            const float a = kTau * static_cast<float>(i) / static_cast<float>(line.size()), u = rx * std::cos(a), v = ry * std::sin(a);
            line[i] = p(x + u * std::cos(turn) - v * std::sin(turn), y + u * std::sin(turn) + v * std::cos(turn));
        }
        draw.polygon(line, tone(color)), draw.polyline(line, dark, pen, true);
    };
    const auto leaf = [&](float x, float y, float angle, float length, float width, Color color) {
        const glm::vec2 way{std::cos(angle), std::sin(angle)}, side{-way.y, way.x};
        std::array<glm::vec2, 12> line;
        for (size_t i = 0; i < 6; ++i) {
            const float t = static_cast<float>(i) / 6.0f, w = width * std::sin(3.14159f * std::pow(t, 0.8f));
            const glm::vec2 on = glm::vec2(x, y) + way * (length * t), back = glm::vec2(x, y) + way * (length * (1.0f - t)), wb = side * (width * std::sin(3.14159f * std::pow(1.0f - t, 0.8f)));
            line[i] = p(on.x + side.x * w, on.y + side.y * w), line[i + 6] = p(back.x - wb.x, back.y - wb.y);
        }
        draw.polygon(line, tone(color)), draw.polyline(line, dark, pen, true);
    };
    const auto stroke = [&](float x0, float y0, float x1, float y1, Color color, float width) { draw.line(p(x0, y0), p(x1, y1), dark, width * s + 2.0f * pen), draw.line(p(x0, y0), p(x1, y1), tone(color), width * s); };
    const auto dot = [&](float x, float y, float r, Color color) { draw.circle(p(x, y), r * s, tone(color)); };
    const Color green(96, 146, 62), deep(62, 108, 48), brown(134, 88, 46), pale(238, 214, 172);
    switch (kind) {
    case FindKind::Honeycomb:
        for (int row = -1; row <= 1; ++row)
            for (int i = -1; i <= 1; ++i) {
                if (row != 0 && i == 1) continue;
                std::array<glm::vec2, 6> cell;
                const float x = 0.56f * (static_cast<float>(i) + (row ? 0.5f : 0.0f)), y = 0.49f * static_cast<float>(row);
                for (size_t k = 0; k < 6; ++k) cell[k] = p(x + 0.31f * std::sin(kTau * static_cast<float>(k) / 6.0f), y + 0.31f * std::cos(kTau * static_cast<float>(k) / 6.0f));
                draw.polygon(cell, tone((i + row) % 2 ? Color(236, 160, 40) : Color(248, 192, 78))), draw.polyline(cell, dark, pen, true);
            }
        break;
    case FindKind::Mushroom:
        blob(0.0f, 0.42f, 0.28f, 0.45f, pale), blob(0.0f, -0.20f, 0.78f, 0.46f, {158, 96, 50});
        if (known) dot(-0.3f, -0.36f, 0.09f, {204, 148, 94}), dot(0.05f, -0.46f, 0.06f, {204, 148, 94});
        break;
    case FindKind::Chanterelle: {
        const std::array<glm::vec2, 7> cup{p(-0.80f, -0.52f), p(-0.24f, 0.06f), p(-0.13f, 0.82f), p(0.13f, 0.82f), p(0.24f, 0.06f), p(0.80f, -0.52f), p(0.0f, -0.36f)};
        draw.polygon(cup, tone({236, 156, 34})), draw.polyline(cup, dark, pen, true), blob(0.0f, -0.50f, 0.80f, 0.21f, {250, 188, 70});
        if (known)
            for (const float x : {-0.36f, -0.12f, 0.12f, 0.36f}) draw.line(p(x, -0.24f), p(0.3f * x, 0.34f), tone({198, 116, 20}), pen);
        break;
    }
    case FindKind::Blackberries:
        leaf(0.0f, -0.42f, -0.5f, 0.78f, 0.20f, green), leaf(0.0f, -0.42f, 3.6f, 0.78f, 0.20f, green);
        for (int i = 0; i < 10; ++i) blob(0.25f * static_cast<float>(i % 3 - 1) + (i / 3 % 2 ? 0.12f : 0.0f) * (i < 9 ? 1.0f : 0.0f), i < 9 ? -0.16f + 0.27f * static_cast<float>(i / 3) : 0.70f, 0.18f, 0.17f, i % 2 ? Color(84, 48, 116) : Color(62, 34, 92));
        break;
    case FindKind::Apple:
        stroke(0.02f, -0.45f, 0.12f, -0.85f, brown, 0.08f), leaf(0.08f, -0.62f, -0.35f, 0.62f, 0.15f, green), blob(-0.2f, 0.16f, 0.50f, 0.58f, {202, 60, 44}), blob(0.2f, 0.16f, 0.50f, 0.58f, {202, 60, 44});
        dot(0.0f, 0.16f, 0.48f, {202, 60, 44});
        if (known) dot(-0.34f, -0.06f, 0.11f, {244, 150, 124});
        break;
    case FindKind::Hazelnuts:
        for (const auto& [x, y] : {std::pair(-0.38f, 0.05f), std::pair(0.38f, 0.05f), std::pair(0.0f, 0.42f)}) {
            for (const float a : {-2.4f, -1.57f, -0.75f}) leaf(x, y - 0.05f, a, 0.55f, 0.13f, green);
            blob(x, y, 0.32f, 0.36f, {176, 108, 54});
        }
        break;
    case FindKind::Lavender:
        for (const float x : {-0.42f, 0.0f, 0.42f}) {
            const float up = x == 0.0f ? -0.92f : -0.66f;
            stroke(0.25f * x, 0.92f, x, up + 0.62f, green, 0.05f);
            for (int i = 0; i < 4; ++i) blob(x, up + 0.18f * static_cast<float>(i), 0.12f + 0.02f * static_cast<float>(i), 0.12f, i % 2 ? Color(142, 104, 196) : Color(168, 130, 216));
        }
        break;
    case FindKind::Clover:
        stroke(0.0f, 0.0f, 0.20f, 0.92f, deep, 0.07f);
        for (int i = 0; i < 4; ++i) {
            const float a = kTau * (static_cast<float>(i) + 0.5f) / 4.0f, x = 0.42f * std::cos(a), y = 0.42f * std::sin(a) - 0.12f;
            blob(x - 0.13f * std::sin(a), y + 0.13f * std::cos(a), 0.27f, 0.27f, {86, 160, 70}), blob(x + 0.13f * std::sin(a), y - 0.13f * std::cos(a), 0.27f, 0.27f, {86, 160, 70});
            dot(0.62f * x, 0.62f * (y + 0.12f) - 0.12f, 0.25f, {86, 160, 70});
        }
        break;
    case FindKind::Amber: {
        const std::array<glm::vec2, 7> lump{p(-0.70f, 0.20f), p(-0.52f, -0.42f), p(0.02f, -0.66f), p(0.58f, -0.40f), p(0.74f, 0.14f), p(0.30f, 0.58f), p(-0.40f, 0.56f)};
        draw.polygon(lump, tone({226, 134, 30})), draw.polyline(lump, dark, pen, true);
        if (known) draw.polygon(std::array{p(-0.40f, -0.30f), p(0.0f, -0.48f), p(0.10f, -0.16f), p(-0.28f, 0.0f)}, tone({250, 194, 92})), dot(0.24f, 0.18f, 0.08f, {92, 48, 14});
        break;
    }
    case FindKind::Coconut:
        blob(0.0f, 0.05f, 0.72f, 0.74f, {124, 78, 44});
        for (const auto& [x, y] : {std::pair(-0.16f, -0.18f), std::pair(0.16f, -0.18f), std::pair(0.0f, 0.10f)}) dot(x, y, 0.09f, {54, 30, 16});
        break;
    case FindKind::Mango:
        blob(0.0f, 0.10f, 0.76f, 0.54f, {240, 152, 44}, -0.5f), leaf(0.52f, -0.42f, -1.1f, 0.55f, 0.13f, green);
        if (known) blob(0.14f, -0.06f, 0.38f, 0.26f, {224, 86, 52}, -0.5f);
        break;
    case FindKind::Pineapple:
        for (const float a : {-2.5f, -0.64f, -2.05f, -1.1f, -1.57f}) leaf(0.0f, -0.18f, a, 0.78f, 0.12f, a == -1.57f ? green : deep);
        blob(0.0f, 0.34f, 0.42f, 0.56f, {234, 164, 48});
        if (known)
            for (const float d : {-0.22f, 0.02f, 0.26f}) draw.line(p(-0.32f, d + 0.12f), p(0.28f, d + 0.42f), tone({178, 108, 26}), pen), draw.line(p(0.32f, d + 0.12f), p(-0.28f, d + 0.42f), tone({178, 108, 26}), pen);
        break;
    case FindKind::Bananas:
        for (int n = 0; n < 3; ++n) {
            std::array<glm::vec2, 16> line;
            const float turn = 0.34f * static_cast<float>(n) - 0.2f;
            for (size_t i = 0; i < 8; ++i) {
                const float t = static_cast<float>(i) / 7.0f, a = 0.55f + 1.85f * t + turn, w = 0.13f * std::sin(3.14159f * (0.10f + 0.85f * t));
                line[i] = p(-0.55f + (1.02f + w) * std::sin(a), -0.62f - (1.02f + w) * std::cos(a) * 0.9f + 0.18f), line[15 - i] = p(-0.55f + (1.02f - w) * std::sin(a), -0.62f - (1.02f - w) * std::cos(a) * 0.9f + 0.18f);
            }
            draw.polygon(line, tone(n % 2 ? Color(238, 190, 56) : Color(250, 212, 86))), draw.polyline(line, dark, pen, true);
        }
        break;
    case FindKind::Hibiscus:
        for (int i = 0; i < 5; ++i) blob(0.44f * std::sin(kTau * static_cast<float>(i) / 5.0f), -0.44f * std::cos(kTau * static_cast<float>(i) / 5.0f), 0.36f, 0.34f, i % 2 ? Color(222, 70, 88) : Color(236, 92, 104));
        dot(0.0f, 0.0f, 0.20f, {140, 24, 50}), stroke(0.0f, 0.0f, 0.34f, -0.34f, {250, 206, 88}, 0.06f), dot(0.36f, -0.36f, 0.09f, {250, 206, 88});
        break;
    case FindKind::Orchid:
        for (int i = 0; i < 5; ++i) blob(0.46f * std::sin(kTau * static_cast<float>(i) / 5.0f), -0.46f * std::cos(kTau * static_cast<float>(i) / 5.0f), i % 5 == 1 || i == 4 ? 0.40f : 0.24f, 0.32f, {226, 212, 240});
        blob(0.0f, 0.10f, 0.17f, 0.22f, {176, 62, 146}), dot(0.0f, 0.0f, 0.07f, {250, 214, 110});
        break;
    case FindKind::Conch: {
        const std::array<glm::vec2, 9> body{p(-0.86f, 0.10f), p(-0.50f, -0.30f), p(-0.18f, -0.56f), p(0.14f, -0.42f), p(0.44f, -0.62f), p(0.68f, -0.18f), p(0.60f, 0.40f), p(0.10f, 0.72f), p(-0.40f, 0.44f)};
        draw.polygon(body, tone({228, 182, 138})), draw.polyline(body, dark, pen, true), blob(0.26f, 0.26f, 0.34f, 0.20f, {226, 122, 112}, -0.7f);
        if (known) draw.line(p(-0.50f, -0.28f), p(-0.40f, 0.42f), tone({178, 122, 82}), pen), draw.line(p(-0.18f, -0.54f), p(-0.10f, 0.18f), tone({178, 122, 82}), pen);
        break;
    }
    case FindKind::Pearl:
    case FindKind::Scallop: {
        const bool pearl = kind == FindKind::Pearl;
        std::array<glm::vec2, 15> fan;
        for (size_t i = 0; i < 13; ++i) {
            const float a = -1.35f + 2.7f * static_cast<float>(i) / 12.0f, r = (1.26f - 0.16f * a * a) * (i % 2 ? 1.0f : 0.94f);
            fan[i] = p(r * std::sin(a) * 0.72f, 0.62f - r * std::cos(a));
        }
        fan[13] = p(0.26f, 0.74f), fan[14] = p(-0.26f, 0.74f);
        draw.polygon(fan, tone(pearl ? Color(150, 150, 164) : Color(238, 166, 134))), draw.polyline(fan, dark, pen, true);
        if (known)
            for (size_t i = 2; i < 12; i += 2) draw.line(p(0.0f, 0.62f), 0.9f * fan[i] + 0.1f * c, tone(pearl ? Color(204, 206, 218) : Color(204, 116, 90)), pen);
        if (pearl) dot(0.0f, 0.36f, 0.30f, kInk), dot(0.0f, 0.36f, 0.25f, {250, 246, 240});
        break;
    }
    case FindKind::Obsidian: {
        const auto shard = [&](std::array<glm::vec2, 4> q, Color lit, Color dim) {
            draw.polygon(q, tone(dim));
            if (known) draw.polygon(std::array{q[0], q[1], q[3]}, tone(lit));
            draw.polyline(q, dark, pen, true);
        };
        shard({p(-0.80f, 0.66f), p(-0.66f, -0.10f), p(-0.40f, 0.10f), p(-0.28f, 0.70f)}, {92, 82, 116}, {58, 50, 76}), shard({p(0.26f, 0.70f), p(0.60f, -0.26f), p(0.80f, 0.12f), p(0.74f, 0.70f)}, {92, 82, 116}, {58, 50, 76});
        shard({p(-0.38f, 0.78f), p(-0.06f, -0.92f), p(0.34f, -0.36f), p(0.38f, 0.78f)}, {112, 100, 140}, {66, 58, 88});
        break;
    }
    case FindKind::Pumice:
        blob(0.0f, 0.10f, 0.80f, 0.56f, {188, 182, 174});
        for (const auto& [x, y] : {std::pair(-0.44f, 0.02f), std::pair(-0.12f, -0.22f), std::pair(0.30f, -0.12f), std::pair(0.50f, 0.18f), std::pair(0.02f, 0.18f), std::pair(-0.28f, 0.38f), std::pair(0.24f, 0.42f)}) dot(x, y, 0.08f, {112, 106, 102});
        break;
    case FindKind::Sulphur:
        blob(0.0f, 0.46f, 0.82f, 0.32f, {158, 140, 92});
        for (const auto& [x, h] : {std::pair(-0.50f, 0.60f), std::pair(0.48f, 0.70f), std::pair(-0.18f, 1.05f), std::pair(0.18f, 0.85f)}) {
            const std::array<glm::vec2, 4> q{p(x - 0.20f, 0.46f), p(1.2f * x - 0.02f, 0.46f - h), p(1.1f * x + 0.18f, 0.56f - 0.6f * h), p(x + 0.18f, 0.50f)};
            draw.polygon(q, tone(h > 0.8f ? Color(250, 216, 62) : Color(228, 188, 40))), draw.polyline(q, dark, pen, true);
        }
        break;
    case FindKind::FireOpal:
        blob(0.0f, 0.22f, 0.82f, 0.58f, {112, 84, 70}), blob(0.02f, 0.04f, 0.52f, 0.42f, {240, 108, 40});
        if (known) blob(-0.14f, -0.06f, 0.20f, 0.14f, {255, 202, 92}, -0.5f), dot(0.24f, 0.06f, 0.11f, {96, 198, 148}), dot(0.02f, 0.24f, 0.08f, {252, 170, 60});
        break;
    case FindKind::AshLily:
        stroke(0.0f, 0.10f, 0.0f, 0.95f, deep, 0.07f), leaf(0.0f, 0.90f, -0.6f, 0.75f, 0.10f, deep), leaf(0.0f, 0.90f, 3.74f, 0.75f, 0.10f, deep);
        for (const float a : {-2.75f, -0.39f, -2.2f, -0.94f, -1.57f}) leaf(0.0f, 0.18f, a, 1.02f, 0.17f, {214, 206, 222});
        for (const float x : {-0.16f, 0.0f, 0.16f}) stroke(0.0f, 0.12f, x, -0.34f, {240, 132, 40}, 0.03f), dot(x, -0.36f, 0.07f, {240, 132, 40});
        break;
    case FindKind::DragonFruit:
        for (const float a : {-2.1f, -1.04f, -1.57f}) leaf(0.0f, -0.35f, a, 0.60f, 0.10f, green);
        blob(0.0f, 0.18f, 0.56f, 0.66f, {226, 64, 116});
        for (const auto& [x, y, a] : {std::array{-0.44f, 0.05f, -2.4f}, std::array{0.44f, 0.05f, -0.74f}, std::array{-0.42f, 0.45f, -2.6f}, std::array{0.42f, 0.45f, -0.54f}, std::array{-0.10f, 0.12f, -1.8f}, std::array{0.12f, 0.46f, -1.4f}}) leaf(x, y, a, 0.40f, 0.09f, {150, 186, 84});
        break;
    case FindKind::Cloudberries:
        leaf(0.0f, 0.30f, 0.5f, 0.85f, 0.26f, green), leaf(0.0f, 0.30f, 2.64f, 0.85f, 0.26f, green);
        for (int i = 0; i < 8; ++i) blob(i ? 0.30f * std::sin(0.898f * static_cast<float>(i)) : 0.0f, -0.12f - (i ? 0.29f * std::cos(0.898f * static_cast<float>(i)) : 0.0f), 0.21f, 0.20f, i % 2 ? Color(246, 164, 62) : Color(236, 140, 42));
        break;
    case FindKind::Lingonberries:
        stroke(0.0f, 0.92f, 0.0f, -0.50f, brown, 0.05f);
        for (int i = 0; i < 6; ++i) leaf(0.0f, 0.55f - 0.22f * static_cast<float>(i), i % 2 ? -0.45f : 3.59f, 0.68f, 0.13f, i % 2 ? green : deep);
        for (const auto& [x, y] : {std::pair(-0.22f, -0.58f), std::pair(0.22f, -0.60f), std::pair(0.0f, -0.32f), std::pair(0.0f, -0.80f)}) blob(x, y, 0.20f, 0.20f, {206, 40, 44});
        break;
    case FindKind::Snowdrops:
        leaf(0.0f, 0.92f, -1.95f, 1.15f, 0.08f, green), leaf(0.05f, 0.92f, -1.15f, 1.10f, 0.08f, deep);
        for (const float x : {-1.0f, 1.0f}) {
            stroke(0.0f, 0.90f, 0.28f * x, -0.62f, green, 0.04f), stroke(0.28f * x, -0.62f, 0.50f * x, -0.56f, green, 0.04f);
            for (const float a : {1.05f, 2.09f, 1.57f}) leaf(0.50f * x, -0.52f, a, 0.60f, 0.13f, {244, 248, 252});
            dot(0.50f * x, -0.52f, 0.09f, green);
        }
        break;
    case FindKind::PineCone:
        for (int row = 0; row < 6; ++row)
            for (int i = 0; i <= 2 + row % 2; ++i) {
                const float wide = 0.62f * std::sin(0.7f + 0.42f * static_cast<float>(row)), n = static_cast<float>(2 + row % 2);
                blob(wide * (2.0f * static_cast<float>(i) / n - 1.0f), -0.66f + 0.27f * static_cast<float>(row), 0.22f, 0.17f, row % 2 ? Color(150, 98, 56) : Color(124, 78, 44));
                if (known) dot(wide * (2.0f * static_cast<float>(i) / n - 1.0f), -0.58f + 0.27f * static_cast<float>(row), 0.07f, {226, 234, 244});
            }
        break;
    case FindKind::IceCrystal:
        for (const auto& [a, h] : {std::pair(-2.45f, 0.92f), std::pair(-0.69f, 0.92f), std::pair(-2.0f, 1.2f), std::pair(-1.14f, 1.2f), std::pair(-1.57f, 1.6f)}) {
            const glm::vec2 way{std::cos(a), std::sin(a)}, side{-way.y * 0.17f, way.x * 0.17f}, foot{0.0f, 0.74f};
            const auto at = [&](float t, float w) { return p(foot.x + way.x * h * t + side.x * w, foot.y + way.y * h * t + side.y * w); };
            const std::array<glm::vec2, 5> q{at(0.0f, -0.7f), at(0.72f, -1.0f), at(1.0f, 0.0f), at(0.72f, 1.0f), at(0.0f, 0.7f)};
            draw.polygon(q, tone({152, 212, 240}));
            if (known) draw.polygon(std::array{q[0], q[1], q[2]}, tone({214, 240, 252}));
            draw.polyline(q, dark, pen, true);
        }
        break;
    case FindKind::Mitten:
        blob(0.44f, 0.10f, 0.20f, 0.36f, {206, 58, 50}, 0.6f), blob(-0.08f, -0.16f, 0.46f, 0.66f, {218, 66, 56});
        if (known)
            for (int i = 0; i < 4; ++i) dot(-0.38f + 0.20f * static_cast<float>(i), -0.20f, 0.07f, {250, 244, 232});
        draw.polygon(std::array{p(-0.56f, 0.40f), p(0.40f, 0.40f), p(0.40f, 0.82f), p(-0.56f, 0.82f)}, tone({246, 238, 224})), draw.polyline(std::array{p(-0.56f, 0.40f), p(0.40f, 0.40f), p(0.40f, 0.82f), p(-0.56f, 0.82f)}, dark, pen, true);
        break;
    case FindKind::Blossom:
        stroke(-0.78f, 0.86f, 0.30f, -0.34f, brown, 0.09f);
        for (const auto& [x, y, r] : {std::array{0.34f, -0.34f, 0.27f}, std::array{-0.42f, 0.08f, 0.22f}, std::array{0.30f, 0.44f, 0.19f}}) {
            for (int i = 0; i < 5; ++i) blob(x + r * std::sin(kTau * static_cast<float>(i) / 5.0f), y - r * std::cos(kTau * static_cast<float>(i) / 5.0f), 0.82f * r, 0.78f * r, i % 2 ? Color(248, 176, 200) : Color(252, 196, 214));
            dot(x, y, 0.42f * r, {214, 74, 116});
        }
        break;
    case FindKind::TeaLeaves:
        stroke(0.0f, 0.92f, 0.0f, 0.0f, green, 0.06f), leaf(0.0f, 0.50f, -0.55f, 0.95f, 0.24f, deep), leaf(0.0f, 0.36f, 3.69f, 0.95f, 0.24f, green), leaf(0.0f, 0.10f, -1.57f, 0.95f, 0.13f, {170, 204, 92});
        break;
    case FindKind::Plum:
        stroke(0.02f, -0.45f, 0.10f, -0.86f, brown, 0.07f), leaf(0.08f, -0.66f, -0.3f, 0.62f, 0.15f, green), blob(0.0f, 0.16f, 0.66f, 0.68f, {138, 56, 118});
        if (known) draw.line(p(0.06f, -0.48f), p(-0.12f, 0.70f), tone({102, 36, 90}), 1.4f * pen), dot(0.30f, -0.08f, 0.11f, {206, 142, 190});
        break;
    case FindKind::BambooShoot: {
        const std::array<glm::vec2, 5> cone{p(-0.46f, 0.84f), p(-0.30f, -0.10f), p(0.0f, -0.94f), p(0.30f, -0.10f), p(0.46f, 0.84f)};
        draw.polygon(cone, tone({212, 186, 108})), draw.polyline(cone, dark, pen, true);
        for (const auto& [x, y, a] : {std::array{-0.40f, 0.84f, -1.25f}, std::array{0.40f, 0.84f, -1.89f}, std::array{-0.24f, 0.22f, -1.30f}, std::array{0.24f, 0.22f, -1.84f}}) leaf(x, y, a, 0.86f, 0.18f, {164, 108, 58});
        leaf(0.0f, -0.55f, -1.57f, 0.42f, 0.09f, green);
        break;
    }
    case FindKind::Persimmon:
        blob(0.0f, 0.16f, 0.78f, 0.62f, {240, 122, 42});
        for (const float a : {-2.75f, -0.39f, 0.5f, 2.64f}) leaf(0.0f, -0.34f, a, 0.48f, 0.14f, green);
        stroke(0.0f, -0.36f, 0.04f, -0.66f, brown, 0.09f);
        if (known) dot(-0.42f, 0.10f, 0.10f, {255, 196, 130});
        break;
    case FindKind::Jade:
        blob(0.0f, 0.08f, 0.80f, 0.54f, {84, 170, 122}, -0.2f);
        if (known) blob(-0.26f, -0.10f, 0.24f, 0.12f, {176, 226, 194}, -0.35f), draw.line(p(0.0f, 0.44f), p(0.46f, -0.10f), tone({52, 128, 88}), pen);
        break;
    case FindKind::Count: break;
    }
}

std::optional<uint16_t> BookPanel::shop(Ui& ui, const GameClient& client, const Rect& where, const Island& island) {
    const ForageBox& box = client.forage();
    std::vector<FindKind> have;
    for (size_t k = 0; k < kFindKindCount; ++k)
        if (box.basket[k]) have.push_back(static_cast<FindKind>(k));
    if (have.empty()) {
        ui.canvas.text({where.lo.x + 10.0f, where.lo.y + 26.0f}, "Your basket is empty. Look around in the woods, in meadows and on beaches: people pay well for what does not grow on their own island.", {.size = 20.0f, .color = kInk, .wrap = where.width() - 20.0f});
        return std::nullopt;
    }
    std::optional<uint16_t> order;
    const std::string& here = client.world()->type(island).id;
    const Scrolled list(ui, "finds", where, kRow * static_cast<float>(have.size()));
    Rect rows = list.rows;
    for (const FindKind kind : have) {
        const Ui::Scope one(ui, static_cast<size_t>(kind));
        const Rect row = rows.cutTop(kRow);
        const FindType& t = findType(kind);
        const uint16_t price = findPrice(kind, island, *client.simulation(), client.adventure().standings);
        listRow(ui, where, row, std::format("{}  x{}", findTitle(kind), box.have(kind)), std::format("{} gold each{}", price, !t.island.empty() && t.island != here ? ". It does not grow here!" : ""), 84.0f, 290.0f);
        findPicture(ui.canvas, kind, {row.lo.x + 42.0f, row.centre().y}, 48.0f);
        Rect buttons = row.inset(6.0f, 14.0f);
        if (smallButton(ui, "all", buttons.cutRight(140.0f), std::format("Sell all {}", price * box.have(kind)), true, true)) order = orderFor(Order::SellFind, static_cast<uint8_t>(static_cast<unsigned>(kind) | kAllOfThem));
        buttons.cutRight(8.0f);
        if (smallButton(ui, "one", buttons.cutRight(116.0f), std::format("Sell {}", price), true, true)) order = orderFor(Order::SellFind, static_cast<uint8_t>(kind));
    }
    return order;
}

std::optional<uint16_t> BookPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const ForageBox& box = client.forage();
    const TackleBox& tackle = client.tackle();
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "book");
    const float high = std::min(740.0f, screen.y - 130.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 14.0f}, {std::min(720.0f, 0.58f * screen.x), high}), "The collection book", 23.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close");
    const auto say = [&](const std::string& text) { draw.text({foot.lo.x, foot.centre().y}, text, {.size = 18.0f, .color = kFaded}); };
    static_assert(kFishPage == 6);
    constexpr std::array<const char*, 7> kPages{"Basket", "Temperate", "Tropical", "Volcanic", "Snowy", "Cherry", "Fish"};
    const size_t before = m_page;
    tabs(ui, "pages", r.cutTop(36.0f), kPages, m_page);
    if (before != m_page) m_shown.reset();
    r.cutTop(10.0f);
    std::optional<uint16_t> order;
    const auto tally = [&](const Rect& row, int count) { draw.text({row.hi.x - 10.0f, row.lo.y + 21.0f}, std::format("x{}", count), {.size = 19.0f, .color = kInk, .align = 1.0f}); };
    if (m_page == 0) {
        std::vector<FindKind> have;
        for (size_t k = 0; k < kFindKindCount; ++k)
            if (box.basket[k]) have.push_back(static_cast<FindKind>(k));
        say("The whole crew shares it. Merchants buy what is in it.");
        if (have.empty()) draw.text({r.lo.x, r.lo.y + 26.0f}, "It is empty. Go ashore and look around in the woods, in meadows and on beaches, and press F to gather what you find.", {.size = 20.0f, .color = kInk, .wrap = r.width()});
        const Scrolled list(ui, "basket", r, kRow * static_cast<float>(have.size()));
        Rect rows = list.rows;
        for (const FindKind kind : have) {
            const Ui::Scope one(ui, static_cast<size_t>(kind));
            const FindType& t = findType(kind);
            const Rect row = rows.cutTop(kRow);
            if (listRow(ui, r, row, std::format("{}  x{}", findTitle(kind), box.have(kind)), t.remark, 84.0f, t.meal > 0.0f ? 134.0f : 0.0f) || !m_shown) m_shown = model(kind);
            findPicture(draw, kind, {row.lo.x + 42.0f, row.centre().y}, 48.0f);
            if (t.meal > 0.0f && smallButton(ui, "eat", rowButton(row), "Eat one", !client.predicted().use)) order = orderFor(Order::EatFind, static_cast<uint8_t>(kind));
        }
    } else if (m_page < kFishPage) {
        const BookPage& page = bookPages()[m_page - 1];
        std::vector<FindKind> kinds;
        for (size_t k = 0; k < kFindKindCount; ++k)
            if (onPage(static_cast<FindKind>(k), page)) kinds.push_back(static_cast<FindKind>(k));
        const auto found = std::ranges::count_if(kinds, [&](FindKind k) { return box.found(k); });
        say(box.pages >> (m_page - 1) & 1 ? "This page is complete!" : std::format("{} of {} found. The full page is worth {} gold", found, kinds.size(), page.reward));
        draw.text({r.lo.x + 4.0f, r.cutTop(40.0f).centre().y}, page.title, {.size = 27.0f, .color = kInk, .face = Face::Title});
        const Scrolled list(ui, page.island, r, kRow * static_cast<float>(kinds.size()));
        Rect rows = list.rows;
        for (const FindKind kind : kinds) {
            const Ui::Scope one(ui, static_cast<size_t>(kind));
            const FindType& t = findType(kind);
            const bool known = box.found(kind);
            const Rect row = rows.cutTop(kRow);
            const bool on = listRow(ui, r, row, known ? findTitle(kind) : "???", known ? t.remark : t.where, 84.0f, known ? 70.0f : 0.0f);
            if (known && (on || !m_shown)) m_shown = model(kind);
            findPicture(draw, kind, {row.lo.x + 42.0f, row.centre().y}, 48.0f, known, known ? 1.0f : 0.55f);
            if (known) tally(row, box.book[static_cast<size_t>(kind)]);
        }
    } else {
        const auto found = std::ranges::count_if(tackle.book, [](const CatchRecord& c) { return c.count > 0; });
        say(std::format("{} of {} kinds caught", found, kFishKindCount));
        const Scrolled list(ui, "fish", r, kRow * static_cast<float>(kFishKindCount));
        Rect rows = list.rows;
        for (size_t i = 0; i < kFishKindCount; ++i) {
            const auto kind = static_cast<FishKind>(i);
            const CatchRecord& c = tackle.book[i];
            const FishType& f = fishType(kind);
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kRow);
            const bool on = listRow(ui, r, row, c.count ? bareName(f.name) : "???", c.count ? f.remark : f.where, 96.0f, c.count ? 140.0f : 0.0f);
            if (c.count && (on || !m_shown)) m_shown = TacklePanel::Shown{fishMesh(kind, Doneness::Raw), 0.6f};
            fishPicture(draw, kind, {row.lo.x + 48.0f, row.centre().y + 2.0f}, 66.0f, c.count > 0);
            if (!c.count) continue;
            tally(row, c.count);
            draw.text({row.hi.x - 10.0f, row.lo.y + 45.0f}, "best " + weightText(fishWeight(c.best)), {.size = 17.0f, .color = kGilt, .align = 1.0f});
        }
    }
    if (shut) close();
    return order;
}

} // namespace game
