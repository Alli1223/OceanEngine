#include "engine/ui/Canvas.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ocean::ui {

namespace {

float cross(glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; }
glm::vec2 turned(glm::vec2 v, float c, float s) { return {c * v.x - s * v.y, s * v.x + c * v.y}; }

glm::vec2 normalOf(glm::vec2 a, glm::vec2 b) {
    const glm::vec2 d = b - a;
    const float l = glm::length(d);
    return l > 1e-6f ? glm::vec2(d.y, -d.x) / l : glm::vec2(0.0f);
}

// Where two edges meet: the way to move the corner so that both edges move by 1.
glm::vec2 mitre(glm::vec2 n0, glm::vec2 n1) {
    const glm::vec2 m = 0.5f * (n0 + n1);
    const float l2 = glm::dot(m, m);
    return l2 > 1e-6f ? m * std::min(1.0f / l2, 3.0f) : n1;
}

} // namespace

void Canvas::begin(glm::vec2 screen, float scale) {
    m_screen = screen;
    m_scale = scale;
    m_vertices.clear();
    m_indices.clear();
    m_commands.clear();
    m_shapes.assign(1, Shape{}); // number 0: plain colour
    m_clips.assign(1, area());
}

uint32_t Canvas::vertex(glm::vec2 p, Color color, glm::vec2 uv, uint32_t shape) {
    m_vertices.push_back({p, uv, color.packed(), shape});
    return static_cast<uint32_t>(m_vertices.size() - 1);
}

void Canvas::index(std::initializer_list<uint32_t> all) {
    const Rect& c = clip();
    if (m_commands.empty() || m_commands.back().clip.lo != c.lo || m_commands.back().clip.hi != c.hi) m_commands.push_back({c, static_cast<uint32_t>(m_indices.size()), 0});
    m_indices.insert(m_indices.end(), all);
    m_commands.back().indexCount += static_cast<uint32_t>(all.size());
}

void Canvas::pushClip(const Rect& c) { m_clips.push_back(c.clipped(clip())); }
void Canvas::popClip() {
    if (m_clips.size() > 1) m_clips.pop_back();
}

void Canvas::quad(glm::vec2 centre, glm::vec2 half, float angle, uint32_t shape) {
    const float c = std::cos(angle), s = std::sin(angle);
    const auto corner = [&](float x, float y) {
        const glm::vec2 local{x * half.x, y * half.y};
        return vertex(centre + (angle == 0.0f ? local : turned(local, c, s)), {}, local, shape);
    };
    const uint32_t a = corner(-1, -1), b = corner(1, -1), d = corner(1, 1), e = corner(-1, 1);
    index({a, b, d, a, d, e});
}

void Canvas::surface(const Rect& where, const Surface& look) {
    const glm::vec2 half = 0.5f * where.size();
    if (half.x <= 0.0f || half.y <= 0.0f || look.alpha <= 0.0f) return;
    m_shapes.push_back({half, std::min(look.radius, std::min(half.x, half.y)), look.border, fade(look.fill, look.alpha).packed(),
                        fade(look.lower.a ? look.lower : look.fill, look.alpha).packed(), fade(look.edge, look.alpha).packed(), look.material, look.soft, look.seed, look.glow, look.plank});
    const float margin = 1.0f / m_scale + (look.material == Material::Shadow ? look.soft : 0.0f);
    quad(where.centre(), half + margin, look.angle, static_cast<uint32_t>(m_shapes.size() - 1));
}

void Canvas::box(const Rect& where, Color fill, float radius, float border, Color edge) { surface(where, {.fill = fill, .radius = radius, .border = border, .edge = edge}); }

void Canvas::shadow(const Rect& where, float radius, float blur, float strength, glm::vec2 offset) {
    surface(where.moved(offset), {.material = Material::Shadow, .fill = {0, 0, 0, 255}, .radius = radius, .soft = blur, .alpha = strength});
}

void Canvas::rect(glm::vec2 lo, glm::vec2 hi, Color color) {
    const uint32_t a = vertex(lo, color), b = vertex({hi.x, lo.y}, color), c = vertex(hi, color), d = vertex({lo.x, hi.y}, color);
    index({a, b, c, a, c, d});
}

