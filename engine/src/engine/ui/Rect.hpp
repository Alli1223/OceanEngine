#pragma once

#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace ocean::ui {

struct Rect {
    glm::vec2 lo{0.0f}, hi{0.0f};

    static Rect at(glm::vec2 corner, glm::vec2 size) { return {corner, corner + size}; }
    static Rect around(glm::vec2 centre, glm::vec2 size) { return {centre - 0.5f * size, centre + 0.5f * size}; }
    glm::vec2 size() const { return hi - lo; }
    float width() const { return hi.x - lo.x; }
    float height() const { return hi.y - lo.y; }
    glm::vec2 centre() const { return 0.5f * (lo + hi); }
    bool contains(glm::vec2 p) const { return p.x >= lo.x && p.y >= lo.y && p.x < hi.x && p.y < hi.y; }
    bool overlaps(const Rect& o) const { return lo.x < o.hi.x && o.lo.x < hi.x && lo.y < o.hi.y && o.lo.y < hi.y; }
    Rect inset(float by) const { return {lo + by, hi - by}; }
    Rect inset(float x, float y) const { return {lo + glm::vec2(x, y), hi - glm::vec2(x, y)}; }
    Rect moved(glm::vec2 by) const { return {lo + by, hi + by}; }
    Rect clipped(const Rect& by) const { return {glm::max(lo, by.lo), glm::max(glm::max(lo, by.lo), glm::min(hi, by.hi))}; }

    // Layout: cut a strip off one side and keep the rest.
    Rect cutTop(float h) { const Rect r{lo, {hi.x, lo.y + h}}; lo.y += h; return r; }
    Rect cutBottom(float h) { const Rect r{{lo.x, hi.y - h}, hi}; hi.y -= h; return r; }
    Rect cutLeft(float w) { const Rect r{lo, {lo.x + w, hi.y}}; lo.x += w; return r; }
    Rect cutRight(float w) { const Rect r{{hi.x - w, lo.y}, hi}; hi.x -= w; return r; }
};

} // namespace ocean::ui
