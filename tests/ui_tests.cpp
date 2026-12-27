// The interface without a window: what widgets do with clicks, keys and text.
#include <engine/ui/Ui.hpp>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>

using namespace ocean::ui;

namespace {

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

std::string clipboard;

struct Stage {
    FontAtlas fonts{{std::string(OCEAN_ASSETS) + "/fonts/Overlock-Black.ttf", std::string(OCEAN_ASSETS) + "/fonts/BerkshireSwash-Regular.ttf"}};
    Ui ui{fonts};
    UiInput input;
    std::function<void()> draw;

    Stage() {
        input.dt = 0.02f;
        input.mouse = glm::vec2(-10.0f);
        ui.readClipboard = [] { return clipboard; };
        ui.writeClipboard = [](const std::string& s) { clipboard = s; };
    }
    void frame() {
        ui.beginFrame(input);
        draw();
        ui.endFrame();
        input.keys.clear();
        input.typed.clear();
        input.wheel = 0.0f;
    }
    void mouse(glm::vec2 at, bool down) { input.mouse = at, input.down = down, frame(); }
    void key(int k, int mods = 0) { input.keys = {{k, mods, false}}, frame(); }
    void type(std::u32string text) { input.typed = std::move(text), frame(); }
};

void buttons() {
    Stage s;
    std::array<int, 3> clicks{};
    bool enabled = true;
    std::array<Ui::Response, 3> seen;
    s.draw = [&] {
        for (size_t i = 0; i < 3; ++i) {
            seen[i] = s.ui.button(s.ui.id(std::to_string(i)), Rect::at({100.0f, 100.0f + 50.0f * static_cast<float>(i)}, {200.0f, 40.0f}), i != 1 || enabled);
            clicks[i] += seen[i].clicked;
        }
    };
    s.frame();
    s.mouse({150, 120}, false);
    check(seen[0].hovered && s.ui.wantsMouse(), "a button is pointed at");
    s.mouse({150, 120}, true);
    check(clicks[0] == 0 && seen[0].held, "pressing alone does nothing");
    s.mouse({150, 120}, false);
    s.frame();
    check(clicks[0] == 1, "letting go clicks, once");
    s.mouse({150, 120}, true), s.mouse({150, 170}, true), s.mouse({150, 170}, false);
    check(clicks[0] == 1 && clicks[1] == 0, "sliding off a button calls it off");
    enabled = false;
    s.mouse({150, 170}, true), s.mouse({150, 170}, false);
    check(clicks[1] == 0, "a disabled button does nothing");
    s.mouse({150, 120}, false);
    s.key(GLFW_KEY_DOWN);
    check(seen[2].focused && !seen[0].hovered, "keys go on from where the mouse was, past what is disabled, and only one is lit");
    s.key(GLFW_KEY_ENTER);
    check(clicks[2] == 1, "Enter presses it");
    s.key(GLFW_KEY_TAB);
    check(seen[0].focused, "Tab goes round");
    s.input.mouse.reset();
    s.input.down = true, s.frame(), s.input.down = false, s.frame();
    check(clicks[0] == 1, "without a mouse nothing is clicked");
}

void text() {
    Stage s;
    std::string line;
    Ui::Editing e;
    const TextStyle style{.size = 20.0f};
    s.draw = [&] { e = s.ui.edit(s.ui.id("line"), Rect::at({100, 100}, {200, 40}), line, 12, style); };
    s.frame();
    s.type(U"no");
    check(line.empty() && !s.ui.wantsKeyboard(), "nothing is typed before it is chosen");
    s.mouse({150, 120}, true), s.mouse({150, 120}, false);
    check(e.active && s.ui.wantsKeyboard(), "a click starts writing");
    s.type(U"hal\u00e9o");
    check(line == "hal\u00e9o", "letters, also beyond ASCII");
    s.key(GLFW_KEY_LEFT), s.key(GLFW_KEY_BACKSPACE);
    check(line == "halo", "a letter of two bytes goes as one");
    s.key(GLFW_KEY_A, GLFW_MOD_CONTROL), s.key(GLFW_KEY_C, GLFW_MOD_CONTROL), s.key(GLFW_KEY_END);
    clipboard += "\n1234567890";
    s.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
    check(line == "halohalo1234", "pasted without line breaks, and only as much as there is room for");
    s.key(GLFW_KEY_HOME), s.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT), s.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
    check(e.from == 0 && e.to == 2, "Shift selects");
    s.type(U"J");
    check(line == "Jlohalo1234", "typing replaces what is selected");
    s.key(GLFW_KEY_ENTER);
    check(e.submitted, "Enter is done");
    s.mouse({600, 600}, true), s.mouse({600, 600}, false);
    s.type(U"x");
    check(line == "Jlohalo1234" && !s.ui.wantsKeyboard(), "a click elsewhere ends it");
}

