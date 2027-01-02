#pragma once

#include "engine/ui/Canvas.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ocean::ui {

// A key that was pressed, or is being repeated. Keys and modifiers use GLFW codes.
struct KeyEvent {
    int key = 0, mods = 0;
    bool repeat = false;
};

// What the player did since last frame, in canvas units.
struct UiInput {
    glm::vec2 screen{1600.0f, 900.0f};
    float scale = 1.0f, dt = 0.0f;
    std::optional<glm::vec2> mouse; // none: it belongs to somebody else
    bool down = false, rightDown = false; // buttons
    float wheel = 0.0f;
    std::vector<KeyEvent> keys;
    std::u32string typed;
};

using Id = uint64_t;

// The game's own interface, drawn anew every frame: widgets are function calls
// that return what happened to them. This class knows what is pointed at, held
// and focused; how things look is up to the game (see game/src/Widgets.hpp).
class Ui : NonMovable {
public:
    explicit Ui(FontAtlas& fonts) : canvas(fonts) {}
    Canvas canvas;

    void beginFrame(const UiInput& input);
    void endFrame();

    glm::vec2 screen() const { return m_input.screen; }
    float dt() const { return m_input.dt; }
    double time() const { return m_time; }
    bool keyPressed(int key) const; // not repeats

    // Whether the game should leave these alone. Follows from the last frame drawn.
    bool wantsMouse() const { return m_wantsMouse; }
    bool wantsKeyboard() const { return m_editing != 0; }
    void claimMouse() { m_claimed = true; } // for anything that can be clicked, once per frame

    // Names only have to be unique within their scope.
    Id id(std::string_view name) const;
    class Scope {
    public:
        Scope(Ui& ui, std::string_view name) : m_ui(ui) { ui.m_scopes.push_back(ui.id(name)); }
        Scope(Ui& ui, size_t number) : Scope(ui, std::to_string(number)) {}
        ~Scope() { m_ui.m_scopes.pop_back(); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        Ui& m_ui;
    };

    struct Response {
        bool hovered = false, held = false, clicked = false;
        bool focused = false; // chosen with the keyboard
        float glow = 0.0f;    // 0..1, follows hovered/focused smoothly
    };
    Response button(Id id, const Rect& where, bool enabled = true);

    // Moves `value` (0..1) to where the handle is dragged, or with the arrow keys by `step`. True if it changed.
    bool slide(Id id, const Rect& track, float& value, float step, Response& response);

    struct Editing {
        Response response;
        bool active = false, submitted = false, changed = false;
        size_t cursor = 0, from = 0, to = 0; // bytes; from..to is selected
        float scroll = 0.0f;                 // how far the text is moved to the left
    };
    // One line of text in `where`, which starts at its left edge. At most `room` bytes.
    Editing edit(Id id, const Rect& where, std::string& text, size_t room, const TextStyle& style);
    void focusText(Id id) { m_focus = m_editing = id, m_selectAll = true; }

    // A part of a panel that can be longer than it is tall. Returns how far to move its contents up.
    float beginScroll(Id id, const Rect& view, float contentHeight, Rect* bar = nullptr);
    void endScroll();

    // A number that follows its target, `rate` per second; starts there
    float ease(Id id, float target, float rate);

    // Something to push around.
    struct Dragged {
        bool hovered = false, dragging = false;
        glm::vec2 moved{0.0f};  // this frame
        bool clicked = false;   // let go without having moved
    };
    Dragged drag(Id id, const Rect& where);
    bool rightClicked() const { return m_rightPressed; }
    std::optional<glm::vec2> mouse() const { return m_input.mouse; }
    bool mouseDown() const { return m_input.down; }
    float wheel() const { return m_input.wheel; }

private:
    struct Item {
        Id id = 0;
        Rect where;
        Id scroll = 0;
        bool focusable = true;
    };
    struct Eased {
        float value = 0.0f;
        uint64_t frame = 0;
    };
    void moveFocus(glm::vec2 direction);
    void stepFocus(int by);
    bool pointedAt(const Rect& where) const;

    UiInput m_input;
    double m_time = 0.0;
    uint64_t m_frame = 0;
    bool m_wasDown = false, m_pressed = false, m_released = false, m_wasRightDown = false, m_rightPressed = false;
    bool m_claimed = false, m_wantsMouse = false;
    bool m_byKeyboard = false;                  // the focus is shown
    bool m_focusMoved = false;
    bool m_sliding = false;                     // the focus is on a slider, which takes left and right
    Id m_held = 0, m_focus = 0, m_editing = 0;
    bool m_activate = false;                    // Enter or Space on the focused one
    glm::vec2 m_pressedAt{0.0f}, m_lastMouse{-1.0f}, m_moved{0.0f};
    float m_travelled = 0.0f;                   // by the mouse since the press
    double m_lastClick = -1.0;
    Id m_lastClicked = 0;

    size_t m_cursor = 0, m_anchor = 0;          // of the text being edited
    bool m_selectAll = false;
    std::vector<Id> m_scopes;
    std::vector<Item> m_items, m_shown;         // this frame's, and the last one's
    std::unordered_map<Id, Eased> m_eased;
    std::unordered_map<Id, float> m_scrolls;
    Id m_scroll = 0;

public:
    // The system's clipboard; without it, copy and paste do nothing.
    std::string (*readClipboard)() = nullptr;
    void (*writeClipboard)(const std::string&) = nullptr;
};

} // namespace ocean::ui
