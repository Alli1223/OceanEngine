#include "engine/ui/Ui.hpp"

#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace ocean::ui {

namespace {

constexpr float kStill = 5.0f; // a mouse that moved less than this has not dragged anything

bool continues(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }
size_t before(const std::string& s, size_t i) {
    while (i > 0 && continues(s[--i])) {}
    return i;
}
size_t after(const std::string& s, size_t i) {
    if (i < s.size()) ++i;
    while (i < s.size() && continues(s[i])) ++i;
    return i;
}

} // namespace

void Ui::beginFrame(const UiInput& input) {
    m_input = input;
    m_time += static_cast<double>(input.dt);
    ++m_frame;
    canvas.begin(input.screen, input.scale);
    m_pressed = input.down && !m_wasDown && input.mouse;
    m_released = !input.down && m_wasDown;
    m_rightPressed = input.rightDown && !m_wasRightDown && input.mouse;
    m_wasRightDown = input.rightDown;
    m_wasDown = input.down;
    m_claimed = false;
    m_activate = m_focusMoved = false;
    m_shown = std::exchange(m_items, {});
    m_scopes.clear();
    m_scroll = 0;

    const auto shown = [&](Id id) { return std::ranges::find(m_shown, id, &Item::id) != m_shown.end(); };
    if (m_editing && !shown(m_editing) && !m_selectAll) m_editing = 0;
    if (m_focus && !shown(m_focus) && !m_selectAll) m_focus = 0;
    if (m_held && !shown(m_held)) m_held = 0;

    m_moved = glm::vec2(0.0f);
    if (const glm::vec2 at = input.mouse.value_or(m_lastMouse); at != m_lastMouse) {
        if (input.mouse) m_byKeyboard = false;
        if (m_held) m_travelled = std::max(m_travelled, glm::length(at - m_pressedAt));
        m_moved = at - m_lastMouse;
        m_lastMouse = at;
    }
    if (m_pressed) {
        m_pressedAt = *input.mouse;
        m_travelled = 0.0f;
        m_byKeyboard = false;
        m_editing = 0; // unless it is a text that was clicked
    }
    for (const KeyEvent& k : input.keys) {
        switch (k.key) {
        case GLFW_KEY_TAB: stepFocus(k.mods & GLFW_MOD_SHIFT ? -1 : 1); break;
        case GLFW_KEY_UP: moveFocus({0.0f, -1.0f}); break;
        case GLFW_KEY_DOWN: moveFocus({0.0f, 1.0f}); break;
        case GLFW_KEY_LEFT:
            if (!m_editing && !m_sliding) moveFocus({-1.0f, 0.0f});
            break;
        case GLFW_KEY_RIGHT:
            if (!m_editing && !m_sliding) moveFocus({1.0f, 0.0f});
            break;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
        case GLFW_KEY_SPACE:
            if (!m_editing && !k.repeat && m_focus && m_byKeyboard) m_activate = true;
            break;
        default: break;
        }
    }
    m_sliding = false;
}

void Ui::endFrame() {
    m_selectAll = false;
    m_wantsMouse = m_claimed;
    if (!m_input.down) m_held = 0;
    std::erase_if(m_eased, [&](const auto& e) { return e.second.frame + 2 < m_frame; });
}

bool Ui::keyPressed(int key) const {
    return std::ranges::any_of(m_input.keys, [&](const KeyEvent& k) { return k.key == key && !k.repeat; });
}

Id Ui::id(std::string_view name) const {
    Id h = 14695981039346656037ull ^ (m_scopes.empty() ? 0 : m_scopes.back());
    for (const char c : name) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    return h ? h : 1;
}

bool Ui::pointedAt(const Rect& where) const { return m_input.mouse && where.contains(*m_input.mouse) && canvas.clip().contains(*m_input.mouse); }

void Ui::stepFocus(int by) {
    std::vector<Id> all;
    for (const Item& i : m_shown)
        if (i.focusable) all.push_back(i.id);
    if (all.empty()) return;
    const auto n = static_cast<std::ptrdiff_t>(all.size());
    const auto it = std::ranges::find(all, m_focus);
    const std::ptrdiff_t at = it == all.end() ? (by > 0 ? -1 : n) : it - all.begin();
    m_focus = all[static_cast<size_t>((at + by + n) % n)];
    m_editing = 0;
    m_byKeyboard = m_focusMoved = true;
}

