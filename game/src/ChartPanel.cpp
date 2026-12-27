#include "ChartPanel.hpp"

#include "HudText.hpp"
#include "PanelLook.hpp"
#include "Wayfinding.hpp"

#include <engine/world/IslandName.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {
constexpr float kNearest = 700.0f, kWidest = 16000.0f;
constexpr std::array<const char*, static_cast<size_t>(SightKind::Count)> kSightNames{"", "", "ship", "storm", "fog"};

void dotted(ImDrawList& draw, ImVec2 a, ImVec2 b) {
    const float length = std::hypot(b.x - a.x, b.y - a.y);
    const int dots = std::min(static_cast<int>(length / 9.0f), 400);
    for (int i = 1; i < dots; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(dots);
        draw.AddCircleFilled({glm::mix(a.x, b.x, t), glm::mix(a.y, b.y, t)}, 1.8f, fade(kRed, 0.8f));
    }
}
} // namespace

std::optional<ChartPanel::Order> ChartPanel::draw(const GameClient& client) {
    if (!m_open) return std::nullopt;
    const BoatState* ship = shipOnChart(client);
    if (!ship || !client.world() || !atChart(client.predicted(), client.ships())) { // walked away, or swept away
        m_open = false;
        return std::nullopt;
    }
    const SeaChart& chart = client.chart();
    const AdventureState& a = client.adventure();
    const WorldGenerator& world = *client.world();
    const glm::vec2 here{ship->position.x, ship->position.z};
    if (m_fresh) m_middle = here, m_fresh = false;

    std::optional<Order> order;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float size = std::min(0.80f * screen.y, 0.9f * screen.x), foot = 2.3f * ImGui::GetFrameHeight();
    const PanelLook look;
    ImGui::SetNextWindowPos({0.5f * screen.x, 0.5f * screen.y}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({size + 36.0f, size + foot + 28.0f});
    if (ImGui::Begin("Sea chart", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList& draw = *ImGui::GetWindowDrawList();
        const ImVec2 corner = ImGui::GetCursorScreenPos(), end{corner.x + size, corner.y + size};
        ImGui::InvisibleButton("sheet", {size, size}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool over = ImGui::IsItemHovered();
        const ImVec2 mouse = ImGui::GetMousePos(), centre{corner.x + 0.5f * size, corner.y + 0.5f * size};
        float scale = 0.5f * size / m_reach;
        auto place = [&](ImVec2 p) { return m_middle + glm::vec2(p.x - centre.x, p.y - centre.y) / scale; };
        if (const float wheel = ImGui::GetIO().MouseWheel; over && wheel != 0.0f) { // what is under the hand stays there
            const glm::vec2 held = place(mouse);
            m_reach = std::clamp(m_reach * std::pow(0.85f, wheel), kNearest, kWidest);
            scale = 0.5f * size / m_reach;
            m_middle += held - place(mouse);
        }
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 5.0f)) {
            const ImVec2 d = ImGui::GetIO().MouseDelta;
            m_middle -= glm::vec2(d.x, d.y) / scale;
        }
        auto at = [&](glm::vec2 p) { return ImVec2{centre.x + (p.x - m_middle.x) * scale, centre.y + (p.y - m_middle.y) * scale}; };

        paper(draw, corner, end, 4242);
        const float rim = 0.022f * size;
        const ImVec2 lo{corner.x + rim, corner.y + rim}, hi{end.x - rim, end.y - rim};
        draw.PushClipRect(lo, hi, true);
        float grid = 1000.0f;
        while (grid * scale < 70.0f) grid *= 2.0f;
        const glm::vec2 from = place(lo), to = place(hi);
        for (float x = std::ceil(from.x / grid) * grid; x < to.x; x += grid) draw.AddLine({at({x, 0.0f}).x, lo.y}, {at({x, 0.0f}).x, hi.y}, fade(kInk, 0.13f), 1.0f);
        for (float z = std::ceil(from.y / grid) * grid; z < to.y; z += grid) draw.AddLine({lo.x, at({0.0f, z}).y}, {hi.x, at({0.0f, z}).y}, fade(kInk, 0.13f), 1.0f);

        m_islands.draw(draw, client, at, scale, lo, hi, 0.58f);
        // What the crew is out here for
        auto errand = [&](int16_t cellX, int16_t cellZ, const char* what, float line) {
            if (const auto i = world.islandInCell(cellX, cellZ)) hudText(draw, {at(i->center).x, at(i->center).y - i->radius * scale - 9.0f - 14.0f * line}, kRed, what, 0.55f, 0.5f, false);
        };
        for (const Hunt& h : a.hunts) errand(h.cellX, h.cellZ, "treasure", 0.0f);
        for (const Delivery& d : a.deliveries) errand(d.cellX, d.cellZ, "delivery", 1.0f);
        for (const Sighting& s : a.sightings)
            if (const char* name = kSightNames[static_cast<size_t>(s.kind)]; *name && s.until > a.time) {
                draw.AddCircle(at(s.position), 9.0f, fade(kInk, 0.7f), 0, 1.6f);
                hudText(draw, {at(s.position).x, at(s.position).y + 18.0f}, fade(kInk, 0.8f), name, 0.55f, 0.5f, false);
            }

        // Which of the marks is under the hand, or which island
        std::optional<size_t> touched;
        for (size_t i = 0; i < chart.course.size(); ++i)
            if (const ImVec2 p = at(chart.course[i]); over && std::hypot(p.x - mouse.x, p.y - mouse.y) < 13.0f) touched = i;
        const glm::vec2 hand = place(mouse);
        const Island* island = nullptr;
        if (over)
            for (const Island& i : m_islands.shown)
                if (glm::length(i.center - hand) < std::max(1.05f * i.radius, 9.0f / scale)) island = &i;
        const glm::vec2 goal = !island ? hand : island->village ? island->square : island->center;

        // The course
        const ImVec2 bow = at(here);
        ImVec2 last = bow;
        glm::vec2 before = here;
        float way = 0.0f;
        for (size_t i = 0; i < chart.course.size(); ++i) {
            const ImVec2 p = at(chart.course[i]);
            dotted(draw, last, p);
            const float leg = glm::length(chart.course[i] - before);
            way += leg;
            if (std::hypot(p.x - last.x, p.y - last.y) > 110.0f) hudText(draw, {0.5f * (p.x + last.x), 0.5f * (p.y + last.y) - 11.0f}, fade(kRed, 0.9f), distanceText(leg), 0.52f, 0.5f, false);
            last = p, before = chart.course[i];
        }
        for (size_t i = 0; i < chart.course.size(); ++i) {
            const ImVec2 p = at(chart.course[i]);
            draw.AddCircleFilled({p.x + 1.5f, p.y + 2.5f}, 9.0f, shade(0, 0, 0, 70));
            draw.AddCircleFilled(p, 9.0f, touched == i ? shade(214, 70, 44, 255) : kRed);
            draw.AddCircle(p, 9.0f, kInk, 0, 1.4f);
            hudText(draw, p, shade(250, 236, 205, 255), std::to_string(i + 1), 0.55f, 0.5f, false);
        }
        shipMark(draw, bow, ship->heading(), 1.3f);
        const bool room = chart.course.size() < kMaxCourse;
        if (over && !touched && room && !ImGui::IsMouseDragging(ImGuiMouseButton_Left, 5.0f)) {
            draw.AddCircle(at(goal), 9.0f, fade(kRed, 0.7f), 0, 1.6f);
            const glm::vec2 d = goal - before;
            const std::string label = std::format("{} {}", distanceText(glm::length(d)), compassPoint(bearing(d)));
            hudText(draw, {mouse.x + 18.0f, mouse.y - 14.0f}, kInk, label, 0.6f, mouse.x > centre.x + 0.3f * size ? 1.15f : 0.0f, false);
        }
        draw.PopClipRect();

        // North, and how far is far
        hudText(draw, {end.x - 2.2f * rim, corner.y + 3.4f * rim}, kInk, "N", 0.95f, 0.5f, false);
        draw.AddTriangleFilled({end.x - 2.2f * rim - 6.0f, corner.y + 2.5f * rim}, {end.x - 2.2f * rim + 6.0f, corner.y + 2.5f * rim}, {end.x - 2.2f * rim, corner.y + 1.4f * rim}, kRed);
        const ImVec2 rule{corner.x + 2.0f * rim, end.y - 2.0f * rim};
        draw.AddLine(rule, {rule.x + grid * scale, rule.y}, kInk, 2.0f);
        for (const float e : {0.0f, grid * scale}) draw.AddLine({rule.x + e, rule.y - 5.0f}, {rule.x + e, rule.y + 5.0f}, kInk, 2.0f);
        hudText(draw, {rule.x + 0.5f * grid * scale, rule.y - 12.0f}, kInk, distanceText(grid), 0.62f, 0.5f, false);

        if (over && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && room && !touched) {
            const ImVec2 dragged = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 5.0f);
            if (ImGui::IsItemDeactivated() && dragged.x == 0.0f && dragged.y == 0.0f) order = Order{orderFor(ocean::Order::AddMark, 0), goal};
        }
        if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && touched) order = Order{orderFor(ocean::Order::RemoveMark, static_cast<uint8_t>(*touched)), {}};

        // Below the sheet
        const auto been = std::ranges::count(chart.islands, Known::Visited, &ChartedIsland::known);
        ImGui::Spacing();
        ImGui::BeginDisabled(chart.course.empty());
        if (ImGui::Button("Rub out the course")) order = Order{orderFor(ocean::Order::ClearCourse, 0), {}};
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Find the ship")) m_middle = here;
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        const std::string known = std::format("{} island{} known, been to {}", chart.islands.size(), chart.islands.size() == 1 ? "" : "s", been);
        ImGui::TextUnformatted((chart.course.empty() ? known : std::format("{}.  The course is {}", known, distanceText(way))).c_str());
        ImGui::TextDisabled("Click  add a mark     Right click  rub one out     Drag  move     Wheel  closer or further     F  done");
    }
    ImGui::End();
    return order;
}

} // namespace game
