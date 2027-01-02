#include "Menu.hpp"

#include <engine/audio/Sounds.hpp>
#include <engine/render/WorldRenderer.hpp>

#include <GLFW/glfw3.h>
#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <random>
#include <span>
#include <utility>

namespace game {

namespace {

constexpr double kPatience = 6.0; // seconds before we say that nobody answers

// Boards on ropes, one below the other, moving a little in the wind.
class Signpost {
public:
    Signpost(Ui& ui, size_t boards, bool hasNote) : m_ui(ui) {
        const float all = kSign.y + static_cast<float>(boards) * (kBoard.y + kGap) + (hasNote ? 100.0f : 0.0f);
        m_y = std::max(0.46f * (ui.screen().y - all), 24.0f);
    }
    void sign(const char* title) {
        const glm::vec2 centre{middle(0.0f), m_y + 0.5f * kSign.y};
        const float angle = tilt();
        ropes(-20.0f, centre.y - 0.5f * kSign.y + 8.0f, 0.36f * kSign.x);
        const Rect where = Rect::around(centre, kSign);
        Canvas& draw = m_ui.canvas;
        draw.surface(where.moved({0.0f, 10.0f}), {.material = Material::Shadow, .fill = {0, 0, 0}, .radius = 14.0f, .soft = 26.0f, .alpha = 0.6f, .angle = angle});
        draw.surface(where, {.material = Material::Wood, .fill = kDarkWood, .radius = 14.0f, .border = 2.5f, .edge = kIron, .seed = 2.0f, .angle = angle});
        draw.surface(where.inset(11.0f), {.material = Material::Wood, .fill = kWood, .radius = 8.0f, .border = 2.0f, .edge = {48, 28, 14}, .seed = 4.4f, .glow = 0.28f, .plank = 43.0f, .angle = angle});
        for (const float x : {-1.0f, 1.0f})
            for (const float y : {-1.0f, 1.0f}) nail(draw, centre + glm::vec2(x * (0.5f * kSign.x - 24.0f), y * (0.5f * kSign.y - 24.0f)), 5.0f);
        draw.text(centre - glm::vec2(0.0f, 9.0f), title, {.size = 104.0f, .color = {255, 236, 190}, .face = Face::Title, .align = 0.5f, .outline = 4.0f, .outlineColor = {56, 30, 12}, .shadow = 0.7f, .angle = angle});
        // Waves underneath
        std::array<glm::vec2, 61> wave;
        for (size_t row = 0; row < 2; ++row) {
            const float width = row ? 150.0f : 250.0f;
            for (size_t i = 0; i < wave.size(); ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(wave.size() - 1);
                const float x = (t - 0.5f) * width;
                wave[i] = centre + glm::vec2(x, 47.0f + 9.0f * static_cast<float>(row) + 3.0f * std::sin(0.21f * x + 1.4f * static_cast<float>(m_ui.time()) + 2.0f * static_cast<float>(row)) + angle * x);
            }
            draw.polyline(wave, row ? Color(108, 176, 184, 200) : Color(140, 208, 208), 3.0f);
        }
        m_y += kSign.y;
    }
    bool button(const char* label) {
        const float top = m_y;
        m_y += kGap;
        const Rect where = Rect::around({middle(m_y), m_y + 0.5f * kBoard.y}, kBoard);
        ropes(top - 8.0f, where.lo.y + 6.0f, 0.38f * kBoard.x);
        const bool pressed = boardButton(m_ui, label, where, label, 31.0f, true, tilt());
        m_y += kBoard.y;
        return pressed;
    }
    void note(const std::string& text, bool problem) {
        const TextStyle style{.size = 18.0f, .color = problem ? kRed : kInk, .align = 0.5f, .wrap = 440.0f};
        const glm::vec2 extent = m_ui.canvas.measure(text, style);
        const Rect paper = Rect::at({0.5f * m_ui.screen().x - 0.5f * extent.x - 28.0f, m_y + 24.0f}, extent + glm::vec2(56.0f, 28.0f));
        sheet(m_ui.canvas, paper, 6.0f);
        m_ui.canvas.text({paper.centre().x, paper.lo.y + 14.0f + 0.5f * m_ui.canvas.lineHeight(style)}, text, style);
    }

private:
    static constexpr glm::vec2 kSign{500.0f, 194.0f}, kBoard{350.0f, 60.0f};
    static constexpr float kGap = 20.0f;
    float swing(float y) const { // seconds behind the sign, the lower the later
        const float t = static_cast<float>(std::fmod(m_ui.time(), 3600.0)) - 0.0022f * y;
        return std::sin(0.9f * t) + 0.4f * std::sin(1.7f * t + 1.0f);
    }
    float middle(float y) const { return 0.5f * m_ui.screen().x + (1.0f + 0.005f * y) * swing(y); }
    float tilt() const { return 0.0045f * swing(m_y); }
    void ropes(float from, float to, float out) {
        for (const float side : {-1.0f, 1.0f}) m_ui.canvas.rope({middle(from) + side * out, from}, {middle(to) + side * out, to}, 6.0f, {206, 170, 112});
    }

