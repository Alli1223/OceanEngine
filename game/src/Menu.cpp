#include "Menu.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <utility>

namespace game {

namespace {

constexpr double kPatience = 6.0; // seconds before we say that nobody answers

template <size_t N> void copyText(std::array<char, N>& to, const std::string& from) { std::snprintf(to.data(), N, "%s", from.c_str()); }

float unit() { return ImGui::GetFontSize(); }

bool wideButton(const char* label) { return ImGui::Button(label, {-1.0f, unit() * 2.1f}); }

void heading(const char* text, float scale) {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(text).x) * 0.5f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::Dummy({0.0f, unit() * 0.4f});
}

void note(const std::string& text, bool problem = false) {
    ImGui::PushStyleColor(ImGuiCol_Text, problem ? ImVec4(1.0f, 0.62f, 0.45f, 1.0f) : ImVec4(1.0f, 0.98f, 0.92f, 0.65f));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

} // namespace

Menu::Menu() : preferences(Preferences::load()) {
    setName(preferences.name);
    if (!preferences.servers.empty()) setAddress(preferences.servers.front());
}

void Menu::open(Page page) {
    m_page = page;
    m_openedAt = ImGui::GetTime();
    m_appearing = true;
}

void Menu::setAddress(const std::string& address) { copyText(m_address, address); }
void Menu::setName(const std::string& name) { copyText(m_name, name); }

Menu::Action Menu::draw(const Info& info) {
    if (!isOpen()) return Action::None;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0.0f, 0.0f}, screen, IM_COL32(4, 14, 24, 110));

    ImGui::PushFont(ImGui::GetIO().Fonts->Fonts.back(), std::clamp(screen.y / 45.0f, 15.0f, 40.0f)); // the scalable one, see ImGuiLayer
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {unit() * 1.6f, unit() * 1.4f});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {unit() * 0.5f, unit() * 0.55f});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {unit() * 0.6f, unit() * 0.45f});
    // The screen is sRGB and ImGui does not know: colours come out lighter than written here.
    const std::pair<ImGuiCol, ImVec4> colors[] = {{ImGuiCol_WindowBg, {0.004f, 0.018f, 0.032f, 0.88f}}, {ImGuiCol_Border, {0.25f, 0.45f, 0.55f, 0.35f}},
                                                  {ImGuiCol_Button, {0.02f, 0.085f, 0.13f, 1.0f}},      {ImGuiCol_ButtonHovered, {0.03f, 0.17f, 0.25f, 1.0f}},
                                                  {ImGuiCol_ButtonActive, {0.05f, 0.26f, 0.36f, 1.0f}}, {ImGuiCol_FrameBg, {0.001f, 0.006f, 0.012f, 1.0f}}};
    for (const auto& [which, color] : colors) ImGui::PushStyleColor(which, color);
    ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(unit() * 23.0f, screen.x * 0.94f), 0.0f});
    if (m_appearing) ImGui::SetNextWindowFocus();
    // A window of its own per page: each remembers which of its buttons the keyboard is at.
    const std::string id = "##menu" + std::to_string(static_cast<int>(m_page));
    ImGui::Begin(id.c_str(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    const Page shown = m_page;
    const bool fresh = m_appearing;
    Action action = Action::None;
    switch (m_page) {
    case Page::Title: action = drawTitle(info); break;
    case Page::Join: action = drawJoin(); break;
    case Page::Connecting: action = drawConnecting(info); break;
    case Page::Pause: action = drawPause(info); break;
    case Page::Closed: break;
    }
    if (m_page == shown) m_appearing = false; // else open() has just been called
    ImGui::End();
    ImGui::PopStyleColor(static_cast<int>(std::size(colors)));
    ImGui::PopStyleVar(3);
    ImGui::PopFont();

    if (!fresh && action == Action::None && m_page == shown && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        if (shown == Page::Join) open(Page::Title);
        else if (shown == Page::Connecting) action = Action::Cancel;
        else if (shown == Page::Pause) action = Action::Resume;
    }
    return action;
}

Menu::Action Menu::drawTitle(const Info& info) {
    Action action = Action::None;
    heading("Ocean", 2.6f);
    if (wideButton("Join a server")) open(Page::Join);
    if (wideButton("Host a game")) action = Action::Host;
    if (wideButton("Quit")) action = Action::Quit;
    if (!info.message.empty()) note(info.message, true);
    else note("Hosting starts a game on this computer. You can play alone, and others can join you.");
    return action;
}

Menu::Action Menu::drawJoin() {
    Action action = Action::None;
    heading("Join a server", 1.6f);

    ImGui::TextUnformatted("Your name");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##name", "Sailor", m_name.data(), m_name.size());

    ImGui::TextUnformatted("Server address");
    if (m_appearing) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(-1.0f);
    bool go = ImGui::InputTextWithHint("##address", "203.0.113.5 or play.example.com:27500", m_address.data(), m_address.size(), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);

    if (!preferences.servers.empty()) {
        ImGui::TextUnformatted("Recent servers");
        std::string forget;
        for (size_t i = 0; i < preferences.servers.size(); ++i) {
            const std::string& server = preferences.servers[i];
            ImGui::PushID(static_cast<int>(i));
            const float cross = ImGui::GetFrameHeight();
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.0f, 0.5f});
            if (ImGui::Button(server.c_str(), {ImGui::GetContentRegionAvail().x - cross - ImGui::GetStyle().ItemSpacing.x, 0.0f})) {
                setAddress(server);
                go = true;
            }
            ImGui::PopStyleVar();
            ImGui::SameLine();
            if (ImGui::Button("x", {cross, 0.0f})) forget = server;
            ImGui::SetItemTooltip("Forget this server");
            ImGui::PopID();
        }
        if (!forget.empty()) {
            preferences.forget(forget);
            preferences.save();
        }
    }

    ImGui::Dummy({0.0f, unit() * 0.2f});
    ImGui::BeginDisabled(address().empty());
    if (wideButton("Join")) go = true;
    ImGui::EndDisabled();
    if (wideButton("Back")) open(Page::Title);
    if (go && !address().empty()) action = Action::Join;
    return action;
}

Menu::Action Menu::drawConnecting(const Info& info) {
    const bool failed = !info.message.empty();
    heading(failed ? "Could not connect" : "Connecting", 1.6f);
    note(address());
    if (failed) {
        note(info.message, true);
    } else if (info.full) {
        note("This ship has a full crew. You go aboard as soon as somebody leaves.", true);
    } else if (info.answered) {
        note("Preparing the world...");
    } else if (ImGui::GetTime() - m_openedAt > kPatience) {
        note("No answer yet, still trying. Check that the address is right, that the server is running and reachable (its UDP port must be forwarded), and that it has the same version of the game.", true);
    } else {
        note("Waiting for the server...");
    }
    return wideButton(failed ? "Back" : "Cancel") ? Action::Cancel : Action::None;
}

Menu::Action Menu::drawPause(const Info& info) {
    Action action = Action::None;
    heading("Ocean", 1.8f);
    if (wideButton("Back to the game")) action = Action::Resume;
    if (wideButton("Settings")) action = Action::Settings;
    if (wideButton(info.hostPort ? "End the game" : "Leave the server")) action = Action::Leave;
    if (wideButton("Quit")) action = Action::Quit;
    std::string text = std::to_string(info.players) + (info.players == 1 ? " sailor" : " sailors") + " in this game, which goes on meanwhile.";
    if (info.hostPort) text += "\nYou are hosting on UDP port " + std::to_string(*info.hostPort) + ". Others join with this computer's address.";
    note(text);
    return action;
}

} // namespace game