void sliding() {
    Stage s;
    float value = 0.5f, up = 0.0f;
    bool changed = false;
    Ui::Response r;
    s.draw = [&] { changed = s.ui.slide(s.ui.id("s"), Rect::at({100, 100}, {200, 20}), value, 0.1f, r); };
    s.frame();
    check(!changed && value == 0.5f, "left alone, a slider does not move");
    s.mouse({250, 110}, true);
    check(std::abs(value - 0.75f) < 0.01f, "it goes to where it is pressed");
    s.mouse({900, 500}, true);
    check(value == 1.0f, "and follows the mouse, no further than its end");
    s.mouse({900, 500}, false), s.mouse({100, 500}, false);
    check(value == 1.0f, "until it is let go");
    s.key(GLFW_KEY_TAB), s.key(GLFW_KEY_LEFT);
    check(std::abs(value - 0.9f) < 0.01f, "arrow keys");

    Stage list;
    int clicked = -1;
    list.draw = [&] {
        up = list.ui.beginScroll(list.ui.id("list"), {{0, 0}, {200, 100}}, 400.0f);
        for (int i = 0; i < 10; ++i)
            if (list.ui.button(list.ui.id(std::to_string(i)), Rect::at({0.0f, 40.0f * static_cast<float>(i) - up}, {200, 40})).clicked) clicked = i;
        list.ui.endScroll();
    };
    list.frame();
    list.mouse({50, 150}, true), list.mouse({50, 150}, false);
    check(clicked == -1, "what is scrolled out of sight cannot be clicked");
    list.input.wheel = -100.0f, list.mouse({50, 50}, false);
    check(up == 300.0f, "the wheel scrolls, no further than the end");
    list.input.wheel = 100.0f, list.frame();
    for (int i = 0; i < 6; ++i) list.key(GLFW_KEY_TAB);
    list.frame();
    check(up > 0.0f, "keys bring into sight what they reach");
}

void dragging() {
    Stage s;
    Ui::Dragged d;
    glm::vec2 moved{0.0f};
    int clicks = 0;
    s.draw = [&] { d = s.ui.drag(s.ui.id("map"), {{0, 0}, {500, 500}}), moved += d.moved, clicks += d.clicked; };
    s.frame();
    s.mouse({100, 100}, true), s.mouse({102, 100}, true), s.mouse({102, 100}, false);
    check(clicks == 1 && moved.x == 0.0f, "a hand that shakes still clicks");
    s.mouse({100, 100}, true), s.mouse({150, 120}, true), s.mouse({160, 120}, true), s.mouse({160, 120}, false);
    check(clicks == 1 && moved.x == 60.0f && moved.y == 20.0f, "one that moves drags");
}

// The area covered by the full-strength part of what was drawn
float inkOf(const Canvas& c) {
    float area = 0.0f;
    for (size_t i = 0; i + 2 < c.indices().size(); i += 3) {
        const auto& a = c.vertices()[c.indices()[i]];
        const auto& b = c.vertices()[c.indices()[i + 1]];
        const auto& d = c.vertices()[c.indices()[i + 2]];
        if ((a.color >> 24) + (b.color >> 24) + (d.color >> 24) < 3 * 255) continue;
        const glm::vec2 u = b.position - a.position, v = d.position - a.position;
        area += 0.5f * std::abs(u.x * v.y - u.y * v.x);
    }
    return area;
}

void drawing() {
    Stage s;
    Canvas& c = s.ui.canvas;
    c.begin({1600, 900}, 1.0f);
    const std::array<glm::vec2, 6> corner{glm::vec2(0, 0), {200, 0}, {200, 100}, {100, 100}, {100, 200}, {0, 200}};
    c.polygon(corner, {255, 255, 255});
    check(std::abs(inkOf(c) - 30000.0f) < 450.0f, "a hollow shape is filled exactly");
    std::array<glm::vec2, 6> back = corner;
    std::ranges::reverse(back);
    c.begin({1600, 900}, 1.0f);
    c.polygon(back, {255, 255, 255});
    check(std::abs(inkOf(c) - 30000.0f) < 450.0f, "whichever way round it is given");
    c.begin({1600, 900}, 1.0f);
    const std::array<glm::vec2, 5> knot{glm::vec2(0, 0), {100, 100}, {100, 0}, {0, 60}, {0, 0}};
    c.polygon(knot, {255, 255, 255});
    check(!c.indices().empty(), "one that crosses itself does no harm");

    const auto lines = s.fonts.lines(Face::Text, 20.0f, "one two three four\nfive incomprehensibilities", 90.0f);
    bool fits = true;
    for (const std::string_view line : lines) fits &= s.fonts.measure(Face::Text, 20.0f, line).x <= 90.0f;
    check(fits && lines.size() >= 5, "lines are broken to fit, long words too");
    c.begin({1600, 900}, 1.0f);
    c.text({10, 10}, "broken \xC3 \xFF\xF0\x9F bytes", {});
    check(c.vertices().size() > 0, "damaged text does no harm");
}

} // namespace

int main(int argc, char** argv) {
    const std::map<std::string, void (*)()> tests{{"ui_buttons", buttons}, {"ui_text", text}, {"ui_sliding", sliding}, {"ui_dragging", dragging}, {"ui_drawing", drawing}};
    for (const auto& [name, run] : tests)
        if (argc < 2 || name == argv[1]) run();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