    Ui& m_ui;
    float m_y;
};

Rect middleOf(const Ui& ui, glm::vec2 size) { return Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 10.0f), glm::min(size, ui.screen() - glm::vec2(40.0f, 70.0f))); }

} // namespace

Menu::Menu() : preferences(Preferences::load()) {
    setName(preferences.name);
    setAddress(preferences.servers.empty() ? kDefaultServer : preferences.servers.front());
}

void Menu::open(Page page) {
    if (page == Page::Settings) m_back = m_page == Page::Closed ? Page::Pause : m_page;
    if (page == Page::Look) {
        m_back = m_page == Page::Closed ? Page::Title : m_page;
        look.open(preferences.look.value_or(ocean::Appearance::random(std::random_device{}())));
    } else look.close();
    if (page == Page::Worlds) {
        m_worlds = savedWorlds(worldsFolder());
        m_sinking.reset();
        m_worldName.clear();
    }
    if (page == Page::Ships) {
        if (m_page != Page::Ships) m_back = m_page;
        m_designs = savedDesigns(designsFolder());
        m_sinking.reset(), m_shipName.reset(), m_shipNote.clear();
        m_asked = false;
    }
    m_page = page;
    m_openFor = 0.0;
    m_appearing = true;
}

void Menu::setAddress(const std::string& address) { m_address = address.substr(0, kMaxAddress); }
void Menu::setName(const std::string& name) { m_name = name.substr(0, ocean::kMaxNameLength); }

Menu::Action Menu::draw(Ui& ui, const Info& info, PlayerSettings& settings) {
    if (!isOpen()) return Action::None;
    ui.claimMouse();
    m_openFor += static_cast<double>(ui.dt());
    // The world goes on behind it, a little darker and most of all at the edges
    if (m_page != Page::Look) ui.canvas.rect({0.0f, 0.0f}, ui.screen(), {6, 14, 22, 84});
    const Page shown = m_page;
    const bool fresh = m_appearing;
    const Ui::Scope scope(ui, static_cast<size_t>(m_page));
    Action action = Action::None;
    switch (m_page) {
    case Page::Title: action = drawTitle(ui, info); break;
    case Page::Worlds: action = drawWorlds(ui, info); break;
    case Page::Join: action = drawJoin(ui); break;
    case Page::Connecting: action = drawConnecting(ui, info); break;
    case Page::Pause: action = drawPause(ui, info); break;
    case Page::Settings: drawSettings(ui, settings); break;
    case Page::Look: action = drawLook(ui); break;
    case Page::Ships: action = drawShips(ui, info); break;
    case Page::Closed: break;
    }
    if ((action == Action::Host || action == Action::Join || action == Action::Design) && !preferences.look) { // nobody goes aboard without a face
        m_after = std::exchange(action, Action::None);
        open(Page::Look);
    }
    if (m_page == shown) m_appearing = false; // else open() has just been called

    if (!fresh && action == Action::None && m_page == shown && ui.keyPressed(GLFW_KEY_ESCAPE)) {
        if (shown == Page::Join || shown == Page::Worlds) open(Page::Title);
        else if (shown == Page::Connecting) action = Action::Cancel;
        else if (shown == Page::Pause) action = Action::Resume;
        else if (shown == Page::Settings || shown == Page::Ships) open(m_back);
    }
    if (shown == Page::Settings && m_page != shown) {
        settings.store(preferences);
        preferences.save();
    }
    return action;
}

