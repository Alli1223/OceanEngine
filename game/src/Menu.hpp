#pragma once

#include "Preferences.hpp"

#include <engine/multiplayer/Protocol.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace game {

// The start menu and the one behind Esc. Only draws and collects what the player
// wants; OceanGame does it.
class Menu {
public:
    enum class Page : uint8_t { Closed, Title, Join, Connecting, Pause };
    enum class Action : uint8_t { None, Host, Join, Cancel, Resume, Settings, Leave, Quit };

    // What is going on, to be shown.
    struct Info {
        std::string message; // why something did not work
        bool full = false;   // the server has no room
        bool answered = false; // the server's world has arrived
        std::optional<uint16_t> hostPort;
        size_t players = 0;
    };

    Menu();
    void open(Page page);
    void close() { m_page = Page::Closed; }
    bool isOpen() const { return m_page != Page::Closed; }
    Page page() const { return m_page; }
    void setAddress(const std::string& address);
    void setName(const std::string& name);

    // Between ImGui's NewFrame and Render.
    Action draw(const Info& info);
    std::string address() const { return trimmed(m_address.data()); }
    std::string name() const { return trimmed(m_name.data()); }

    Preferences preferences;

private:
    Action drawTitle(const Info& info);
    Action drawJoin();
    Action drawConnecting(const Info& info);
    Action drawPause(const Info& info);

    Page m_page = Page::Closed;
    double m_openedAt = 0.0;
    bool m_appearing = false; // first frame of a page
    std::array<char, 256> m_address{};
    std::array<char, ocean::kMaxNameLength + 1> m_name{};
};

} // namespace game
