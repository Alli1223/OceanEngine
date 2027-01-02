#include "DockView.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <format>

namespace game {

using namespace ocean;

namespace {
constexpr std::array<Color, 3> kSizes{Color{126, 226, 200}, Color{255, 214, 122}, Color{255, 158, 112}};
constexpr Color kGone{240, 96, 76};
Color colourOf(BerthSize s) { return kSizes[static_cast<size_t>(s)]; }

// From above, the bow at +y; half widths and half lengths of a hull
constexpr std::array<glm::vec2, 15> kHull{{{0.0f, 1.0f}, {0.34f, 0.84f}, {0.66f, 0.62f}, {0.88f, 0.36f}, {1.0f, 0.05f}, {1.0f, -0.5f}, {0.9f, -0.82f}, {0.68f, -1.0f},
                                           {-0.68f, -1.0f}, {-0.9f, -0.82f}, {-1.0f, -0.5f}, {-1.0f, 0.05f}, {-0.88f, 0.36f}, {-0.66f, 0.62f}, {-0.34f, 0.84f}}};
constexpr float kAfloat = 0.15f; // metres above calm water

uint16_t exampleOf(BerthSize s) { return static_cast<uint16_t>(std::ranges::find(boatTypes(), berthClass(s).example, &BoatType::id) - boatTypes().begin()); }

void hull(Canvas& draw, glm::vec2 at, glm::vec2 half, Color color) { // lying on its side, for the tally
    std::array<glm::vec2, kHull.size()> line;
    for (size_t i = 0; i < line.size(); ++i) line[i] = at + glm::vec2(kHull[i].y * half.x, kHull[i].x * half.y);
    draw.polygon(line, fade(color, 0.45f));
    draw.polyline(line, color, 1.8f, true);
}
} // namespace

void DockView::update(const Homestead& now, const Homestead& then, const Depths& height, const Depths& after) {
    m_age = 0;
    const std::vector<Moorage> before = moorages(berthsAt(now, pierRuns(now, height), height)), planned = moorages(berthsAt(then, pierRuns(then, after), after));
    const auto in = [](const std::vector<Moorage>& all, const Moorage& m) {
        return std::ranges::any_of(all, [&](const Moorage& o) { return o.size == m.size && glm::length(o.middle - m.middle) < 1.0f; });
    };
    m_marks.clear();
    for (const Moorage& m : planned) m_marks.push_back({m, in(before, m) ? Change::None : Change::New});
    for (const Moorage& m : before) // only if nothing else takes its place
        if (!in(planned, m) && std::ranges::none_of(planned, [&](const Moorage& o) { return glm::dot(o.berth.out, m.berth.out) > 0.9f && glm::length(o.middle - m.middle) < 30.0f; })) m_marks.push_back({m, Change::Gone});
    m_now = countSizes(before), m_then = countSizes(planned);
}

void DockView::marks(Ui& ui, const FlyCamera& camera) const {
    Canvas& draw = ui.canvas;
    const glm::vec2 size = ui.screen();
    const glm::mat4 all = camera.projection(size.x / size.y) * camera.view();
    const auto onto = [&](glm::vec4 c) { return glm::vec2((c.x / c.w * 0.5f + 0.5f) * size.x, (c.y / c.w * 0.5f + 0.5f) * size.y); };
    struct Label {
        glm::vec2 at;
        float wide;
        const Mark* mark;
    };
    std::vector<Label> labels;
    for (const Mark& m : m_marks) {
        const BoatModel& ship = boatModel(exampleOf(m.place.size));
        const glm::vec2 sea = m.place.berth.sea, side = m.place.berth.out;
        const auto at = [&](glm::vec2 p) { // of the hull: 1 = its edge
            const glm::vec2 w = m.place.middle + side * (p.x * ship.halfBeam) + sea * (p.y * ship.halfLength);
            return all * glm::vec4(w.x, kAfloat, w.y, 1.0f);
        };
        // What lies behind the eye is cut off
        std::vector<glm::vec2> line;
        float left = 1e9f, right = -1e9f;
        for (size_t i = 0; i < kHull.size(); ++i) {
            const glm::vec4 a = at(kHull[i]), b = at(kHull[(i + 1) % kHull.size()]);
            constexpr float kNear = 0.5f;
            if (a.w > kNear) line.push_back(onto(a));
            if ((a.w > kNear) != (b.w > kNear)) line.push_back(onto(glm::mix(a, b, (kNear - a.w) / (b.w - a.w))));
        }
        if (line.size() < 3) continue;
        for (const glm::vec2 p : line) left = std::min(left, p.x), right = std::max(right, p.x);
        const Color color = m.change == Change::Gone ? kGone : colourOf(m.place.size);
        if (m.change != Change::Gone) draw.polygon(line, fade(color, m.change == Change::New ? 0.34f : 0.2f));
        draw.polyline(line, fade(kIron, 0.5f), 5.0f, true);
        draw.polyline(line, color, m.change == Change::New ? 3.4f : 2.4f, true);
        if (const glm::vec4 middle = at({0.0f, 0.0f}); middle.w > 1.0f) labels.push_back({onto(middle), glm::length(onto(middle) - line.front()) + 0.5f * (right - left), &m});
    }
    for (const Label& l : labels) { // above all of them
        const Mark& m = *l.mark;
        const BerthClass& c = berthClass(m.place.size);
        const Color color = m.change == Change::Gone ? kGone : colourOf(m.place.size);
        if (l.wide < 60.0f) { // far away
            draw.circle(l.at, 6.5f, kIron), draw.circle(l.at, 5.0f, color);
            continue;
        }
        const std::string name = m.change == Change::Gone ? std::format("{}: lost", c.name) : m.change == Change::New ? std::format("+ {}", c.name) : std::string(c.name);
        const std::string more = m.place.alone > m.place.size ? std::format("{}, or a large one if those beside it are empty", c.ships) : std::string(c.ships);
        const bool close = l.wide > 150.0f;
        const TextStyle big{.size = 19.0f, .color = color, .align = 0.5f}, little{.size = 15.0f, .color = kCream, .align = 0.5f};
        const float wide = std::max(draw.measure(name, big).x, close ? draw.measure(more, little).x : 0.0f) + 24.0f, high = close ? 46.0f : 28.0f;
        const Rect tag = Rect::around(l.at, {wide, high});
        draw.box(tag, {22, 13, 7, 205}, 8.0f, 1.5f, fade(color, 0.85f));
        draw.text({l.at.x, close ? l.at.y - 9.0f : l.at.y}, name, big);
        if (close) draw.text({l.at.x, l.at.y + 11.0f}, more, little);
    }
}

std::string DockView::summary(std::span<const Moorage> all) {
    const auto n = countSizes(all);
    std::string kinds;
    for (size_t i = n.size(); i-- > 0;)
        if (n[i]) kinds += std::format("{}{} {}", kinds.empty() ? "" : ", ", n[i], i == 0 ? "small" : i == 1 ? "medium" : "large");
    return all.empty() ? "No room for ships yet" : std::format("{} {} at once: {}", all.size(), all.size() == 1 ? "ship" : "ships", kinds);
}

Rect DockView::tally(Ui& ui, glm::vec2 rightTop) const {
    Canvas& draw = ui.canvas;
    const int total = m_then[0] + m_then[1] + m_then[2];
    const Rect card{{rightTop.x - 292.0f, rightTop.y}, {rightTop.x, rightTop.y + (total ? 172.0f : 208.0f)}};
    draw.shadow(card, 10.0f, 14.0f, 0.45f);
    draw.surface(card, {.material = Material::Wood, .fill = kDarkWood, .radius = 10.0f, .border = 1.8f, .edge = kIron, .seed = 7.0f});
    Rect r = card.inset(14.0f, 10.0f);
    const Rect head = r.cutTop(30.0f);
    draw.text({head.lo.x, head.centre().y}, "Ships at the same time", {.size = 20.0f, .color = kCream, .shadow = 0.7f});
    draw.text({head.hi.x, head.centre().y}, std::to_string(total), {.size = 26.0f, .color = total ? kGold : kSoft, .align = 1.0f, .shadow = 0.7f});
    draw.line({r.lo.x, r.lo.y + 1.0f}, {r.hi.x, r.lo.y + 1.0f}, fade(kCream, 0.25f), 1.4f);
    r.cutTop(7.0f);
    for (size_t i = 0; i < m_then.size(); ++i) {
        const auto size = static_cast<BerthSize>(i);
        const BerthClass& c = berthClass(size);
        const Rect row = r.cutTop(36.0f);
        const int count = m_then[i], more = count - m_now[i];
        const Color color = count ? colourOf(size) : fade(kSoft, 0.55f);
        hull(draw, {row.lo.x + 24.0f, row.centre().y}, glm::vec2(13.0f, 4.5f) + static_cast<float>(i) * glm::vec2(5.0f, 1.2f), color);
        draw.text({row.lo.x + 56.0f, row.centre().y - 8.0f}, std::format("{}, up to {:.0f} m", c.name, static_cast<double>(c.longest)), {.size = 17.5f, .color = count ? kCream : kSoft});
        draw.text({row.lo.x + 56.0f, row.centre().y + 9.0f}, c.ships, {.size = 14.5f, .color = kSoft});
        draw.text({row.hi.x, row.centre().y}, std::to_string(count), {.size = 22.0f, .color = color, .align = 1.0f, .shadow = 0.6f});
        if (more) draw.text({row.hi.x - 22.0f, row.centre().y}, std::format("{:+}", more), {.size = 16.0f, .color = more > 0 ? kSizes[0] : kGone, .align = 1.0f});
    }
    if (!total) draw.text({r.lo.x, r.lo.y + 12.0f}, "Draw a pier out to sea: 4 sections over 2 m of water for a sloop, 6 over 5 m for a galleon.", {.size = 15.0f, .color = kCream, .wrap = r.width()});
    return card;
}

} // namespace game