void Ui::moveFocus(glm::vec2 direction) {
    const auto it = std::ranges::find(m_shown, m_focus, &Item::id);
    if (it == m_shown.end()) return stepFocus(direction.x + direction.y > 0.0f ? 1 : -1);
    const Rect from = it->where;
    const Item* best = nullptr;
    float least = std::numeric_limits<float>::max();
    for (const Item& i : m_shown) {
        if (i.id == m_focus || !i.focusable) continue;
        const glm::vec2 way = i.where.centre() - from.centre();
        const float ahead = glm::dot(way, direction);
        if (ahead < 1.0f) continue;
        // To the side only what is not in line at all counts
        const bool vertical = direction.y != 0.0f;
        const float gap = vertical ? std::max({i.where.lo.x - from.hi.x, from.lo.x - i.where.hi.x, 0.0f}) : std::max({i.where.lo.y - from.hi.y, from.lo.y - i.where.hi.y, 0.0f});
        const float off = std::abs(vertical ? way.x : way.y);
        const float cost = ahead + 6.0f * gap + 0.1f * off;
        if (cost < least) least = cost, best = &i;
    }
    if (!best) return;
    m_focus = best->id;
    m_editing = 0;
    m_byKeyboard = m_focusMoved = true;
}

float Ui::ease(Id id, float target, float rate) {
    const auto [it, fresh] = m_eased.try_emplace(id, Eased{target, m_frame});
    Eased& e = it->second;
    e.frame = m_frame;
    if (!fresh) e.value = target + (e.value - target) * std::exp(-rate * m_input.dt);
    if (std::abs(e.value - target) < 1e-3f) e.value = target;
    return e.value;
}

Ui::Response Ui::button(Id id, const Rect& where, bool enabled) {
    claimMouse();
    Response r;
    const bool over = pointedAt(where);
    if (enabled) {
        m_items.push_back({id, where, m_scroll, true});
        if (over && m_pressed) m_held = m_focus = id;
        r.held = m_held == id && m_input.down;
        r.hovered = over && !m_byKeyboard && (m_held == 0 || m_held == id); // a mouse left lying does not count while keys are used
        if (r.hovered && !m_editing) m_focus = id;                           // where the keys go on from
        r.focused = m_focus == id && m_byKeyboard;
        r.clicked = (m_released && m_held == id && over) || (r.focused && m_activate);
        if (r.clicked && m_activate) m_activate = false;
        if (r.focused && m_focusMoved && m_scroll) { // into view
            const Rect& view = canvas.clip();
            float& scroll = m_scrolls[m_scroll];
            if (where.lo.y < view.lo.y) scroll -= view.lo.y - where.lo.y + 6.0f;
            if (where.hi.y > view.hi.y) scroll += where.hi.y - view.hi.y + 6.0f;
        }
    }
    r.glow = ease(id, r.hovered || r.focused ? 1.0f : 0.0f, 16.0f);
    return r;
}

bool Ui::slide(Id id, const Rect& track, float& value, float step, Response& r) {
    const float old = value;
    r = button(id, track);
    if (r.held && m_input.mouse) value = std::clamp((m_input.mouse->x - track.lo.x) / track.width(), 0.0f, 1.0f);
    if (r.hovered && m_input.wheel != 0.0f && !m_scroll) value = std::clamp(value + step * m_input.wheel, 0.0f, 1.0f);
    m_sliding |= r.focused;
    if (r.focused)
        for (const KeyEvent& k : m_input.keys)
            if (k.key == GLFW_KEY_LEFT || k.key == GLFW_KEY_RIGHT) value = std::clamp(value + (k.key == GLFW_KEY_LEFT ? -step : step), 0.0f, 1.0f);
    return value != old;
}

Ui::Dragged Ui::drag(Id id, const Rect& where) {
    claimMouse();
    m_items.push_back({id, where, 0, false});
    Dragged d;
    d.hovered = pointedAt(where) && (m_held == 0 || m_held == id);
    if (d.hovered && m_pressed) m_held = id;
    d.dragging = m_held == id && m_input.down && m_travelled >= kStill;
    if (d.dragging) d.moved = m_moved;
    d.clicked = m_held == id && m_released && m_travelled < kStill && d.hovered;
    return d;
}

float Ui::beginScroll(Id id, const Rect& view, float contentHeight, Rect* bar) {
    claimMouse();
    float& scroll = m_scrolls[id];
    const float most = std::max(contentHeight - view.height(), 0.0f);
    if (pointedAt(view)) scroll -= 60.0f * m_input.wheel;
    if (most > 0.0f && bar) {
        const Id handle = id ^ 0x5cull;
        if (const bool over = pointedAt(*bar); over && m_pressed) m_held = handle;
        m_items.push_back({handle, *bar, 0, false});
        const float length = std::max(bar->height() * view.height() / contentHeight, 26.0f);
        if (m_held == handle && m_input.mouse) scroll = (m_input.mouse->y - bar->lo.y - 0.5f * length) / (bar->height() - length) * most;
    }
    scroll = std::clamp(scroll, 0.0f, most);
    if (bar) {
        const float length = std::max(bar->height() * std::min(view.height() / std::max(contentHeight, 1.0f), 1.0f), 26.0f);
        const float at = most > 0.0f ? scroll / most * (bar->height() - length) : 0.0f;
        *bar = most > 0.0f ? Rect{{bar->lo.x, bar->lo.y + at}, {bar->hi.x, bar->lo.y + at + length}} : Rect{bar->lo, bar->lo};
    }
    canvas.pushClip(view);
    m_scroll = id;
    return std::round(scroll);
}