Menu::Action Menu::drawTitle(Ui& ui, const Info& info) {
    Action action = Action::None;
    Signpost post(ui, 6, true);
    post.sign("Fairwinds");
    if (post.button("Host a game")) open(Page::Worlds);
    if (post.button("Join a server")) open(Page::Join);
    if (post.button("Your ships")) open(Page::Ships);
    if (post.button("Your sailor")) m_after = Action::None, open(Page::Look);
    if (post.button("Settings")) open(Page::Settings);
    if (post.button("Quit")) action = Action::Quit;
    post.note(info.message.empty() ? "Hosting starts a game on this computer. You can play alone, and others can join you." : info.message, !info.message.empty());
    return action;
}

Menu::Action Menu::drawLook(Ui& ui) {
    switch (look.draw(ui, "Your sailor")) {
    case LookEditor::Result::Open: return Action::None;
    case LookEditor::Result::Done: {
        preferences.look = look.look();
        preferences.save();
        const Action next = std::exchange(m_after, Action::None);
        open(m_back);
        return next;
    }
    case LookEditor::Result::Cancelled: break;
    }
    m_after = Action::None;
    open(m_back);
    return Action::None;
}

Menu::Action Menu::drawPause(Ui& ui, const Info& info) {
    Action action = Action::None;
    Signpost post(ui, info.designing ? 5 : 6, true);
    post.sign("Fairwinds");
    if (post.button("Back to the game")) action = Action::Resume;
    if (!info.designing && post.button("Ships and crews")) action = Action::Crews;
    if (post.button(info.designing ? "Save your design" : "Your ships")) open(Page::Ships);
    if (post.button("Settings")) open(Page::Settings);
    if (post.button(info.designing ? "Leave the shipyard" : info.saved ? "Save and leave" : info.hostPort ? "End the game" : "Leave the server")) action = Action::Leave;
    if (post.button("Quit")) action = Action::Quit;
    std::string text = std::to_string(info.players) + (info.players == 1 ? " sailor" : " sailors") + " in this game, which goes on meanwhile.";
    if (info.designing) text = "Press B aboard for furniture, all of it free. Save your design before you leave.";
    else if (info.hostPort) text += "\nOthers join at this computer's address, port " + std::to_string(*info.hostPort) + ".";
    if (info.failing) text = "This world cannot be saved. Is the disk full? Trying again every half minute.";
    else if (info.saved) text += "\nThe world is saved as you play.";
    post.note(text, info.failing);
    return action;
}

