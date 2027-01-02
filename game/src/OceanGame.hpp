#pragma once

#include "AdventureHud.hpp"
#include "LookoutHud.hpp"
#include "SpeechBubbles.hpp"
#include "FishingHud.hpp"
#include "FurniturePanel.hpp"
#include "CharacterStage.hpp"
#include "BookPanel.hpp"
#include "BuildMode.hpp"
#include "ChartPanel.hpp"
#include "JoinPanel.hpp"
#include "ShipPanel.hpp"
#include "TacklePanel.hpp"
#include "WeaponHud.hpp"
#include "CrewPanel.hpp"
#include "ManifestPanel.hpp"
#include "EstatePanel.hpp"
#include "OfficePanel.hpp"
#include "LivestockPanel.hpp"
#include "GestureWheel.hpp"
#include "SeedPanel.hpp"
#include "CraftPanel.hpp"
#include "VillagerPanel.hpp"
#include "HarbourPanel.hpp"
#include "PackPanel.hpp"
#include "WeaponPanel.hpp"
#include "TradePanel.hpp"
#include "Keeper.hpp"
#include "Menu.hpp"
#include "PlayerControl.hpp"
#include "SessionOptions.hpp"

#include <engine/app/Application.hpp>
#include <engine/audio/AudioDevice.hpp>
#include <engine/audio/Mixer.hpp>
#include <engine/audio/SoundBank.hpp>
#include <engine/audio/Soundscape.hpp>
#include <engine/boats/BoatView.hpp>
#include <engine/combat/ShotView.hpp>
#include "engine/combat/ShotView.hpp"
#include <engine/items/ItemView.hpp>
#include <engine/multiplayer/GameClient.hpp>
#include <engine/multiplayer/GameServer.hpp>
#include <engine/physics/ocean/OceanSimulation.hpp>
#include <engine/render/Camera.hpp>
#include <engine/render/WorldRenderer.hpp>
#include <engine/world/DayNightCycle.hpp>
#include <engine/world/Fauna.hpp>
#include <engine/world/SeaLifeView.hpp>
#include <engine/world/WorldGenerator.hpp>
#include <engine/world/WorldStreamer.hpp>

#include <array>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace game {

struct LaunchOptions : SessionOptions {
    bool validation = false;
    std::optional<float> particleSpacing;
    float flySpeed = 0.0f; // m/s: move the camera forward automatically (streaming tests)
    // Automated capture: save a screenshot after N frames, then quit.
    std::optional<std::filesystem::path> screenshotPath;
    int screenshotFrame = 600;
    int screenshotCount = 1;     // > 1: a sequence FILE_0.png, FILE_1.png, ...
    int screenshotInterval = 45; // frames between shots of a sequence
    bool hideUI = false;
    std::optional<int> cameraPreset; // start with the free camera; none = play
    std::string watch; // follow an animal of this species, or a ship of the islanders: trader, trader-at-pier, trader-at-sea, trader-waiting
    int debugView = 0;
    bool probe = false; // print simulation statistics periodically
    std::optional<int> quality;       // ocean::GraphicsQuality, over what the settings say
    std::optional<float> renderScale; // likewise
    bool noVsync = false;             // likewise: as many frames as the GPU can draw (for measuring)
    // Multiplayer
    bool dedicated = false;  // server only, no window
    std::string join;        // address of a server; empty = the menu, or host a game
    bool host = false;       // at once, without the menu
    std::string saved;       // host this one of the player's worlds at once; a new one if there is none of that name
    std::string name;
    ocean::NetConditions net; // simulated bad connection
    std::string house;               // free camera at a house of this kind (HouseType::id) ...
    std::array<float, 5> houseEye{4.0f, 2.6f, 11.0f, 200.0f, -8.0f}; // ... x, y, z in its own space, turn and tilt in degrees
    std::optional<glm::vec4> aboard; // free camera at x, y, z on the ship, looking w degrees from the bow to port
    float shipAngle = 132.0f;        // camera 9: degrees from the bow
    bool thirdPerson = false;
    bool noClip = false; // start out flying
    bool mute = false;   // no sound card at all
    std::optional<std::filesystem::path> recordAudio; // write the sound to a WAV file instead of playing it
    bool autosail = false;    // host: weigh anchor and set sail at once (tests, demos)
    bool atAnchor = false;    // host: start at anchor off the island instead of at the pier
    std::optional<glm::vec2> shipAt; // host: start the ship here (tests)
    int tool = 0;             // in hand at the start
    std::string give;         // host: an item of this kind on the deck in front of the first player
    bool treasureMap = false; // host: start with a map of the home island and one of another
    int gold = 0;             // host: to start with
    int holes = 0;            // host: start with this many in the hull
    float flood = 0.0f;       // host: and this full of water, 0..1
    int standing = 0;         // host: points with the village at the start; with 60 or more it holds a festival
    bool fullStore = false;   // host: one of every piece of furniture in the ship's store
    std::string show;         // open this at once (tests, screenshots): title, join, connecting, pause, settings, trade, deliveries, shop, store, chart, creator, barber
    std::optional<int> post;  // host: our player at this station of the ship, steering or hauling (BoatType::stations)
    std::optional<float> salvo;      // for pictures: a broadside to port, fired this many seconds ago
    std::string rod;          // host: our player has this rod, or "all": one of everything for the crew
    std::string fish;         // host: this kind takes the bait next, and our player fishes for it by themselves, at the stern; "all" fills the book
    bool finds = false;       // host: some of everything that can be gathered in the basket
    bool helmets = false;     // host: the crew has diving helmets ("--dive wreck:helmet")
    std::string dive;         // host: our player swims into the "wreck" or the "cave" at home
    std::string gather;       // host: our player stands in front of one of these (FindType::id), at home
    std::string weapon;       // host: every weapon with its upgrades and ammunition in the chest, and this one in hand; "musket:fire", "longbow:aim" and "pistol:load" show it at work
    std::vector<std::string> hire; // host: hands aboard from the start: their tasks (crewTask().id), "plank" for one who has to walk it, "trouble" for one up to no good
    std::string use;          // host: a piece of furniture on the deck, and our player using it: "toilet", "sofa:2" for the third place, "sofa@150" to look from 150 degrees round (items/Uses.cpp)
    bool useAshore = false;   // use: --use-ashore, in a house at home rather than on deck
    std::string muster;       // free camera: a row of people, each with another weapon: "rest", "aim", "fire:0.1", "load:0.5:30", how far they are with it and turned how many degrees
    std::string meet;         // free camera in front of a villager at home who is doing this (part of DoingInfo::saying)
    std::vector<std::string> stage; // free camera with a row of characters (CharacterStage.hpp); a sequence of pictures shows them in turn
    int crew = 0;             // extra clients that just stand there (tests)
};

