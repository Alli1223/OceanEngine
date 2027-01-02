#pragma once

#include "LookEditor.hpp"
#include "PlayerSettings.hpp"
#include "Preferences.hpp"
#include "SavedWorlds.hpp"
#include "ShipDesigns.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/Protocol.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace game {

// The start menu and the one behind Esc. Only draws and collects what the player
// wants; OceanGame does it.
class Menu {
public:
    enum class Page : uint8_t { Closed, Title, Worlds, Join, Connecting, Pause, Settings, Look, Ships };
    enum class Action : uint8_t { None, Host, Join, Cancel, Resume, Leave, Quit,
                                  Design, SaveShip, BringShip, Crews, EmptyShip, FurnishShip }; // with design(), or designName()

    // What is going on, to be shown.
    struct Info {
        std::string message; // why something did not work
        bool full = false;   // the server has no room
        bool answered = false; // the server's world has arrived
        std::optional<uint16_t> hostPort;
        size_t players = 0;
        bool saved = false, failing = false; // the hosted world is kept on disk; or it should be, but that does not work
        bool playing = false, designing = false; // in a game; in one for furnishing a ship
        std::string ship, title; // the kind they are aboard of and could save, and what she is called; empty: none
        size_t pieces = 0;       // of furniture in her
        bool bringing = false;   // a ship is on her way
        ocean::BringResult brought = ocean::BringResult::None;
    };

    Menu();
    void open(Page page);
    void close() { m_page = Page::Closed; }
    bool isOpen() const { return m_page != Page::Closed; }
    Page page() const { return m_page; }
    void setAddress(const std::string& address);
    void setName(const std::string& name);

    // `settings` are changed as the player moves the sliders.
    Action draw(Ui& ui, const Info& info, PlayerSettings& settings);
    std::string address() const { return trimmed(m_address); }
    std::string name() const { return trimmed(m_name); }

    // With Action::Host: which world. One without a file is new.
    struct Choice {
        std::filesystem::path path;
        std::string name;
        bool fresh = false;
        bool first = false; // and there are no others
    };
    const Choice& choice() const { return m_choice; }
    const std::optional<ocean::ShipDesign>& design() const { return m_design; } // none: a new one
    const std::string& designName() const { return m_saveAs; }
    void shipSaved(bool worked);

    Preferences preferences;
    LookEditor look; // open while its page is

private:
    Action drawTitle(Ui& ui, const Info& info);
    Action drawWorlds(Ui& ui, const Info& info);
    Action drawJoin(Ui& ui);
    Action drawShips(Ui& ui, const Info& info);
    Action drawLook(Ui& ui);
    Action drawConnecting(Ui& ui, const Info& info);
    Action drawPause(Ui& ui, const Info& info);
    void drawSettings(Ui& ui, PlayerSettings& settings);

    static constexpr size_t kMaxAddress = 255;
    static constexpr const char* kDefaultServer = ""; // filled in until another has been joined
    Page m_page = Page::Closed, m_back = Page::Title; // m_back: where the settings or the looks were opened from
    Action m_after = Action::None; // what they wanted before they were asked for their looks
    double m_openFor = 0.0;
    bool m_appearing = false; // first frame of a page
    std::string m_address, m_name;
    std::vector<SavedWorld> m_worlds; // read when their page is opened
    std::string m_worldName;
    std::optional<size_t> m_sinking; // the one they are asked about before it is deleted
    Choice m_choice;
    std::vector<SavedDesign> m_designs; // likewise
    std::optional<ocean::ShipDesign> m_design;
    std::optional<std::string> m_shipName; // as typed; none = not touched yet
    std::string m_saveAs, m_shipNote;
    bool m_shipTrouble = false, m_asked = false; // m_asked: for a ship to come, since the page was opened
    std::optional<float> m_interfaceSize; // while its slider is held: it must not move under the hand
    std::optional<float> m_renderScale;   // while its slider is held: changing it rebuilds the screen's images
};

} // namespace game