Menu::Action Menu::drawWorlds(Ui& ui, const Info& info) {
    constexpr float kRow = 66.0f;
    const bool any = !m_worlds.empty();
    const float list = any ? 14.0f + kRow * std::min(static_cast<float>(m_worlds.size()), 5.0f) : 0.0f;
    const TextStyle problem{.size = 18.0f, .color = kRed, .wrap = 560.0f};
    const float trouble = info.message.empty() ? 0.0f : ui.canvas.measure(info.message, problem).y + 14.0f;
    Rect r = panel(ui, middleOf(ui, {680.0f, (any ? 330.0f : 280.0f) + list + trouble}), any ? "Your worlds" : "A new world", 5.0f);
    Canvas& draw = ui.canvas;
    Action action = Action::None;

    const Rect back = r.cutBottom(54.0f);
    if (boardButton(ui, "back", back.inset(170.0f, 0.0f), "Back")) open(Page::Title);
    r.cutBottom(12.0f);
    if (trouble > 0.0f) {
        const Rect row = r.cutBottom(trouble);
        draw.text({row.lo.x, row.lo.y + 0.5f * draw.lineHeight(problem)}, info.message, problem);
    }
    Rect fresh = r.cutBottom(50.0f);
    if (any) {
        const Rect title = r.cutBottom(34.0f);
        draw.text({title.lo.x, title.centre().y}, "A new world", {.size = 20.0f, .color = kInk});
        r.cutBottom(4.0f);
    } else {
        draw.text({r.lo.x, r.lo.y + 14.0f}, "Give it a name. It is saved as you play, with your ships, your cargo and your gold. You can play alone, and others can join you.", {.size = 19.0f, .color = kInk, .wrap = r.width()});
    }
    const Rect start = fresh.cutRight(176.0f).inset(0.0f, 3.0f);
    fresh.cutRight(12.0f);
    const std::string spare = freeWorldName(m_worlds);
    bool begin = textField(ui, "world name", fresh.inset(0.0f, 3.0f), m_worldName, kMaxWorldName, spare).submitted;
    begin |= smallButton(ui, "start", start, "Set sail");
    const std::filesystem::path folder = worldsFolder();
    if (begin) {
        const std::string name = trimmed(m_worldName).empty() ? spare : trimmed(m_worldName);
        m_choice = {.path = folder.empty() ? folder : pathForWorld(folder, name), .name = name, .fresh = true, .first = !any};
        action = Action::Host;
    }
    if (!any) return action;

    const Scrolled scrolled(ui, "worlds", r, kRow * static_cast<float>(m_worlds.size()));
    Rect rows = scrolled.rows;
    std::optional<size_t> gone;
    for (size_t i = 0; i < m_worlds.size(); ++i) {
        const SavedWorld& w = m_worlds[i];
        const Ui::Scope scope(ui, i);
        Rect row = rows.cutTop(kRow);
        const bool good = w.state == ocean::LoadResult::Loaded, asked = m_sinking == i;
        std::string about;
        if (asked) about = "Delete it for good, with all that is in it?";
        else if (good) about = std::format("{}   {} at sea   {} gold   {}", w.ship.empty() ? "No ship yet" : w.ship, timeText(w.time), w.gold, ageText(w.age));
        else about = w.state == ocean::LoadResult::OtherVersion ? "Saved by a newer version of the game" : w.state == ocean::LoadResult::Damaged ? "The file is damaged" : "The file cannot be read";
        listRow(ui, r, row, w.name, about, 10.0f, asked ? 210.0f : 176.0f);
        if (asked) {
            Rect buttons = row.cutRight(200.0f).inset(0.0f, 15.0f);
            if (smallButton(ui, "keep", buttons.cutRight(94.0f), "Keep it")) m_sinking.reset();
            buttons.cutRight(8.0f);
            if (smallButton(ui, "delete", buttons, "Delete")) gone = i;
            continue;
        }
        const Rect cross = row.cutRight(40.0f);
        if (good && smallButton(ui, "sail", row.cutRight(126.0f).inset(0.0f, 14.0f), "Sail on")) {
            m_choice = {.path = w.path, .name = w.name};
            action = Action::Host;
        }
        if (crossButton(ui, "ask", cross.centre())) m_sinking = i;
    }
    if (gone) {
        std::error_code error;
        std::filesystem::remove(m_worlds[*gone].path, error);
        m_worlds = savedWorlds(folder);
        m_sinking.reset();
    }
    return action;
}

void Menu::shipSaved(bool worked) {
    m_shipTrouble = !worked;
    m_shipNote = worked ? std::format("\"{}\" is saved on this computer.", m_saveAs) : "She cannot be saved. Is the disk full?";
    m_designs = savedDesigns(designsFolder());
    m_sinking.reset();
}

