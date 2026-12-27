#include "Paper.hpp"

#include "HudText.hpp"
#include "Wayfinding.hpp"

#include <engine/core/Hash.hpp>
#include <engine/world/IslandName.hpp>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace game {

using namespace ocean;

ImU32 shade(int r, int g, int b, int a) {
    auto linear = [](int c) { return static_cast<int>(std::lround(255.0f * std::pow(static_cast<float>(c) / 255.0f, 2.2f))); };
    return IM_COL32(linear(r), linear(g), linear(b), a);
}

ImU32 fade(ImU32 c, float a) { return (c & 0x00FFFFFFu) | (static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT); }

void paper(ImDrawList& draw, ImVec2 lo, ImVec2 hi, uint32_t seed) {
    std::vector<ImVec2> edge;
    Rng rng(seed);
    const float w = hi.x - lo.x, h = hi.y - lo.y, rough = 0.008f * std::max(w, h);
    constexpr int kSteps = 22;
    const std::array<ImVec2, 5> corner{ImVec2{lo.x, lo.y}, {hi.x, lo.y}, {hi.x, hi.y}, {lo.x, hi.y}, {lo.x, lo.y}};
    for (size_t side = 0; side < 4; ++side)
        for (int i = 0; i < kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps, d = rng.range(0.0f, rough) * (rng.chance(0.08f) ? 2.6f : 1.0f);
            ImVec2 p{glm::mix(corner[side].x, corner[side + 1].x, t), glm::mix(corner[side].y, corner[side + 1].y, t)};
            (side % 2 ? p.x : p.y) += side == 0 || side == 3 ? d : -d;
            edge.push_back(p);
        }
    std::vector<ImVec2> shadow = edge;
    for (ImVec2& p : shadow) p.x += 5.0f, p.y += 7.0f;
    const auto n = static_cast<int>(edge.size());
    draw.AddConcavePolyFilled(shadow.data(), n, shade(0, 0, 0, 90));
    draw.AddConcavePolyFilled(edge.data(), n, shade(222, 194, 142, 250));
    for (int i = 0; i < 7; ++i) { // darker towards the edges
        const float in = rough * 2.2f + static_cast<float>(i) * 0.010f * w;
        draw.AddRect({lo.x + in, lo.y + in}, {hi.x - in, hi.y - in}, shade(120, 76, 32, 26 - 3 * i), 6.0f, 0.012f * w);
    }
    for (int i = 0; i < 9; ++i) draw.AddCircleFilled({glm::mix(lo.x, hi.x, rng.range(0.08f, 0.92f)), glm::mix(lo.y, hi.y, rng.range(0.08f, 0.92f))}, w * rng.range(0.01f, 0.06f), shade(150, 100, 48, 12));
    draw.AddPolyline(edge.data(), n, shade(110, 70, 32, 220), 1.6f, ImDrawFlags_Closed);
}

void cross(ImDrawList& draw, ImVec2 p, float r, float thick) {
    draw.AddLine({p.x - r, p.y - 0.85f * r}, {p.x + r, p.y + 0.9f * r}, kRed, thick);
    draw.AddLine({p.x + 0.95f * r, p.y - r}, {p.x - 0.9f * r, p.y + 0.95f * r}, kRed, thick);
}