void Canvas::line(glm::vec2 a, glm::vec2 b, Color color, float width) {
    const float pixel = 1.0f / m_scale, thick = std::max(width, pixel);
    const glm::vec2 d = b - a;
    surface(Rect::around(0.5f * (a + b), {std::max(glm::length(d), thick), thick}), {.fill = fade(color, width / thick), .angle = std::atan2(d.y, d.x)});
}

void Canvas::rope(glm::vec2 a, glm::vec2 b, float width, Color color) {
    const glm::vec2 d = b - a;
    surface(Rect::around(0.5f * (a + b), {glm::length(d), width}), {.material = Material::Rope, .fill = color, .angle = std::atan2(d.y, d.x)});
}

void Canvas::circle(glm::vec2 centre, float radius, Color color) { box(Rect::around(centre, glm::vec2(2.0f * radius)), color, radius); }

void Canvas::ring(glm::vec2 centre, float radius, Color color, float width) { // width to both sides of the radius
    const float outer = radius + 0.5f * width, pixel = 1.0f / m_scale, thick = std::max(width, pixel);
    box(Rect::around(centre, glm::vec2(2.0f * outer)), {color.r, color.g, color.b, 0}, outer, thick, fade(color, width / thick));
}

void Canvas::triangle(glm::vec2 a, glm::vec2 b, glm::vec2 c, Color color) {
    const std::array<glm::vec2, 3> points{a, b, c};
    polygon(points, color);
}

void Canvas::polygon(std::span<const glm::vec2> points, Color color) {
    const size_t n = points.size();
    if (n < 3 || color.a == 0) return;
    float area = 0.0f;
    for (size_t i = 0; i < n; ++i) area += cross(points[i], points[(i + 1) % n]);
    if (area == 0.0f) return;
    const float side = area > 0.0f ? 1.0f : -1.0f; // which way is out

    // The inside, and a soft edge one pixel wide around it
    const float half = 0.5f / m_scale;
    const auto base = static_cast<uint32_t>(m_vertices.size());
    for (size_t i = 0; i < n; ++i) {
        const glm::vec2 out = side * half * mitre(normalOf(points[(i + n - 1) % n], points[i]), normalOf(points[i], points[(i + 1) % n]));
        vertex(points[i] - out, color);
        vertex(points[i] + out, fade(color, 0.0f));
    }
    for (size_t i = 0; i < n; ++i) {
        const uint32_t a = base + 2 * static_cast<uint32_t>(i), b = base + 2 * static_cast<uint32_t>((i + 1) % n);
        index({a, a + 1, b + 1, a, b + 1, b});
    }
    // Cut off one ear after the other
    std::vector<size_t> left(n);
    std::iota(left.begin(), left.end(), size_t{0});
    const auto isEar = [&](size_t k) {
        const size_t m = left.size();
        const glm::vec2 a = points[left[(k + m - 1) % m]], b = points[left[k]], c = points[left[(k + 1) % m]];
        if (side * cross(b - a, c - b) <= 0.0f) return false;
        return std::ranges::none_of(left, [&](size_t i) {
            const glm::vec2 p = points[i];
            if (p == a || p == b || p == c) return false;
            return side * cross(b - a, p - a) >= 0.0f && side * cross(c - b, p - b) >= 0.0f && side * cross(a - c, p - c) >= 0.0f;
        });
    };
    size_t at = 0, tried = 0;
    while (left.size() > 3) {
        const size_t m = left.size();
        at %= m;
        if (!isEar(at) && tried++ < m) { // nothing left that is one: an outline that crosses itself. Cut anyway.
            ++at;
            continue;
        }
        tried = 0;
        const auto v = [&](size_t k) { return base + 2 * static_cast<uint32_t>(left[k % m]); };
        index({v(at + m - 1), v(at), v(at + 1)});
        left.erase(left.begin() + static_cast<std::ptrdiff_t>(at));
    }
    index({base + 2 * static_cast<uint32_t>(left[0]), base + 2 * static_cast<uint32_t>(left[1]), base + 2 * static_cast<uint32_t>(left[2])});
}