// The ships this player has designed: from the title to work on them, in a game to save and to bring them.
Menu::Action Menu::drawShips(Ui& ui, const Info& info) {
    constexpr float kRow = 66.0f;
    const bool canSave = !info.ship.empty(), canBring = info.playing && !info.designing;
    std::string note = m_shipNote;
    bool trouble = m_shipTrouble;
    if (m_asked) {
        using enum ocean::BringResult;
        trouble = !info.bringing && info.brought != Welcome;
        note = info.bringing ? "Sending word to the harbour..." : info.brought == NoRoom ? "There is no room here for another ship." : info.brought == Unusable ? "This game does not know how to build her." : info.brought == NotHere ? "Ships cannot be brought here now." : "She is here.";
    }
    if (note.empty()) note = m_designs.empty() ? canSave ? "Give her a name and save her. Then you can bring her to any game you join." : "Design a ship, room by room. Then you can bring her to any game you join." : canBring ? "A ship you bring drops anchor near the others, and you go aboard her." : "";
    Rect r = panel(ui, middleOf(ui, {700.0f, 230.0f + (canSave ? 96.0f : info.playing ? 0.0f : 62.0f) + (info.designing && canSave ? 54.0f : 0.0f) + (m_designs.empty() ? 0.0f : 14.0f + kRow * std::min(static_cast<float>(m_designs.size()), 5.0f))}), "Your ships", 6.0f);
    Canvas& draw = ui.canvas;
    Action action = Action::None;

    const Rect back = r.cutBottom(54.0f);
    if (boardButton(ui, "back", back.inset(180.0f, 0.0f), "Back")) open(m_back);
    r.cutBottom(10.0f);
    const Rect says = r.cutBottom(40.0f);
    draw.text({says.lo.x, says.centre().y}, note, {.size = 18.0f, .color = trouble ? kRed : kFaded});
    if (!info.playing) {
        if (boardButton(ui, "new", r.cutBottom(54.0f).inset(140.0f, 0.0f), "Design a new ship")) m_design.reset(), action = Action::Design;
        r.cutBottom(8.0f);
    }
    if (canSave) {
        const std::string spare = !info.title.empty() ? info.title : freeDesignName(m_designs, info.ship);
        if (!m_shipName) m_shipName = info.title;
        const Rect head = r.cutTop(32.0f);
        draw.text({head.lo.x, head.centre().y}, std::format("The ship you are aboard: {}, {} pieces of furniture", info.ship, info.pieces), {.size = 19.0f, .color = kInk});
        Rect row = r.cutTop(50.0f);
        const std::string name = ocean::cleanName(m_shipName->empty() ? spare : *m_shipName);
        const bool there = std::ranges::any_of(m_designs, [&](const SavedDesign& d) { return d.design.name == name; });
        const Rect button = row.cutRight(190.0f).inset(0.0f, 3.0f);
        row.cutRight(12.0f);
        bool save = textField(ui, "ship name", row.inset(0.0f, 3.0f), *m_shipName, ocean::kMaxDesignName, spare).submitted;
        save |= smallButton(ui, "save", button, there ? "Save over it" : "Save the design");
        if (save && !name.empty()) m_saveAs = name, m_asked = false, action = Action::SaveShip;
        if (info.designing) {
            Rect whole = r.cutTop(54.0f).inset(0.0f, 7.0f);
            if (smallButton(ui, "empty", whole.cutLeft(0.5f * whole.width() - 6.0f), "Clear out all furniture")) action = Action::EmptyShip;
            whole.cutLeft(12.0f);
            if (smallButton(ui, "furnish", whole, "Furnish her completely")) action = Action::FurnishShip;
        }
        r.cutTop(14.0f);
    }
    if (m_designs.empty()) return action;

    const Scrolled scrolled(ui, "designs", r, kRow * static_cast<float>(m_designs.size()));
    Rect rows = scrolled.rows;
    std::optional<size_t> gone;
    for (size_t i = 0; i < m_designs.size(); ++i) {
        const SavedDesign& d = m_designs[i];
        const Ui::Scope scope(ui, i);
        Rect row = rows.cutTop(kRow);
        const bool asked = m_sinking == i;
        listRow(ui, r, row, d.design.name, asked ? "Delete this design for good?" : std::format("{}   {} pieces   {}", ocean::boatTypes()[d.design.type].name, d.design.pieces.size(), ageText(d.age)), 10.0f, asked ? 210.0f : 190.0f);
        if (asked) {
            Rect buttons = row.cutRight(200.0f).inset(0.0f, 15.0f);
            if (smallButton(ui, "keep", buttons.cutRight(94.0f), "Keep it")) m_sinking.reset();
            buttons.cutRight(8.0f);
            if (smallButton(ui, "delete", buttons, "Delete")) gone = i;
            continue;
        }
        const Rect cross = row.cutRight(40.0f);
        const Rect button = row.cutRight(140.0f).inset(0.0f, 14.0f);
        if (!info.playing && smallButton(ui, "work", button, "Work on her")) m_design = d.design, action = Action::Design;
        if (canBring && smallButton(ui, "bring", button, "Bring her", !info.bringing)) m_design = d.design, m_asked = true, action = Action::BringShip;
        if (crossButton(ui, "ask", cross.centre())) m_sinking = i;
    }
    if (gone) {
        std::error_code error;
        std::filesystem::remove(m_designs[*gone].path, error);
        m_designs = savedDesigns(designsFolder());
        m_sinking.reset();
    }
    return action;
}

