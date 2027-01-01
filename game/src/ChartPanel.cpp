#include "ChartPanel.hpp"

#include "HudText.hpp"
#include "Wayfinding.hpp"

#include <engine/homestead/Homestead.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/Scatter.hpp>
#include <engine/world/WorldColliders.hpp>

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
constexpr std::array<const char*, static_cast<size_t>(SightKind::Count)> kSightNames{"", "", "ship", "storm", "fog", "whales", "wreck"};

void dotted(Canvas& draw, glm::vec2 a, glm::vec2 b) {
    const float length = std::hypot(b.x - a.x, b.y - a.y);
    const int dots = std::min(static_cast<int>(length / 9.0f), 400);
    for (int i = 1; i < dots; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(dots);
        draw.circle({glm::mix(a.x, b.x, t), glm::mix(a.y, b.y, t)}, 1.8f, fade(kRed, 0.8f));
    }
}
} // namespace

std::optional<ChartPanel::Order> ChartPanel::draw(Ui& ui, const GameClient& client) {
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
    const Ui::Scope scope(ui, "chart");
    const glm::vec2 screen = ui.screen();
    const float size = std::min(screen.y - 190.0f, screen.x - 100.0f), foot = 98.0f, frame = 17.0f;
    const Rect whole = Rect::around(0.5f * screen, glm::vec2(size, size + foot) + 2.0f * frame);
    Canvas& draw = ui.canvas;
    panel(ui, whole, {}, 21.0f);
    const glm::vec2 corner = whole.lo + frame, end = corner + size, centre = corner + 0.5f * size;
    {
        const Ui::Dragged hold = ui.drag(ui.id("sheet"), {corner, end});
        const bool over = hold.hovered;
        const glm::vec2 mouse = ui.mouse().value_or(centre);
        float scale = 0.5f * size / m_reach;
        auto place = [&](glm::vec2 p) { return m_middle + (p - centre) / scale; };
        if (const float wheel = ui.wheel(); over && wheel != 0.0f) { // what is under the hand stays there
            const glm::vec2 held = place(mouse);
            m_reach = std::clamp(m_reach * std::pow(0.85f, wheel), kNearest, kWidest);
            scale = 0.5f * size / m_reach;
            m_middle += held - place(mouse);
        }
        m_middle -= hold.moved / scale;
        auto at = [&](glm::vec2 p) { return centre + (p - m_middle) * scale; };

        const float rim = 0.022f * size;
        const glm::vec2 lo{corner.x + rim, corner.y + rim}, hi{end.x - rim, end.y - rim};
        draw.pushClip({lo, hi});
        float grid = 1000.0f;
        while (grid * scale < 70.0f) grid *= 2.0f;
        const glm::vec2 from = place(lo), to = place(hi);
        for (float x = std::ceil(from.x / grid) * grid; x < to.x; x += grid) draw.line({at({x, 0.0f}).x, lo.y}, {at({x, 0.0f}).x, hi.y}, fade(kInk, 0.13f), 1.0f);
        for (float z = std::ceil(from.y / grid) * grid; z < to.y; z += grid) draw.line({lo.x, at({0.0f, z}).y}, {hi.x, at({0.0f, z}).y}, fade(kInk, 0.13f), 1.0f);

        m_islands.draw(draw, client, at, scale, lo, hi, 0.78f);
        // What the crew is out here for
        auto errand = [&](int16_t cellX, int16_t cellZ, const char* what, float line) {
            if (const auto i = world.islandInCell(cellX, cellZ)) hudText(draw, {at(i->center).x, at(i->center).y - i->radius * scale - 9.0f - 14.0f * line}, kRed, what, 0.74f, 0.5f, false);
        };
        const double hours = client.simulation()->clock.hoursAt(a.time);
        for (const Hunt& h : a.hunts) errand(h.cellX, h.cellZ, "treasure", 0.0f);
        for (const Delivery& d : a.deliveries) errand(d.cellX, d.cellZ, "delivery", 1.0f);
        for (const Standing& s : a.standings)
            if (s.festival != kNoFestival && hours < 24.0 * s.festival + static_cast<double>(kFestivalUntil)) errand(s.cellX, s.cellZ, "festival", 2.0f);
        for (const Sighting& s : a.sightings)
            if (const char* name = kSightNames[static_cast<size_t>(s.kind)]; *name && s.until > a.time) {
                draw.ring(at(s.position), 9.0f, fade(kInk, 0.7f), 1.6f);
                hudText(draw, {at(s.position).x, at(s.position).y + 18.0f}, fade(kInk, 0.8f), name, 0.74f, 0.5f, false);
            }

        // Which of the marks is under the hand, which port, or which island
        std::optional<size_t> touched;
        for (size_t i = 0; i < chart.course.size(); ++i)
            if (const glm::vec2 p = at(chart.course[i].at); over && std::hypot(p.x - mouse.x, p.y - mouse.y) < 13.0f) touched = i;
        struct Port {
            const Island* island;
            glm::vec2 place;
        };
        std::vector<Port> ports;
        for (const Island& i : m_islands.shown) {
            const bool own = homesteadAt(client.homesteads(), i.cellX, i.cellZ);
            if (!i.village && !own) continue;
            const auto layout = !client.colliders() ? nullptr : own ? client.colliders()->layoutSoon(i) : client.colliders()->layoutIfReady(i);
            if (const auto place = portOf(i, layout.get())) ports.push_back({&i, *place});
        }
        const Port* port = nullptr;
        const auto badge = [&](const Port& p) { // along the shore from it: the town is behind, and ships lie in front
            const glm::vec2 out = p.place - p.island->center;
            return at(p.place) + (6.0f * out + 27.0f * glm::vec2(-out.y, out.x)) / std::max(glm::length(out), 1.0f);
        };
        float closest = 16.0f;
        for (const Port& p : ports)
            if (const glm::vec2 b = badge(p); over && glm::length(b - mouse) < closest) closest = glm::length(b - mouse), port = &p;
        const glm::vec2 hand = place(mouse);
        const Island* island = nullptr;
        if (over && !port)
            for (const Island& i : m_islands.shown)
                if (glm::length(i.center - hand) < std::max(1.05f * i.radius, 9.0f / scale)) island = &i;
        // A speck is meant as a whole. On a larger island it counts on which side the mark is
        const bool speck = island && island->radius * scale < 16.0f;
        const glm::vec2 goal = port ? port->place : speck ? island->center : hand;
        for (const Port& p : ports) {
            const glm::vec2 b = badge(p);
            const bool held = &p == port && !touched;
            draw.circle({b.x + 1.0f, b.y + 1.5f}, held ? 13.0f : 10.0f, Color(0, 0, 0, 60));
            draw.circle(b, held ? 13.0f : 10.0f, held ? Color(255, 226, 150, 255) : Color(236, 214, 166, 255));
            draw.ring(b, held ? 13.0f : 10.0f, held ? kRed : kInk, 1.4f);
            mark(draw, MapMark::Anchor, b, held ? 8.5f : 6.5f);
        }

        // The course
        const glm::vec2 bow = at(here);
        glm::vec2 last = bow;
        glm::vec2 before = here;
        float way = 0.0f;
        for (size_t i = 0; i < chart.course.size(); ++i) {
            const glm::vec2 p = at(chart.course[i].at);
            dotted(draw, last, p);
            const float leg = glm::length(chart.course[i].at - before);
            way += leg;
            if (std::hypot(p.x - last.x, p.y - last.y) > 110.0f) hudText(draw, {0.5f * (p.x + last.x), 0.5f * (p.y + last.y) - 11.0f}, fade(kRed, 0.9f), distanceText(leg), 0.72f, 0.5f, false);
            last = p, before = chart.course[i].at;
        }
        for (size_t i = 0; i < chart.course.size(); ++i) {
            const glm::vec2 p = at(chart.course[i].at);
            draw.circle({p.x + 1.5f, p.y + 2.5f}, 9.0f, Color(0, 0, 0, 70));
            draw.circle(p, 9.0f, touched == i ? Color(214, 70, 44, 255) : kRed);
            draw.ring(p, 9.0f, kInk, 1.4f);
            hudText(draw, p, Color(250, 236, 205, 255), std::to_string(i + 1), 0.74f, 0.5f, false);
            if (chart.course[i].port) { // to go alongside there
                draw.circle({p.x + 10.0f, p.y - 10.0f}, 7.5f, Color(236, 214, 166, 255));
                draw.ring({p.x + 10.0f, p.y - 10.0f}, 7.5f, kInk, 1.2f);
                mark(draw, MapMark::Anchor, {p.x + 10.0f, p.y - 10.0f}, 5.0f);
            }
        }
        shipMark(draw, bow, ship->heading(), 1.3f);
        const bool room = chart.course.size() < kMaxCourse;
        if (over && !touched && room && !hold.dragging) {
            draw.ring(at(goal), 9.0f, fade(kRed, 0.7f), 1.6f);
            const glm::vec2 d = goal - before;
            const std::string label = std::format("{}{} {}", port ? "Dock at " + islandName(world, *port->island) + ", " : "", distanceText(glm::length(d)), compassPoint(bearing(d)));
            hudText(draw, {mouse.x + 18.0f, mouse.y - 14.0f}, kInk, label, 0.82f, mouse.x > centre.x + 0.3f * size ? 1.15f : 0.0f, false);
        }
        draw.popClip();

        // North, and how far is far
        hudText(draw, {end.x - 2.2f * rim, corner.y + 3.4f * rim}, kInk, "N", 0.95f, 0.5f, false);
        draw.triangle({end.x - 2.2f * rim - 6.0f, corner.y + 2.5f * rim}, {end.x - 2.2f * rim + 6.0f, corner.y + 2.5f * rim}, {end.x - 2.2f * rim, corner.y + 1.4f * rim}, kRed);
        const glm::vec2 rule{corner.x + 2.0f * rim, end.y - 2.0f * rim};
        draw.line(rule, {rule.x + grid * scale, rule.y}, kInk, 2.0f);
        for (const float e : {0.0f, grid * scale}) draw.line({rule.x + e, rule.y - 5.0f}, {rule.x + e, rule.y + 5.0f}, kInk, 2.0f);
        hudText(draw, {rule.x + 0.5f * grid * scale, rule.y - 12.0f}, kInk, distanceText(grid), 0.75f, 0.5f, false);

        if (hold.clicked && room && !touched) order = Order{orderFor(port ? ocean::Order::AddPort : ocean::Order::AddMark, 0), goal};
        if (over && ui.rightClicked() && touched) order = Order{orderFor(ocean::Order::RemoveMark, static_cast<uint8_t>(*touched)), {}};

        // Below the sheet
        const auto been = std::ranges::count(chart.islands, Known::Visited, &ChartedIsland::known);
        Rect below{{corner.x + 16.0f, end.y + 4.0f}, {end.x - 16.0f, whole.hi.y - frame - 6.0f}};
        game::rule(draw, below.lo.x, below.hi.x, below.lo.y);
        const Rect keys = below.cutBottom(40.0f);
        below.cutTop(8.0f);
        if (smallButton(ui, "clear", below.cutLeft(186.0f), "Rub out the course", !chart.course.empty())) order = Order{orderFor(ocean::Order::ClearCourse, 0), {}};
        below.cutLeft(10.0f);
        if (smallButton(ui, "find", below.cutLeft(134.0f), "Find the ship")) m_middle = here;
        const std::string known = std::format("{} island{} known, been to {}", chart.islands.size(), chart.islands.size() == 1 ? "" : "s", been);
        draw.text({below.hi.x, below.centre().y}, chart.course.empty() ? (ports.empty() ? known : "Click an anchor to dock in that port") : std::format("The course is {}", distanceText(way)), {.size = 18.0f, .color = kInk, .align = 1.0f});
        prompt(ui, keys.centre(), "Click  add a mark     Right click  rub one out     Drag  move     Wheel  closer or further     F  done", {.size = std::min(16.0f, 0.021f * size), .color = kInk, .backed = false});
    }
    return order;
}

} // namespace game
