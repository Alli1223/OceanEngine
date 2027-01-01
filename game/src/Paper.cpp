#include "Paper.hpp"

#include "HudText.hpp"
#include "Wayfinding.hpp"

#include <engine/world/IslandName.hpp>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <span>

namespace game {

using namespace ocean;

void paper(Canvas& draw, glm::vec2 lo, glm::vec2 hi, uint32_t seed) { sheet(draw, {lo, hi}, 0.37f * static_cast<float>(seed % 211), 0.010f * std::max(hi.x - lo.x, hi.y - lo.y)); }

void cross(Canvas& draw, glm::vec2 p, float r, float thick) {
    draw.line({p.x - r, p.y - 0.85f * r}, {p.x + r, p.y + 0.9f * r}, kRed, thick);
    draw.line({p.x + 0.95f * r, p.y - r}, {p.x - 0.9f * r, p.y + 0.95f * r}, kRed, thick);
}

void mark(Canvas& draw, MapMark kind, glm::vec2 p, float s) {
    using M = MapMark;
    const Color soft = fade(kInk, 0.72f), fill = Color(214, 182, 126, 255);
    const auto outline = [&](std::initializer_list<glm::vec2> points, Color color, float width) { draw.polyline(std::span(points.begin(), points.size()), color, width, true); };
    switch (kind) {
    case M::Tree:
        draw.triangle({p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}, Color(104, 108, 60, 150));
        outline({{p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}}, soft, 1.0f);
        break;
    case M::Palm:
        draw.line({p.x, p.y}, {p.x + 0.2f * s, p.y - s}, soft, 1.4f);
        for (const float a : {-2.7f, -2.0f, -1.2f, -0.5f, 0.1f}) draw.line({p.x + 0.2f * s, p.y - s}, {p.x + (0.2f + 0.6f * std::cos(a)) * s, p.y - s + 0.55f * s * std::sin(a)}, Color(92, 96, 50, 210), 1.5f);
        break;
    case M::House: {
        const std::array<glm::vec2, 5> wall{glm::vec2{p.x - 0.6f * s, p.y}, {p.x - 0.6f * s, p.y - 0.6f * s}, {p.x, p.y - 1.2f * s}, {p.x + 0.6f * s, p.y - 0.6f * s}, {p.x + 0.6f * s, p.y}};
        draw.polygon(wall, fill);
        draw.polyline(wall, kInk, 1.4f, true);
        break;
    }
    case M::Lighthouse:
{
            const std::array<glm::vec2, 4> tower{glm::vec2(p.x - 0.35f * s, p.y), {p.x + 0.35f * s, p.y}, {p.x + 0.2f * s, p.y - 1.7f * s}, {p.x - 0.2f * s, p.y - 1.7f * s}};
            draw.polygon(tower, fill);
            draw.polyline(tower, kInk, 1.4f, true);
        }
        draw.circle({p.x, p.y - 2.0f * s}, 0.28f * s, kInk);
        for (const float side : {-1.0f, 1.0f}) draw.line({p.x + side * 0.5f * s, p.y - 2.0f * s}, {p.x + side * 1.2f * s, p.y - 2.25f * s}, soft, 1.2f);
        break;
    case M::Stones:
        for (const float x : {-0.8f, 0.0f, 0.8f}) draw.box({{p.x + (x - 0.2f) * s, p.y - (x == 0.0f ? 1.2f : 0.85f) * s}, {p.x + (x + 0.2f) * s, p.y}}, kInk, 2.0f);
        break;
    case M::Statue:
        draw.box({{p.x - 0.35f * s, p.y - 1.4f * s}, {p.x + 0.35f * s, p.y}}, kInk, 5.0f);
        draw.circle({p.x - 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        draw.circle({p.x + 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        break;
    case M::Anchor: {
        const float w = std::max(0.17f * s, 1.5f);
        draw.ring({p.x, p.y - 0.72f * s}, 0.2f * s, kInk, w);
        draw.line({p.x, p.y - 0.52f * s}, {p.x, p.y + 0.8f * s}, kInk, w);
        draw.line({p.x - 0.42f * s, p.y - 0.28f * s}, {p.x + 0.42f * s, p.y - 0.28f * s}, kInk, w);
        glm::vec2 last{p.x - 0.72f * s, p.y + 0.2f * s};
        for (int i = 1; i <= 10; ++i) {
            const float a = 3.0f - 2.86f * static_cast<float>(i) / 10.0f;
            const glm::vec2 next{p.x + 0.72f * s * std::cos(a), p.y + 0.12f * s + 0.68f * s * std::sin(a)};
            draw.line(last, next, kInk, w);
            last = next;
        }
        for (const float side : {-1.0f, 1.0f}) draw.triangle({p.x + side * 0.95f * s, p.y + 0.3f * s}, {p.x + side * 0.48f * s, p.y + 0.22f * s}, {p.x + side * 0.76f * s, p.y - 0.14f * s}, kInk);
        break;
    }
    case M::Camp: outline({{p.x - 0.7f * s, p.y}, {p.x + 0.7f * s, p.y}, {p.x, p.y - s}}, kInk, 1.6f); break;
    }
}


void shipMark(Canvas& draw, glm::vec2 p, float heading, float s) {
    const float a = bearing({std::sin(heading), std::cos(heading)});
    const glm::vec2 f{std::sin(a), -std::cos(a)}, r{-f.y, f.x};
    auto q = [&](float fwd, float side) { return glm::vec2{p.x + (f.x * fwd + r.x * side) * s, p.y + (f.y * fwd + r.y * side) * s}; };
    const std::array<glm::vec2, 5> hull{q(11, 0), q(3, 4.5f), q(-8, 3.5f), q(-8, -3.5f), q(3, -4.5f)};
    draw.polygon(hull, Color(54, 84, 104, 255));
    draw.polyline(hull, kInk, 1.4f, true);
}

const BoatState* shipOnChart(const GameClient& client) {
    return client.self().boat ? findBoat(client.boats(), client.self().boat) : client.boats().empty() ? nullptr : &client.boats().front();
}

void ChartIslands::draw(Canvas& draw, const GameClient& client, const std::function<glm::vec2(glm::vec2)>& at, float scale, glm::vec2 lo, glm::vec2 hi, float text) {
    const WorldGenerator& world = *client.world();
    if (m_world != &world || m_seed != client.config().world.seed) m_coasts.clear(), m_world = &world, m_seed = client.config().world.seed;
    shown.clear();
    for (const ChartedIsland& c : client.chart().islands) {
        const auto found = world.islandInCell(c.cellX, c.cellZ);
        if (!found) continue;
        const Island& i = *found;
        const glm::vec2 centre = at(i.center);
        const float round = 1.7f * i.radius * scale;
        if (centre.x + round < lo.x || centre.x - round > hi.x || centre.y + round < lo.y || centre.y - round > hi.y) continue;
        shown.push_back(i);
        Coast& coast = m_coasts[i.id()];
        if (coast.name.empty()) coast.name = islandName(world, i);
        const bool named = i.radius * scale > 5.0f;
        if (c.known == Known::Heard) { // hearsay: roughly here
            const float r = std::max(i.radius * scale, 5.0f);
            const int dashes = std::clamp(static_cast<int>(r * 0.5f), 7, 40);
            for (int k = 0; k < dashes; ++k) {
                const float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(dashes), b = a + 0.55f * glm::two_pi<float>() / static_cast<float>(dashes);
                draw.line({centre.x + r * std::cos(a), centre.y + r * std::sin(a)}, {centre.x + r * std::cos(b), centre.y + r * std::sin(b)}, fade(kInk, 0.6f), 1.4f);
            }
            hudText(draw, centre, fade(kInk, 0.6f), "?", std::clamp(r / 22.0f, 0.55f, 1.3f), 0.5f, false);
            if (named) hudText(draw, {centre.x, centre.y + r + 11.0f}, fade(kInk, 0.65f), coast.name, text, 0.5f, false);
            continue;
        }
        if (coast.shape.empty()) {
            const std::vector<float> shore = coastline(world, i, 60);
            for (size_t k = 0; k < shore.size(); ++k) {
                const float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(shore.size());
                coast.shape.push_back(shore[k] * glm::vec2(std::cos(a), std::sin(a)));
            }
        }
        std::vector<glm::vec2> shape;
        float south = 0.0f;
        for (const glm::vec2 p : coast.shape) shape.push_back(at(i.center + p)), south = std::max(south, p.y);
        draw.polyline(shape, Color(176, 160, 122, 150), 7.0f, true); // shallows
        draw.polygon(shape, c.known == Known::Visited ? Color(188, 150, 88, 255) : Color(206, 176, 122, 255));
        draw.polyline(shape, kInk, 1.4f, true);
        if (i.village && c.known == Known::Visited) mark(draw, MapMark::House, at(i.square), std::clamp(0.12f * i.radius * scale, 7.5f, 14.0f));
        if (named) hudText(draw, {centre.x, centre.y + south * scale + 13.0f}, fade(kInk, 0.9f), coast.name, text, 0.5f, false);
    }
}

} // namespace game