void mark(ImDrawList& draw, MapMark kind, ImVec2 p, float s) {
    using M = MapMark;
    const ImU32 soft = fade(kInk, 0.72f), fill = shade(214, 182, 126, 255);
    switch (kind) {
    case M::Tree:
        draw.AddTriangleFilled({p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}, shade(104, 108, 60, 150));
        draw.AddTriangle({p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}, soft, 1.0f);
        break;
    case M::Palm:
        draw.AddLine({p.x, p.y}, {p.x + 0.2f * s, p.y - s}, soft, 1.4f);
        for (const float a : {-2.7f, -2.0f, -1.2f, -0.5f, 0.1f}) draw.AddLine({p.x + 0.2f * s, p.y - s}, {p.x + (0.2f + 0.6f * std::cos(a)) * s, p.y - s + 0.55f * s * std::sin(a)}, shade(92, 96, 50, 210), 1.5f);
        break;
    case M::House: {
        const std::array<ImVec2, 5> wall{ImVec2{p.x - 0.6f * s, p.y}, {p.x - 0.6f * s, p.y - 0.6f * s}, {p.x, p.y - 1.2f * s}, {p.x + 0.6f * s, p.y - 0.6f * s}, {p.x + 0.6f * s, p.y}};
        draw.AddConvexPolyFilled(wall.data(), 5, fill);
        draw.AddPolyline(wall.data(), 5, kInk, 1.4f, ImDrawFlags_Closed);
        break;
    }
    case M::Lighthouse:
        draw.AddQuadFilled({p.x - 0.35f * s, p.y}, {p.x + 0.35f * s, p.y}, {p.x + 0.2f * s, p.y - 1.7f * s}, {p.x - 0.2f * s, p.y - 1.7f * s}, fill);
        draw.AddQuad({p.x - 0.35f * s, p.y}, {p.x + 0.35f * s, p.y}, {p.x + 0.2f * s, p.y - 1.7f * s}, {p.x - 0.2f * s, p.y - 1.7f * s}, kInk, 1.4f);
        draw.AddCircleFilled({p.x, p.y - 2.0f * s}, 0.28f * s, kInk);
        for (const float side : {-1.0f, 1.0f}) draw.AddLine({p.x + side * 0.5f * s, p.y - 2.0f * s}, {p.x + side * 1.2f * s, p.y - 2.25f * s}, soft, 1.2f);
        break;
    case M::Stones:
        for (const float x : {-0.8f, 0.0f, 0.8f}) draw.AddRectFilled({p.x + (x - 0.2f) * s, p.y - (x == 0.0f ? 1.2f : 0.85f) * s}, {p.x + (x + 0.2f) * s, p.y}, kInk, 2.0f);
        break;
    case M::Statue:
        draw.AddRectFilled({p.x - 0.35f * s, p.y - 1.4f * s}, {p.x + 0.35f * s, p.y}, kInk, 5.0f);
        draw.AddCircleFilled({p.x - 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        draw.AddCircleFilled({p.x + 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        break;
    case M::Camp: draw.AddTriangle({p.x - 0.7f * s, p.y}, {p.x + 0.7f * s, p.y}, {p.x, p.y - s}, kInk, 1.6f); break;
    }
}


void shipMark(ImDrawList& draw, ImVec2 p, float heading, float s) {
    const float a = bearing({std::sin(heading), std::cos(heading)});
    const glm::vec2 f{std::sin(a), -std::cos(a)}, r{-f.y, f.x};
    auto q = [&](float fwd, float side) { return ImVec2{p.x + (f.x * fwd + r.x * side) * s, p.y + (f.y * fwd + r.y * side) * s}; };
    const std::array<ImVec2, 5> hull{q(11, 0), q(3, 4.5f), q(-8, 3.5f), q(-8, -3.5f), q(3, -4.5f)};
    draw.AddConvexPolyFilled(hull.data(), 5, shade(54, 84, 104, 255));
    draw.AddPolyline(hull.data(), 5, kInk, 1.4f, ImDrawFlags_Closed);
}

const BoatState* shipOnChart(const GameClient& client) {
    return client.self().boat ? findBoat(client.boats(), client.self().boat) : client.boats().empty() ? nullptr : &client.boats().front();
}

void ChartIslands::draw(ImDrawList& draw, const GameClient& client, const std::function<ImVec2(glm::vec2)>& at, float scale, ImVec2 lo, ImVec2 hi, float text) {
    const WorldGenerator& world = *client.world();
    if (m_world != &world || m_seed != client.config().world.seed) m_coasts.clear(), m_world = &world, m_seed = client.config().world.seed;
    shown.clear();
    for (const ChartedIsland& c : client.chart().islands) {
        const auto found = world.islandInCell(c.cellX, c.cellZ);
        if (!found) continue;
        const Island& i = *found;
        const ImVec2 centre = at(i.center);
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
                draw.AddLine({centre.x + r * std::cos(a), centre.y + r * std::sin(a)}, {centre.x + r * std::cos(b), centre.y + r * std::sin(b)}, fade(kInk, 0.6f), 1.4f);
            }
            hudText(draw, centre, fade(kInk, 0.6f), "?", std::clamp(r / 22.0f, 0.55f, 1.3f), 0.5f, false);
            if (named) hudText(draw, {centre.x, centre.y + r + 9.0f}, fade(kInk, 0.65f), coast.name, text, 0.5f, false);
            continue;
        }
        if (coast.shape.empty()) {
            const std::vector<float> shore = coastline(world, i, 60);
            for (size_t k = 0; k < shore.size(); ++k) {
                const float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(shore.size());
                coast.shape.push_back(shore[k] * glm::vec2(std::cos(a), std::sin(a)));
            }
        }
        std::vector<ImVec2> shape;
        float south = 0.0f;
        for (const glm::vec2 p : coast.shape) shape.push_back(at(i.center + p)), south = std::max(south, p.y);
        const auto n = static_cast<int>(shape.size());
        draw.AddPolyline(shape.data(), n, shade(176, 160, 122, 150), 7.0f, ImDrawFlags_Closed); // shallows
        draw.AddConcavePolyFilled(shape.data(), n, c.known == Known::Visited ? shade(188, 150, 88, 255) : shade(206, 176, 122, 255));
        draw.AddPolyline(shape.data(), n, kInk, 1.4f, ImDrawFlags_Closed);
        if (i.village && c.known == Known::Visited) mark(draw, MapMark::House, at(i.square), std::clamp(0.12f * i.radius * scale, 7.5f, 14.0f));
        if (named) hudText(draw, {centre.x, centre.y + south * scale + 11.0f}, fade(kInk, 0.9f), coast.name, text, 0.5f, false);
    }
}

} // namespace game