// Open-world island sandbox: an endless, seeded ocean of procedurally
// generated islands with vegetation, villages, lanterns and wildlife, a day and
// night cycle, and a ship. Everybody plays on a server: either somebody else's, or
// one hosted on this machine (GameServer, on its own thread) that others can join.
class OceanGame final : public ocean::Application {
public:
    explicit OceanGame(const LaunchOptions& options);
    ~OceanGame() override;

protected:
    void onUpdate(float dt) override;
    void onUI() override;
    void onFrameStart(const ocean::FrameContext& frame) override;
    void onFixedUpdate(const ocean::FrameContext& frame, float dt) override;
    void onRender(const ocean::FrameContext& frame) override;
    void onResize(VkExtent2D extent) override;

private:
    void host();                           // as the command line says; only kept with --save-file
    void hostWorld(const Menu::Choice& world); // from the menu
    bool serve(ocean::SessionConfig config, const std::filesystem::path& path, const std::string& name, const std::optional<ocean::ShipDesign>& design = {});
    void designShip(const std::optional<ocean::ShipDesign>& design); // none: a new one
    std::pair<const ocean::BoatState*, const ocean::FittedBoat*> shipToSave() const; // nothing if we are aboard of none
    void stopServing();                    // after a last save
    void join(const std::string& address); // as a guest; looks the address up in the background
    void connectTo(const ocean::NetAddress& server);
    void finishJoining();
    void leave();                          // back to our own, empty world
    void openMenu(Menu::Page page);
    void closeMenu();
    void doMenuAction(Menu::Action action);
    bool hosting() const { return m_server != nullptr; }
    PlayerSettings playerSettings() const;
    void apply(const PlayerSettings& settings);
    void sitDown();        // at the barber's
    void closePanels();
    bool anyPanel() const;
    void meet();           // LaunchOptions::meet
    void showLooks(float dt); // whoever is being dressed, in front of the camera
    void goGathering(ocean::PlayerControls& controls); // LaunchOptions::gather
    void goDiving(ocean::PlayerControls& controls);    // LaunchOptions::dive
    void showAtOnce();     // LaunchOptions::show
    void pushConfig();     // host: changed settings, for everybody
    void followSession();  // takes over what the server says
    void updatePlayer(float dt);
    void updateSound(float dt);
    void captureMouse(bool captured);
    double clock() const { return m_clock; } // the moment being shown, on the sea clock