Menu::Action Menu::drawJoin(Ui& ui) {
    const size_t recent = preferences.servers.size();
    const float list = recent ? 44.0f + 42.0f * static_cast<float>(recent) : 0.0f;
    Rect r = panel(ui, middleOf(ui, {580.0f, 460.0f + list}), "Join a server", 1.0f);
    Canvas& draw = ui.canvas;
    const TextStyle label{.size = 20.0f, .color = kInk};
    draw.text({r.lo.x, r.cutTop(28.0f).centre().y}, "Your name", label);
    textField(ui, "name", r.cutTop(44.0f), m_name, ocean::kMaxNameLength, "Sailor");
    if (smallButton(ui, "look", r.cutTop(52.0f).inset(0.0f, 8.0f), "What you look like")) m_after = Action::None, open(Page::Look);
    r.cutTop(8.0f);
    draw.text({r.lo.x, r.cutTop(28.0f).centre().y}, "Server address", label);
    if (m_appearing) ui.focusText(ui.id("address"));
    bool go = textField(ui, "address", r.cutTop(44.0f), m_address, kMaxAddress, "203.0.113.5 or play.example.com:27500").submitted;

    if (recent) {
        r.cutTop(12.0f);
        draw.text({r.lo.x, r.cutTop(28.0f).centre().y}, "Recent servers", label);
        std::string forget;
        for (size_t i = 0; i < recent; ++i) {
            const Ui::Scope scope(ui, i);
            Rect row = r.cutTop(42.0f).inset(0.0f, 3.0f);
            const Rect cross = row.cutRight(40.0f);
            if (smallButton(ui, "server", row, preferences.servers[i])) {
                setAddress(preferences.servers[i]);
                go = true;
            }
            if (crossButton(ui, "forget", cross.centre())) forget = preferences.servers[i];
        }
        if (!forget.empty()) {
            preferences.forget(forget);
            preferences.save();
        }
    }
    const Rect back = r.cutBottom(54.0f);
    r.cutBottom(12.0f);
    const Rect join = r.cutBottom(54.0f);
    if (boardButton(ui, "join", join.inset(70.0f, 0.0f), "Join", 28.0f, !address().empty())) go = true;
    if (boardButton(ui, "back", back.inset(70.0f, 0.0f), "Back")) open(Page::Title);
    return go && !address().empty() ? Action::Join : Action::None;
}

Menu::Action Menu::drawConnecting(Ui& ui, const Info& info) {
    const bool failed = !info.message.empty();
    std::string text = "Waiting for the server...";
    bool problem = failed;
    if (failed) text = info.message;
    else if (info.full) text = "This ship has a full crew. You go aboard as soon as somebody leaves.", problem = true;
    else if (info.answered) text = "Preparing the world...";
    else if (m_openFor > kPatience) text = "No answer yet, still trying. Check that the address is right, that the server is running and reachable (its UDP port must be forwarded), and that it has the same version of the game.", problem = true;
    const TextStyle style{.size = 20.0f, .color = problem ? kRed : kInk, .align = 0.5f, .wrap = 460.0f};
    const float high = ui.canvas.measure(text, style).y;
    Rect r = panel(ui, middleOf(ui, {560.0f, high + (failed ? 220.0f : 300.0f)}), failed ? "Could not connect" : "Connecting", 3.0f);
    ui.canvas.text(r.cutTop(34.0f).centre(), address(), {.size = 22.0f, .color = kFaded, .align = 0.5f});
    if (!failed) { // a ship's wheel, turning
        const glm::vec2 c = r.cutTop(84.0f).centre();
        const float turn = 1.3f * static_cast<float>(std::fmod(ui.time(), 3600.0));
        for (int i = 0; i < 8; ++i) {
            const float a = turn + 0.785398f * static_cast<float>(i);
            ui.canvas.line(c, c + 34.0f * glm::vec2(std::cos(a), std::sin(a)), {112, 66, 30}, 5.0f);
            ui.canvas.circle(c + 33.0f * glm::vec2(std::cos(a), std::sin(a)), 4.0f, {112, 66, 30});
        }
        ui.canvas.ring(c, 23.0f, {84, 48, 22}, 8.0f);
        ui.canvas.ring(c, 23.0f, {160, 104, 52}, 4.0f);
        ui.canvas.circle(c, 8.0f, {84, 48, 22});
        ui.canvas.circle(c, 5.0f, kBrass);
    }
    ui.canvas.text({r.centre().x, r.cutTop(high + 12.0f).lo.y + 0.5f * ui.canvas.lineHeight(style)}, text, style);
    return boardButton(ui, "cancel", r.cutBottom(54.0f).inset(110.0f, 0.0f), failed ? "Back" : "Cancel") ? Action::Cancel : Action::None;
}