void Ui::endScroll() {
    canvas.popClip();
    m_scroll = 0;
}

Ui::Editing Ui::edit(Id id, const Rect& where, std::string& text, size_t room, const TextStyle& style) {
    Editing e;
    const bool wasEditing = m_editing == id && !m_selectAll;
    e.response = button(id, where);
    const auto widthTo = [&](size_t i) { return canvas.measure(std::string_view(text).substr(0, i), style).x; };
    float& scroll = m_scrolls[id];
    const auto indexAt = [&](float x) { // the gap between two letters that is closest
        size_t best = 0;
        for (size_t i = 0; i <= text.size(); i = i < text.size() ? after(text, i) : i + 1)
            if (std::abs(widthTo(i) - x) < std::abs(widthTo(best) - x)) best = i;
        return best;
    };
    m_cursor = m_editing == id ? std::min(m_cursor, text.size()) : m_cursor;
    m_anchor = m_editing == id ? std::min(m_anchor, text.size()) : m_anchor;

    if (e.response.held && m_input.mouse) {
        const size_t at = indexAt(m_input.mouse->x - where.lo.x + scroll);
        if (m_pressed) {
            m_editing = id;
            m_cursor = m_anchor = at;
            if (m_lastClicked == id && m_time - m_lastClick < 0.35) m_anchor = 0, m_cursor = text.size(), m_travelled = -1e6f; // twice: all of it
            m_lastClicked = id;
            m_lastClick = m_time;
        } else if (m_travelled > kStill) {
            m_cursor = at;
        }
    }
    if (e.response.focused && m_focusMoved) m_editing = id, m_selectAll = true;
    if (m_editing == id && m_selectAll) m_anchor = 0, m_cursor = text.size(), m_selectAll = false;

    if (m_editing == id && wasEditing) {
        const auto erase = [&] {
            const size_t a = std::min(m_cursor, m_anchor), b = std::max(m_cursor, m_anchor);
            text.erase(a, b - a);
            m_cursor = m_anchor = a;
            e.changed |= a != b;
            return a != b;
        };
        const auto insert = [&](char32_t c) {
            if (c < 0x20 || c == 0x7F) return;
            std::string bytes;
            appendUtf8(bytes, c);
            if (text.size() + bytes.size() > room) return;
            text.insert(m_cursor, bytes);
            m_cursor = m_anchor = m_cursor + bytes.size();
            e.changed = true;
        };
        for (const KeyEvent& k : m_input.keys) {
            const bool shift = k.mods & GLFW_MOD_SHIFT, control = k.mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER);
            const auto go = [&](size_t to) {
                m_cursor = to;
                if (!shift) m_anchor = to;
            };
            const size_t lo = std::min(m_cursor, m_anchor), hi = std::max(m_cursor, m_anchor);
            switch (k.key) {
            case GLFW_KEY_LEFT: go(control ? 0 : lo != hi && !shift ? lo : before(text, m_cursor)); break;
            case GLFW_KEY_RIGHT: go(control ? text.size() : lo != hi && !shift ? hi : after(text, m_cursor)); break;
            case GLFW_KEY_HOME: go(0); break;
            case GLFW_KEY_END: go(text.size()); break;
            case GLFW_KEY_BACKSPACE:
                if (lo == hi) m_anchor = control ? 0 : before(text, m_cursor);
                erase();
                break;
            case GLFW_KEY_DELETE:
                if (lo == hi) m_anchor = control ? text.size() : after(text, m_cursor);
                erase();
                break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER: e.submitted = !k.repeat; break;
            case GLFW_KEY_A:
                if (control) m_anchor = 0, m_cursor = text.size();
                break;
            case GLFW_KEY_C:
            case GLFW_KEY_X:
                if (control && lo != hi && writeClipboard) {
                    writeClipboard(text.substr(lo, hi - lo));
                    if (k.key == GLFW_KEY_X) erase();
                }
                break;
            case GLFW_KEY_V:
                if (control && readClipboard) {
                    const std::string pasted = readClipboard();
                    erase();
                    for (std::string_view rest = pasted; !rest.empty();) insert(takeCharacter(rest));
                }
                break;
            default: break;
            }
        }
        if (!m_input.typed.empty()) erase();
        for (const char32_t c : m_input.typed) insert(c);
    }

    e.active = m_editing == id;
    if (e.active) {
        e.cursor = m_cursor;
        e.from = std::min(m_cursor, m_anchor), e.to = std::max(m_cursor, m_anchor);
        const float x = widthTo(m_cursor), all = widthTo(text.size());
        scroll = std::clamp(scroll, x - where.width() + 4.0f, x);
        scroll = std::clamp(scroll, 0.0f, std::max(all - where.width() + 4.0f, 0.0f));
    } else scroll = 0.0f;
    e.scroll = scroll;
    return e;
}

} // namespace ocean::ui