    void createWorld();
    void streamWorld();
    void reloadShaders();
    void applyCameraPreset(int preset);
    void teleportToIsland(const ocean::Island& island);
    void teleportToNextIsland();
    const ocean::BoatState& watchedShip();
    void watchWildlife(); // keeps the camera on an animal of the species m_watch
    void splashAtCursor();
    void printProbe();
    float surfaceOffset() const;
    ocean::Environment environment() const;

    // Windows for debugging, with ImGui. What players see is drawn with ui().
    void drawMultiplayerSettings();
    void drawStatsWindow();
    void drawSettingsWindow();
    void drawSoundSettings();
    void drawAdventureSettings();
    void fillStore();
    void hireAnybody();
    void holeShip(int size);
    std::vector<ocean::Shot> salvo(float age) const; // LaunchOptions::salvo
    void handOut(uint8_t type); // host: an item at the feet of our player

    LaunchOptions m_options;
    ocean::FlyCamera m_camera;
    std::unique_ptr<ocean::GameServer> m_server; // when hosting
    std::unique_ptr<KeeperThread> m_keeper;      // of its world, if that is saved. Goes before the server
    std::unique_ptr<ocean::GameClient> m_client;
    std::vector<std::unique_ptr<ocean::GameClient>> m_crew; // LaunchOptions::crew
    ocean::BoatView m_boatView;
    ocean::ShotView m_shotView;
    ocean::SeaLifeView m_seaLife;
    ocean::Appearance m_look = ocean::Appearance::ordinary(); // of the player: chosen in the menu, or at a barber's
    std::optional<CharacterStage> m_stage; // LaunchOptions::stage
    size_t m_staged = 0;
    bool m_dressing = false; // the menu has the camera at the person being dressed
    ocean::ItemView m_itemView;
    AdventureHud m_adventureHud;
    SpeechBubbles m_speech;
    LookoutHud m_lookoutHud;
    Spyglass m_glass;
    float m_fovY = 1.0f; // of the naked eye
    float m_mouseSpeed = 1.0f, m_interfaceSize = 1.0f;
    UseView m_useView;
    int m_useStep = 0;
    Following m_following; // our player
    void startUsing(ocean::PlayerControls& controls);
    void fishAlone(ocean::PlayerControls& controls); // LaunchOptions::fish
    void drill(ocean::PlayerControls& controls);     // LaunchOptions::weapon
    void muster();                                   // LaunchOptions::muster
    void nextWeapon(int steps);                      // on their belt
    void stepBelt(int steps);                        // to the next place with something in it, or to empty hands
    bool takeOut(ocean::Tool gear, uint8_t kind = ocean::kAnyKind); // from the belt; false if it is not there
    void followBelt();                               // m_tool and m_weapon: what the chosen place holds
    int m_fishStep = 0;
    bool m_fishing = false;
    int m_postStep = 0; // of LaunchOptions::post
    int m_showStep = 0; // of showAtOnce()
    FurniturePanel m_furniture;
    TradePanel m_trade;
    TacklePanel m_tacklePanel;
    BookPanel m_book;
    std::optional<ocean::FindSpot> m_gatherAt;
    int m_gatherStep = 0;
    std::optional<ocean::SunkenSite> m_diveAt;
    size_t m_diveStep = 0;
    int m_diveWait = 0;
    ShipPanel m_shipPanel;
    JoinPanel m_joinPanel; // with whom to sail
    WeaponPanel m_weaponPanel;
    HarbourPanel m_harbour;
    PackPanel m_pack;
    CrewPanel m_crewPanel;
    ManifestPanel m_manifest;
    BuildMode m_build; // claiming an island, and creator mode
    EstatePanel m_estate;
    OfficePanel m_office;
    SeedPanel m_seeds;
    GestureWheel m_wheel;
    LivestockPanel m_livestock;
    CraftPanel m_craft;
    VillagerPanel m_villager;
    void settlers();
    std::vector<ocean::ItemView::Person> m_settlers;    // villagers of their own, near enough to be seen
    std::optional<ocean::AdventureState> m_scene;       // everything there is to see, with what these have in their hands
    bool showLand();   // LaunchOptions::show: on an island of one's own
    int m_landWait = 0;
    glm::vec2 m_showField{0.0f};
    std::optional<ocean::Workplace> m_showBench;
    std::optional<ocean::Built> m_showPen;
    uint8_t m_showWho = 0;
    std::optional<LandOrder> m_landOrder; // what goes with m_order
    WeaponSight m_sight;
    uint8_t m_weapon = 0; // in hand, with Tool::Weapon
    std::string m_drill;  // what our player does with it by themselves (LaunchOptions::weapon)
    int m_drillStep = 0;
    std::optional<glm::vec3> m_practice; // and where they look all the while: a target
    FishingHud m_fishingHud;
    uint8_t m_rodSeen = 0;  // PlayerState::rod: a new one is taken in hand at once
    std::map<uint8_t, float> m_eating; // seconds they still chew
    ChartPanel m_chart;
    LookEditor m_barber;           // at the barber's: the look is sent when they are happy with it
    LookEditor::Spot m_mirror;     // where one stands meanwhile
    uint16_t m_order = 0; // for the server, with the next step
    double m_pushedAt = -9.0;  // when they last put a shoulder to a ship on the beach
    int m_sailAsked = 0;       // from the helm: this much sail
    double m_sailAskedAt = -9.0; // and until the crew has heard of it, that counts
    glm::vec2 m_mark{0.0f};
    std::optional<glm::vec2> m_lookAtOnce; // yaw and pitch, for pictures
    int m_turn = 0;       // of what is about to be put down
    uint8_t m_carried = 0;
    bool m_panelOpen = false; // and the mouse is free for it
    int m_chosen = kEmptyHands; // place on the belt
    ocean::Tool m_tool{};       // from there; or set by those who show something, who are then given it
    std::pair<ocean::Tool, uint8_t> m_followed{};
    bool m_clickSpent = false; // the click that caught the mouse does nothing else
    std::vector<ocean::ItemView::Person> m_holders; // scratch
    std::vector<ocean::PropInstance> m_instances; // scratch
    ocean::SessionConfig m_config; // in force
    ocean::SessionConfig m_firstConfig; // as we were started, for new worlds
    uint32_t m_configSeen = 0, m_worldSeen = 0;
    bool m_playing = true;  // as a person; otherwise the free camera
    bool m_noClip = false;  // while playing: the view flies about and the body stays where it is
    bool m_flying = false;  // no-clip has taken over the camera
    bool m_captured = false; // the mouse turns the head
    ViewMode m_viewMode = ViewMode::FirstPerson;
    double m_clock = 0.0;
    std::array<char, 64> m_joinText{};
    std::string m_joinRequest; // connect after this frame
    bool m_hostRequest = false, m_refloatRequest = false;
    std::string m_networkMessage;
    Menu m_menu;
    Menu::Action m_menuAction = Menu::Action::None; // for the next frame
    bool m_interactive = false; // somebody sits in front of it: no screenshots or tests
    std::future<std::optional<ocean::NetAddress>> m_lookup;
    std::optional<ocean::SessionConfig> m_ownConfig; // while a guest: what we had before