void Menu::drawSettings(Ui& ui, PlayerSettings& s) {
    Rect r = panel(ui, middleOf(ui, {680.0f, 760.0f}), "Settings", 7.0f);
    const Rect foot = r.cutBottom(54.0f);
    r.cutBottom(14.0f);
    if (boardButton(ui, "back", foot.inset(170.0f, 0.0f), "Back")) open(m_back);

    constexpr float kRow = 38.0f, kHead = 50.0f;
    const Scrolled scrolled(ui, "all", r, 3.0f * kHead + kRow * static_cast<float>(2 + ocean::kSoundGroupCount + 8 + 3) + 6.0f);
    Rect rows = scrolled.rows;
    Canvas& draw = ui.canvas;
    const auto heading = [&](const char* text) {
        const Rect row = rows.cutTop(kHead);
        const float y = row.centre().y + 4.0f;
        draw.text({row.lo.x, y}, text, {.size = 29.0f, .color = kInk, .face = Face::Title});
        rule(draw, row.lo.x + draw.measure(text, {.size = 29.0f, .face = Face::Title}).x + 18.0f, row.hi.x, y + 2.0f);
    };
    const auto slide = [&](const char* text, float& value, float lo, float hi, const auto& say, bool* held = nullptr) {
        Rect row = rows.cutTop(kRow);
        draw.text({row.lo.x + 4.0f, row.centre().y}, text, {.size = 20.0f, .color = kInk});
        draw.text({row.hi.x - 4.0f, row.centre().y}, say(value), {.size = 18.0f, .color = kFaded, .align = 1.0f});
        row.lo.x += 218.0f, row.hi.x -= 66.0f;
        slider(ui, text, row, value, lo, hi, held);
    };
    const auto percent = [](float v) { return std::format("{:.0f} %", static_cast<double>(100.0f * v)); };

    heading("Sound");
    slide("Volume", s.sound.volume, 0.0f, 1.0f, percent);
    for (size_t g = 0; g < ocean::kSoundGroupCount; ++g) slide(ocean::kSoundGroupNames[g], s.sound.groups[g], 0.0f, 1.5f, percent);
    tick(ui, "mute", rows.cutTop(kRow), "Silence  (M)", s.sound.muted);
    heading("Picture");
    slide("Brightness", s.brightness, 0.5f, 2.0f, percent);
    slide("Field of view", s.fieldOfView, 45.0f, 90.0f, [](float v) { return std::format("{:.0f}°", static_cast<double>(v)); });
    slide("Cartoon look", s.cartoon, 0.0f, 1.0f, percent);
    slide("Drawn outlines", s.outlines, 0.0f, 1.0f, percent);
    bool held = false;
    float size = m_interfaceSize.value_or(s.interfaceSize);
    slide("Size of the interface", size, 0.8f, 1.3f, percent, &held);
    if (held) m_interfaceSize = size;
    else s.interfaceSize = size, m_interfaceSize.reset();
    slide("Detail", s.quality, 0.0f, 2.0f, [](float v) { return std::string(ocean::kGraphicsQualityNames[std::lround(std::clamp(v, 0.0f, 2.0f))]); });
    s.quality = std::round(s.quality);
    bool scaling = false;
    float scale = m_renderScale.value_or(s.renderScale);
    slide("Resolution", scale, 0.5f, 1.0f, percent, &scaling);
    scale = std::round(scale * 20.0f) / 20.0f; // in steps of 5 %
    if (scaling) m_renderScale = scale;
    else s.renderScale = scale, m_renderScale.reset();
    tick(ui, "vsync", rows.cutTop(kRow), "Wait for the screen (VSync)", s.vsync);
    heading("Playing");
    slide("Mouse speed", s.mouse, 0.2f, 3.0f, percent);
    tick(ui, "compass", rows.cutTop(kRow), "Compass on the screen while aboard", s.compassAboard);
    tick(ui, "self", rows.cutTop(kRow), "Show me on treasure maps", s.showSelf);
}

} // namespace game
