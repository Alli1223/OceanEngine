#include "Icons.hpp"

#include <engine/fishing/Tackle.hpp>
#include <engine/items/Lantern.hpp>
#include <engine/items/Music.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>
#include <initializer_list>
#include <vector>

// Every icon is a few flat shapes with one dark line around all of them together, and light from above on the left.
namespace game {

using namespace ocean;

namespace {
constexpr Color kLine{38, 24, 16}, kOak{186, 120, 62}, kOakLight{222, 160, 94}, kSteel{178, 192, 200}, kShine{236, 243, 246}, kShade{128, 142, 152}, kGoldish{236, 180, 74}, kGoldLight{255, 222, 142}, kLeaf{240, 218, 168}, kScarlet{206, 62, 44};
using V = glm::vec2;

class Sketch { // from -1 to 1, y down
public:
    Sketch(Canvas& draw, V at, float s, float alpha) : m_draw(draw), m_at(at), m_s(s), m_alpha(alpha) {}
    ~Sketch() {
        for (const Part& p : m_parts)
            if (!p.detail) paint(p, kLine, 0.13f);
        for (const Part& p : m_parts) paint(p, p.fill, 0.0f);
    }
    Sketch(const Sketch&) = delete;
    Sketch& operator=(const Sketch&) = delete;
    void shape(std::initializer_list<V> points, Color fill, bool detail = false) { m_parts.push_back({points, fill, 0.0f, detail}); }
    void shape(std::vector<V> points, Color fill, bool detail = false) { m_parts.push_back({std::move(points), fill, 0.0f, detail}); }
    void bar(V a, V b, float width, Color fill, bool detail = false) { m_parts.push_back({{a, b}, fill, width, detail}); }
    void dot(V at, float r, Color fill, bool detail = false) { m_parts.push_back({{at}, fill, r, detail}); }
    void curve(std::vector<V> points, float width, Color fill, bool detail = false) {
        for (size_t i = 0; i + 1 < points.size(); ++i) bar(points[i], points[i + 1], width, fill, detail);
    }

private:
    struct Part {
        std::vector<V> points;
        Color fill;
        float width = 0.0f; // of a bar, or radius of a dot
        bool detail = false; // inside another: without a line around it
    };
    void paint(const Part& p, Color color, float grown) {
        color = fade(color, m_alpha);
        const auto to = [&](V v) { return m_at + m_s * v; };
        if (p.points.size() == 1) return m_draw.circle(to(p.points[0]), m_s * (p.width + grown), color);
        if (p.points.size() == 2) {
            const V a = to(p.points[0]), b = to(p.points[1]), d = b - a;
            const float w = m_s * (p.width + 2.0f * grown);
            return m_draw.surface(Rect::around(0.5f * (a + b), {glm::length(d) + w, w}), {.fill = color, .radius = 0.5f * w, .angle = std::atan2(d.y, d.x)});
        }
        if (grown > 0.0f) { // round corners
            for (size_t i = 0; i < p.points.size(); ++i) paint({{p.points[i], p.points[(i + 1) % p.points.size()]}, color, 2.0f * grown}, color, 0.0f);
            return;
        }
        std::vector<V> all;
        for (const V v : p.points) all.push_back(to(v));
        m_draw.polygon(all, color);
    }
    Canvas& m_draw;
    V m_at;
    float m_s, m_alpha;
    std::vector<Part> m_parts;
};

std::vector<V> arc(V centre, V radius, float from, float to, int steps = 14) { // degrees; 0 = right, 90 = down
    std::vector<V> all;
    for (int i = 0; i <= steps; ++i) {
        const float a = glm::radians(from + (to - from) * static_cast<float>(i) / static_cast<float>(steps));
        all.push_back(centre + radius * V(std::cos(a), std::sin(a)));
    }
    return all;
}
std::vector<V> rounded(V centre, V radius) {
    auto all = arc(centre, radius, 0.0f, 360.0f, 24);
    all.pop_back();
    return all;
}
Color glowOf(const LanternType& t, float white) { return ocean::ui::mix(onScreen({t.color, 1.0f}), {255, 255, 255}, white); }

void tool(Sketch& d, Tool which) {
    switch (which) {
    case Tool::Hands: // a palm
        for (const auto& [a, b] : std::initializer_list<std::pair<V, V>>{{{-0.40f, 0.1f}, {-0.46f, -0.46f}}, {{-0.14f, 0.0f}, {-0.16f, -0.74f}}, {{0.14f, 0.0f}, {0.15f, -0.70f}}, {{0.38f, 0.1f}, {0.43f, -0.44f}}, {{0.36f, 0.56f}, {0.78f, 0.12f}}}) d.bar(a, b, 0.24f, {240, 194, 150});
        d.shape({{-0.52f, 0.02f}, {0.50f, 0.02f}, {0.50f, 0.52f}, {0.30f, 0.82f}, {-0.32f, 0.82f}, {-0.52f, 0.54f}}, {240, 194, 150});
        break;
    case Tool::Shovel:
        d.bar({0.60f, -0.66f}, {-0.16f, 0.14f}, 0.17f, kOak);
        d.bar({0.38f, -0.86f}, {0.80f, -0.44f}, 0.19f, kOakLight);
        d.shape({{0.12f, 0.20f}, {-0.20f, -0.12f}, {-0.64f, 0.26f}, {-0.84f, 0.84f}, {-0.26f, 0.64f}}, kSteel);
        d.shape({{-0.20f, -0.12f}, {-0.64f, 0.26f}, {-0.84f, 0.84f}, {-0.06f, 0.02f}}, kShine, true);
        break;
    case Tool::Map: // rolled up at both ends, with a cross on it
        d.shape({{-0.72f, -0.56f}, {0.72f, -0.56f}, {0.72f, 0.56f}, {-0.72f, 0.56f}}, kLeaf);
        d.bar({-0.74f, -0.60f}, {-0.74f, 0.60f}, 0.26f, {222, 190, 128});
        d.bar({0.74f, -0.60f}, {0.74f, 0.60f}, 0.26f, {222, 190, 128});
        for (const V p : {V(-0.44f, 0.30f), V(-0.24f, 0.14f), V(-0.02f, 0.16f)}) d.dot(p, 0.07f, {150, 104, 60}, true);
        d.bar({0.14f, -0.30f}, {0.46f, 0.04f}, 0.14f, kScarlet, true);
        d.bar({0.46f, -0.30f}, {0.14f, 0.04f}, 0.14f, kScarlet, true);
        break;
    case Tool::Hammer:
        d.bar({0.14f, -0.24f}, {-0.60f, 0.72f}, 0.20f, kOak);
        d.shape({{-0.36f, -0.56f}, {-0.10f, -0.86f}, {0.52f, -0.38f}, {0.78f, 0.14f}, {0.42f, 0.04f}, {0.22f, -0.10f}}, kSteel);
        d.bar({-0.10f, -0.74f}, {0.44f, -0.32f}, 0.10f, kShine, true);
        break;
    case Tool::Bucket:
        d.curve(arc({0.0f, -0.26f}, {0.60f, 0.58f}, 180.0f, 360.0f), 0.08f, kSteel);
        d.shape({{-0.70f, -0.28f}, {0.70f, -0.28f}, {0.50f, 0.82f}, {-0.50f, 0.82f}}, kOak);
        d.shape({{-0.70f, -0.28f}, {-0.30f, -0.28f}, {-0.22f, 0.82f}, {-0.50f, 0.82f}}, kOakLight, true);
        d.shape({{-0.70f, -0.28f}, {0.70f, -0.28f}, {0.67f, -0.08f}, {-0.67f, -0.08f}}, kSteel, true);
        d.shape({{-0.59f, 0.36f}, {0.59f, 0.36f}, {0.55f, 0.56f}, {-0.55f, 0.56f}}, kSteel, true);
        break;
    case Tool::Spyglass:
        d.bar({-0.74f, 0.58f}, {-0.44f, 0.34f}, 0.26f, kGoldish);
        d.bar({-0.34f, 0.26f}, {0.14f, -0.12f}, 0.38f, {128, 62, 42});
        d.bar({0.22f, -0.18f}, {0.64f, -0.52f}, 0.54f, kGoldish);
        d.bar({0.18f, -0.34f}, {0.54f, -0.62f}, 0.11f, kGoldLight, true);
        d.bar({0.62f, -0.76f}, {0.86f, -0.42f}, 0.13f, {176, 222, 232});
        break;
    case Tool::Net: {
        d.bar({-0.78f, 0.82f}, {0.06f, -0.04f}, 0.16f, kOak);
        d.shape({{0.02f, -0.44f}, {0.72f, 0.02f}, {0.72f, 0.44f}, {0.50f, 0.70f}, {0.20f, 0.52f}, {0.0f, 0.10f}}, {232, 240, 234});
        for (const float t : {0.25f, 0.5f, 0.75f}) d.bar({0.06f + 0.60f * t, -0.38f + 0.42f * t}, {0.10f + 0.46f * t, 0.28f + 0.30f * t}, 0.04f, {150, 172, 164}, true);
        d.bar({0.06f, 0.10f}, {0.70f, 0.34f}, 0.04f, {150, 172, 164}, true);
        std::vector<V> hoop;
        for (const V p : arc({0.0f, 0.0f}, {0.52f, 0.25f}, 0.0f, 360.0f, 18)) hoop.emplace_back(0.38f + 0.80f * p.x - 0.60f * p.y, -0.24f + 0.60f * p.x + 0.80f * p.y);
        d.curve(hoop, 0.11f, kOakLight);
        break;
    }
    case Tool::Axe:
        d.bar({-0.60f, 0.84f}, {0.34f, -0.66f}, 0.19f, kOak);
        d.shape({{0.02f, -0.42f}, {0.28f, -0.82f}, {0.88f, -0.66f}, {0.92f, -0.22f}, {0.74f, 0.20f}, {0.36f, -0.20f}}, kSteel);
        d.shape({{0.88f, -0.66f}, {0.92f, -0.22f}, {0.74f, 0.20f}, {0.68f, -0.24f}}, kShine, true);
        break;
    case Tool::Pickaxe:
        d.bar({-0.60f, 0.84f}, {0.26f, -0.48f}, 0.19f, kOak);
        d.shape({{-0.70f, -0.50f}, {-0.14f, -0.84f}, {0.44f, -0.70f}, {0.80f, -0.24f}, {0.84f, 0.42f}, {0.52f, -0.02f}, {0.20f, -0.34f}, {-0.16f, -0.50f}}, kSteel);
        d.shape({{-0.70f, -0.50f}, {-0.14f, -0.84f}, {0.44f, -0.70f}, {0.30f, -0.60f}, {-0.12f, -0.70f}}, kShine, true);
        break;
    case Tool::WateringCan: {
        const Color tin{92, 158, 168}, light{150, 206, 210};
        d.bar({0.16f, 0.36f}, {0.70f, -0.30f}, 0.17f, tin);
        d.bar({0.52f, -0.46f}, {0.88f, -0.16f}, 0.19f, light);
        d.curve(arc({-0.24f, -0.10f}, {0.40f, 0.52f}, 190.0f, 350.0f), 0.11f, tin);
        d.shape({{-0.70f, -0.14f}, {0.22f, -0.14f}, {0.30f, 0.74f}, {-0.78f, 0.74f}}, tin);
        d.shape({{-0.70f, -0.14f}, {-0.46f, -0.14f}, {-0.50f, 0.74f}, {-0.78f, 0.74f}}, light, true);
        break;
    }
    case Tool::Rod:
    case Tool::Weapon:
    case Tool::Lantern:
    case Tool::Instrument:
    case Tool::Count: break;
    }
}

void rod(Sketch& d, size_t kind) {
    constexpr std::array<Color, kRodCount> kWoods{{{150, 104, 60}, {212, 184, 92}, {226, 196, 150}, {196, 120, 84}, {74, 104, 140}, {236, 124, 112}, {206, 154, 66}, {236, 230, 212}, {126, 44, 50}}};
    const Color wood = kWoods[std::min(kind, kWoods.size() - 1)];
    d.bar({-0.80f, 0.80f}, {-0.42f, 0.36f}, 0.22f, {90, 56, 36});
    d.bar({-0.40f, 0.34f}, {0.52f, -0.78f}, 0.11f, wood);
    d.dot({-0.20f, 0.44f}, 0.19f, kGoldish), d.dot({-0.20f, 0.44f}, 0.08f, kLine, true);
    d.bar({0.54f, -0.78f}, {0.62f, 0.24f}, 0.04f, kShine);
    d.dot({0.62f, 0.44f}, 0.19f, kShine), d.shape(arc({0.62f, 0.44f}, {0.19f, 0.19f}, 180.0f, 360.0f), kScarlet, true);
}

void lantern(Sketch& d, const LanternType& t) {
    const Color glow = glowOf(t, 0.15f), bright = glowOf(t, 0.65f);
    switch (t.mesh) {
    case PropKind::PaperLantern:
        d.bar({-0.80f, -0.34f}, {0.56f, -0.84f}, 0.10f, {196, 170, 86});
        d.bar({0.16f, -0.66f}, {0.16f, -0.42f}, 0.04f, kLine);
        d.shape(rounded({0.16f, 0.10f}, {0.56f, 0.50f}), glow);
        d.shape(rounded({0.16f, 0.10f}, {0.26f, 0.46f}), bright, true);
        for (const float y : {-0.16f, 0.10f, 0.36f}) d.bar({0.16f - 0.46f, y}, {0.16f + 0.46f, y}, 0.03f, fade(kLine, 0.35f), true);
        d.bar({-0.04f, -0.42f}, {0.36f, -0.42f}, 0.13f, {70, 44, 36}), d.bar({-0.04f, 0.62f}, {0.36f, 0.62f}, 0.13f, {70, 44, 36});
        d.bar({0.16f, 0.74f}, {0.16f, 0.90f}, 0.10f, kScarlet);
        break;
    case PropKind::BullseyeLantern:
        d.curve(arc({0.0f, -0.50f}, {0.30f, 0.32f}, 180.0f, 360.0f), 0.08f, kGoldish);
        d.shape({{-0.36f, -0.44f}, {0.36f, -0.44f}, {0.54f, -0.20f}, {0.54f, 0.82f}, {-0.54f, 0.82f}, {-0.54f, -0.20f}}, {82, 92, 106});
        d.bar({-0.50f, -0.18f}, {0.50f, -0.18f}, 0.08f, kGoldish, true), d.bar({-0.50f, 0.78f}, {0.50f, 0.78f}, 0.08f, kGoldish, true);
        d.dot({0.0f, 0.30f}, 0.40f, kGoldish, true), d.dot({0.0f, 0.30f}, 0.30f, glow, true), d.dot({-0.07f, 0.23f}, 0.16f, bright, true);
        break;
    case PropKind::GlowJar:
        d.curve(arc({0.0f, -0.52f}, {0.40f, 0.34f}, 180.0f, 360.0f), 0.07f, {196, 156, 92});
        d.shape({{-0.36f, -0.40f}, {0.36f, -0.40f}, {0.56f, -0.10f}, {0.56f, 0.64f}, {0.40f, 0.84f}, {-0.40f, 0.84f}, {-0.56f, 0.64f}, {-0.56f, -0.10f}}, glow);
        d.bar({-0.32f, -0.50f}, {0.32f, -0.50f}, 0.20f, kGoldish);
        for (const V p : {V(-0.28f, 0.10f), V(0.22f, 0.0f), V(0.0f, 0.34f), V(0.32f, 0.42f), V(-0.30f, 0.54f), V(0.08f, 0.64f)}) d.dot(p, 0.09f, bright, true);
        break;
    default: { // a flame behind glass, between a foot and a roof
        const bool candle = t.mesh == PropKind::CandleLantern, storm = t.mesh == PropKind::StormLantern;
        const Color metal = candle ? kSteel : kGoldish, light = candle ? kShine : kGoldLight;
        d.curve(arc({0.0f, -0.56f}, {storm ? 0.46f : 0.28f, 0.34f}, 180.0f, 360.0f), 0.08f, metal);
        if (storm) d.shape(rounded({0.0f, 0.16f}, {0.48f, 0.46f}), glow);
        else d.shape({{-0.40f, -0.26f}, {0.40f, -0.26f}, {0.40f, 0.60f}, {-0.40f, 0.60f}}, glow);
        if (candle) d.bar({0.0f, 0.38f}, {0.0f, 0.56f}, 0.22f, kLeaf, true);
        d.shape({{0.0f, -0.18f}, {0.16f, 0.12f}, {0.10f, 0.32f}, {-0.10f, 0.32f}, {-0.16f, 0.12f}}, bright, true);
        d.shape({{-0.20f, -0.62f}, {0.20f, -0.62f}, {0.56f, -0.26f}, {-0.56f, -0.26f}}, metal);
        d.bar({-0.14f, -0.54f}, {-0.40f, -0.32f}, 0.08f, light, true);
        d.shape({{-0.50f, 0.60f}, {0.50f, 0.60f}, {0.58f, 0.84f}, {-0.58f, 0.84f}}, metal);
        if (!storm) d.bar({-0.40f, -0.20f}, {-0.40f, 0.56f}, 0.07f, metal, true), d.bar({0.40f, -0.20f}, {0.40f, 0.56f}, 0.07f, metal, true);
        else d.bar({-0.46f, 0.16f}, {0.46f, 0.16f}, 0.05f, metal, true);
    }
    }
}

void instrument(Sketch& d, PropKind mesh) {
    switch (mesh) {
    case PropKind::Concertina:
        d.shape({{-0.44f, -0.46f}, {0.44f, -0.46f}, {0.44f, 0.46f}, {-0.44f, 0.46f}}, kScarlet);
        for (const float x : {-0.30f, -0.10f, 0.10f, 0.30f}) d.bar({x, -0.42f}, {x, 0.42f}, 0.07f, {244, 220, 176}, true);
        for (const float s : {-1.0f, 1.0f}) {
            d.shape({{s * 0.50f, -0.60f}, {s * 0.84f, -0.46f}, {s * 0.84f, 0.46f}, {s * 0.50f, 0.60f}}, kOak);
            for (const float y : {-0.24f, 0.0f, 0.24f}) d.dot({s * 0.68f, y}, 0.06f, kShine, true);
        }
        break;
    case PropKind::Fiddle:
        d.bar({0.10f, -0.14f}, {0.66f, -0.72f}, 0.14f, {92, 54, 32});
        d.dot({-0.42f, 0.42f}, 0.40f, {198, 104, 46}), d.dot({-0.06f, 0.04f}, 0.30f, {198, 104, 46});
        d.dot({-0.48f, 0.36f}, 0.22f, {226, 142, 74}, true);
        d.bar({-0.56f, 0.56f}, {0.60f, -0.66f}, 0.04f, kLeaf, true);
        d.bar({0.52f, -0.86f}, {0.80f, -0.58f}, 0.12f, {92, 54, 32});
        d.bar({0.20f, 0.86f}, {0.86f, 0.14f}, 0.07f, kOakLight);
        break;
    case PropKind::TinWhistle:
        d.bar({-0.60f, 0.60f}, {0.72f, -0.72f}, 0.22f, kSteel);
        d.bar({-0.60f, 0.52f}, {0.62f, -0.70f}, 0.06f, kShine, true);
        d.bar({-0.76f, 0.76f}, {-0.56f, 0.56f}, 0.27f, {64, 128, 84});
        for (const float t : {0.0f, 0.18f, 0.36f, 0.54f, 0.72f}) d.dot({-0.18f + t, 0.18f - t}, 0.055f, kLine, true);
        break;
    default: // a hand drum and its stick
        d.dot({-0.12f, 0.04f}, 0.66f, kOak), d.dot({-0.12f, 0.04f}, 0.52f, {246, 228, 190}, true);
        d.dot({-0.12f, 0.04f}, 0.18f, {226, 196, 146}, true);
        d.bar({0.34f, 0.44f}, {0.82f, 0.86f}, 0.12f, kOakLight), d.dot({0.28f, 0.38f}, 0.15f, {126, 72, 42});
        break;
    }
}

void weapon(Sketch& d, WeaponHold hold) {
    const Color dark{96, 54, 34};
    switch (hold) {
    case WeaponHold::Sword:
        d.shape({{-0.44f, 0.24f}, {-0.22f, 0.46f}, {0.42f, 0.10f}, {0.86f, -0.84f}, {0.26f, -0.34f}}, kSteel);
        d.shape({{-0.44f, 0.24f}, {-0.34f, 0.34f}, {0.34f, -0.12f}, {0.86f, -0.84f}, {0.26f, -0.34f}}, kShine, true);
        d.bar({-0.44f, 0.46f}, {-0.76f, 0.78f}, 0.18f, dark);
        d.bar({-0.62f, 0.10f}, {-0.10f, 0.62f}, 0.15f, kGoldish);
        break;
    case WeaponHold::Rapier:
        d.bar({-0.34f, 0.34f}, {0.84f, -0.84f}, 0.09f, kShine);
        d.bar({-0.46f, 0.46f}, {-0.80f, 0.80f}, 0.16f, dark);
        d.dot({-0.34f, 0.34f}, 0.26f, kGoldish), d.dot({-0.38f, 0.30f}, 0.12f, kGoldLight, true);
        break;
    case WeaponHold::Greatsword:
        d.shape({{-0.44f, 0.18f}, {-0.18f, 0.44f}, {0.80f, -0.52f}, {0.90f, -0.90f}, {0.52f, -0.80f}}, kSteel);
        d.shape({{-0.44f, 0.18f}, {-0.31f, 0.31f}, {0.90f, -0.90f}, {0.52f, -0.80f}}, kShine, true);
        d.bar({-0.36f, 0.36f}, {-0.80f, 0.80f}, 0.18f, dark), d.dot({-0.82f, 0.82f}, 0.13f, kGoldish);
        d.bar({-0.72f, -0.02f}, {0.02f, 0.72f}, 0.16f, kGoldish);
        break;
    case WeaponHold::Pistol:
        d.shape({{-0.72f, -0.36f}, {-0.14f, -0.36f}, {0.30f, -0.16f}, {-0.22f, 0.06f}, {-0.48f, 0.78f}, {-0.84f, 0.68f}, {-0.64f, 0.08f}}, kOak);
        d.bar({-0.40f, -0.36f}, {0.82f, -0.36f}, 0.22f, kSteel), d.bar({-0.38f, -0.41f}, {0.80f, -0.41f}, 0.06f, kShine, true);
        d.bar({-0.44f, -0.52f}, {-0.60f, -0.72f}, 0.11f, kGoldish);
        d.curve(arc({-0.10f, 0.08f}, {0.17f, 0.17f}, -10.0f, 190.0f, 8), 0.05f, kGoldish);
        break;
    case WeaponHold::Long:
        d.shape({{-0.94f, 0.38f}, {-0.34f, 0.0f}, {-0.02f, -0.10f}, {-0.10f, 0.20f}, {-0.78f, 0.78f}}, kOak);
        d.bar({-0.20f, 0.06f}, {0.60f, -0.42f}, 0.19f, kOak);
        d.bar({-0.16f, -0.08f}, {0.90f, -0.70f}, 0.14f, kSteel), d.bar({-0.14f, -0.12f}, {0.88f, -0.73f}, 0.04f, kShine, true);
        d.bar({-0.24f, -0.14f}, {-0.38f, -0.36f}, 0.10f, kGoldish);
        break;
    case WeaponHold::Bow:
        d.bar({-0.34f, -0.86f}, {-0.34f, 0.86f}, 0.04f, kShine);
        d.curve(arc({-0.34f, 0.0f}, {0.72f, 0.88f}, -90.0f, 90.0f), 0.16f, kOak);
        d.bar({-0.70f, 0.0f}, {0.60f, 0.0f}, 0.07f, kOakLight);
        d.shape({{0.58f, -0.20f}, {0.94f, 0.0f}, {0.58f, 0.20f}}, kSteel);
        d.shape({{-0.86f, -0.16f}, {-0.60f, -0.02f}, {-0.60f, 0.02f}, {-0.86f, 0.16f}}, kScarlet);
        break;
    case WeaponHold::Count: break;
    }
}
} // namespace

void weaponIcon(Canvas& draw, WeaponHold hold, glm::vec2 at, float size, float alpha) {
    Sketch d(draw, at, size, alpha);
    weapon(d, hold);
}

void itemIcon(Canvas& draw, const ItemType& type, glm::vec2 at, float size, float alpha) {
    Sketch d(draw, at, size, alpha);
    switch (type.gear) {
    case Tool::Lantern: lantern(d, *type.lantern); break;
    case Tool::Instrument: instrument(d, type.mesh); break;
    case Tool::Weapon: weapon(d, weapons()[type.kind].hold); break;
    case Tool::Rod: rod(d, type.kind); break;
    default: tool(d, type.gear); break;
    }
}

} // namespace game