    ocean::WorldParams m_worldParams; // being edited
    std::shared_ptr<ocean::WorldGenerator> m_world;
    std::unique_ptr<ocean::WorldStreamer> m_streamer;
    std::unique_ptr<ocean::OceanSimulation> m_ocean;
    std::unique_ptr<ocean::WorldRenderer> m_renderer;
    std::unique_ptr<ocean::Fauna> m_fauna;
    ocean::DayNightCycle m_dayNight;

    // Sound; the device is last because it reads from the others until it is gone.
    ocean::SoundBank m_sounds;
    ocean::Mixer m_mixer{m_sounds};
    ocean::Soundscape m_soundscape{m_mixer};
    ocean::MixerSettings m_volume;
    std::vector<ocean::SoundPerson> m_audible; // scratch
    std::unique_ptr<ocean::AudioRecorder> m_recorder;
    std::unique_ptr<ocean::AudioDevice> m_audio;

    ocean::PbfSettings m_pendingSettings; // resolution changes apply on reset
    ocean::Island m_homeIsland;

    uint16_t m_watchedShip = 0;
    std::string m_watch;         // species the camera follows; empty = none
    bool m_rebuildWorld = false; // world settings changed
    bool m_showUI = true;
    bool m_vsync = true;
    int m_quality = 2;
    struct Splash {
        glm::vec2 position{0.0f};
        double time = -1e9; // sea clock
        float strength = 0.0f;
    };
    std::array<Splash, 4> m_splashes; // ring buffer
    size_t m_nextSplash = 0;
    float m_splashRadius = 2.5f;
    float m_splashStrength = 7.0f;
    uint64_t m_frameNumber = 0;
    std::vector<float> m_frameTimes; // --probe: milliseconds, since it was printed last
    float m_worstCpu = 0.0f;
};

} // namespace game