void Canvas::polyline(std::span<const glm::vec2> points, Color color, float width, bool closed) {
    const size_t n = points.size();
    if (n < 2) return;
    const float pixel = 1.0f / m_scale, thick = std::max(width, pixel);
    color = fade(color, width / thick);
    const float inner = 0.5f * (thick - pixel), outer = 0.5f * (thick + pixel);
    const auto base = static_cast<uint32_t>(m_vertices.size());
    for (size_t i = 0; i < n; ++i) {
        const bool first = i == 0 && !closed, last = i + 1 == n && !closed;
        const glm::vec2 before = first ? glm::vec2(0.0f) : normalOf(points[(i + n - 1) % n], points[i]), after = last ? before : normalOf(points[i], points[(i + 1) % n]);
        const glm::vec2 out = mitre(first ? after : before, after);
        vertex(points[i] - outer * out, fade(color, 0.0f));
        vertex(points[i] - inner * out, color);
        vertex(points[i] + inner * out, color);
        vertex(points[i] + outer * out, fade(color, 0.0f));
    }
    for (size_t i = 0; i + (closed ? 0 : 1) < n; ++i) {
        const uint32_t a = base + 4 * static_cast<uint32_t>(i), b = base + 4 * static_cast<uint32_t>((i + 1) % n);
        for (uint32_t k = 0; k < 3; ++k) index({a + k, a + k + 1, b + k + 1, a + k, b + k + 1, b + k});
    }
}

void Canvas::textLines(glm::vec2 at, std::span<const std::string_view> lines, const TextStyle& style, uint32_t shape, float size) {
    const float c = std::cos(style.angle), s = std::sin(style.angle);
    float baseline = m_fonts.ascent(style.face) * size - 0.5f * lineHeight(style);
    for (std::string_view line : lines) {
        float x = -style.align * m_fonts.measure(style.face, size, line).x;
        const FontAtlas::Glyph* last = nullptr;
        while (!line.empty()) {
            const FontAtlas::Glyph& g = m_fonts.glyph(style.face, takeCharacter(line), size * m_scale);
            if (last) x += m_fonts.kerning(style.face, *last, g) * size;
            if (g.uvHi.x > g.uvLo.x) {
                const glm::vec2 lo = glm::vec2(x, baseline) + g.lo * size, hi = glm::vec2(x, baseline) + g.hi * size;
                const auto corner = [&](glm::vec2 p, glm::vec2 uv) { return vertex(at + (style.angle == 0.0f ? p : turned(p, c, s)), {}, uv, shape); };
                const uint32_t a = corner(lo, g.uvLo), b = corner({hi.x, lo.y}, {g.uvHi.x, g.uvLo.y}), d = corner(hi, g.uvHi), e = corner({lo.x, hi.y}, {g.uvLo.x, g.uvHi.y});
                index({a, b, d, a, d, e});
            }
            x += g.advance * size;
            last = &g;
        }
        baseline += lineHeight(style);
    }
}

void Canvas::text(glm::vec2 at, std::string_view text, const TextStyle& style) {
    if (text.empty() || style.color.a == 0) return;
    const auto lines = m_fonts.lines(style.face, style.size, text, style.wrap);
    // Lines start on whole pixels, so that small letters come out evenly
    if (style.angle == 0.0f) at.y = std::round(at.y * m_scale) / m_scale;
    const float reach = m_fonts.glyph(style.face, U'o', style.size * m_scale).reach * style.size;
    const auto shape = [&](Color fill, Color edge, float outline, float soft) {
        m_shapes.push_back({.radius = reach, .border = std::min(outline, 0.9f * reach), .fill = fill.packed(), .edge = edge.packed(), .material = Material::Text, .soft = soft});
        return static_cast<uint32_t>(m_shapes.size() - 1);
    };
    if (style.shadow > 0.0f) {
        const float off = std::max(0.06f * style.size, 1.0f);
        const Color dark = fade({0, 0, 0, style.color.a}, style.shadow);
        textLines(at + glm::vec2(0.5f * off, off), lines, style, shape(dark, dark, style.outline + 0.03f * style.size, 0.07f * style.size), style.size);
    }
    textLines(at, lines, style, shape(style.color, fade(style.outlineColor, static_cast<float>(style.color.a) / 255.0f), style.outline, 0.0f), style.size);
}

} // namespace ocean::ui
