#include "OceanGame.hpp"

#include "WorldSettings.hpp"

#include <engine/items/Pet.hpp>
#include <engine/homestead/Office.hpp>
#include <engine/homestead/Homesteads.hpp>
#include <engine/homestead/Showcase.hpp>
#include <engine/boats/Damage.hpp>
#include <engine/boats/Gunnery.hpp>
#include <engine/boats/Stranding.hpp>
#include <engine/core/Log.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/Noise.hpp>
#include <engine/world/Scatter.hpp>
#include <engine/world/WorldColliders.hpp>
#include <engine/rhi/Device.hpp>
#include <engine/rhi/GpuProfiler.hpp>

#include <chrono>
#include <format>
#include <thread>

#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <ranges>
#include <string>

namespace game {

namespace {

ocean::ApplicationDesc makeAppDesc(const LaunchOptions& options) {
    ocean::ApplicationDesc desc;
    desc.window.title = "Fairwinds";
    desc.window.width = 1600;
    desc.window.height = 900;
#ifndef NDEBUG
    desc.enableValidation = true;
#else
    desc.enableValidation = options.validation;
#endif
    desc.fixedTimestep = 1.0 / 100.0;
    for (const auto& [name, value] : options.simOverrides)
        if (name == "rate") desc.fixedTimestep = 1.0 / static_cast<double>(value);
    desc.maxFixedStepsPerFrame = 3;
    return desc;
}

// First point below the water walking outward from an island's centre.
glm::vec2 findShore(const ocean::WorldGenerator& world, const ocean::Island& island, glm::vec2 dir) {
    for (float r = island.radius * 0.3f; r < island.influenceRadius(world.params()); r += 0.5f) {
        const glm::vec2 p = island.center + dir * r;
        if (world.height(p) < -0.2f) return p;
    }
    return island.center + dir * island.radius;
}

} // namespace

OceanGame::OceanGame(const LaunchOptions& options) : Application(makeAppDesc(options)), m_options(options) {
    if (options.particleSpacing) m_pendingSettings.particleSpacing = std::clamp(*options.particleSpacing, 0.15f, 0.6f);
    m_showUI = !options.hideUI;
    for (const auto& [name, value] : options.simOverrides) {
        ocean::PbfSettings& ps = m_pendingSettings;
        if (name == "iterations") ps.solverIterations = static_cast<int>(value);
        else if (name == "xsph") ps.xsphViscosity = value;
        else if (name == "omega") ps.overRelaxation = value;
        else if (name == "vorticity") ps.vorticity = value;
        else if (name == "relaxation") ps.relaxation = value;
        else if (name == "scorr") ps.artificialPressure = value;
        else if (name == "friction") ps.terrainFriction = value;
        else if (name == "spacing") ps.particleSpacing = value;
        else if (name == "kernel") ps.kernelRatio = value;
        else if (name == "wind" || name == "winddir" || name == "swell" || name == "surf" || name == "period" || name == "waves" || name == "chop" || name == "stormwaves") {
        } // makeSessionConfig()
        else if (name == "particles") {
        } // applied in createWorld()
        else if (name == "fog" || name == "haze" || name == "bloom" || name == "exposure" || name == "cartoon" || name == "outlines") {
        } // render settings, applied below
        else if (name != "rate") ocean::log::warn("Unknown --sim setting '{}'", name);
    }
    m_config = makeSessionConfig(options);
    m_interactive = !options.cameraPreset && options.watch.empty() && options.flySpeed == 0.0f && !options.screenshotPath && !options.hideUI;
    m_worldParams = m_config.world;

    m_renderer = std::make_unique<ocean::WorldRenderer>(device(), uploadQueue(), deletionQueue(), jobs(),
                                                        swapchain().format());
    m_renderer->settings().debugView = static_cast<ocean::DebugView>(std::clamp(options.debugView, 0, 4));
    if (m_interactive) { // pictures and tests look the same for everybody
        PlayerSettings settings = playerSettings();
        // Until the player chooses, an integrated GPU (most laptops) starts with less detail.
        if (device().properties().deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            settings.quality = static_cast<float>(ocean::GraphicsQuality::Low);
            settings.renderScale = 0.75f;
        }
        settings.load(m_menu.preferences);
        apply(settings);
    }
    if (options.quality) ocean::applyQuality(m_renderer->settings(), static_cast<ocean::GraphicsQuality>(*options.quality)), m_quality = *options.quality;
    if (options.renderScale) m_renderer->settings().renderScale = *options.renderScale;
    if (options.noVsync) setPresentMode(ocean::rhi::PresentMode::Mailbox), m_vsync = false;
    for (const auto& [name, value] : options.simOverrides) {
        ocean::RenderSettings& rs = m_renderer->settings();
        if (name == "fog") rs.fogBankDensity = value;
        else if (name == "haze") rs.hazeDensity = value;
        else if (name == "bloom") rs.bloomStrength = value;
        else if (name == "cartoon") rs.cartoon = std::clamp(value, 0.0f, 1.0f);
        else if (name == "outlines") rs.outlines = std::clamp(value, 0.0f, 1.0f);
        else if (name == "exposure") m_dayNight.settings().exposureBias = value;
    }
    createWorld();
    m_watch = options.watch;
    m_playing = !options.cameraPreset && options.watch.empty() && options.flySpeed == 0.0f;
    if (m_playing) m_showUI = false;
    m_noClip = m_playing && options.noClip;
    if (options.thirdPerson) m_viewMode = ViewMode::ThirdPerson;
    applyCameraPreset(options.cameraPreset.value_or(0));
    if (!options.stage.empty() || !options.muster.empty()) m_fovY = glm::radians(16.0f); // from far away, so that the row looks straight
    if (!options.muster.empty()) m_camera.lookAt(m_camera.position(), m_camera.position() + glm::vec3(m_camera.forward().x, 0.0f, m_camera.forward().z)); // level
    m_tool = static_cast<ocean::Tool>(std::clamp(options.tool, 0, static_cast<int>(ocean::Tool::Count) - 1));
    if (options.recordAudio) {
        m_sounds.wait();
        m_recorder = std::make_unique<ocean::AudioRecorder>(m_mixer, *options.recordAudio);
    } else if (!options.mute && !options.screenshotPath) {
        m_audio = std::make_unique<ocean::AudioDevice>(m_mixer);
    }

    if (m_interactive) {
        if (options.name.empty()) m_options.name = m_menu.name();
        else m_menu.setName(options.name);
    }
    const bool scripted = options.host || options.autosail || options.atAnchor || options.shipAt || options.crew > 0 || options.treasureMap || options.gold > 0 || options.standing > 0 || options.holes > 0 || options.flood > 0.0f || options.fullStore || !options.give.empty() || !options.rod.empty() || !options.weapon.empty() || !options.fish.empty() || options.finds || !options.gather.empty() || !options.dive.empty();
    m_config.chooseShip = (m_config.chooseShip && m_interactive && !scripted) || options.show == "ship"; // pictures and tests start at once
    m_firstConfig = m_config;
    if (!options.join.empty()) join(options.join);
    else if (options.show.starts_with("shipyard")) designShip(ocean::ShipDesign{.name = "Sea Cloud", .type = static_cast<uint16_t>(std::ranges::find(ocean::shipTypes(), "royal-clipper-bare", &ocean::BoatType::id) - ocean::shipTypes().begin()), .pieces = {}});
    else if (!options.saved.empty()) {
        const auto folder = worldsFolder();
        const auto worlds = savedWorlds(folder);
        const auto it = std::ranges::find(worlds, options.saved, &SavedWorld::name);
        const std::string name = options.saved.substr(0, kMaxWorldName);
        hostWorld(it != worlds.end() ? Menu::Choice{.path = it->path, .name = it->name} : Menu::Choice{.path = pathForWorld(folder, name), .name = name, .fresh = true, .first = worlds.empty()});
        if (!hosting()) openMenu(Menu::Page::Worlds);
    } else if (m_interactive && !scripted) openMenu(Menu::Page::Title);
    else host();
}

// -------------------------------------------------------------------------------------------------
// Multiplayer

void OceanGame::stopServing() {
    m_keeper.reset();
    m_server.reset();
}

// From an empty deck to a server that runs. False: m_networkMessage says why not.
bool OceanGame::serve(ocean::SessionConfig config, const std::filesystem::path& path, const std::string& name, const std::optional<ocean::ShipDesign>& design) {
    m_client.reset();
    m_crew.clear();
    stopServing();
    m_lookup = {};
    m_networkMessage.clear();
    m_ownConfig.reset();
    config.sea.weather.previous = config.sea.weather.mode;
    config.sea.weather.changedAt = -1e9;
    auto server = std::make_unique<ocean::GameServer>(config);
    if (design) server->setDesign(*design);
    auto keeper = path.empty() ? nullptr : std::make_unique<Keeper>(path, m_options.saveInterval, name);
    if (keeper && !keeper->load(*server, config.world.seed)) {
        m_networkMessage = "The world cannot be read from the disk.";
        return false;
    }
    const ocean::SessionConfig resumed = server->config(); // its clock goes on from where it was
    if (!server->start(m_options.port, true)) {
        m_networkMessage = "No free network port";
        return false;
    }
    if (keeper && !keeper->begin(*server)) {
        m_networkMessage = "The world cannot be saved: its old file would be lost.";
        return false;
    }
    m_server = std::move(server);
    if (keeper) m_keeper = std::make_unique<KeeperThread>(std::move(keeper), *m_server);
    const bool elsewhere = !ocean::sameWorld(m_config, resumed);
    m_config = resumed;
    m_clock = m_server->time();
    m_ocean->setWaveSettings(m_config.sea.waves);
    if (elsewhere) {
        m_worldParams = m_config.world;
        createWorld();
    }
    return true;
}

void OceanGame::hostWorld(const Menu::Choice& world) {
    ocean::SessionConfig config = m_firstConfig;
    config.docked = true;
    if (world.fresh) {
        if (!world.first) { // the first is the one behind the menu
            std::random_device dice;
            config.world.seed = dice() % 1'000'000u;
            config.world.homeType = static_cast<int>(dice() % config.world.types.size());
        }
    } else {
        ocean::WorldSave save;
        if (ocean::readWorldSave(world.path, save) != ocean::LoadResult::Loaded) {
            m_networkMessage = "The world cannot be read from the disk.";
            return;
        }
        if (!ocean::decodeWorld(save.world, config.world)) config.world.seed = save.seed; // from an older version: see GameServer::resume
    }
    if (serve(config, world.path, world.name)) connectTo({0x7f000001, m_server->port()});
}

// Nothing but a ship to furnish, lying off the home island in fair weather.
void OceanGame::designShip(const std::optional<ocean::ShipDesign>& design) {
    ocean::SessionConfig config = m_firstConfig;
    config.designing = true;
    config.chooseShip = !design;
    config.traders = 0;
    config.damage = false;
    config.docked = true;
    config.sea.weather.mode = ocean::WeatherMode::Clear;
    config.setHours(config.startTime, 11.0);
    config.clockPaused = true;
    if (!m_ownConfig) m_ownConfig = m_config; // what the menu goes back to
    const auto own = m_ownConfig;
    if (serve(config, {}, "", design)) connectTo({0x7f000001, m_server->port()});
    m_ownConfig = own;
}

// The ship of the crew that we are aboard of, with her furniture.
std::pair<const ocean::BoatState*, const ocean::FittedBoat*> OceanGame::shipToSave() const {
    if (!m_client || !m_client->playing()) return {};
    const uint16_t aboard = m_client->predicted().boat;
    const ocean::BoatState* boat = aboard && !ocean::isTrader(aboard) ? ocean::findBoat(m_client->boats(), aboard) : nullptr;
    const auto ship = std::ranges::find(m_client->ships(), aboard, &ocean::FittedBoat::boat);
    if (!boat || boat->spec().tender || ship == m_client->ships().end()) return {};
    return {boat, &*ship};
}

void OceanGame::host() {
    ocean::SessionConfig config = m_config;
    config.setHours(config.startTime, m_config.hoursAt(m_clock)); // the new server's clock starts at zero
    config.docked = !m_options.atAnchor && !m_options.shipAt && !m_options.autosail;
    if (!serve(config, m_options.saveFile, "")) return;
    if (m_options.shipAt)
        m_server->modifyBoats([at = *m_options.shipAt](std::vector<ocean::BoatState>& boats) {
            boats.front().position = {at.x, 0.0f, at.y};
            boats.front().holding = false;
            boats.front().cable = 0.0f;
        });
    if (m_options.autosail)
        m_server->modifyBoats([](std::vector<ocean::BoatState>& boats) {
            for (ocean::BoatState& b : boats) {
                b.holding = false;
                b.cable = 0.0f;
                for (auto& sail : b.sails) sail.lowered = 1.0f;
            }
        });
    connectTo({0x7f000001, m_server->port()});
    for (int i = 0; i < m_options.crew; ++i) {
        m_crew.push_back(std::make_unique<ocean::GameClient>(jobs()));
        m_crew.back()->setLook(ocean::Appearance::random(static_cast<uint32_t>(i) * 31u + 5u));
        m_crew.back()->connect({0x7f000001, m_server->port()}, std::array{"Bo", "Cy", "Dee", "Edda", "Finn"}[static_cast<size_t>(i) % 5], m_options.net);
    }
}

void OceanGame::join(const std::string& address) {
    if (!m_ownConfig) {
        m_ownConfig = m_config;
        m_ownConfig->setHours(m_config.startTime, m_config.hoursAt(m_clock));
    }
    m_client.reset();
    m_crew.clear();
    stopServing();
    m_soundscape.reset();
    m_networkMessage.clear();
    m_menu.setAddress(address);
    // Looking up a name can take seconds. The thread owns all it uses, so nobody has to wait for it.
    std::promise<std::optional<ocean::NetAddress>> found;
    m_lookup = found.get_future();
    std::thread([address, promise = std::move(found)]() mutable { promise.set_value(ocean::resolveAddress(address, ocean::kDefaultPort)); }).detach();
    if (m_interactive) openMenu(Menu::Page::Connecting);
}

void OceanGame::connectTo(const ocean::NetAddress& server) {
    if (m_interactive && m_menu.preferences.look) m_look = *m_menu.preferences.look;
    m_client = std::make_unique<ocean::GameClient>(jobs());
    m_configSeen = m_worldSeen = 0;
    m_client->setLook(m_look);
    if (!m_client->connect(server, m_options.name, m_options.net)) m_networkMessage = "This computer cannot open a network connection.";
    ocean::log::info("Joining {}", server.toString());
}

void OceanGame::finishJoining() {
    if (m_lookup.valid() && m_lookup.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        if (const auto server = m_lookup.get()) {
            connectTo(*server);
        } else {
            m_networkMessage = "There is no such address.";
            ocean::log::error("Cannot find the server");
        }
    }
    if (m_menu.page() == Menu::Page::Connecting && m_client && m_client->playing() && m_client->status() == ocean::GameClient::Status::Playing) {
        m_menu.preferences.remember(m_menu.address());
        m_menu.preferences.save();
        closeMenu();
    }
}

void OceanGame::leave() {
    m_client.reset();
    m_crew.clear();
    stopServing();
    m_lookup = {};
    m_networkMessage.clear();
    m_configSeen = m_worldSeen = 0;
    if (m_ownConfig) {
        const bool rebuild = !ocean::sameWorld(m_config, *m_ownConfig);
        m_config = *std::exchange(m_ownConfig, std::nullopt);
        m_clock = m_config.startTime;
        m_ocean->setWaveSettings(m_config.sea.waves);
        if (rebuild) {
            m_worldParams = m_config.world;
            createWorld();
        }
    }
    m_soundscape.reset(); // it only follows a running game
    m_noClip = m_flying = false;
    m_playing = true;
    m_showUI = false;
    applyCameraPreset(0);
}

void OceanGame::openMenu(Menu::Page page) {
    captureMouse(false);
    m_menu.open(page);
}

void OceanGame::closeMenu() {
    m_menu.close();
    captureMouse(m_playing);
}

void OceanGame::doMenuAction(Menu::Action action) {
    switch (action) {
    case Menu::Action::None: break;
    case Menu::Action::Host:
        hostWorld(m_menu.choice());
        if (hosting()) closeMenu();
        break;
    case Menu::Action::Join:
        m_options.name = m_menu.preferences.name = m_menu.name();
        m_menu.preferences.save();
        join(m_menu.address());
        break;
    case Menu::Action::Cancel:
        leave();
        openMenu(Menu::Page::Join);
        break;
    case Menu::Action::Resume: closeMenu(); break;
    case Menu::Action::Leave:
        leave();
        openMenu(Menu::Page::Title);
        break;
    case Menu::Action::Quit: requestQuit(); break;
    case Menu::Action::Design:
        designShip(m_menu.design());
        if (hosting()) closeMenu();
        break;
    case Menu::Action::SaveShip:
        if (const auto [boat, ship] = shipToSave(); ship) {
            ocean::ShipDesign design = ocean::designOf(boat->type, ship->fittings);
            design.name = m_menu.designName();
            m_menu.shipSaved(saveDesign(designsFolder(), std::move(design)));
        }
        break;
    case Menu::Action::Crews:
        closeMenu();
        if (m_client && m_client->playing()) m_joinPanel.open();
        break;
    case Menu::Action::BringShip:
        if (m_client && m_menu.design()) m_client->bringShip(*m_menu.design());
        break;
    case Menu::Action::EmptyShip: m_order = ocean::orderFor(ocean::Order::EmptyShip, 0); break;
    case Menu::Action::FurnishShip: m_order = ocean::orderFor(ocean::Order::FurnishShip, 0); break;
    }
}

PlayerSettings OceanGame::playerSettings() const {
    const ocean::RenderSettings& rs = m_renderer->settings();
    return {.sound = m_volume, .interfaceSize = m_interfaceSize, .fieldOfView = glm::degrees(m_fovY), .brightness = m_dayNight.settings().exposureBias, .cartoon = rs.cartoon, .outlines = rs.outlines,
            .mouse = m_mouseSpeed, .vsync = m_vsync, .quality = static_cast<float>(m_quality), .renderScale = rs.renderScale, .compassAboard = m_adventureHud.compassAboard, .showSelf = m_adventureHud.showSelf};
}

void OceanGame::apply(const PlayerSettings& s) {
    m_volume = s.sound;
    uiSize() = m_interfaceSize = s.interfaceSize;
    m_fovY = glm::radians(s.fieldOfView);
    m_dayNight.settings().exposureBias = s.brightness;
    m_renderer->settings().cartoon = s.cartoon;
    m_renderer->settings().outlines = s.outlines;
    m_mouseSpeed = s.mouse;
    m_vsync = s.vsync;
    setPresentMode(m_vsync ? ocean::rhi::PresentMode::Fifo : ocean::rhi::PresentMode::Mailbox);
    m_quality = std::clamp(static_cast<int>(std::lround(s.quality)), 0, 2);
    ocean::applyQuality(m_renderer->settings(), static_cast<ocean::GraphicsQuality>(m_quality));
    m_renderer->settings().renderScale = std::clamp(s.renderScale, 0.5f, 1.0f);
    m_adventureHud.compassAboard = s.compassAboard;
    m_adventureHud.showSelf = s.showSelf;
}

void OceanGame::showAtOnce() {
    const std::string& page = m_options.show;
    if (page.empty() || page == "ship" || m_showStep > 2) return;
    using enum Menu::Page;
    for (const auto& [name, menu] : {std::pair("title", Title), std::pair("worlds", Worlds), std::pair("join", Join), std::pair("connecting", Connecting), std::pair("pause", Pause), std::pair("settings", Settings), std::pair("creator", Look), std::pair("ships", Ships)})
        if (page == name) {
            m_showStep = 3;
            return openMenu(menu);
        }
    // The others only work where they belong: go there first
    if (!hosting() || !m_client || !m_client->playing() || !m_client->simulation()) return;
    if (page.starts_with("land")) return void(showLand());
    if (page.starts_with("shipyard")) {
        if (m_client->ships().empty()) return;
        m_showStep = 3;
        return page == "shipyard" ? openMenu(Menu::Page::Ships) : m_furniture.open(FurniturePanel::View::Store);
    }
    const ocean::PlayerState& self = m_client->predicted();
    if (page == "crews" || page == "tags") { // with --crew: the second sails on a ship of their own, and the third with them
        ocean::PlayerControls k;
        if (m_crew.size() < 3 || !m_crew[2]->playing() || ++m_landWait < 60) return;
        const uint16_t theirs = m_crew[1]->predicted().ship;
        const auto tell = [&](size_t who, ocean::Order what, uint8_t which, uint16_t extra) { k.order = ocean::orderFor(what, which), k.extra = extra, m_crew[who]->update(0.02f, k); };
        if (m_showStep == 0) {
            const auto junk = static_cast<uint8_t>(std::ranges::find(ocean::shipTypes(), "junk", &ocean::BoatType::id) - ocean::shipTypes().begin());
            tell(0, ocean::Order::SailWith, 0, 1), tell(1, ocean::Order::SailOwn, junk, 0), m_showStep = 1, m_landWait = 0;
        } else if (theirs > 1 && m_showStep == 1) tell(2, ocean::Order::SailWith, 0, theirs), m_showStep = 2, m_landWait = 0;
        else if (m_showStep == 2) {
            m_showStep = 3;
            if (page == "crews") m_joinPanel.open();
            else if (const ocean::BoatState* ship = ocean::findBoat(m_client->boats(), theirs)) { // Bo is on a visit there
                m_server->movePlayer(m_crew[0]->id(), m_crew[1]->predicted().position, theirs);
                const glm::vec3 to = ship->position - ocean::worldPose(self, m_client->boats()).position;
                const ocean::BoatState* under = ocean::findBoat(m_client->boats(), self.boat);
                m_server->movePlayer(m_client->id(), m_client->boats().front().spec().stations.front().stand);
                m_lookAtOnce = glm::vec2(std::atan2(to.x, to.z) - (under ? under->heading() : 0.0f), 0.02f);
            }
        }
        return;
    }
    if (page == "gestures" || page == "tunes" || page.starts_with("emote")) { // "emote3": that one of emotes()
        if (m_showStep == 0) {
            if (page == "tunes") m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.hand(m_client->id(), ocean::itemType("fiddle"), 0); });
            m_showStep = 1;
        } else if (page.starts_with("emote")) m_order = ocean::orderFor(ocean::Order::Emote, static_cast<uint8_t>(std::atoi(page.c_str() + 5))), m_showStep = 3;
        else if (page != "tunes" || self.carrying) m_wheel.open(), m_showStep = 3;
        return;
    }
    if (page == "busking") { // in a village, with a fiddle
        const auto life = m_client->colliders()->life(m_homeIsland);
        if (!life || !m_homeIsland.village) return;
        if (m_showStep == 0) {
            const glm::vec2 p = m_homeIsland.square - 4.5f * m_homeIsland.villageDir;
            m_server->movePlayer(m_client->id(), {p.x, m_client->world()->height(p) + 0.2f, p.y}, uint16_t{0});
            m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.hand(m_client->id(), ocean::itemType("fiddle"), 0); });
            m_showStep = 1;
        } else if (self.carrying && !self.boat && self.grounded) m_order = ocean::orderFor(ocean::Order::Play, 1), m_showStep = 3;
        return;
    }
    if (page == "bag" || page == "belt") { // "bag": with a good many things in it
        if (m_showStep == 0) {
            m_server->givePack(m_client->id(), [](ocean::Pack& p) {
                for (const char* id : {"spyglass", "ship-lantern", "fiddle", "weapon-pistol", "axe", "rod-ash", "watering-can", "insect-net", "pickaxe", "candle-lantern", "paper-lantern", "bullseye-lantern", "glow-jar", "storm-lantern", "concertina", "tin-whistle", "hand-drum", "weapon-cutlass", "weapon-longbow", "weapon-musket"}) p.add(ocean::itemType(id));
            });
            m_showStep = 1;
        } else if (self.pack.find(ocean::Tool::Spyglass)) {
            m_chosen = 5, m_showStep = 3;
            if (page == "bag") m_pack.open();
        }
        return;
    }
    if (page == "store") {
        m_showStep = 3;
        return m_furniture.open(FurniturePanel::View::Store);
    }
    if (page == "basket" || page.starts_with("book")) {
        if (m_client->tackle().revision == 0 || m_client->forage().revision == 0) return;
        m_showStep = 3;
        const auto pages = ocean::bookPages();
        const auto it = std::ranges::find_if(pages, [&](const ocean::BookPage& p) { return page == std::string("book-") + p.island; });
        return m_book.open(page == "basket" ? 0 : it != pages.end() ? static_cast<size_t>(it - pages.begin()) + 1 : BookPanel::kFishPage);
    }
    if (page == "tackle" || page == "bobbers") {
        if (m_client->tackle().revision == 0) return;
        m_showStep = 3;
        return m_tacklePanel.open(page == "tackle" ? 0 : 1);
    }
    if (page == "chart" || page == "chart-port") { // with a course: round to the far side of the island, and back into port
        for (const ocean::FittedBoat& ship : m_client->ships())
            for (const ocean::Fitting& f : ship.fittings)
                if (m_showStep == 0 && ship.boat == self.boat && f.spec().furniture() && ocean::chartSheet(ocean::kPieces[static_cast<size_t>(f.spec().piece)].kind)) {
                    m_server->movePlayer(m_client->id(), f.position + glm::vec3(0.0f, 0.0f, 0.9f));
                    m_showStep = 1;
                    if (page == "chart-port")
                        m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
                            a.addMark(m_homeIsland.center - 0.8f * m_homeIsland.radius * m_homeIsland.villageDir);
                            if (const auto port = ocean::portOf(m_homeIsland, nullptr)) a.addMark(*port, true);
                        });
                }
        if (m_showStep == 1 && ocean::atChart(self, m_client->ships())) m_chart.open(), m_showStep = 3;
        return;
    }
    if (page == "range") {
        const auto layout = m_client->colliders() ? m_client->colliders()->layoutSoon(m_homeIsland) : nullptr;
        if (!layout) return;
        m_showStep = 3;
        if (layout->targets.empty()) return;
        const ocean::IslandLayout::Target& t = layout->targets.front();
        const glm::vec3 there = t.centre + 8.0f * glm::vec3(std::sin(t.yaw), 0.0f, std::cos(t.yaw));
        const ocean::BoatState* ship = self.boat ? ocean::findBoat(m_client->boats(), self.boat) : nullptr;
        m_server->movePlayer(m_client->id(), ship ? ship->toLocal(there) : there);
        m_practice = t.centre;
        return;
    }
    if (page == "options" && m_showStep == 1) { // things at the merchant's feet, and eyes on them
        const auto layout = m_client->colliders()->layoutSoon(m_homeIsland);
        const auto t = layout ? std::ranges::find(layout->people, ocean::TownRole::Merchant, &ocean::Townsperson::role) : std::vector<ocean::Townsperson>::const_iterator{};
        if (!layout || t == layout->people.end() || self.boat || glm::length(self.position - t->position) > 3.0f) return;
        m_showStep = 3;
        const glm::vec3 to = glm::normalize(self.position - t->position), side{to.z, 0.0f, -to.x};
        m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            a.spawn(ocean::itemType("captain-chest"), t->position + 0.6f * to + 0.35f * side + glm::vec3(0.0f, 0.3f, 0.0f), 0, 350);
            a.spawn(ocean::itemType("rum-keg"), t->position + 0.6f * to - 0.45f * side + glm::vec3(0.0f, 0.3f, 0.0f));
        });
        m_lookAtOnce = glm::vec2(std::atan2(-to.x, -to.z), -0.35f);
        return;
    }
    if (page == "bunk") { // of the first of the hired hands
        const ocean::BoatState* ship = self.boat ? ocean::findBoat(m_client->boats(), self.boat) : nullptr;
        const auto fitted = ship ? std::ranges::find(m_client->ships(), ship->id, &ocean::FittedBoat::boat) : m_client->ships().end();
        if (fitted == m_client->ships().end() || m_client->crew().hands.empty()) return;
        const auto own = ocean::bedOf(ship->spec(), fitted->fittings, m_client->crew().hands.front().id);
        if (!own) return;
        const auto bed = std::ranges::find(fitted->fittings, own->fitting, &ocean::Fitting::id);
        const glm::quat q = glm::angleAxis(bed->yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::vec3 heels = bed->position + q * ocean::uses()[own->use].at;
        const glm::vec3 there = heels + q * glm::angleAxis(ocean::uses()[own->use].yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::vec3(ocean::uses()[own->use].at.x > 0.5f ? -1.2f : 0.0f, 0.0f, ocean::uses()[own->use].at.x > 0.5f ? -0.3f : 1.3f);
        if (m_showStep == 0) {
            m_server->movePlayer(m_client->id(), {there.x, bed->position.y + 0.1f, there.z}), m_showStep = 1;
            return;
        }
        if (glm::length(glm::vec2(self.position.x - there.x, self.position.z - there.z)) > 0.5f) return;
        const glm::vec3 to = heels - self.position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
        m_lookAtOnce = glm::vec2(std::atan2(to.x, to.z), std::atan2(to.y, std::hypot(to.x, to.z)));
        m_showStep = 3;
        return;
    }
    if (page.starts_with("castaway")) { // one of the hands on the beach, and the player next to them
        const auto& stranded = m_client->crew().castaways;
        if (stranded.empty() && !m_client->crew().hands.empty() && m_showStep == 0) {
            const glm::vec2 out = glm::normalize(glm::vec2(self.position.x, self.position.z) + glm::vec2(0.1f)), from = m_homeIsland.center - (m_homeIsland.radius * 1.6f + 60.0f) * out;
            glm::vec2 at = from;
            while (glm::length(at - m_homeIsland.center) > 5.0f && m_client->world()->height(at) < 1.0f) at += out;
            m_server->maroon(ocean::kFirstHand, {at.x, m_client->world()->height(at), at.y}, page == "castaway-talk");
            m_showStep = 1;
        } else if (!stranded.empty() && m_showStep == 1) {
            const glm::vec2 b{stranded.front().beach.x, stranded.front().beach.z}, in = glm::normalize(m_homeIsland.center - b), side{-in.y, in.x}, there = b + 2.2f * side + 1.0f * in;
            m_server->movePlayer(m_client->id(), {there.x, m_client->world()->height(there) + 0.2f, there.y}, uint16_t{0});
            m_showStep = 2;
        } else if (m_showStep == 2 && !stranded.empty() && glm::length(self.position - stranded.front().beach) < 4.0f) {
            const glm::vec3 to = stranded.front().beach - self.position;
            m_lookAtOnce = glm::vec2(std::atan2(to.x, to.z), -0.08f);
            if (page == "castaway-talk") m_crewPanel.talkTo(stranded.front().hand.id);
            m_showStep = 3;
        }
        return;
    }
    if (page.starts_with("manifest") || page == "stores") { // the board, what is on it, and the shelves
        const ocean::BoatState* ship = self.boat ? ocean::findBoat(m_client->boats(), self.boat) : nullptr;
        if (!ship || !ship->spec().manifest) return;
        if (m_showStep == 0) {
            glm::vec4 before = *ship->spec().manifest;
            if (page == "stores")
                for (const ocean::Furnishing& f : ship->spec().furnishings)
                    if (ocean::keeps(f.kind, ocean::Provision::Food)) before = {f.at, f.yaw};
            m_server->movePlayer(m_client->id(), glm::vec3(before) + (page == "stores" ? 1.5f : 1.1f) * glm::vec3(std::sin(before.w), 0.0f, std::cos(before.w)) + glm::vec3(0.0f, 0.1f, 0.0f));
            m_lookAtOnce = glm::vec2(before.w + glm::pi<float>(), page == "stores" ? -0.35f : -0.10f);
            if (page == "manifest")
                m_server->modifyAdventure([](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
                    for (const char* id : {"timber", "fruit-crate", "fruit-crate", "spice-box", "rum-keg"}) a.stow(ocean::itemType(id));
                    a.stockGalley(3);
                });
            m_showStep = 1;
        } else if (page == "manifest" && ocean::atManifest(self, m_client->boats())) m_manifest.open(), m_showStep = 3;
        return;
    }
    if (page.starts_with("crew") || page == "jobs" || page == "jobs-crew" || page == "job-board") {
        const bool aboard = page.starts_with("crew");
        const ocean::BoatState* ship = self.boat ? ocean::findBoat(m_client->boats(), self.boat) : nullptr;
        const auto layout = m_client->colliders() ? m_client->colliders()->layoutSoon(m_homeIsland) : nullptr;
        if (page == "crew-talk") { // go and find them
            const auto hand = std::ranges::find(m_client->others(), ocean::kFirstHand, &ocean::PlayerSnapshot::id);
            if (hand == m_client->others().end() || !ship || m_client->crew().hands.empty()) return;
            if (m_showStep++ == 0) m_server->movePlayer(m_client->id(), hand->state.position + glm::vec3(0.3f, 0.05f, -1.7f)), m_lookAtOnce = glm::vec2(0.0f, -0.05f);
            else if (glm::length(hand->state.position - self.position) < 4.0f) m_crewPanel.talkTo(ocean::kFirstHand), m_showStep = 3;
            else if (m_showStep > 1) m_showStep = 0; // they have walked on
            return;
        }
        if (m_showStep == 0) {
            const std::optional<glm::vec4> board = aboard ? ship ? ship->spec().crewBoard : std::nullopt : layout ? layout->jobBoard : std::nullopt;
            if (!board) return;
            const glm::vec3 there = glm::vec3(*board) + 1.7f * glm::vec3(std::sin(board->w), 0.0f, std::cos(board->w)) + glm::vec3(0.0f, 0.1f, 0.0f);
            m_server->movePlayer(m_client->id(), !aboard && ship ? ship->toLocal(there) : there);
            m_lookAtOnce = glm::vec2(board->w + glm::pi<float>() - (!aboard && ship ? ship->heading() : 0.0f), -0.10f);
            m_showStep = 1;
        } else if (aboard ? ocean::atCrewBoard(self, m_client->boats()) : ocean::atJobBoard(self, m_client->boats(), *m_client->simulation()).has_value()) {
            if (page == "crew") m_crewPanel.openBoard();
            else if (page != "crew-board" && page != "job-board") m_crewPanel.openJobs(page == "jobs-crew" ? 1 : 0);
            m_showStep = 3;
        }
        return;
    }
    const auto role = page == "shop" ? ocean::TownRole::FurnitureSeller : page == "barber" ? ocean::TownRole::Barber : page.starts_with("weapon") ? ocean::TownRole::Weaponsmith : page.starts_with("harbour") ? ocean::TownRole::HarbourMaster : ocean::TownRole::Merchant;
    if (m_showStep == 0) {
        const auto layout = m_client->colliders() ? m_client->colliders()->layoutSoon(m_homeIsland) : nullptr;
        if (!layout) return;
        for (const ocean::Townsperson& t : layout->people)
            if (t.role == role) {
                const glm::vec3 there = t.position + (role == ocean::TownRole::Barber ? -1.2f : 1.4f) * glm::vec3(std::sin(t.yaw), 0.0f, std::cos(t.yaw)) + glm::vec3(0.0f, 0.1f, 0.0f);
                const ocean::BoatState* ship = self.boat ? ocean::findBoat(m_client->boats(), self.boat) : nullptr;
                m_server->movePlayer(m_client->id(), ship ? ship->toLocal(there) : there);
            }
        m_showStep = 1;
    } else if (ocean::nearTownsperson(self, role, m_client->boats(), *m_client->simulation())) {
        if (page == "shop") m_furniture.open(FurniturePanel::View::Shop);
        else if (page == "barber") sitDown();
        else if (role == ocean::TownRole::Weaponsmith) m_weaponPanel.open(page == "weapon-upgrades" ? 1 : page == "weapon-ammunition" ? 2 : 0);
        else if (role == ocean::TownRole::HarbourMaster) m_harbour.open(page == "harbour-sails" ? 1 : page == "harbour-ship" ? 2 : page == "harbour-tools" ? 3 : 0);
        else m_trade.open(page == "trade-tools" ? 4 : page == "deliveries" ? 1 : page == "tackle-shop" ? 2 : page == "finds" ? 3 : 0);
        m_showStep = 3;
    }
}

void OceanGame::fishAlone(ocean::PlayerControls& controls) {
    const ocean::PlayerState& p = m_client->predicted();
    const ocean::BoatState* ship = ocean::findBoat(m_client->boats(), p.boat);
    if (!ship) return;
    if (!p.rod) { // from the rack
        const auto fitted = std::ranges::find(m_client->ships(), ship->id, &ocean::FittedBoat::boat);
        if (fitted == m_client->ships().end()) return;
        const auto rack = std::ranges::find_if(fitted->fittings, [](const ocean::Fitting& f) { return f.spec().furniture() && ocean::kPieces[static_cast<size_t>(f.spec().piece)].kind == ocean::Furniture::RodRack; });
        if (rack == fitted->fittings.end()) return;
        if (++m_fishStep == 2) m_server->movePlayer(m_client->id(), rack->position + 1.1f * glm::vec3(std::sin(rack->yaw), 0.0f, std::cos(rack->yaw)));
        controls.look = {std::remainder(rack->yaw + glm::pi<float>() - m_client->lookYaw(), glm::two_pi<float>()), -0.55f - m_client->lookPitch()};
        if (m_fishStep == 150) controls.order = ocean::orderFor(ocean::Order::TakeRod, static_cast<uint8_t>(ocean::RodKind::Ash)), m_fishStep = -60;
        return;
    }
    const auto& deck = ship->spec().stations.front().stand; // the helm is aft on every ship
    if (++m_fishStep == 2) m_server->movePlayer(m_client->id(), {0.35f, deck.y, ship->spec().hull.zMin() + 1.4f});
    if (m_fishStep < 60) controls.look = {std::remainder(glm::pi<float>() - m_client->lookYaw(), glm::two_pi<float>()), -0.12f - m_client->lookPitch()};
    controls.tool = m_tool = ocean::Tool::Rod;
    const auto line = m_client->line();
    if (line && line->phase == ocean::LinePhase::Fight) { // looks at it, a little against its run
        const glm::vec3 at = ship->toLocal(line->fish) - p.position, way = glm::conjugate(ship->rotation) * line->velocity;
        const float across = way.x * at.z - way.z * at.x, lean = 0.35f * glm::clamp(across / (1.0f + glm::length(at)), -1.0f, 1.0f);
        controls.look = {0.05f * std::remainder(std::atan2(at.x, at.z) - lean - m_client->lookYaw(), glm::two_pi<float>()), 0.0f};
    }
    controls.act = line ? line->phase == ocean::LinePhase::Bite || (line->phase == ocean::LinePhase::Fight && line->tension < 0.75f) : !p.carrying && m_fishStep > 70 && p.charge >= 0.0f && p.charge < 0.75f && !p.lineOut;
}

void OceanGame::nextWeapon(int steps) {
    const ocean::Pack& pack = m_client->predicted().pack;
    for (int i = 1; i <= static_cast<int>(ocean::kBeltSlots); ++i) {
        const int slot = ((m_chosen + (steps > 0 ? i : -i)) % static_cast<int>(ocean::kBeltSlots) + static_cast<int>(ocean::kBeltSlots)) % static_cast<int>(ocean::kBeltSlots);
        if (const ocean::ItemType* t = pack.at(static_cast<size_t>(slot)); t && t->gear == ocean::Tool::Weapon) return void(m_chosen = slot);
    }
}
void OceanGame::stepBelt(int steps) {
    const ocean::Pack& pack = m_client->predicted().pack;
    constexpr int kAll = static_cast<int>(ocean::kBeltSlots) + 1; // and the empty hands, before the first
    for (; steps; steps -= steps > 0 ? 1 : -1)
        do m_chosen = (m_chosen + 1 + (steps > 0 ? 1 : -1) + kAll) % kAll - 1;
        while (m_chosen >= 0 && !pack.at(static_cast<size_t>(m_chosen)));
}
bool OceanGame::takeOut(ocean::Tool gear, uint8_t kind) {
    const auto slot = m_client->predicted().pack.find(gear, kind);
    if (!slot || *slot >= ocean::kBeltSlots) return false;
    m_chosen = static_cast<int>(*slot);
    return true;
}
void OceanGame::followBelt() {
    const ocean::Pack& pack = m_client->predicted().pack;
    if (std::pair(m_tool, m_weapon) != m_followed && m_tool != ocean::Tool::Hands) { // somebody wants to show it
        const auto kind = m_tool == ocean::Tool::Weapon || m_tool == ocean::Tool::Lantern || m_tool == ocean::Tool::Instrument ? m_weapon : ocean::kAnyKind;
        if (!takeOut(m_tool, kind)) {
            if (hosting() && m_tool != ocean::Tool::Rod) {
                m_server->givePack(m_client->id(), [&](ocean::Pack& p) {
                    const uint8_t type = ocean::gearItem(m_tool, kind == ocean::kAnyKind ? uint8_t{0} : kind);
                    if (!p.find(type)) p.add(type);
                });
                return; // it comes with the next news from the server
            }
        }
    } else if (m_tool == ocean::Tool::Hands && m_followed.first != ocean::Tool::Hands) m_chosen = kEmptyHands;
    const ocean::ItemType* type = m_chosen >= 0 ? pack.at(static_cast<size_t>(m_chosen)) : nullptr;
    m_tool = type ? type->gear : ocean::Tool::Hands;
    if (type) m_weapon = type->kind;
    m_followed = {m_tool, m_weapon};
}

// Weapon after weapon in somebody's hands, at one moment of the work
void OceanGame::muster() {
    using ocean::Handling;
    std::array<float, 2> number{0.5f, 0.0f}; // how far, and turned how many degrees
    const std::string& asked = m_options.muster;
    const std::string what = asked.substr(0, asked.find(':'));
    for (size_t i = 0, at = asked.find(':'); i < number.size() && at != std::string::npos; ++i, at = asked.find(':', at + 1)) parseNumber(asked.substr(at + 1, asked.find(':', at + 1) - at - 1), number[i]);
    const glm::vec3 ahead = m_camera.forward(), side = glm::normalize(glm::cross(ahead, glm::vec3(0.0f, 1.0f, 0.0f))), middle = m_camera.position() + 18.5f * ahead - glm::vec3(0.0f, 1.0f, 0.0f);
    m_holders.clear();
    if (what == "band" || what == "gestures") { // the whole band and two who dance, close by; or one for every gesture
        const size_t many = what == "band" ? ocean::instruments().size() + 2 : ocean::emotes().size();
        for (size_t i = 0; i < many; ++i) {
            ocean::PlayerState p;
            p.position = m_camera.position() + (what == "band" ? 7.5f : 14.0f) * glm::normalize(glm::vec3(ahead.x, 0.0f, ahead.z)) + side * ((what == "band" ? 1.15f : 1.0f) * (static_cast<float>(i) - 0.5f * static_cast<float>(many - 1))) - glm::vec3(0.0f, 1.0f, 0.0f);
            p.yaw = std::atan2(-ahead.x, -ahead.z) + glm::radians(number[1]), p.grounded = true;
            m_holders.push_back({static_cast<uint8_t>(246 + i), p, ocean::Appearance::random(static_cast<uint32_t>(i) + 21u)});
            if (what == "gestures") m_holders.back().performs = ocean::emotes()[i].motion, m_holders.back().since = m_clock - static_cast<double>(number[0]), m_holders.back().still = true;
            else if (i < ocean::instruments().size()) m_holders.back().instrument = static_cast<int>(i);
            else m_holders.back().pose = ocean::Motion::Dance;
        }
        return;
    }
    for (uint8_t i = 0; i < ocean::weapons().size(); ++i) {
        const auto kind = ocean::weapons()[i].kind;
        ocean::PlayerState p;
        p.position = middle + side * (1.1f * (static_cast<float>(i) - 0.5f * static_cast<float>(ocean::weapons().size() - 1)));
        p.yaw = std::atan2(-ahead.x, -ahead.z) + glm::radians(number[1]);
        p.grounded = true, p.tool = ocean::Tool::Weapon, p.weapon = i, p.ready = number[0], p.pull = 1.0f;
        p.aiming = what == "aim";
        p.handling = what == "fire" ? kind == ocean::WeaponKind::Blade ? Handling::Swinging : Handling::Recoil
                     : what == "load" && kind == ocean::WeaponKind::Firearm ? Handling::Loading
                     : what != "rest" && kind == ocean::WeaponKind::Bow ? Handling::Drawing : Handling::Ready;
        m_holders.push_back({static_cast<uint8_t>(200 + i), p, ocean::Appearance::random(i + 3u)});
    }
}

// Somebody at practice, for pictures and tests
void OceanGame::drill(ocean::PlayerControls& controls) {
    const ocean::PlayerState& p = m_client->predicted();
    if (p.tool != ocean::Tool::Weapon) return;
    ++m_drillStep;
    if (m_practice && !p.boat) {
        const glm::vec3 to = *m_practice - p.position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
        controls.look = {std::remainder(std::atan2(to.x, to.z) - m_client->lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - m_client->lookPitch()};
    }
    const bool blade = ocean::weapons()[p.weapon].kind == ocean::WeaponKind::Blade, bow = ocean::weapons()[p.weapon].kind == ocean::WeaponKind::Bow;
    if (m_drill == "aim") controls.aim = true, controls.act = bow;
    else if (m_drill == "fire") controls.aim = !blade, controls.act = blade || (bow ? p.ready < 1.0f || p.handling != ocean::Handling::Drawing : p.handling == ocean::Handling::Ready && m_drillStep % 2 == 0);
    else if (m_drill == "load") controls.act = p.handling == ocean::Handling::Ready && m_drillStep % 2 == 0;
}

// The villagers of an island of the crew's own are drawn like players. What they carry, and the lines they
// fish with, nobody has to be told about: it follows from what they are doing.
void OceanGame::settlers() {
    m_settlers.clear();
    m_scene.reset();
    const double now = m_client->viewTime();
    for (const ocean::Homestead& h : m_client->homesteads())
        for (const ocean::Settler& s : h.settlers) {
            const ocean::SettlerBody body = ocean::bodyOf(s, now);
            if (glm::length(body.state.position - m_camera.position()) > 260.0f) continue;
            const auto remark = ocean::settlerRemark(h, s, now);
            m_settlers.push_back({.id = s.id, .state = body.state, .look = s.look(), .talking = body.talking || remark.has_value(), .eating = body.eating, .pose = body.pose, .instrument = body.instrument});
            const ocean::AdventureState& real = m_client->adventure();
            if (body.instrument >= 0) continue; // in their hands already
            const bool fishing = s.now.chore == ocean::Chore::Fish && s.there(now) && now < s.now.ends();
            if (!fishing && (!body.state.carrying || std::ranges::contains(real.items, s.id, &ocean::ItemState::holder))) continue;
            if (!m_scene) m_scene = real;
            if (fishing) {
                const float a = static_cast<float>(std::sin(0.4 * now + static_cast<double>(s.id)));
                glm::vec3 bobber = body.state.position + 3.4f * glm::vec3(std::sin(s.now.yaw + 0.05f * a), 0.0f, std::cos(s.now.yaw + 0.05f * a));
                bobber.y = m_client->sea() ? m_client->sea()->height({bobber.x, bobber.z}) : 0.0f;
                m_settlers.back().state.lineOut = true;
                ocean::FishingLine line;
                line.player = s.id, line.phase = ocean::LinePhase::Adrift, line.bobber = bobber, line.length = 4.0f;
                m_scene->lines.push_back(line);
            } else {
                ocean::ItemState held;
                held.id = static_cast<uint16_t>(60000 + s.id), held.type = static_cast<uint8_t>(body.state.carrying - 1), held.holder = s.id, held.position = body.state.position;
                m_scene->items.push_back(std::move(held));
            }
        }
    m_holders.insert(m_holders.end(), m_settlers.begin(), m_settlers.end());
}

bool OceanGame::anyPanel() const { return m_pack.isOpen() || m_furniture.isOpen() || m_trade.isOpen() || m_chart.isOpen() || m_barber.isOpen() || m_tacklePanel.isOpen() || m_book.isOpen() || m_weaponPanel.isOpen() || m_harbour.isOpen() || m_crewPanel.isOpen() || m_manifest.isOpen() || m_estate.isOpen() || m_office.isOpen() || m_wheel.isOpen() || m_seeds.isOpen() || m_livestock.isOpen() || m_craft.isOpen() || m_villager.isOpen() || m_build.creating(); }
void OceanGame::closePanels() {
    m_pack.close(), m_furniture.open(FurniturePanel::View::Closed), m_trade.close(), m_chart.close(), m_barber.close(), m_tacklePanel.close(), m_book.close(), m_weaponPanel.close(), m_harbour.close(), m_crewPanel.close(), m_manifest.close(), m_estate.close(), m_office.close(), m_seeds.close(), m_wheel.close(), m_livestock.close(), m_craft.close(), m_villager.close(), m_build.close();
}

void OceanGame::sitDown() {
    m_barber.open(m_client->look());
    // Seen from where there is most room, but not with the barber in the way
    m_mirror.feet = m_client->self().position;
    m_mirror.room = 0.0f;
    const auto town = m_client->colliders()->layoutSoon(m_client->world()->nearestIsland({m_mirror.feet.x, m_mirror.feet.z}, 100.0f).value_or(m_homeIsland));
    for (int i = 0; i < 24; ++i) {
        const float yaw = glm::two_pi<float>() * static_cast<float>(i) / 24.0f;
        const glm::vec3 way{std::sin(yaw), 0.0f, std::cos(yaw)};
        float room = 4.5f;
        for (const float up : {0.9f, 1.5f})
            for (const float side : {-0.6f, 0.0f, 0.6f}) // not through a doorway
                room = std::min(room, roomBeyond(*m_client, m_mirror.feet + glm::vec3(side * way.z, up, -side * way.x), way, 4.5f));
        if (town)
            for (const ocean::Townsperson& t : town->people) {
                const glm::vec3 d = t.position - m_mirror.feet;
                const float along = glm::dot(d, way);
                if (along > 0.0f && glm::length(d - along * way) < 0.6f) room = std::min(room, along - 0.5f);
            }
        if (room > m_mirror.room + 0.05f) m_mirror.room = room, m_mirror.facing = yaw;
    }
}

void OceanGame::meet() {
    if (m_options.meet.empty() || !m_client || !m_client->playing() || !m_client->colliders()) return;
    const auto life = m_client->colliders()->life(m_homeIsland);
    if (!life) return;
    for (size_t i = 0; i < life->people.size(); ++i) {
        const ocean::VillagerPose p = m_client->simulation()->pose(m_homeIsland, *life, i, m_clock);
        if (p.walking || std::string_view(ocean::doingInfo(p.doing).saying).find(m_options.meet) == std::string_view::npos) continue;
        const glm::vec3 middle = p.position + glm::vec3(0.0f, p.lying ? 0.3f : 0.95f, 0.0f);
        float yaw = p.yaw, room = 0.0f;
        for (const float turn : {0.7f, -0.7f, 0.2f, 1.3f, -1.3f, 2.0f, -2.0f}) { // from in front if there is room
            const glm::vec3 way{std::sin(p.yaw + turn), p.lying ? 1.0f : 0.25f, std::cos(p.yaw + turn)};
            if (const float r = roomBeyond(*m_client, middle, glm::normalize(way), 2.2f); r > room + 0.3f) room = r, yaw = p.yaw + turn;
        }
        const glm::vec3 way = glm::normalize(glm::vec3(std::sin(yaw), p.lying ? 1.0f : 0.25f, std::cos(yaw)));
        m_camera.lookAt(middle + std::max(room - 0.1f, 0.8f) * way, middle);
        return;
    }
}

void OceanGame::showLooks(float dt) {
    const VkExtent2D extent = swapchain().extent();
    const glm::vec2 screen = glm::vec2(static_cast<float>(extent.width), static_cast<float>(extent.height)) * (ui().screen().y / static_cast<float>(std::max(extent.height, 1u)));
    if (m_menu.look.isOpen()) { // on the beach, with the sea behind them
        const float waves = glm::radians(m_config.sea.waves.windDirectionDeg);
        const glm::vec2 out = -glm::vec2(std::cos(waves), std::sin(waves)), at = findShore(*m_world, m_homeIsland, out) - out * 5.0f;
        m_menu.look.show(m_camera, m_renderer->characters(), {{at.x, m_world->height(at), at.y}, std::atan2(-out.x, -out.y), 6.0f}, screen, dt);
        m_dressing = true;
    } else if (std::exchange(m_dressing, false) && !m_client) applyCameraPreset(0);
    if (m_barber.isOpen()) m_barber.show(m_camera, m_renderer->characters(), m_mirror, screen, dt);
    if (m_shipPanel.isOpen() && m_client && !m_client->boats().empty()) m_shipPanel.look(m_camera, m_client->boats().front(), m_homeIsland, screen, dt);
    if (m_joinPanel.isOpen() && m_client && !m_menu.isOpen()) m_joinPanel.look(m_camera, *m_client, screen, dt);
}

void OceanGame::pushConfig() {
    if (m_server) m_server->setConfig(m_config);
}

void OceanGame::followSession() {
    if (!m_client) { // behind the menu
        m_ocean->setClock(m_clock);
        m_dayNight.setHours(m_config.hoursAt(m_clock));
        return;
    }
    if (m_client->playing()) {
        m_clock = m_client->viewTime();
        m_ocean->setClock(m_clock);
    }
    if (m_client->configGeneration() != m_configSeen) {
        m_configSeen = m_client->configGeneration();
        const bool rebuild = !ocean::sameWorld(m_config, m_client->config()) || m_world == nullptr || !m_client->world() ||
                             (m_worldSeen != 0 && m_client->worldGeneration() != m_worldSeen);
        m_worldSeen = m_client->worldGeneration();
        // The host's own settings are newer than what comes back from the server.
        if (!hosting()) m_config = m_client->config();
        else m_config.ship = m_client->config().ship; // but the ship has been chosen there
        m_ocean->setWaveSettings(m_config.sea.waves);
        if (rebuild) {
            if (!hosting()) m_worldParams = m_config.world;
            createWorld();
        }
    }
    // What people do to the land comes to the client's world: ours has to be another view of the same
    if (m_world && m_client->world() && ocean::sameWorld(m_config, m_client->config()) && &m_world->edits() != &m_client->world()->edits()) createWorld();
    m_dayNight.setHours(m_config.hoursAt(m_clock));
}

void OceanGame::captureMouse(bool captured) {
    m_captured = captured;
    input().setCursorCaptured(captured);
    ImGuiIO& io = ImGui::GetIO();
    constexpr int kIgnore = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoKeyboard;
    if (captured) {
        ImGui::SetWindowFocus(nullptr); // the debugging windows
        io.ConfigFlags |= kIgnore;
    } else {
        io.ConfigFlags &= ~kIgnore;
    }
}

void OceanGame::updatePlayer(float dt) {
    const bool menu = m_menu.isOpen();
    if (m_panelOpen && !(m_client && m_client->playing())) { // cut off from the ship: nothing to choose any more
        closePanels();
        m_panelOpen = false;
    }
    m_shipPanel.follow(m_client.get());
    if (m_shipPanel.isOpen() && !menu) {
        if (const int by = (input().keyPressed(GLFW_KEY_DOWN) ? 1 : 0) - (input().keyPressed(GLFW_KEY_UP) ? 1 : 0)) m_shipPanel.step(by);
        if (input().keyPressed(GLFW_KEY_ENTER)) m_shipPanel.take();
    }
    m_joinPanel.follow(m_client.get());
    const bool leaving = m_joinPanel.isOpen() && !m_joinPanel.asked() && !menu && input().keyPressed(GLFW_KEY_ESCAPE);
    if (leaving) m_joinPanel.close();
    else if (m_joinPanel.isOpen() && !menu) {
        if (const int by = (input().keyPressed(GLFW_KEY_DOWN) ? 1 : 0) - (input().keyPressed(GLFW_KEY_UP) ? 1 : 0)) m_joinPanel.step(by);
        if (input().keyPressed(GLFW_KEY_ENTER)) m_joinPanel.take();
    }
    if (!menu && !leaving && (!m_panelOpen || m_shipPanel.isOpen() || m_joinPanel.isOpen()) && m_interactive && input().keyPressed(GLFW_KEY_ESCAPE)) openMenu(Menu::Page::Pause);
    else if (!menu && input().keyPressed(GLFW_KEY_F2)) {
        m_playing = !m_playing;
        m_noClip = false;
        captureMouse(m_playing);
        m_showUI = !m_playing;
    }
    if (m_playing && !m_menu.isOpen()) {
        if (!input().mouseDown(GLFW_MOUSE_BUTTON_LEFT)) m_clickSpent = false;
        if (!m_captured) m_clickSpent = true;
        if (m_captured && !m_noClip) {
            for (int i = 0; i < static_cast<int>(ocean::kBeltSlots); ++i)
                if (input().keyPressed(i < 9 ? GLFW_KEY_1 + i : GLFW_KEY_0)) m_chosen = m_chosen == i ? kEmptyHands : i; // once more: put it away
        }
        bool closedPanel = false;
        const ocean::PlayerState* self = m_client && m_client->playing() ? &m_client->predicted() : nullptr;
        if (self && !m_noClip) {
            if (self->carrying != m_carried) m_carried = self->carrying, m_turn = 0;
            if (std::exchange(m_rodSeen, self->rod) != self->rod && self->rod) takeOut(ocean::Tool::Rod);
            const bool fish = self->carrying && ocean::itemTypes()[self->carrying - 1u].isFish();
            if (m_captured && fish && input().keyPressed(GLFW_KEY_X)) m_order = ocean::orderFor(ocean::Order::Eat, 0);
            if (m_captured && self->carrying && ocean::itemTypes()[self->carrying - 1u].meal > 0.0f && input().keyPressed(GLFW_KEY_Z)) m_order = ocean::orderFor(ocean::Order::Eat, 0);
            if (m_captured && self->tool == ocean::Tool::Rod && !self->lineOut)
                if (const int way = (input().keyPressed(GLFW_KEY_R) ? 1 : 0) - (input().keyPressed(GLFW_KEY_Q) ? 1 : 0)) // the next bobber they have
                    for (int i = 1, n = static_cast<int>(ocean::kBobberCount), k = self->bobber; i < n; ++i)
                        if (k = (k + way + n) % n; m_client->tackle().has(static_cast<ocean::BobberKind>(k))) {
                            m_order = ocean::orderFor(ocean::Order::ChooseBobber, static_cast<uint8_t>(k));
                            break;
                        }
            // The wheel goes through what there is to do here, if that is more than one thing
            const bool glass = self->acting && self->tool == ocean::Tool::Spyglass, several = m_captured && !glass && m_client->options().list.size() > 1;
            const int wheel = static_cast<int>(input().scrollDelta());
            if (several) m_client->choose(-wheel);
            if (m_captured && self->tool == ocean::Tool::Weapon)
                if (const int way = (input().keyPressed(GLFW_KEY_R) ? 1 : 0) - (input().keyPressed(GLFW_KEY_Q) ? 1 : 0)) nextWeapon(way);
            if (m_captured && self->tool == ocean::Tool::Map && input().keyPressed(GLFW_KEY_R)) m_adventureHud.nextMap();
            if (m_captured && !m_noClip && !several && !glass && !self->carrying && self->station < 0 && !m_build.claiming()) stepBelt(-wheel);
            if (m_captured && !self->carrying && !self->lineOut && !self->use && self->mode == ocean::PlayerMode::Walk && m_chosen >= 0 && input().keyPressed(GLFW_KEY_X))
                if (const auto slot = static_cast<size_t>(m_chosen); self->pack.at(slot)) m_landOrder = LandOrder{.order = ocean::orderFor(ocean::Order::PackDrop, static_cast<uint8_t>(slot)), .extra = static_cast<uint16_t>(self->pack.slots[slot] - 1u)};
            if (m_captured && !self->boat && input().keyDown(GLFW_KEY_R) && m_clock - m_pushedAt > 0.15) // off the beach, as long as they hold it
                if (const ocean::BoatState* ship = ocean::pushable(*self, m_client->boats(), *m_client->world(), m_clock - m_pushedAt < 0.5 ? 1.0f : 0.6f)) m_pushedAt = m_clock, m_landOrder = LandOrder{.order = ocean::orderFor(ocean::Order::PushShip, 0), .extra = ship->id};
            if (m_captured && self->carrying && self->boat) {
                m_turn += (several ? 0 : wheel) + (input().keyPressed(GLFW_KEY_R) ? 1 : 0) - (input().keyPressed(GLFW_KEY_Q) ? 1 : 0);
                if (!fish && input().keyPressed(GLFW_KEY_X)) m_order = ocean::orderFor(ocean::Order::PutAway, static_cast<uint8_t>(self->carrying - 1));
            }
            if (m_captured && input().keyPressed(GLFW_KEY_K) && self->boat && std::ranges::any_of(m_client->crew().hands, [](const ocean::Hand& h) { return h.task == ocean::CrewTask::Gunner; })) m_order = ocean::orderFor(ocean::Order::Broadside, 0);
            if (m_captured)
                if (const int way = (input().keyPressed(GLFW_KEY_W) ? 1 : 0) - (input().keyPressed(GLFW_KEY_S) ? 1 : 0); way && crewMinds(*m_client)) { // the helm has no other use for these
                    const int now = m_clock - m_sailAskedAt < 1.0 && m_clock >= m_sailAskedAt ? m_sailAsked : m_client->crew().canvas;
                    m_sailAsked = std::clamp(now + way, 0, static_cast<int>(ocean::kSailSteps)), m_sailAskedAt = m_clock;
                    m_order = ocean::orderFor(ocean::Order::SetSails, static_cast<uint8_t>(m_sailAsked));
                }
            if (m_captured && input().keyPressed(GLFW_KEY_G)) m_order = ocean::orderFor(ocean::Order::CallOut, 0);
            if (m_captured && m_build.claiming() && (input().keyPressed(GLFW_KEY_B) || input().keyPressed(GLFW_KEY_F))) m_build.close();
            else if (m_captured && !self->boat && !self->carrying && input().keyPressed(GLFW_KEY_B) && !m_client->homestead()) m_build.openClaim();
            else if (const ocean::Homestead* land = m_client->homestead(); m_captured && land && !land->open(m_client->name()) && input().keyPressed(GLFW_KEY_B)) m_landOrder = LandOrder{.order = ocean::orderFor(ocean::Order::JoinTown, 0)};
            else if (m_captured && !self->boat && !self->carrying && !self->use && input().keyPressed(GLFW_KEY_B) && !anyPanel()) m_build.openHouse(*m_client, m_camera); // at home
            const bool wheelOpen = m_wheel.isOpen() && input().keyPressed(GLFW_KEY_T);
            const bool wasOpen = anyPanel(), letGo = input().keyPressed(GLFW_KEY_ESCAPE) && m_build.letGo();
            const auto what = m_client->interaction();
            if (letGo) {
            } else if (wheelOpen) m_wheel.close();
            else if (m_captured && input().keyPressed(GLFW_KEY_T) && GestureWheel::ready(*self)) m_wheel.open();
            else if (wasOpen && ((m_chart.isOpen() && input().keyPressed(GLFW_KEY_F)) || (m_tacklePanel.isOpen() && input().keyPressed(GLFW_KEY_F)) || (m_book.isOpen() && input().keyPressed(GLFW_KEY_J)) || (m_pack.isOpen() && input().keyPressed(GLFW_KEY_I)) || input().keyPressed(GLFW_KEY_B) || input().keyPressed(GLFW_KEY_ESCAPE) || input().keyPressed(GLFW_KEY_TAB))) closePanels();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Chart) {
                m_chart.open();
                if (m_audio || m_recorder) m_soundscape.stage().play(ocean::Sound::Paper, m_camera.position() + 1.0f * m_camera.forward(), 0.9f, 0.9f);
            }
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::CrewBoard) m_crewPanel.openBoard();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Manifest) m_manifest.open();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::JobBoard) m_crewPanel.openJobs();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::StockBoard) m_estate.open();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Office) m_office.open();
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Sow) m_seeds.open(what->target);
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Pen) m_livestock.open(what->target);
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Craft) m_craft.openAt(*m_client, static_cast<uint8_t>(what->target & 0xffu), what->at);
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Settler) m_villager.open(static_cast<uint8_t>(what->target));
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Plans) {
                if (const ocean::Homestead* land = m_client->homestead(); land && land->open(m_client->name())) m_build.openPlans(*m_client, m_camera, 1.0f);
                if (m_audio || m_recorder) m_soundscape.stage().play(ocean::Sound::Paper, m_camera.position() + 1.0f * m_camera.forward(), 0.9f, 0.9f);
            }
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Hand) m_crewPanel.talkTo(static_cast<uint8_t>(what->target));
            else if (m_captured && input().keyPressed(GLFW_KEY_F) && what && what->kind == ocean::Interaction::Kind::Browse) {
                const auto person = ocean::townspersonFor(what->target, ocean::worldPose(*self, m_client->boats()).position, *m_client->simulation());
                if (person && person->role == ocean::TownRole::Merchant) m_trade.open();
                else if (person && person->role == ocean::TownRole::Barber) sitDown();
                else if (person && person->role == ocean::TownRole::Weaponsmith) m_weaponPanel.open();
                else if (person && person->role == ocean::TownRole::HarbourMaster) m_harbour.open();
                else m_furniture.open(FurniturePanel::View::Shop);
            } else if (m_captured && what && what->kind == ocean::Interaction::Kind::Rack && ((input().keyPressed(GLFW_KEY_F) && !self->rod) || input().keyPressed(GLFW_KEY_B))) m_tacklePanel.open(0);
            else if (m_captured && what && what->kind == ocean::Interaction::Kind::OpenChest && input().keyPressed(GLFW_KEY_F)) {
                if (const ocean::Fitting* chest = m_client->fitting(what->target)) m_tacklePanel.openChest(chest->worth);
            } else if (m_captured && input().keyPressed(GLFW_KEY_J) && !self->lineOut) self->tool == ocean::Tool::Rod ? m_book.open(BookPanel::kFishPage) : m_book.open();
            else if (m_captured && input().keyPressed(GLFW_KEY_B) && self->boat && self->station < 0) m_furniture.open(FurniturePanel::View::Store), takeOut(ocean::Tool::Hammer);
            else if (m_captured && input().keyPressed(GLFW_KEY_I) && !wasOpen) m_pack.open();
            if (anyPanel() || m_shipPanel.isOpen() || m_joinPanel.isOpen()) {
                if (m_captured) captureMouse(false);
                m_panelOpen = true;
            } else if (m_panelOpen) {
                m_panelOpen = false;
                closedPanel = true;
                captureMouse(true);
            }
        }
        if (m_panelOpen || closedPanel) { // whose Esc or Tab it was
        } else if (m_captured && (input().keyPressed(GLFW_KEY_TAB) || input().keyPressed(GLFW_KEY_ESCAPE))) captureMouse(false);
        else if (!m_captured && (input().mousePressed(GLFW_MOUSE_BUTTON_LEFT) || input().keyPressed(GLFW_KEY_TAB))) captureMouse(true);
        if (input().keyPressed(GLFW_KEY_C) && !m_shipPanel.isOpen() && !m_joinPanel.isOpen()) {
            m_noClip = !m_noClip;
            if (m_noClip) captureMouse(true);
        }
        if (!m_noClip && input().keyPressed(GLFW_KEY_V)) m_viewMode = m_viewMode == ViewMode::FirstPerson ? ViewMode::ThirdPerson : ViewMode::FirstPerson, m_useView.switched(m_viewMode);
        if (input().keyPressed(GLFW_KEY_F1)) {
            m_showUI = !m_showUI;
            if (m_showUI) captureMouse(false);
        }
    }
    if (m_client) {
        ocean::PlayerControls controls = readControls(input(), m_playing && m_captured && !m_noClip, m_mouseSpeed);
        controls.refloat = std::exchange(m_refloatRequest, false);
        controls.act &= !m_clickSpent && !m_build.claiming();
        controls.look *= m_sight.slower() / m_glass.magnification();
        if (m_client->playing()) followBelt();
        controls.tool = m_tool;
        controls.weapon = m_weapon;
        controls.turn = m_turn;
        controls.order = std::exchange(m_order, uint16_t{0});
        controls.mark = m_mark;
        if (!m_landOrder) m_landOrder = m_build.take();
        if (m_landOrder && !controls.order) {
            const LandOrder o = *std::exchange(m_landOrder, std::nullopt);
            controls.order = o.order, controls.mark = o.mark, controls.height = o.height, controls.angle = o.angle, controls.extra = o.extra;
            const auto what = static_cast<ocean::Order>(o.order >> 8);
            if (m_audio || m_recorder) {
                const glm::vec3 there{o.mark.x, std::max(m_world->height(o.mark), 0.0f), o.mark.y};
                const glm::vec3 near = m_camera.position() + 2.0f * m_camera.forward();
                if (what == ocean::Order::Landscape && m_landWait++ % 3 == 0) m_soundscape.stage().play(ocean::Sound::Dig, near, 0.7f);
                else if (what == ocean::Order::Build || what == ocean::Order::MovePiece || what == ocean::Order::ClaimIsland) m_soundscape.stage().play(ocean::Sound::NailBlow, near, 0.8f), m_soundscape.stage().play(ocean::Sound::ChestThud, there, 1.0f);
                else if (what == ocean::Order::Sow) m_soundscape.stage().play(ocean::Sound::Dig, near, 0.5f, 1.3f), m_soundscape.stage().play(ocean::Sound::Dig, near, 0.4f, 1.5f, 0, 0.35f);
                else if (what == ocean::Order::PackDrop || what == ocean::Order::PackStow) m_soundscape.stage().play(ocean::Sound::ChestThud, near, 0.4f, 1.6f);
                else if (what == ocean::Order::TakeDown || what == ocean::Order::ClearTree) m_soundscape.stage().play(ocean::Sound::TimberGroan, near, 0.7f, 1.4f);
            }
        }
        if (m_options.post && hosting() && m_client->playing()) {
            const ocean::PlayerState& p = m_client->predicted();
            const ocean::BoatState* ship = ocean::findBoat(m_client->boats(), p.boat);
            const auto n = static_cast<size_t>(*m_options.post);
            if (++m_postStep == 5 && ship && n < ship->spec().stations.size()) m_server->movePlayer(m_client->id(), ship->spec().stations[n].stand);
            if (m_postStep > 12 && m_postStep % 8 == 0 && p.station < 0) controls.use = true;
            const bool gun = ship && p.station >= 0 && ship->spec().stations[static_cast<size_t>(p.station)].kind == ocean::StationKind::Cannon;
            if (gun) controls.act = m_postStep > 28 && (m_postStep - 28) % 600 < 560; // fires, and loads again
            else if (m_postStep > 60) controls.move = {m_postStep / 90 % 2 ? 1.0f : -0.4f, 1.0f}; // and at work there
        }
        if (const auto way = std::exchange(m_lookAtOnce, std::nullopt); way && m_client->playing()) controls.look = {std::remainder(way->x - m_client->lookYaw(), glm::two_pi<float>()), way->y - m_client->lookPitch()};
        if (m_options.show == "land-push" && m_showStep == 2) {
            if (m_landWait == 30) controls.use = true;
            if (m_landWait > 60) controls.move.y = 1.0f;
        }
        if (m_options.show == "land-chop" || m_options.show == "land-mine" || m_options.show == "land-water") controls.act = m_showStep == 2;
        if (m_client->playing()) m_useView.update(*m_client, m_viewMode, controls, dt);
        if (!m_options.use.empty() && hosting() && m_client->playing()) startUsing(controls);
        if (!m_options.gather.empty() && hosting() && m_client->playing() && m_client->simulation() && m_client->forage().revision > 0) goGathering(controls);
        if (!m_options.dive.empty() && hosting() && m_client->playing() && m_client->simulation()) goDiving(controls);
        if (m_fishing && m_client->playing()) fishAlone(controls);
        if ((!m_drill.empty() || m_practice) && m_client->playing()) drill(controls);
        m_client->update(dt, controls);
    }
    const ocean::PlayerState* looker = m_client && m_client->playing() && m_playing && !m_noClip ? &m_client->predicted() : nullptr;
    if (looker) m_glass.update(looker->acting && looker->tool == ocean::Tool::Spyglass, input().scrollDelta(), dt);
    else m_glass.putAway();
    m_sight.update(looker, dt);
    m_camera.fovY() = m_glass.fovY(m_sight.fovY(m_fovY));
    const ViewMode viewMode = m_glass.raised() > 0.0f ? ViewMode::FirstPerson : m_viewMode;
    for (auto& mate : m_crew) mate->update(dt, {});
    if (!m_client || !m_client->playing()) m_clock += static_cast<double>(dt);
    followSession();
    const bool started = m_client && m_client->playing();
    if (m_noClip || !started || m_client->status() != ocean::GameClient::Status::Playing) m_build.close();
    if (m_build.creating()) m_build.update(input(), ui(), m_camera, *m_client, dt);
    else if (m_playing && started && !(m_noClip && m_flying)) followPlayer(m_camera, *m_client, *m_world, viewMode, m_following, dt), m_sight.shake(m_camera); // also to take off from the eyes
    if (m_noClip && m_flying && m_captured) m_camera.fly(input(), dt, true);
    m_flying = m_noClip && (m_flying || started);

    const float wind = glm::radians(m_config.sea.waves.windDirectionDeg);
    if (m_client) m_boatView.setYard(m_client->adventure().yard);
    m_boatView.setCourse(m_client && !m_client->chart().course.empty() ? std::optional(m_client->chart().course.front().at) : std::nullopt);
    m_boatView.update(m_client && m_client->playing() ? std::span<const ocean::BoatState>(m_client->boats()) : std::span<const ocean::BoatState>{}, m_clock, dt,
                      {std::cos(wind), std::sin(wind)}, m_client ? m_client->sea() : nullptr, m_camera.position());
    m_shotView.update(m_options.salvo ? std::span<const ocean::Shot>(salvo(*m_options.salvo)) : started ? std::span<const ocean::Shot>(m_client->shots()) : std::span<const ocean::Shot>{}, m_client ? std::span<const ocean::BoatState>(m_client->boats()) : std::span<const ocean::BoatState>{}, m_clock, {std::cos(wind), std::sin(wind)}, m_client ? m_client->sea() : nullptr);
    for (const auto& s : m_shotView.splashes()) m_splashes[m_nextSplash++ % m_splashes.size()] = {s.position, s.time, s.strength};
    if (!started || !m_client->simulation()) {
        m_itemView.clear();
        return;
    }
    m_holders.clear();
    for (const ocean::PlayerSnapshot& p : m_client->others()) m_holders.push_back({p.id, p.state, p.look});
    m_holders.push_back({m_client->id(), m_client->self(), m_client->look(), m_playing && !m_noClip && viewMode == ViewMode::FirstPerson});
    if (m_shipPanel.isOpen() || m_joinPanel.isOpen() || m_build.creating()) m_holders.back().throughTheirEyes = false;
    if (m_build.claiming()) {
        if (m_captured || !m_interactive) m_build.update(input(), m_camera, *m_client);
    }
    if (!m_options.muster.empty()) muster();
    if (m_barber.isOpen()) m_holders.back().state.tool = ocean::Tool::Hands, m_holders.back().throughTheirEyes = false; // drawn by showLooks()
    const glm::mat4 view = m_camera.view();
    const ocean::ItemView::Eye eye{m_camera.position(), m_camera.forward(), {view[0][1], view[1][1], view[2][1]}};
    std::optional<ocean::ItemView::Preview> held;
    if (const auto where = m_client->placement(); where && (where->fits || ocean::itemTypes()[m_client->predicted().carrying - 1u].furniture()) && !m_noClip && m_playing) {
        held = ocean::ItemView::Preview{&ocean::itemTypes()[m_client->predicted().carrying - 1u], m_client->predicted().boat, *where};
        if (const auto mine = std::ranges::find(m_client->adventure().items, m_client->id(), &ocean::ItemState::holder); mine != m_client->adventure().items.end()) held->worth = mine->worth;
        for (auto& h : m_holders) h.placing = h.id == m_client->id();
    }
    for (const ocean::Hand& hand : m_client->crew().hands)
        if (const auto h = std::ranges::find(m_holders, hand.id, &ocean::ItemView::Person::id); h != m_holders.end()) h->pose = ocean::poseOf(hand, m_client->viewTime()), h->talking = hand.saying.until > m_client->viewTime(), h->instrument = hand.doing == ocean::CrewDoing::Playing ? 0 : -1, h->eating = hand.doing == ocean::CrewDoing::Dining && h->state.use && std::fmod(m_client->viewTime() + 3.7 * hand.id, 14.0) < 9.0;
    for (const ocean::Castaway& c : m_client->crew().castaways)
        if (const auto h = std::ranges::find(m_holders, c.hand.id, &ocean::ItemView::Person::id); h != m_holders.end()) h->pose = ocean::poseOf(c.hand, m_client->viewTime()), h->talking = c.hand.saying.until > m_client->viewTime();
    for (auto& [id, left] : m_eating) left -= dt;
    for (auto& h : m_holders)
        if (const auto e = m_eating.find(h.id); e != m_eating.end()) h.eating = e->second > 0.0f;
    settlers();
    m_itemView.concert(m_holders, m_client->adventure(), m_client->boats(), m_clock);
    m_itemView.update(m_scene ? *m_scene : m_client->adventure(), m_holders, m_client->boats(), *m_client->simulation(), eye, m_clock, dt);
    m_itemView.villagers(m_client->adventure(), m_holders, m_client->boats(), *m_client->simulation(), eye, m_clock, dt);
    m_itemView.plank(m_client->crew(), m_client->others(), m_client->boats());
    m_itemView.belongings(m_client->crew(), m_client->ships(), m_client->boats(), eye);
    m_itemView.crews(m_client->boats(), *m_client->simulation(), eye, m_clock, dt);
    m_itemView.homesteads(*m_client->simulation(), eye, m_client->simulation()->sea->time());
    m_itemView.felling(m_holders, *m_client->simulation(), eye, m_clock);
    if (m_build.creating() || m_build.claiming()) m_build.show(m_itemView, *m_client);
    if (const auto sketch = m_build.sketch(*m_client)) m_client->sketch(*sketch);
    BuildMode::showOthers(m_itemView, *m_client);
    m_itemView.wonders(*m_client->simulation(), eye, m_clock);
    m_itemView.forage(m_client->adventure(), m_holders, m_client->boats(), *m_client->simulation(), eye, m_clock);
    m_itemView.furnish(m_client->ships(), m_client->boats(), eye, held, m_client->rack(), m_client->adventure().stores);
    m_itemView.chart(m_client->chart(), m_client->ships(), m_client->boats(), *m_client->world(), eye);
    if (const auto piece = m_furniture.shown()) m_itemView.show(*piece, eye, m_clock);
    if (const auto thing = m_harbour.gear.shown()) m_itemView.show(*thing, eye, m_clock);
    if (const auto wheel = m_harbour.shown()) m_itemView.display(*wheel, 0.75f, eye, m_clock);
    if (const auto weapon = m_weaponPanel.shown()) m_itemView.display(ocean::weapons()[*weapon].mesh, 0.62f * std::max(ocean::weapons()[*weapon].length, 0.5f), eye, m_clock);
    if (const auto thing = m_book.shown()) m_itemView.display(thing->kind, thing->reach, eye, m_clock);
    if (const auto thing = m_tacklePanel.shown()) m_itemView.display(thing->kind, thing->reach, eye, m_clock);
    for (const auto& voice : m_speech.follow(*m_client, dt))
        if (m_audio || m_recorder) m_soundscape.stage().play(ocean::Sound::Mumble, voice.position, voice.gain, voice.pitch);
    for (const ocean::AdventureEvent& e : m_adventureHud.follow(*m_client)) {
        m_fishingHud.follow(*m_client, e);
        if (e.kind == ocean::EventKind::Ate || e.kind == ocean::EventKind::SharedMeal || e.kind == ocean::EventKind::AteFind) m_eating[e.player] = 2.4f;
        if (e.kind == ocean::EventKind::CannotBuild && e.player == m_client->id()) m_build.say(ocean::obstacleText(static_cast<ocean::Obstacle>(e.value)));
        if (!m_audio && !m_recorder) continue;
        const glm::vec3 at = m_camera.position() + 1.5f * m_camera.forward();
        const bool mine = e.player == m_client->id();
        if (e.kind == ocean::EventKind::Called) {
            const auto mate = std::ranges::find(m_client->others(), e.player, &ocean::PlayerSnapshot::id);
            const glm::vec3 mouth = mine || mate == m_client->others().end() ? at : ocean::worldPose(mate->state, m_client->boats()).position + glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
            m_soundscape.stage().play(ocean::Sound::Hail, mouth, mine ? 0.8f : 1.0f, 0.92f + 0.05f * static_cast<float>(e.player % 5));
        } else if (e.kind == ocean::EventKind::TreasureFound || e.kind == ocean::EventKind::Salvaged || e.kind == ocean::EventKind::FestivalCalled) m_soundscape.stage().play(ocean::Sound::Discovery, at);
        else if (e.kind == ocean::EventKind::BoughtGear || e.kind == ocean::EventKind::SoldGear || e.kind == ocean::EventKind::BoughtBoat || e.kind == ocean::EventKind::StoresBought || e.kind == ocean::EventKind::BoughtRefit || e.kind == ocean::EventKind::NewLook || e.kind == ocean::EventKind::Sold || e.kind == ocean::EventKind::Bought || e.kind == ocean::EventKind::SoldBack || e.kind == ocean::EventKind::SoldGoods || e.kind == ocean::EventKind::BoughtGoods || e.kind == ocean::EventKind::Delivered || e.kind == ocean::EventKind::DeliveredLate || e.kind == ocean::EventKind::WishGranted || e.kind == ocean::EventKind::SoldFish || e.kind == ocean::EventKind::SoldFinds || e.kind == ocean::EventKind::PageFilled || e.kind == ocean::EventKind::BoughtTackle || e.kind == ocean::EventKind::FestivalPresent || e.kind == ocean::EventKind::BoughtWeapon || e.kind == ocean::EventKind::BoughtUpgrade || e.kind == ocean::EventKind::BoughtAmmo) m_soundscape.stage().play(ocean::Sound::Coins, at);
        else if (e.kind == ocean::EventKind::IslandClaimed || e.kind == ocean::EventKind::OfficeRebuilt || e.kind == ocean::EventKind::TownReady) m_soundscape.stage().play(ocean::Sound::Discovery, at);
        else if (e.kind == ocean::EventKind::PlanFound || e.kind == ocean::EventKind::StoryCame || e.kind == ocean::EventKind::StoryThanks || e.kind == ocean::EventKind::WorkStep) m_soundscape.stage().play(ocean::Sound::Discovery, at);
        else if (e.kind == ocean::EventKind::MarketDay) m_soundscape.stage().play(ocean::Sound::Coins, at);
        else if (e.kind == ocean::EventKind::TownGrew || e.kind == ocean::EventKind::WorkDone) { // the bells
            m_soundscape.stage().play(ocean::Sound::Discovery, at);
            for (int i = 0; i < 6; ++i) m_soundscape.stage().play(ocean::Sound::ShipBell, at, 0.8f, i % 2 ? 0.84f : 1.12f, 0, 0.9f + 0.75f * static_cast<float>(i));
        } else if ((e.kind == ocean::EventKind::Harvested || e.kind == ocean::EventKind::Tended || e.kind == ocean::EventKind::PenFed) && mine) for (int i = 0; i < 4; ++i) m_soundscape.stage().play(ocean::Sound::Pluck, at, 0.8f, 0.9f + 0.06f * static_cast<float>(i), 0, 0.16f * static_cast<float>(i));
        else if (e.kind == ocean::EventKind::BeastSold || e.kind == ocean::EventKind::BeastBought || e.kind == ocean::EventKind::YardSold || e.kind == ocean::EventKind::YardBought) m_soundscape.stage().play(ocean::Sound::Coins, at, 0.7f);
        else if (e.kind == ocean::EventKind::TreeFelled || e.kind == ocean::EventKind::RockBroken) {
            const auto mate = std::ranges::find(m_client->others(), e.player, &ocean::PlayerSnapshot::id);
            const glm::vec3 there = mine || mate == m_client->others().end() ? at : ocean::worldPose(mate->state, m_client->boats()).position;
            if (e.kind == ocean::EventKind::TreeFelled) m_soundscape.stage().play(ocean::Sound::TimberGroan, there, 1.0f, 1.25f), m_soundscape.stage().play(ocean::Sound::HullCrash, there, 0.35f, 1.3f, 0, 1.35f);
            else m_soundscape.stage().play(ocean::Sound::HullCrash, there, 0.35f, 1.8f);
        } else if (mine && e.kind == ocean::EventKind::Caught) m_soundscape.stage().play(ocean::Sound::CatchTune, at, e.value & ocean::kFirstOfItsKind ? 1.2f : 0.9f);
        else if (e.kind == ocean::EventKind::Gathered) {
            const ocean::FindType& found = ocean::findType(static_cast<ocean::FindKind>(std::min<size_t>(e.value & 0xff, ocean::kFindKindCount - 1)));
            if (mine) m_soundscape.stage().play(found.lives > 0.0f ? ocean::Sound::Plop : ocean::Sound::Pluck, at);
            if (e.value & ocean::kFirstOfItsKind) m_soundscape.stage().play(ocean::Sound::CatchTune, at, 0.9f, 1.12f);
        } else if (mine && e.kind == ocean::EventKind::AteFind) m_soundscape.stage().play(ocean::Sound::Bite, at), m_soundscape.stage().play(ocean::Sound::Bite, at, 0.9f, 0.9f, 0, 0.9f);
        else if (mine && e.kind == ocean::EventKind::LineLost && e.value == static_cast<uint16_t>(ocean::LineNews::Snapped)) m_soundscape.stage().play(ocean::Sound::LineSnap, at);
        else if (mine && (e.kind == ocean::EventKind::Ate || e.kind == ocean::EventKind::SharedMeal)) m_soundscape.stage().play(ocean::Sound::Bite, at), m_soundscape.stage().play(ocean::Sound::Bite, at, 0.9f, 0.9f, 0, 0.9f), m_soundscape.stage().play(ocean::Sound::Gulp, at, 1.0f, 1.0f, 0, 1.9f);
        else if (mine && (e.kind == ocean::EventKind::MapInBottle || e.kind == ocean::EventKind::MapFromTrader || e.kind == ocean::EventKind::JobTaken)) m_soundscape.stage().play(ocean::Sound::Paper, at);
    }
}

// Pictures of an island of one's own: "land" from above, "land-plans", "land-brush", "land-stock", "land-rules",
// "land-island", "land-claim", "land-chop", "land-mine", "land-yard", "land-pier"
bool OceanGame::showLand() {
    const std::string page = m_options.show.size() > 5 ? m_options.show.substr(5) : "";
    static std::optional<std::pair<ocean::Island, ocean::Landing>> found; // one picture per run
    static std::optional<ocean::Felled> thing;
    const uint8_t me = m_client->id();
    ++m_landWait;
    const auto at = [&](glm::vec2 p, float up = 0.2f) { return glm::vec3(p.x, m_client->world()->height(p) + up, p.y); };
    const auto lookAt = [&](glm::vec3 p) {
        const glm::vec3 to = p - m_client->predicted().position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
        m_lookAtOnce = glm::vec2(std::atan2(to.x, to.z), std::atan2(to.y, std::hypot(to.x, to.z)));
    };
    const bool work = page == "chop" || page == "mine";
    if (m_showStep == 0) {
        m_server->modifyAdventure([](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.earn(900); });
        m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld& sim) {
            found = ocean::nearestLanding(*sim.world, m_homeIsland.center);
            if (!found) return;
            if (page.starts_with("hall") || page == "harbour" || page == "building" || page == "grand") {
                lands.settle(found->first, found->second.office, found->second.yaw); // nothing in the way yet
                if (page == "grand") lands.put(found->first.cellX, found->first.cellZ, "plan:grand", found->second.root, found->second.yaw);
                for (const char* what : {"timber", "stone", "iron"}) lands.stock(found->first.cellX, found->first.cellZ, what, 60);
            } else if (page != "claim" && !work) ocean::showHomestead(lands, *sim.world, found->first, found->second, page != "paths" && page != "quay-side");
            if (page == "pier" || page == "yard") {
                lands.rule(found->first.cellX, found->first.cellZ, "timber", ocean::StockRule::Sell, 8);
                lands.rule(found->first.cellX, found->first.cellZ, "iron", ocean::StockRule::Buy, 30);
            }
            if (work)
                for (float r = 0.0f; r < 0.7f * found->first.radius && !thing; r += 12.0f)
                    for (float a = 0.0f; a < 6.28f && !thing; a += 0.5f) {
                        const glm::vec2 p = found->first.center + r * glm::vec2(std::cos(a), std::sin(a));
                        std::vector<ocean::Felled> all;
                        sim.colliders->prefetch(p, true), sim.colliders->gatherRaw(p, 12.0f, all);
                        for (const ocean::Felled& f : all)
                            if (ocean::rawOf(f.kind) == (page == "chop" ? ocean::Raw::Timber : ocean::Raw::Stone) && f.kind != ocean::PropKind::Log && f.scale > 0.7f && std::abs(sim.world->height(f.at + glm::vec2(0.0f, 2.0f)) - sim.world->height(f.at)) < 0.4f) thing = f;
                    }
        });
        if (!found) return m_showStep = 3, false;
        const auto& [island, l] = *found;
        const glm::vec2 along{l.sea.y, -l.sea.x};
        m_server->modifyBoats([&](std::vector<ocean::BoatState>& boats) { // the ship lies off the pier
            ocean::BoatState& b = boats.front();
            b.lines = {}, b.holding = true, b.cable = 12.0f;
            const glm::vec2 p = l.root + l.sea * (4.0f * static_cast<float>(l.sections) + 24.0f) + along * 30.0f;
            b.position = {p.x, b.position.y, p.y};
        });
        glm::vec2 stand = l.office + l.sea * 14.0f - along * 4.0f;
        if (page == "claim") stand = l.office + l.sea * 16.0f;
        const bool village = page.starts_with("villag") || page == "craft" || page == "workshops" || page == "baker" || page == "sawing";
        if (village) { // somebody of every trade, by day, with work to do
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld& sim) {
                for (size_t t = 1; t < ocean::kSettlerTrades; ++t) lands.welcome(island.cellX, island.cellZ, static_cast<ocean::SettlerTrade>(t));
                for (const char* what : {"flour-sack", "honey-crate", "wool-bale", "planks"}) lands.stock(island.cellX, island.cellZ, what, 6);
                const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
                for (const ocean::Workplace& w : ocean::workplaces(*h, *sim.world)) {
                    if (w.bench == ocean::Bench::Saw) lands.order(island.cellX, island.cellZ, w.piece, "planks", ocean::Job::kAlways), lands.order(island.cellX, island.cellZ, w.piece, "sea-chest", 2);
                    if (w.bench == ocean::Bench::Stove && h->find(w.piece)->spec().id == "house:bakery") lands.order(island.cellX, island.cellZ, w.piece, "honey-cakes", 5), lands.order(island.cellX, island.cellZ, w.piece, "bread", ocean::Job::kAlways);
                    const ocean::Bench wanted = page == "sawing" ? ocean::Bench::Saw : ocean::Bench::Stove;
                    if (w.bench == wanted && (wanted == ocean::Bench::Saw || h->find(w.piece)->spec().id == "house:bakery")) m_showBench = w;
                }
            });
            stand = l.office + l.sea * 17.0f - along * 9.0f;
            if (page == "villagers" || page == "workshops") stand = l.office + along * 4.1f + l.sea * 4.6f;
        }
        const bool animals = page == "hens" || page == "paddock" || page == "animals" || page == "herder";
        if (animals) m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) {
            const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
            if (const ocean::Built* pen = h->first(page == "hens" ? "hen-run" : "paddock")) {
                m_showPen = *pen;
                const glm::vec3 p = ocean::inPen(*pen, page == "hens" ? glm::vec3(1.6f, 0.0f, 4.4f) : page == "animals" ? glm::vec3(-1.6f, 0.0f, 4.7f) : glm::vec3(3.4f, 0.0f, 6.4f));
                stand = {p.x, p.z};
            }
            if (page == "herder") lands.welcome(island.cellX, island.cellZ, ocean::SettlerTrade::Herder);
        });
        if (page == "dance") m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) {
            for (size_t t = 0; t < 7; ++t) lands.welcome(island.cellX, island.cellZ, static_cast<ocean::SettlerTrade>(t));
            const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
            if (const ocean::Built* b = h->first("bandstand")) {
                m_showPen = *b;
                const glm::vec2 p = glm::vec2(b->position.x, b->position.z) + 6.5f * glm::vec2(std::sin(b->yaw + 0.5f), std::cos(b->yaw + 0.5f));
                stand = p;
            }
        });
        const bool pets = page == "pets" || page == "pet" || page == "dogs";
        if (pets || page == "food" || page == "arms") stand = l.office + l.sea * 19.0f + along * 3.0f;
        if (page == "yard") stand = l.office + along * 8.6f + l.sea * 7.5f;
        if (page == "pier") stand = l.root + l.sea * 14.0f;
        if (page == "stock" || page == "rules" || page == "island" || page == "town" || page == "residents" || page == "board") stand = l.office + along * 4.1f + l.sea * 4.6f;
        const bool farm = page == "farm" || page == "sow" || page == "water";
        std::optional<glm::vec2> field; // the one to stand at
        if (farm) m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld& sim) {
            const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
            for (const ocean::Built& p : h->pieces) {
                const ocean::Plot* plot = p.spec().field ? h->plot(p.id) : nullptr;
                if (p.spec().field && !field && (page == "sow" ? !plot : page == "water" ? plot && plot->crop == ocean::cropIndex("carrots") : plot != nullptr)) field = glm::vec2(p.position.x, p.position.z);
            }
            (void)sim;
        });
        if (field) stand = page == "farm" ? *field - along * 1.0f + l.sea * 5.0f : *field + l.sea * (page == "sow" ? -2.0f : 2.0f);
        if (field) m_showField = *field;
        if (page == "water") m_server->fillCan(me, 6);
        if (work && thing) stand = thing->at + glm::vec2(0.0f, 1.5f + 0.5f * thing->scale);
        glm::vec3 there = at(stand);
        if (page == "pier") there.y = ocean::kPierDeck + 0.2f;
        if (page == "plans" || page == "brush" || page == "place" || page == "office" || page == "wagons" || page == "building" || page == "tools" || page == "harbour" || page == "grand") {
            const glm::vec2 table = l.office + along * ocean::kPlanTable.x + l.sea * (ocean::kPlanTable.z + 1.15f);
            there = at(table, 1.2f);
        }
        if (page.starts_with("hall")) { // the main building, as the one of that number in offices(): "land-hall7"
            const size_t which = std::min<size_t>(static_cast<size_t>(std::max(std::atoi(page.c_str() + 4), 0)), ocean::offices().size() - 1);
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) { lands.office(island.cellX, island.cellZ, ocean::offices()[which].house); });
            there = at(l.office + l.sea * 14.5f - along * 7.5f);
        }
        if (page == "paths" || page.starts_with("quay")) {
            int count = 0;
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) { count = page == "paths" ? ocean::showPaths(lands, island, l.office + l.sea * 7.0f - along * 1.0f, l.yaw) : ocean::showQuay(lands, island, l); });
            ocean::log::info("{} pieces of it", count);
            if (page == "paths") there = at(l.office + l.sea * 4.0f - along * 1.0f, 0.3f);
            else if (page == "quay") there = glm::vec3(l.root.x, ocean::kPierDeck + 0.3f, l.root.y) + 24.0f * glm::vec3(l.sea.x, 0.0f, l.sea.y);
            else there = glm::vec3(l.root.x, -0.2f, l.root.y) + 19.0f * glm::vec3(l.sea.x, 0.0f, l.sea.y) + 15.0f * glm::vec3(along.x, 0.0f, along.y); // out of the water
        }
        if (page.starts_with("house")) { // creator mode inside a home: "land-house", "-rooms", "-beds", "-tall" from above, "-outside"
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) {
                uint16_t id = 0;
                for (float back = 26.0f; back < 110.0f && !id; back += 4.0f) // with room around it
                    for (float side = 0.0f; side < 70.0f && !id; side += 5.0f)
                        for (const float s : {-side, side})
                            if (!id) id = lands.put(island.cellX, island.cellZ, "house:farmhouse", l.office - l.sea * back + along * s, l.yaw);
                const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
                if (!id || !h) return;
                for (const char* what : {"timber", "stone", "iron"}) lands.stock(island.cellX, island.cellZ, what, 400);
                m_showPen = *h->find(id);
            });
            if (m_showPen) there = m_showPen->position + glm::vec3(0.0f, 0.1f, 0.0f) + 0.5f * glm::vec3(l.sea.x, 0.0f, l.sea.y);
            if (m_showPen) there.y += m_showPen->spec().house->level(0);
        }
        if (page.starts_with("built-")) { // one building, or a great work after so many steps: "land-built-cathedral@2"
            const size_t sign = page.find('@');
            const std::string what = page.substr(6, sign == std::string::npos ? sign : sign - 6);
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) {
                uint16_t id = 0;
                for (float back = 8.0f; back < 110.0f && !id; back += 4.0f)
                    for (float side = 0.0f; side < 70.0f && !id; side += 5.0f)
                        for (const float s : {-side, side})
                            if (!id) id = lands.put(island.cellX, island.cellZ, what, l.office - l.sea * back + along * s, l.yaw);
                const ocean::Homestead* h = ocean::homesteadAt(lands.lands(), island.cellX, island.cellZ);
                if (!id || !h) return;
                m_showPen = *h->find(id);
                for (int i = sign == std::string::npos ? 0 : std::atoi(page.c_str() + sign + 1); i > 0; --i) lands.finishStep(island.cellX, island.cellZ, id);
            });
            if (m_showPen) {
                const ocean::Buildable& b = m_showPen->spec();
                const float away = std::max({1.9f * b.half.x, 1.7f * b.half.y, 1.0f * b.height}) + 3.0f, a = m_showPen->yaw + 0.55f;
                there = at(glm::vec2(m_showPen->position.x, m_showPen->position.z) + away * glm::vec2(std::sin(a), std::cos(a)));
            }
        }
        if (page == "craft" && m_showBench) there = m_showBench->stand + glm::vec3(0.0f, 0.3f, 0.0f);
        if (page == "park") there = at(l.office + l.sea * 9.5f + along * 8.6f);
        m_server->movePlayer(me, there, uint16_t{0});
        if (page == "park") m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            float x = -4.6f;
            for (const auto& [id, type] : ocean::wagonTypes()) {
                if (ocean::ItemState* w = a.spawn(ocean::itemType(id), at(l.office + l.sea * 5.4f + along * (8.6f + x)))) {
                    w->yaw = l.yaw + 0.55f;
                    for (size_t i = 0; i < type.holds / 2; ++i) w->load.push_back({ocean::itemType(i % 3 ? "timber" : i % 2 ? "stone" : "carrot-crate"), 0});
                }
                x += 2.3f;
            }
        });
        if (pets) m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            size_t i = 0;
            for (const auto& [id, type] : ocean::petTypes()) {
                if (page == "pet" ? id != "pet-ginger-cat" : page == "dogs" && !type.dog) continue;
                const float x = page == "pet" ? 0.0f : page == "dogs" ? static_cast<float>(i % 3) - 1.0f : 0.62f * (static_cast<float>(i) - 2.5f);
                if (ocean::ItemState* pet = a.spawn(ocean::itemType(id), at(stand - l.sea * (page == "pet" ? 1.2f : 2.2f) + along * x), uint16_t{0}, static_cast<uint16_t>(5 + 7 * i))) pet->yaw = l.yaw + 0.8f - 0.33f * static_cast<float>(i), pet->follows = page == "dogs" ? me : uint8_t{0};
                ++i;
            }
        });
        if (page == "food") m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            float x = -0.9f;
            for (const char* id : {"egg-basket", "milk-churn", "pancakes", "omelette"}) a.spawn(ocean::itemType(id), at(stand - l.sea * 1.3f + along * std::exchange(x, x + 0.6f)), uint16_t{0});
        });
        if (page == "arms") m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.hand(me, ocean::itemType("pet-ginger-cat"), 5); });
        if (page == "wagon" || page == "push")
            m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
                if (ocean::ItemState* w = a.spawn(ocean::itemType("wagon"), at(stand + along * 1.9f))) {
                    w->yaw = std::atan2(along.x, along.y) + (page == "wagon" ? 0.9f : 0.0f);
                    for (const char* id : {"timber", "timber", "timber", "timber", "stone", "stone", "timber", "iron", "carrot-crate"}) w->load.push_back({ocean::itemType(id), 0});
                }
                if (page == "wagon")
                    for (const float side : {-1.2f, 1.3f}) a.spawn(ocean::itemType("timber"), at(stand + along * 2.4f + l.sea * side));
            });
        m_landWait = 0, m_showStep = 1;
        return true;
    }
    if (!found) return false;
    const auto& [island, l] = *found;
    const glm::vec2 along{l.sea.y, -l.sea.x};
    if ((page == "pier" || page == "yard") && m_showStep == 1 && m_landWait > 90) { // until one of the islanders' ships is being seen to
        const bool busy = std::ranges::any_of(m_server->traders(), [&](const auto& t) {
            const ocean::Trading& b = t.first.trading;
            return b.cellX == island.cellX && b.cellZ == island.cellZ && (b.task == ocean::TradeTask::Unloading || b.task == ocean::TradeTask::Loading) && b.aboard > 1.5f && b.aboard < 6.0f;
        });
        if (!busy) return m_server->hurry(1.5), true;
        if (page == "pier" && m_client->predicted().position.y < ocean::kPierDeck - 0.1f) { // it was not there yet when they came
            const glm::vec2 p = l.root + l.sea * 30.0f;
            m_server->movePlayer(me, {p.x, ocean::kPierDeck + 0.2f, p.y}, uint16_t{0});
            m_landWait = 40;
            return true;
        }
    }
    if (m_showStep == 1 && (page == "village" || page == "villager" || page == "baker" || page == "sawing") && m_landWait > 40) { // until they are at it
        const ocean::Homestead* h = m_client->homestead();
        const double now = m_client->viewTime();
        const auto is = [&](const ocean::Settler& s) { return s.trade == (page == "baker" ? ocean::SettlerTrade::Cook : page == "sawing" ? ocean::SettlerTrade::Crafter : ocean::SettlerTrade::Farmer); };
        const auto one = h ? std::ranges::find_if(h->settlers, is) : std::vector<ocean::Settler>::const_iterator{};
        const bool ready = h && one != h->settlers.end() && one->now.start > 0.0 && (page == "village" ? m_landWait > 200 : page == "villager" ? one->there(now) && ocean::choreInfo(one->now.chore).work && one->now.ends() - now > 1.0 : one->now.chore == ocean::Chore::Craft && one->there(now));
        if ((page == "village" || page == "baker") && m_landWait == 60) m_server->hurry(page == "baker" ? 30.0 : 14.0);
        if (!ready) return m_landWait < 1500;
        if (page != "village") {
            const glm::vec3 p = one->position(now);
            const float yaw = one->now.yaw, side = page == "villager" ? 1.0f : page == "baker" ? 2.3f : 1.1f;
            if (page != "villager" || m_landWait < 1400) {
                const glm::vec3 beside = p + 1.9f * glm::vec3(std::sin(yaw + side), 0.0f, std::cos(yaw + side));
                m_server->movePlayer(me, beside + glm::vec3(0.0f, 0.3f, 0.0f), uint16_t{0});
            }
            m_showWho = one->id;
        }
        m_landWait = 91, m_showStep = 2;
        return true;
    }
    if (m_showStep == 2 && page == "village") lookAt(at(l.office + l.sea * 2.0f + along * 2.0f, 1.2f)), m_showStep = 3;
    if (m_showStep == 2 && (page == "villager" || page == "baker" || page == "sawing")) {
        const ocean::Homestead* h = m_client->homestead();
        const ocean::Settler* s = h ? h->settler(m_showWho) : nullptr;
        if (s && m_landWait > 105) lookAt(s->position(m_client->viewTime()) + glm::vec3(0.0f, 1.0f, 0.0f));
        if (page == "villager" && s && m_landWait > 112) m_villager.open(s->id), m_showStep = 3;
        return true;
    }
    if (page.starts_with("house") && m_showPen && m_showStep == 1) {
        const ocean::HousePlan plan = ocean::HousePlan{}.with(ocean::AnnexSide::Left, ocean::Annex::Bedroom).with(ocean::AnnexSide::Right, ocean::Annex::Room).withFloors(1);
        if (m_landWait == 40 && (page == "house-tall" || page == "house-outside")) m_landOrder = LandOrder{.order = ocean::orderFor(ocean::Order::ExtendHouse, plan.code), .extra = m_showPen->id};
        if (m_landWait == 65 && page == "house-outside") { // one can only order it from there
            const glm::vec3 p = m_showPen->position;
            m_server->movePlayer(me, at(glm::vec2(p.x, p.z) + 13.0f * l.sea + 9.0f * along, 0.3f), uint16_t{0});
        }
        if (m_landWait <= 90) return true;
        const ocean::Homestead* land = m_client->homestead();
        const ocean::Built* b = land ? land->find(m_showPen->id) : nullptr;
        if (page == "house-outside") lookAt(m_showPen->position + glm::vec3(0.0f, 3.0f, 0.0f));
        else if (b) {
            m_build.openPlans(*m_client, m_camera, 1.0f);
            m_build.openHouse(*b, page == "house-rooms" || page == "house-tall", 0);
            if (page == "house-rooms") m_build.plan(plan);
            if (page == "house-beds") m_build.search("bed"), m_build.choose("piece:country-bed"), m_build.aimAt(b->position + glm::vec3(1.0f, b->spec().house->level(0), 1.0f));
        }
        m_showStep = 3;
        return true;
    }
    if (page == "dance" && m_showStep == 1 && m_landWait == 60) m_server->hurry(25.0);
    if (m_showStep == 1 && m_landWait > 90) {
        if (page == "craft" && m_showBench) lookAt(m_showBench->origin + glm::vec3(0.0f, 0.8f, 0.0f)), m_craft.open(m_showBench->piece, m_showBench->bench);
        if (page == "villagers" || page == "workshops") m_estate.open(page == "villagers" ? 3 : 2);
        if (page == "farm") lookAt(at(m_showField + along * 6.0f - l.sea * 2.0f, 0.4f));
        if (page == "paths") lookAt(at(l.office + l.sea * 10.0f - along * 1.0f, 0.0f));
        if (page.starts_with("quay")) lookAt(at(l.root, 0.0f) + 11.0f * glm::vec3(along.x, 0.0f, along.y) + 3.0f * glm::vec3(l.sea.x, 0.0f, l.sea.y));
        if (page.starts_with("built-") && m_showPen) lookAt(m_showPen->position + glm::vec3(0.0f, 0.42f * m_showPen->spec().height, 0.0f));
        else if (page == "dance" && m_showPen) lookAt(m_showPen->position + glm::vec3(0.0f, 1.3f, 0.0f));
        else if (m_showPen) lookAt(ocean::inPen(*m_showPen, page == "hens" ? glm::vec3(-0.2f, 0.5f, -0.4f) : glm::vec3(-0.6f, 0.6f, 0.0f)));
        if (page == "animals" && m_showPen) m_livestock.open(m_showPen->id);
        if (page == "pets" || page == "food" || page == "pet" || page == "dogs") lookAt(at(glm::vec2(m_client->predicted().position.x, m_client->predicted().position.z) - l.sea * (page == "pet" || page == "food" ? 1.3f : 2.4f), 0.35f));
        if (page == "sow" || page == "water") lookAt(at(m_showField, 0.2f));
        if (page == "water") m_tool = ocean::Tool::WateringCan;
        if (page == "wagon" || page == "push") lookAt(at(glm::vec2(m_client->predicted().position.x, m_client->predicted().position.z) + along * (page == "push" ? 4.0f : 1.9f), 0.4f));
        if (page.empty() || page == "walk") lookAt(at(l.office, 2.0f));
        if (page.starts_with("hall")) lookAt(at(l.office - along * 1.5f, 3.0f));
        if (page == "park") lookAt(at(l.office + l.sea * 5.0f + along * 8.6f, 0.9f));
        if (page == "claim") lookAt(at(l.office, 0.4f)), m_build.openClaim();
        if (page == "yard" || page == "pier") lookAt(page == "pier" ? glm::vec3(l.root.x, 1.8f, l.root.y) + 60.0f * glm::vec3(l.sea.x, 0.0f, l.sea.y) : at(l.office + along * 8.6f, 0.7f));
        if (page == "office" || page == "plans" || page == "brush" || page == "place" || page == "wagons" || page == "building" || page == "tools" || page == "harbour") lookAt(at(l.office + along * ocean::kPlanTable.x + l.sea * ocean::kPlanTable.z, 1.3f));
        if (page == "wagons" || page == "building" || page == "tools") m_office.open(page == "building" ? 1 : page == "tools" ? 2 : 0);
        if (page == "stock" || page == "rules" || page == "island" || page == "town") m_estate.open(page == "rules" ? 1 : page == "town" ? 4 : page == "island" ? 5 : 0);
        if (page == "residents") {
            m_server->modifyLand([&](ocean::Homesteads& lands, ocean::SimulationWorld&) {
                lands.foundBy(m_client->name());
                auto& h = const_cast<ocean::Homestead&>(lands.lands().front()); // what they would have done in an hour
                lands.join(h, "Bo"), h.residents.push_back({.name = "Cy", .given = 64});
                h.residents[0].given = 840, h.residents[0].built = 31, h.residents[1].given = 515, h.residents[1].built = 12;
            });
            m_estate.open(6);
        }
        if (page == "board") lookAt(at(l.office + along * 4.1f + l.sea * 2.9f, 1.4f));
        if (work && thing) lookAt(at(thing->at, 1.2f)), m_tool = page == "chop" ? ocean::Tool::Axe : ocean::Tool::Pickaxe;
        if (page == "plans" || page == "brush" || page == "place" || page == "harbour" || page == "grand") {
            m_build.openPlans(*m_client, m_camera, 1.0f);
            if (page == "place") m_build.choose("house:settler's house"), m_build.aimAt(at(l.office + along * 9.0f + l.sea * 12.0f, 0.0f));
            if (page == "harbour") m_build.choose("plan:pier"), m_build.aimAt(at(l.root, 0.0f));
            if (page == "grand") m_build.choose("pier"), m_build.aimAt(at(l.root + along * 46.0f + l.sea * 30.0f, 0.0f)), m_build.lookFrom(at(l.root - l.sea * 34.0f, 62.0f), std::atan2(l.sea.x, l.sea.y), -0.72f);
            if (page == "brush") m_build.choosePage(4), m_build.aimAt(at(l.root + along * 16.0f + l.sea * 3.0f, 0.0f));
        }
        m_showStep = work || page == "water" || page == "sow" || page == "push" ? 2 : 3;
        m_landWait = 0;
    }
    if (m_showStep == 2 && page == "sow" && m_landWait > 20) {
        if (const auto what = m_client->interaction(); what && what->kind == ocean::Interaction::Kind::Sow) m_seeds.open(what->target);
        m_showStep = 3;
    }
    return true;
}

// All her port guns at once, frozen at one moment
std::vector<ocean::Shot> OceanGame::salvo(float age) const {
    std::vector<ocean::Shot> shots;
    if (!m_client || m_client->boats().empty()) return shots;
    const ocean::BoatState& boat = m_client->boats().front();
    for (size_t i = 0; i < boat.spec().guns.size(); ++i) {
        if (boat.spec().guns[i].side < 0.0f) continue;
        const ocean::GunAim aim = ocean::gunAim(boat, i);
        const float speed = ocean::shotType(ocean::ShotKind::RoundShot).speed, flight = ocean::gunRange(boat, i) / speed;
        shots.push_back({.id = static_cast<uint16_t>(i + 1), .boat = boat.id, .from = aim.muzzle, .velocity = speed * aim.direction, .fired = m_clock - static_cast<double>(age), .end = age > flight ? ocean::ShotEnd::Water : ocean::ShotEnd::Flying, .flight = flight});
    }
    return shots;
}

void OceanGame::updateSound(float dt) {
    if (!m_audio && !m_recorder) return;
    if (m_client && m_client->playing() && m_client->sea()) {
        const glm::vec3 eye = m_camera.position();
        m_client->lookAround(eye);
        m_audible.clear();
        m_audible.push_back({m_client->id(), m_client->self(), true});
        m_audible.back().hits = ocean::chops(m_client->self().tool) && ocean::workInReach(m_client->self(), *m_client->simulation());
        for (const ocean::PlayerSnapshot& p : m_client->others()) {
            m_audible.push_back({p.id, p.state, false});
            m_audible.back().hits = p.state.acting && ocean::chops(p.state.tool) && ocean::workInReach(p.state, *m_client->simulation());
        }
        for (const ocean::ItemView::Person& s : m_settlers) {
            m_audible.push_back({s.id, s.state, false});
            m_audible.back().hits = s.state.acting && ocean::chops(s.state.tool);
        }
        for (const ocean::ItemView::Person& p : m_holders) { // music, and feet that follow it
            auto heard = std::ranges::find(m_audible, p.id, &ocean::SoundPerson::id);
            if (heard == m_audible.end() && m_options.muster.empty()) continue;
            if (heard == m_audible.end()) m_audible.push_back({p.id, p.state, false}), heard = m_audible.end() - 1;
            heard->instrument = p.instrument, heard->tune = p.tune, heard->since = p.since;
            heard->dances = p.performs == ocean::Motion::Dance || p.performs == ocean::Motion::Hornpipe;
        }
        const ocean::Environment env = environment();
        std::optional<glm::vec3> music;
        if (const auto island = m_client->world()->nearestIsland({eye.x, eye.z}, 120.0f); island && m_client->simulation()->celebrating(*island, m_clock))
            if (const auto life = m_client->colliders()->life(*island)) music = life->music;
        m_soundscape.configure(m_volume);
        m_soundscape.update({.ear = {eye, m_camera.forward()},
                             .time = m_clock,
                             .dt = dt,
                             .world = *m_client->world(),
                             .sea = *m_client->sea(),
                             .colliders = *m_client->colliders(),
                             .boats = m_client->boats(),
                             .hulls = m_boatView.hulls(),
                             .people = m_audible,
                             .items = m_client->adventure().items,
                             .ships = m_client->ships(),
                             .shots = m_client->shots(),
                             .lines = m_client->adventure().lines,
                             .swarms = m_client->adventure().swarms,
                             .hive = m_itemView.hive(),
                             .fauna = m_fauna.get(),
                             .seaLife = &m_seaLife,
                             .weather = env.weather.at({eye.x, eye.z}),
                             .windSpeed = env.windSpeed,
                             .windDirection = env.windDirection,
                             .lightning = env.lightning,
                             .night = env.sky.nightFactor,
                             .animals = m_itemView.animals(),
                             .music = music});
    }
    if (m_recorder) m_recorder->advance(dt);
}

OceanGame::~OceanGame() {
    stopServing();
    // GPU work may still reference resources owned by members destroyed below.
    device().waitIdle();
}

void OceanGame::createWorld() {
    device().waitIdle();
    const uint32_t seed = m_config.world.seed;
    m_world = std::make_shared<ocean::WorldGenerator>(m_config.world);
    if (m_client && m_client->world() && ocean::sameWorld(m_config, m_client->config())) m_world->share(*m_client->world()); // what people have done to it
    if (!m_streamer) m_streamer = std::make_unique<ocean::WorldStreamer>(m_world, jobs());
    else m_streamer->reset(m_world);
    if (!m_ocean) {
        m_ocean = std::make_unique<ocean::OceanSimulation>(device(), deletionQueue(), jobs(), m_world, seed);
        for (const auto& [name, value] : m_options.simOverrides)
            if (name == "particles") m_ocean->settings().particles = value != 0.0f;
        m_ocean->setWaveSettings(m_config.sea.waves);
        m_ocean->resetParticles(m_pendingSettings);
    } else {
        m_ocean->setWorld(m_world, seed);
    }
    if (!m_fauna) m_fauna = std::make_unique<ocean::Fauna>(m_world);
    else m_fauna->setWorld(m_world);
    m_renderer->terrain().clear();
    m_renderer->terrain().setPalettes(m_world->params().types);
    m_renderer->props().clear();
    m_renderer->setWorld(m_world);
    m_soundscape.reset();
    // Stay at the same island when only its settings changed.
    auto island = m_world->islandInCell(m_homeIsland.cellX, m_homeIsland.cellZ);
    if (!island) island = m_world->islandInCell(0, 0);
    m_homeIsland = island.value_or(ocean::Island{});
    ocean::log::info("World seed {}: {} at ({:.0f}, {:.0f})", seed, describeIsland(*m_world, m_homeIsland),
                     static_cast<double>(m_homeIsland.center.x), static_cast<double>(m_homeIsland.center.y));
}

// Camera presets around an island, relative to its windward shore (where the
// waves come in).
void OceanGame::applyCameraPreset(int preset) {
    const ocean::Island& island = m_homeIsland;
    const float waveAngle = glm::radians(m_config.sea.waves.windDirectionDeg);
    const glm::vec2 out = -glm::vec2(std::cos(waveAngle), std::sin(waveAngle)); // from the island towards the waves
    const glm::vec2 shore = findShore(*m_world, island, out);
    const glm::vec2 side{-out.y, out.x};
    auto at = [&](glm::vec2 xz, float y) { return glm::vec3(xz.x, y, xz.y); };
    switch (preset) {
    case 1: // on the beach looking at the surf
        m_camera.lookAt(at(shore - out * 7.0f + side * 3.0f, 2.6f), at(shore + out * 14.0f, 0.3f));
        break;
    case 2: // high overview of the island
        m_camera.lookAt(at(island.center + out * (island.radius * 1.5f + 110.0f) + side * 40.0f, island.radius * 0.6f + 45.0f), at(island.center, 0.0f));
        break;
    case 3: // low over the water, along the incoming waves
        m_camera.lookAt(at(shore + out * 12.0f + side * 14.0f, 2.6f), at(shore - side * 6.0f, 0.5f));
        break;
    case 4: { // on the beach further along the shore, looking back at the surf
        const glm::vec2 a = glm::normalize(out + side * 1.1f);
        const glm::vec2 p = findShore(*m_world, island, a) - a * 5.0f;
        m_camera.lookAt(at(p, std::max(m_world->height(p), 0.0f) + 1.8f), at(shore + out * 6.0f - side * 6.0f, 0.8f));
        break;
    }
    case 5: // out at sea, a few metres above the swell
        m_camera.lookAt(at(shore + out * 140.0f - side * 60.0f, 5.0f), at(shore + out * 200.0f - side * 110.0f, 0.5f));
        break;
    case 6: { // the village from beside its dock, or the nearest beach if there is none
        if (!island.village) return applyCameraPreset(1);
        const glm::vec2 sea = island.villageDir, along{-sea.y, sea.x};
        m_camera.lookAt(at(island.bay + along * 17.0f + sea * 8.0f, 6.5f), at(island.square + sea * 4.0f, 2.5f));
        break;
    }
    case 7: { // among the trees
        glm::vec2 best = island.center;
        float bestForest = -1.0f;
        for (int i = 0; i < 400; ++i) {
            const float r = island.radius * 0.7f * std::sqrt(static_cast<float>(i) / 400.0f), a = 2.4f * static_cast<float>(i);
            const glm::vec2 p = island.center + glm::vec2(std::cos(a), std::sin(a)) * r;
            const float h = m_world->height(island, p);
            if (h < 2.5f || h > 14.0f || m_world->normal(island, p).y < 0.93f) continue;
            const float forest = m_world->forest(island, p);
            if (forest > bestForest) {
                bestForest = forest;
                best = p;
            }
        }
        const float eye = m_world->height(island, best) + 2.2f;
        const glm::vec2 ahead = best + side * 20.0f;
        m_camera.lookAt(at(best, eye), at(ahead, m_world->height(island, ahead) + 3.5f));
        break;
    }
    case 9: { // the ship, seen from outside; follows her
        if (!m_client || m_client->boats().empty()) break;
        const ocean::BoatState& boat = watchedShip();
        if (m_options.aboard) { // a fixed spot on board
            const glm::vec3 eye{*m_options.aboard}, ahead{std::sin(glm::radians(m_options.aboard->w)), -0.18f, std::cos(glm::radians(m_options.aboard->w))};
            m_camera.lookAt(boat.toWorld(eye), boat.toWorld(eye + ahead));
            break;
        }
        const float yaw = boat.heading() + glm::radians(m_options.shipAngle);
        const float size = ocean::boatModel(boat.type).halfLength, away = 2.25f * size;
        const glm::vec3 target = boat.position + glm::vec3(0.0f, 0.48f * size, 0.0f);
        m_camera.lookAt(target + glm::vec3(std::sin(yaw) * away, 0.2f * size, std::cos(yaw) * away), target);
        break;
    }
    case 10: { // a house of the village, or of the nearest one that has it
        const ocean::HouseType& type = *std::ranges::find(ocean::houseTypes(), m_options.house, &ocean::HouseType::id);
        std::vector<ocean::Island> islands;
        const glm::vec2 reach(6.0f * m_worldParams.cellSize);
        m_world->islandsInBox(island.center - reach, island.center + reach, islands);
        std::ranges::sort(islands, {}, [&](const ocean::Island& i) { return glm::length(i.center - island.center); });
        for (const ocean::Island& i : islands) {
            if (!i.village) continue;
            const ocean::IslandLayout layout = ocean::layoutIsland(*m_world, i);
            const auto it = std::ranges::find(layout.props, type.outside, &ocean::PlacedProp::kind);
            if (it == layout.props.end()) continue;
            const float yaw = 2.0f * std::atan2(it->instance.rotation.y, it->instance.rotation.w), c = std::cos(yaw), s = std::sin(yaw);
            const auto& [x, y, z, turn, tilt] = m_options.houseEye;
            const float a = yaw + glm::radians(turn), t = glm::radians(tilt);
            const glm::vec3 eye = glm::vec3(it->instance.positionScale) + glm::vec3(c * x + s * z, y, -s * x + c * z);
            m_camera.lookAt(eye, eye + glm::vec3(std::sin(a) * std::cos(t), std::sin(t), std::cos(a) * std::cos(t)));
            break;
        }
        break;
    }
    case 11: // under water, off the beach
        m_camera.lookAt(at(shore + out * 45.0f, -1.3f), at(shore + out * 65.0f + side * 6.0f, -1.9f));
        break;
    case 8: // in the village square
        if (!island.village) return applyCameraPreset(7);
        m_camera.lookAt(at(island.square + island.villageDir * 13.0f, m_world->height(island, island.square) + 2.4f),
                        at(island.square - island.villageDir * 10.0f, m_world->height(island, island.square) + 2.6f));
        break;
    default: // from the open sea towards the island
        m_camera.lookAt(at(shore + out * 34.0f + side * 10.0f, 7.0f), at(shore - out * 12.0f, 1.0f));
        break;
    }
}

void OceanGame::teleportToIsland(const ocean::Island& island) {
    m_homeIsland = island;
    applyCameraPreset(0);
}

void OceanGame::teleportToNextIsland() {
    std::vector<ocean::Island> islands;
    const glm::vec3 p = m_camera.position();
    const glm::vec2 c{p.x, p.z};
    const glm::vec2 reach(3.0f * m_worldParams.cellSize);
    m_world->islandsInBox(c - reach, c + reach, islands);
    std::erase_if(islands, [&](const ocean::Island& i) { return i.id() == m_homeIsland.id(); });
    if (islands.empty()) return;
    // The nearest island in the direction the camera faces, else the nearest overall.
    const glm::vec3 f = m_camera.forward();
    const glm::vec2 fwd = glm::length(glm::vec2(f.x, f.z)) > 1e-3f ? glm::normalize(glm::vec2(f.x, f.z)) : glm::vec2(1, 0);
    auto score = [&](const ocean::Island& i) {
        const glm::vec2 d = i.center - c;
        const float dist = glm::length(d);
        return dist * (glm::dot(d / std::max(dist, 1.0f), fwd) > 0.3f ? 1.0f : 3.0f);
    };
    teleportToIsland(*std::min_element(islands.begin(), islands.end(),
                                       [&](const auto& a, const auto& b) { return score(a) < score(b); }));
}

// --watch trader, or one that is at a pier, at sea or waiting; otherwise the crew's own ship
const ocean::BoatState& OceanGame::watchedShip() {
    const std::vector<ocean::BoatState>& boats = m_client->boats();
    if (!m_watch.starts_with("trader")) return boats.front();
    const ocean::BoatState* best = nullptr;
    const auto away = [&](const ocean::BoatState& b) { return b.id == m_watchedShip ? -1.0f : glm::length(b.position - boats.front().position); }; // stays with one for as long as she fits
    for (const ocean::BoatState& b : boats) {
        using enum ocean::TradeTask;
        const ocean::TradeTask task = b.trading.task;
        const bool wanted = ocean::isTrader(b.id) && (m_watch == "trader" || (m_watch == "trader-at-pier" && b.trading.alongside()) || (m_watch == "trader-at-sea" && task == Sailing) || (m_watch == "trader-waiting" && task == Waiting && b.holding));
        if (wanted && (!best || away(b) < away(*best))) best = &b;
    }
    if (best) m_watchedShip = best->id;
    return best ? *best : boats.front();
}

void OceanGame::watchWildlife() {
    if (m_watch.starts_with("trader")) return applyCameraPreset(9);
    if (m_watch.empty()) return;
    if (m_watch == "fish") { // the nearest shoal in the sea, from close by
        const auto all = m_itemView.fishing().swimmers();
        const auto near = std::ranges::min_element(all, {}, [&](const ocean::Swimmer& s) { return glm::length(s.position - m_camera.position()); });
        if (near == all.end()) return;
        const glm::vec3 out = glm::normalize(m_camera.position() - near->position + glm::vec3(0.0f, 1e-3f, 0.0f));
        const float away = 1.2f + 1.6f * ocean::fishLength(near->kind, near->weight);
        m_camera.lookAt(near->position + away * glm::normalize(glm::vec3(out.x, 0.25f, out.z)), near->position);
        return;
    }
    if (const size_t cut = m_watch.find('@'); m_watch.starts_with("whales") || m_watch.starts_with("orcas") || m_watch.starts_with("pod")) { // of the open sea; "whales@30,8,60": away, up, degrees from ahead
        const auto kind = m_watch[0] == 'w' ? ocean::SeaCreature::Humpback : m_watch[0] == 'o' ? ocean::SeaCreature::Orca : ocean::SeaCreature::Dolphin;
        std::vector<ocean::Pod> pods;
        ocean::podsNear(*m_world, m_homeIsland.center, 9000.0f, pods);
        const auto far = [&](const ocean::Pod& p) { return p.kind == kind ? glm::length(p.centre - m_homeIsland.center) : 1e9f; };
        const auto pod = std::ranges::min_element(pods, {}, far);
        if (pod == pods.end() || pod->kind != kind) return ocean::log::warn("No {} anywhere near", m_watch), m_watch.clear();
        float away = 26.0f, up = 7.0f, turn = 70.0f;
        if (cut != std::string::npos) std::sscanf(m_watch.c_str() + cut + 1, "%f,%f,%f", &away, &up, &turn);
        const ocean::SwimPose pose = ocean::swim(*pod, 0, m_clock);
        const float yaw = std::atan2(pose.forward.x, pose.forward.z) + glm::radians(turn);
        const glm::vec3 p{pose.position.x, 0.0f, pose.position.z};
        m_camera.lookAt(p + glm::vec3(away * std::sin(yaw), up, away * std::cos(yaw)), p + glm::vec3(0.0f, up < 0.0f ? pose.position.y : 0.0f, 0.0f));
        return;
    }
    if (m_watch.starts_with("place:")) { // a landmark, as "place:koi_pond" or, from another distance, height and side, "place:pagoda@20,6,45"
        std::string name = m_watch.substr(6, m_watch.find('@') - 6);
        std::ranges::replace(name, '_', ' ');
        const ocean::IslandLayout layout = ocean::layoutIsland(*m_world, m_homeIsland);
        const auto it = std::ranges::find_if(layout.props, [&](const ocean::PlacedProp& p) { return name == ocean::propDef(p.kind).name; });
        float away = 7.0f, up = 2.5f, turn = 30.0f;
        if (const size_t more = m_watch.find('@'); more != std::string::npos) std::sscanf(m_watch.c_str() + more + 1, "%f,%f,%f", &away, &up, &turn);
        if (it == layout.props.end()) ocean::log::warn("No {} on this island", name);
        else {
            const float yaw = 2.0f * std::atan2(it->instance.rotation.y, it->instance.rotation.w) + glm::radians(turn);
            const glm::vec3 p{it->instance.positionScale};
            glm::vec3 eye = p + glm::vec3(away * std::sin(yaw), up, away * std::cos(yaw));
            eye.y = std::max(eye.y, m_world->height(m_homeIsland, {eye.x, eye.z}) + 0.8f);
            m_camera.lookAt(eye, p + glm::vec3(0.0f, 0.35f * up, 0.0f));
        }
        m_watch.clear();
        return;
    }
    const ocean::IslandType& type = m_world->type(m_homeIsland);
    const auto spec = std::find_if(type.wildlife.begin(), type.wildlife.end(), [&](const auto& w) { return w.name == m_watch; });
    const auto place = spec != type.wildlife.end() ? m_fauna->locate(m_homeIsland, *spec) : std::nullopt;
    if (!place) {
        ocean::log::warn("No {} on this island", m_watch);
        m_watch.clear();
        return;
    }
    // The animal nearest to where the group lives; the group itself until it has been spawned.
    const ocean::PropInstance* target = nullptr;
    float nearest = 60.0f;
    for (const ocean::PropInstance& i : m_fauna->instances(spec->kind)) {
        const float d = glm::length(glm::vec3(i.positionScale) - *place);
        if (d < nearest) {
            nearest = d;
            target = &i;
        }
    }
    const glm::vec3 p = target ? glm::vec3(target->positionScale) : *place;
    const float distance = std::clamp(spec->range * 0.35f, 0.9f, 7.0f);
    glm::vec3 eye = p + glm::vec3(0.75f, spec->behaviour == ocean::Behaviour::Walk ? 0.65f : 0.35f, 0.65f) * distance;
    eye.y = std::max(eye.y, m_world->height(m_homeIsland, {eye.x, eye.z}) + 0.4f);
    m_camera.lookAt(eye, p + glm::vec3(0.0f, 0.08f * distance, 0.0f));
}

void OceanGame::reloadShaders() {
    device().waitIdle();
    try {
        m_ocean->solver().createPipelines();
        m_renderer->createPipelines();
        ocean::log::info("Shaders reloaded");
    } catch (const std::exception& e) {
        ocean::log::error("Shader reload failed: {}", e.what());
    }
}

float OceanGame::surfaceOffset() const { return 0.6f * m_renderer->particleRenderRadius(); }

void OceanGame::splashAtCursor() {
    const VkExtent2D extent = swapchain().extent();
    const ocean::Ray ray = m_camera.screenRay(input().mousePosition(),
                                              {static_cast<float>(extent.width), static_cast<float>(extent.height)});
    const float seaLevel = m_world->seaLevel() + m_ocean->seaLevelOffset();
    if (std::abs(ray.direction.y) < 1e-4f) return;
    const float t = (seaLevel - ray.origin.y) / ray.direction.y;
    if (t <= 0.0f) return;
    const glm::vec3 hit = ray.origin + ray.direction * t;
    m_splashes[m_nextSplash++ % m_splashes.size()] = {{hit.x, hit.z}, m_ocean->time(), m_splashStrength / 7.0f};
    if (m_audio || m_recorder) m_soundscape.stage().play(ocean::Sound::SplashBig, hit, 1.0f);
    if (!m_ocean->particlesActive()) return;
    // Impulse centred just below the surface: pushes water down and outward,
    // like a rock dropped into the sea.
    m_ocean->solver().addImpulse(hit + glm::vec3(0.0f, 0.6f, 0.0f), m_splashRadius, m_splashStrength);
}

void OceanGame::streamWorld() {
    const ocean::PlayerState* self = m_client && m_client->playing() && m_playing && !m_noClip ? &m_client->predicted() : nullptr;
    const VkExtent2D screen = swapchain().extent();
    m_streamer->update(m_camera.position(), m_glass.focus(m_camera, static_cast<float>(screen.width) / static_cast<float>(std::max(screen.height, 1u)), self && self->boat && m_camera.position().y > 9.0f, ui().dt()));
    m_renderer->props().setMagnification(m_glass.magnification());
    m_renderer->props().setCut(m_client && m_client->playing() && m_build.creating() ? m_build.cut(*m_client) : std::nullopt);
    m_renderer->characters().setMagnification(m_glass.magnification());
    for (const ocean::ChunkKey& key : m_streamer->takeRemoved()) {
        m_renderer->terrain().removeChunk(key);
        m_renderer->props().removeChunk(key);
    }
    for (const ocean::ChunkData& chunk : m_streamer->takeCompleted(24)) {
        m_renderer->terrain().setChunk(chunk);
        if (chunk.scatter) m_renderer->props().setChunk(chunk.key, *chunk.scatter);
    }
}

void OceanGame::onUpdate(float dt) {
    ++m_frameNumber;
    doMenuAction(std::exchange(m_menuAction, Menu::Action::None));
    if (std::exchange(m_hostRequest, false)) host();
    if (!m_joinRequest.empty()) join(std::exchange(m_joinRequest, {}));
    finishJoining();
    if (!m_playing && !m_menu.isOpen()) m_camera.update(input(), dt);
    showAtOnce();
    updatePlayer(dt);
    if (!m_options.stage.empty()) { // one after the other, for one picture each
        const int late = m_frameNumber - m_options.screenshotFrame;
        const auto k = std::min(late <= 0 ? size_t{0} : static_cast<size_t>((late - 1) / m_options.screenshotInterval + 1), m_options.stage.size() - 1);
        if (!m_stage || k != m_staged) m_stage.emplace(m_options.stage[k]), m_staged = k;
    }
    if (m_stage) m_stage->draw(m_renderer->characters(), m_camera, dt);
    for (const auto& [key, person] : m_itemView.people().all())
        if (person.seen && !(m_barber.isOpen() && m_client && key == ocean::PeopleView::kPlayers + m_client->id())) m_renderer->characters().add(person.actor, person.look, {.shadowOnly = person.fromInside});
    if (const ocean::OwnArms& arms = m_itemView.ownArms(); arms.seen() && m_client)
        if (const auto* self = m_itemView.people().find(ocean::PeopleView::kPlayers + m_client->id())) m_renderer->characters().add(arms.position(), arms.rotation(), 1.0f, arms.skin(), self->look, {.shadow = false});
    showLooks(dt);
    meet();
    if (m_options.cameraPreset == 9 || m_options.aboard) applyCameraPreset(9);
    if (m_options.flySpeed != 0.0f) {
        const glm::vec3 f = m_camera.forward();
        const glm::vec3 flat = glm::normalize(glm::vec3(f.x, 0.0f, f.z));
        const glm::vec3 p = m_camera.position() + flat * (m_options.flySpeed * dt);
        m_camera.lookAt(p, p + f);
    }

    if (!m_playing && !m_menu.isOpen()) { // tools for looking at the world
        if (input().keyPressed(GLFW_KEY_R)) m_ocean->resetParticles(m_pendingSettings);
        if (input().keyPressed(GLFW_KEY_G) && hosting()) {
            m_worldParams.seed = std::random_device{}();
            m_rebuildWorld = true;
        }
        if (input().keyPressed(GLFW_KEY_N)) teleportToNextIsland();
        if (input().keyPressed(GLFW_KEY_T) && hosting()) {
            m_config.setHours(m_clock, m_config.hoursAt(m_clock) + 1.0);
            pushConfig();
        }
        if (input().keyPressed(GLFW_KEY_F1)) m_showUI = !m_showUI;
        for (int i = 0; i < 9; ++i)
            if (input().keyPressed(GLFW_KEY_1 + i)) {
                m_watch.clear();
                applyCameraPreset(i);
            }
        if (input().mousePressed(GLFW_MOUSE_BUTTON_LEFT) && !ImGui::GetIO().WantCaptureMouse) splashAtCursor();
    }
    if (input().keyPressed(GLFW_KEY_M)) m_volume.muted = !m_volume.muted;
    if (input().keyPressed(GLFW_KEY_F5)) reloadShaders();
    if (input().keyPressed(GLFW_KEY_F12)) requestScreenshot("fairwinds_screenshot.png");

    if (m_rebuildWorld) {
        m_rebuildWorld = false;
        m_config.world = m_worldParams;
        createWorld();
        m_worldSeen = 0; // our own copy is already the new one
        pushConfig();
        // Don't leave the camera inside a new hill.
        const glm::vec3 p = m_camera.position(), f = m_camera.forward();
        const float ground = m_world->height(glm::vec2(p.x, p.z)) + 2.0f;
        if (p.y < ground) m_camera.lookAt({p.x, ground, p.z}, glm::vec3(p.x, ground, p.z) + f);
    }

    m_ocean->update(m_camera.position(), m_camera.forward(), dt);
    streamWorld();
    m_fauna->update(m_camera.position(), m_clock, dt, m_dayNight.state(),
                    m_world->seaLevel() + m_ocean->seaLevelOffset(), m_client ? m_client->sea() : nullptr);
    if (m_fauna->settings().enabled) m_seaLife.update(*m_world, m_client ? m_client->sea() : nullptr, m_client && m_client->playing() ? std::span<const ocean::BoatState>(m_client->boats()) : std::span<const ocean::BoatState>{}, m_camera.position(), m_clock, dt, m_dayNight.state().nightFactor);
    else m_seaLife.clear();
    for (const auto& s : m_seaLife.splashes()) m_splashes[m_nextSplash++ % m_splashes.size()] = {s.position, s.time, s.strength};
    watchWildlife();
    updateSound(dt);
    if (hosting() && m_client && m_client->playing()) { // what the command line asked for
        if (!m_options.give.empty() && m_options.use.empty()) {
            const uint8_t given = ocean::itemType(std::exchange(m_options.give, {}));
            if (const ocean::ItemType& t = ocean::itemTypes()[given]; t.packed() && t.gear != ocean::Tool::Rod) m_tool = t.gear, m_weapon = t.kind;
            else handOut(given);
        }
        for (int n = std::exchange(m_options.holes, 0); n > 0; --n) holeShip(1 + n % 3);
        if (const float water = std::exchange(m_options.flood, 0.0f); water > 0.0f) m_server->modifyBoats([&](std::vector<ocean::BoatState>& boats) { boats.front().water = water; });
        if (std::exchange(m_options.fullStore, false)) fillStore();
        if (!m_options.rod.empty() || !m_options.fish.empty() || m_options.finds) {
            m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
                if (!m_options.rod.empty()) a.giveTackle();
                for (size_t i = 0; i < ocean::kFishKindCount; ++i)
                    if (m_options.fish == ocean::fishType(static_cast<ocean::FishKind>(i)).id) a.fishing().tempt(static_cast<ocean::FishKind>(i), ocean::middlingWeight(static_cast<ocean::FishKind>(i)));
                if (m_options.fish == "all") a.fillBook();
                if (m_options.finds) a.fillBasket();
            });
            for (size_t i = 0; i < ocean::kRodCount; ++i)
                if (m_options.rod == ocean::rodType(static_cast<ocean::RodKind>(i)).id) m_server->giveRod(m_client->id(), static_cast<ocean::RodKind>(i));
            m_fishing = !m_options.fish.empty() && m_options.fish != "all";
            m_options.rod.clear(), m_options.fish.clear();
        }
        if (const std::string asked = std::exchange(m_options.weapon, {}); !asked.empty()) {
            m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.arm(ocean::Arsenal::everything()); });
            const size_t colon = asked.find(':');
            m_weapon = static_cast<uint8_t>(std::ranges::find(ocean::weapons(), asked.substr(0, colon), &ocean::WeaponType::id) - ocean::weapons().begin());
            m_tool = ocean::Tool::Weapon;
            if (colon != std::string::npos) m_drill = asked.substr(colon + 1);
        }
        for (const std::string& what : std::exchange(m_options.hire, {}))
            if (what == "anybody") hireAnybody();
            else m_server->modifyCrew([&](ocean::CrewMind& crew, double time) {
                const auto n = static_cast<uint32_t>(crew.book().hands.size());
                constexpr std::array kNames{"Rook", "Hattie", "Tam", "Marlow", "Bess", "Cobb", "Una", "Salty"};
                crew.hire({.key = n + 1, .name = kNames[n % kNames.size()], .look = ocean::Appearance::random(n * 77u + 9u)}, time, static_cast<ocean::Temper>((n * 3 + 4) % static_cast<uint32_t>(ocean::Temper::Count)));
                const uint8_t id = crew.book().hands.back().id;
                for (size_t t = 0; t < ocean::kCrewTasks; ++t)
                    if (what == ocean::crewTask(static_cast<ocean::CrewTask>(t)).id) crew.assign(id, static_cast<ocean::CrewTask>(t));
                if (what == "plank") crew.condemn(id);
                if (what == "mutiny") crew.stir();
                if (what == "uniform") crew.dress({static_cast<uint8_t>(n % 4 + 1), 12});
                if (what == "wish") crew.longFor(id, {.kind = ocean::CrewWish::Kind::Whales, .until = 1e12}), crew.drill(id, ocean::CrewTask::Sails, 80), crew.owe(35);
                if (what == "trouble") crew.provoke(id, ocean::Mischief::Alarm, time);
            });
        if (std::exchange(m_options.helmets, false)) m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.fitRefit(ocean::Refit::Helmets); });
        if (const int gold = std::exchange(m_options.gold, 0); gold > 0) m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.earn(static_cast<uint32_t>(gold)); });
        if (const int points = std::exchange(m_options.standing, 0); points > 0) m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld& sim) { a.please(m_homeIsland, points, m_client->id(), sim); });
        if (std::exchange(m_options.treasureMap, false))
            m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld& sim) {
                a.giveMap(0, m_client->id(), m_homeIsland.center, sim, true);
                a.giveMap(1, m_client->id(), m_homeIsland.center, sim);
            });
    }

    if (m_options.probe) {
        m_frameTimes.push_back(dt * 1000.0f);
        m_worstCpu = std::max(m_worstCpu, cpuFrameMs()); // of the frame before
        if (m_frameNumber % 120 == 0) printProbe();
    }
    if (m_options.screenshotPath) {
        const int64_t since = static_cast<int64_t>(m_frameNumber) - m_options.screenshotFrame;
        const int64_t interval = m_options.screenshotInterval, count = m_options.screenshotCount;
        if (since >= 0 && since % interval == 0 && since / interval < count) {
            std::filesystem::path path = *m_options.screenshotPath;
            if (count > 1)
                path.replace_filename(path.stem().string() + "_" + std::to_string(since / interval) + path.extension().string());
            ocean::log::info("Picture at {:.1f} s on the sea clock", m_clock);
            requestScreenshot(path);
        }
        if (since == (count - 1) * interval + 3) requestQuit();
    }
}

void OceanGame::printProbe() {
    const glm::vec3 f = m_ocean->focusPoint();
    ocean::log::info("t={:.1f}s particles={} seaOffset={:+.3f} focus=({:.0f},{:.0f}) chunks={} props={} lights={} "
                     "fauna={} time={:.2f}h Hs={:.2f}m fps={:.0f}",
                     m_ocean->time(), m_ocean->solver().particleCount(), static_cast<double>(m_ocean->seaLevelOffset()),
                     static_cast<double>(f.x), static_cast<double>(f.z), m_renderer->terrain().chunkCount(),
                     m_renderer->props().chunkCount(), m_renderer->pointLightCount(), m_fauna->count(),
                     static_cast<double>(m_dayNight.settings().timeOfDay),
                     static_cast<double>(m_ocean->waves().significantHeight()), static_cast<double>(fps()));
    std::string passes;
    float total = 0.0f;
    for (const auto& entry : profiler().results()) {
        passes += std::format(" {}={:.2f}", entry.name, static_cast<double>(entry.milliseconds));
        total += entry.milliseconds;
    }
    ocean::log::info("Sound: {} voices, {:.1f} % of a core, peak {:.2f}", m_mixer.voices(), static_cast<double>(m_mixer.load() * 100.0f), static_cast<double>(m_mixer.level()));
    std::string heard;
    for (size_t i = 0; i < ocean::kSoundCount; ++i)
        if (const uint32_t n = m_soundscape.stage().plays(static_cast<ocean::Sound>(i))) heard += std::format(", {} x{}", ocean::soundDef(static_cast<ocean::Sound>(i)).name, n);
    if (!heard.empty()) ocean::log::info("Heard so far: {}", heard.substr(2));
    const ocean::PropRenderer& props = m_renderer->props();
    ocean::log::info("Props: {} draws of {} things, {:.2f} M triangles; shadows {} draws of {}, {:.2f} M triangles", props.drawCallsLastFrame(), props.instancesLastFrame(),
                     static_cast<double>(props.trianglesLastFrame()) * 1e-6, props.shadowDrawCallsLastFrame(), props.shadowInstancesLastFrame(), static_cast<double>(props.shadowTrianglesLastFrame()) * 1e-6);
    ocean::log::info("CPU {:.1f} ms, GPU {:.1f} ms:{}", static_cast<double>(cpuFrameMs()), static_cast<double>(total), passes);
    std::ranges::sort(m_frameTimes); // what is felt is the longest, not the average
    if (!m_frameTimes.empty())
        ocean::log::info("Frames: half within {:.1f} ms, longest {:.1f} ms; longest CPU {:.1f} ms, longest step of the server {:.1f} ms", static_cast<double>(m_frameTimes[m_frameTimes.size() / 2]), static_cast<double>(m_frameTimes.back()),
                         static_cast<double>(m_worstCpu), static_cast<double>(m_server ? m_server->takeStats().slowestStepMs : 0.0f));
    m_frameTimes.clear();
    m_worstCpu = 0.0f;
}

void OceanGame::onFrameStart(const ocean::FrameContext& frame) {
    m_ocean->beginFrame(frame.frameIndex, surfaceOffset(), frame.deltaTime);
}

void OceanGame::onFixedUpdate(const ocean::FrameContext& frame, float dt) {
    m_ocean->step(frame.cmd, profiler(), dt);
}

ocean::Environment OceanGame::environment() const {
    ocean::Environment env;
    env.sky = m_dayNight.state();
    const ocean::DayNightSettings& dn = m_dayNight.settings();
    env.sunIrradiance = dn.sunIntensity * glm::vec3(1.0f, 0.97f, 0.93f);
    env.moonIrradiance = dn.moonIntensity * (0.15f + 0.85f * env.sky.moonPhase) * glm::vec3(0.78f, 0.85f, 1.0f);
    const float a = glm::radians(m_config.sea.waves.windDirectionDeg);
    env.windDirection = {std::cos(a), std::sin(a)};

    const glm::vec3 eye = m_camera.position();
    const glm::vec2 here{eye.x, eye.z};
    const ocean::WeatherSettings& ws = m_config.sea.weather;
    env.weather = ocean::weatherAround(m_config.world.seed, ws, env.windDirection, ocean::weatherCell(here, m_clock, env.windDirection), m_clock);
    env.lightning = ocean::lightningAt(m_config.world.seed, env.weather, here, m_clock);
    const ocean::WeatherAmounts w = env.weather.at(here);
    env.windSpeed = ocean::windSpeedAt(w, ws, m_config.sea.waves.windSpeed);
    env.windStrength = std::min(env.windSpeed / 6.0f, 2.6f);
    env.fogBanks = 1.0f - 0.9f * w.x;
    // Clouds take the sun; the eye adapts to most of it.
    const float shade = 1.0f - 0.94f * ocean::smoothstep(0.1f, 0.95f, w.w);
    env.sky.lightRadiance *= shade;
    env.sky.sunRadiance *= shade;
    env.sky.moonRadiance *= shade;
    env.sky.starVisibility *= 1.0f - w.w;
    env.sky.lampFactor = std::max({env.sky.lampFactor, 0.55f * ocean::smoothstep(0.3f, 0.6f, w.x), 0.6f * ocean::smoothstep(0.4f, 0.8f, w.y)}); // lanterns are lit when it gets dark
    if (const auto island = m_world->nearestIsland(here, 420.0f)) { // the air of an island reaches some way out to sea
        const ocean::IslandType& type = m_world->type(*island);
        const float close = 1.0f - ocean::smoothstep(40.0f, 400.0f, glm::length(here - island->center) - island->radius);
        env.air = type.air;
        env.drift = close * (type.air == ocean::Air::Petals ? (island->cover == ocean::IslandCover::Barren ? 0.0f : 0.35f + 0.65f * m_world->forest(*island, here)) : 1.0f);
        env.snow = type.snow ? ocean::smoothstep(0.15f, 0.6f, close) : 0.0f;
        env.aurora = type.snow ? close * ocean::smoothstep(0.45f, 0.95f, env.sky.nightFactor) * (1.0f - w.w) : 0.0f;
    }
    env.sky.exposure *= std::lerp(1.0f, 1.35f, w.w * (1.0f - w.y)) * std::lerp(1.0f, 1.1f, w.x);
    return env;
}

void OceanGame::onRender(const ocean::FrameContext& frame) {
    const float aspect = static_cast<float>(frame.extent.width) / static_cast<float>(frame.extent.height);
    ocean::WorldView view;
    view.view = m_camera.view();
    view.projection = m_camera.projection(aspect);
    view.cameraPosition = m_camera.position();
    view.nearPlane = m_camera.nearPlane();
    view.fovY = m_camera.fovY();
    view.aspect = aspect;
    view.time = static_cast<float>(std::fmod(m_clock, 3600.0));
    view.deltaTime = frame.deltaTime;

    m_ocean->endFrame(frame.cmd, frame.frameIndex);

    for (size_t k = 0; k < ocean::kPropKindCount; ++k) {
        const auto kind = static_cast<ocean::PropKind>(k);
        const auto animals = m_fauna->instances(kind);
        const auto ships = m_boatView.instances(kind), things = m_itemView.instances(kind), shots = m_shotView.instances(kind), swimmers = m_seaLife.instances(kind);
        m_instances.assign(animals.begin(), animals.end());
        m_instances.insert(m_instances.end(), ships.begin(), ships.end());
        m_instances.insert(m_instances.end(), things.begin(), things.end());
        m_instances.insert(m_instances.end(), shots.begin(), shots.end());
        m_instances.insert(m_instances.end(), swimmers.begin(), swimmers.end());
        m_renderer->props().setDynamic(frame.frameIndex, kind, m_instances, k < ocean::kWorldKindCount ? ~size_t{0} : m_itemView.shadowCasters(kind));
    }
    std::vector<ocean::PointLight> lamps = m_boatView.lights();
    lamps.insert(lamps.end(), m_itemView.lights().begin(), m_itemView.lights().end());
    lamps.insert(lamps.end(), m_shotView.lights().begin(), m_shotView.lights().end());
    m_renderer->props().setDynamicLights(std::move(lamps));

    ocean::WaterState water;
    water.waves = m_ocean->waveBuffer(frame.frameIndex);
    water.waveCount = static_cast<uint32_t>(m_ocean->waves().gpuData().size());
    water.waveTimeOffset = m_ocean->renderTimeOffset();
    water.fluidActive = m_ocean->particlesActive();
    if (water.fluidActive) water.fluid = m_ocean->solver().particles();
    water.time = m_ocean->time();
    water.surfPeriod = m_config.sea.surfPeriod;
    // Surf grows with the sea state offshore.
    water.surfHeight = ocean::surfHeight(m_config.sea, m_ocean->waves().significantHeight());
    water.compression = m_ocean->waves().compression();
    water.choppiness = std::clamp(m_config.sea.waves.choppiness, 0.0f, 1.0f);
    water.hulls = m_boatView.hulls();
    for (size_t i = 0; i < m_splashes.size(); ++i) {
        const Splash& s = m_splashes[i];
        const double age = water.time - s.time;
        water.splashes[i] = {s.position, age < 8.0 ? static_cast<float>(age) : -1.0f, s.strength};
    }
    for (size_t i = 0; i < std::min(water.spouts.size(), m_seaLife.spouts().size()); ++i) water.spouts[i] = m_seaLife.spouts()[i];
    water.seaLevel = m_world->seaLevel() + (water.fluidActive ? m_ocean->seaLevelOffset() : 0.0f);
    if (m_client && m_client->sea()) {
        const glm::vec2 here{view.cameraPosition.x, view.cameraPosition.z};
        const auto at = [&](float x, float z) { return m_client->sea()->height(here + glm::vec2(x, z)); };
        water.seaHere = {at(0, 0), (at(0.3f, 0) - at(-0.3f, 0)) / 0.6f, (at(0, 0.3f) - at(0, -0.3f)) / 0.6f};
    }
    water.domainMin = m_ocean->solver().domain().min;
    water.domainMax = m_ocean->solver().domain().max;
    water.surfaceOffset = surfaceOffset();
    m_renderer->render(frame, profiler(), view, environment(), water);
}

void OceanGame::onResize(VkExtent2D extent) { m_renderer->resize(extent); }

// -------------------------------------------------------------------------------------------------
// UI

void OceanGame::onUI() {
    if (m_menu.isOpen()) {
        Menu::Info info{.message = m_networkMessage};
        if (m_client) {
            info.full = m_client->status() == ocean::GameClient::Status::Full;
            info.answered = m_client->configGeneration() > 0;
            info.players = static_cast<size_t>(std::ranges::count_if(m_client->others(), [](const ocean::PlayerSnapshot& p) { return !ocean::isHand(p.id); })) + 1;
        }
        if (m_client && m_client->playing()) {
            info.playing = true, info.designing = m_client->config().designing;
            info.bringing = m_client->bringing(), info.brought = m_client->brought();
            if (const auto [boat, ship] = shipToSave(); ship) {
                info.ship = boat->spec().name, info.title = ship->title;
                info.pieces = static_cast<size_t>(std::ranges::count_if(ship->fittings, [](const ocean::Fitting& f) { return f.spec().furniture(); }));
            }
        }
        if (m_server) info.hostPort = m_server->port();
        if (m_keeper) info.saved = true, info.failing = m_keeper->failing();
        PlayerSettings settings = playerSettings();
        m_menuAction = m_menu.draw(ui(), info, settings);
        apply(settings);
        return;
    }
    if (m_playing && m_client && !m_options.hideUI) {
        if (m_client->playing()) BuildMode::nameOthers(ui(), *m_client, m_camera);
        if (m_noClip) drawFlightHud(ui(), m_camera, m_captured);
        else if (m_build.creating()) {
            if (m_client->playing()) m_build.draw(ui(), *m_client, m_camera);
        } else if (m_shipPanel.isOpen()) {
            if (const auto wish = m_shipPanel.draw(ui(), m_client->boats().front().type)) {
                if (!wish->design) m_client->chooseShip(wish->type, wish->final);
                else if (!m_client->bringing() && m_client->brought() == ocean::BringResult::None) m_client->bringShip(*wish->design);
            }
        } else if (m_joinPanel.isOpen() && m_client->playing()) {
            if (const auto wish = m_joinPanel.draw(ui(), *m_client)) {
                if (wish->design) m_client->bringShip(*wish->design);
                else m_landOrder = wish->order;
            }
        } else if (m_barber.isOpen() && m_client->playing()) {
            const auto result = m_barber.draw(ui(), "At the barber's");
            if (result == LookEditor::Result::Done) {
                m_look = m_barber.look();
                m_client->setLook(m_look);
                if (m_interactive) m_menu.preferences.look = m_look, m_menu.preferences.save();
            }
            if (result != LookEditor::Result::Open || !ocean::nearTownsperson(m_client->predicted(), ocean::TownRole::Barber, m_client->boats(), *m_client->simulation())) m_barber.close();
        } else {
            m_lookoutHud.draw(ui(), *m_client, m_camera, m_glass);
            m_speech.draw(ui(), *m_client, m_camera);
            m_adventureHud.draw(ui(), *m_client, m_camera, m_chosen);
            m_fishingHud.draw(ui(), *m_client);
            if (!m_panelOpen) drawWeaponHud(ui(), *m_client, m_camera);
            drawHud(ui(), *m_client, m_camera, m_captured || m_panelOpen, m_panelOpen);
            if (const uint8_t who = m_client->choosing(); who && m_client->playing()) {
                const auto mate = std::ranges::find(m_client->others(), who, &ocean::PlayerSnapshot::id);
                prompt(ui(), {0.5f * ui().screen().x, 0.3f * ui().screen().y}, (mate != m_client->others().end() ? mate->name : "Somebody") + " is choosing the ship", {.size = 24.0f});
            }
            if (m_client->playing())
                for (const auto order : {m_furniture.draw(ui(), *m_client), m_trade.draw(ui(), *m_client), m_tacklePanel.draw(ui(), *m_client), m_book.draw(ui(), *m_client), m_weaponPanel.draw(ui(), *m_client), m_harbour.draw(ui(), *m_client), m_crewPanel.draw(ui(), *m_client), m_manifest.draw(ui(), *m_client)})
                    if (order) m_order = *order;
            if (m_client->playing())
                if (const auto drawn = m_chart.draw(ui(), *m_client)) m_order = drawn->order, m_mark = drawn->mark;
            if (m_client->playing()) {
                if (const auto wish = m_wheel.draw(ui(), *m_client, m_clock)) m_order = *wish, m_chosen = static_cast<ocean::Order>(*wish >> 8) == ocean::Order::Emote ? kEmptyHands : m_chosen;
                if (const auto wish = m_estate.draw(ui(), *m_client)) m_landOrder = *wish;
                if (const auto wish = m_office.draw(ui(), *m_client)) m_landOrder = *wish;
                if (const auto wish = m_pack.draw(ui(), *m_client, m_chosen)) m_landOrder = *wish;
                for (GearCounter* counter : {&m_office.gear, &m_harbour.gear, &m_trade.gear})
                    if (const auto wish = counter->take()) m_landOrder = *wish;
                if (const auto wish = m_seeds.draw(ui(), *m_client)) m_landOrder = *wish;
                if (const auto wish = m_livestock.draw(ui(), *m_client)) m_landOrder = *wish;
                if (const auto bench = m_estate.wantsBench()) m_estate.close(), m_craft.open(bench->first, bench->second);
                if (const auto wish = m_craft.draw(ui(), *m_client)) m_landOrder = *wish;
                if (const auto wish = m_villager.draw(ui(), *m_client)) m_landOrder = *wish;
                if (m_build.claiming()) m_build.draw(ui(), *m_client, m_camera);
            }
        }
    }
    if (!m_showUI) return;
    drawStatsWindow();
    drawSettingsWindow();
}

namespace {
// A part of the settings window. Its widgets have names of their own: two parts may both have a "Weather".
struct Section {
    bool open;
    explicit Section(const char* name, ImGuiTreeNodeFlags flags = 0) : open(ImGui::CollapsingHeader(name, flags)) { ImGui::PushID(name); }
    ~Section() { ImGui::PopID(); }
    Section(const Section&) = delete;
    Section& operator=(const Section&) = delete;
};
} // namespace

void OceanGame::drawMultiplayerSettings() {
    const Section section("Multiplayer", ImGuiTreeNodeFlags_DefaultOpen);
    if (!section.open) return;
    if (m_server) {
        ImGui::Text("Hosting on port %u, %zu aboard", m_server->port(), m_server->playerCount());
        ImGui::TextDisabled("Others: fairwinds --join <this computer's address>:%u", m_server->port());
        ImGui::Text("Server step %.2f ms", static_cast<double>(m_server->stepMilliseconds()));
    } else if (m_client) {
        const char* states[] = {"Connecting to", "Sailing with", "Lost", "Full:"};
        ImGui::Text("%s %s", states[static_cast<size_t>(m_client->status())], m_client->server().toString().c_str());
    }
    if (m_client && m_client->playing()) {
        const auto& s = m_client->stats();
        ImGui::Text("Round trip %.0f ms, shown %.0f ms behind, %u corrections", static_cast<double>(s.roundTrip * 1000.0f), static_cast<double>(s.delay * 1000.0f), s.corrections);
        if (ImGui::Button("Back to the ship (H)")) {
            ocean::PlayerControls c;
            c.returnAboard = true;
            m_client->update(0.0f, c);
        }
        ImGui::SameLine();
        if (ImGui::Button("Refloat the ship")) m_refloatRequest = true;
    }
    if (hosting()) {
        const auto ships = ocean::shipTypes();
        if (ImGui::BeginCombo("Ship", ships[m_config.ship].name.c_str())) {
            for (size_t i = 0; i < ships.size(); ++i)
                if (ImGui::Selectable(ships[i].name.c_str(), i == m_config.ship) && i != m_config.ship) {
                    m_config.ship = static_cast<uint16_t>(i);
                    pushConfig();
                }
            ImGui::EndCombo();
        }
        if (ImGui::Checkbox("Ships can be damaged and sink", &m_config.damage)) pushConfig();
        if (ImGui::Checkbox("The other ships lie at anchor nearby", &m_config.fleet)) pushConfig();
    }
    ImGui::InputTextWithHint("##address", "address or address:port", m_joinText.data(), m_joinText.size());
    ImGui::SameLine();
    if (ImGui::Button("Join") && m_joinText[0] != 0) m_joinRequest = m_joinText.data();
    if (!m_server && ImGui::Button("Host a game")) m_hostRequest = true;
    if (!m_networkMessage.empty()) ImGui::TextWrapped("%s", m_networkMessage.c_str());
}

void OceanGame::drawStatsWindow() {
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::Begin("Stats", nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    ImGui::Text("%s", device().properties().deviceName);
    ImGui::Text("%.0f FPS  (CPU %.2f ms)", static_cast<double>(fps()), static_cast<double>(cpuFrameMs()));
    const glm::vec3 p = m_camera.position();
    const float hours = m_dayNight.settings().timeOfDay;
    ImGui::Text("Position (%.0f, %.1f, %.0f)   %02d:%02d", static_cast<double>(p.x), static_cast<double>(p.y),
                static_cast<double>(p.z), static_cast<int>(hours), static_cast<int>(std::fmod(hours, 1.0f) * 60.0f));
    ImGui::Text("Island: %s", describeIsland(*m_world, m_homeIsland).c_str());
    if (m_ocean->settings().particles)
        ImGui::Text("Particles: %u   sea offset %+.2f m%s", m_ocean->solver().particleCount(),
                    static_cast<double>(m_ocean->seaLevelOffset()), m_ocean->particlesActive() ? "" : "  (filling)");
    ImGui::Text("Waves %.1f m, surf every %.0f s", static_cast<double>(m_ocean->waves().significantHeight()),
                static_cast<double>(m_config.sea.surfPeriod));
    const ocean::Environment env = environment();
    const ocean::WeatherAmounts w = env.weather.at({p.x, p.z});
    ImGui::Text("Weather: wind %.0f m/s, storm %.0f %%, rain %.0f %%, fog %.0f %%", static_cast<double>(env.windSpeed), static_cast<double>(w.x * 100.0f),
                static_cast<double>(w.z * 100.0f), static_cast<double>(w.y * 100.0f));
    ImGui::Text("Sim time: %.1f s  (%d steps/frame)", m_ocean->time(), fixedStepsLastFrame());
    ImGui::Text("Chunks %zu  props %zu (%u draws, %llu inst)", m_renderer->terrain().chunkCount(),
                m_renderer->props().chunkCount(), m_renderer->props().drawCallsLastFrame(),
                static_cast<unsigned long long>(m_renderer->props().instancesLastFrame()));
    ImGui::Text("Lights %u  animals %zu  jobs %d", m_renderer->pointLightCount(), m_fauna->count(),
                m_streamer->jobsInFlight());
    ImGui::Separator();
    float total = 0.0f;
    for (const auto& entry : profiler().results()) {
        ImGui::Text("%-18s %6.2f ms", entry.name.c_str(), static_cast<double>(entry.milliseconds));
        total += entry.milliseconds;
    }
    ImGui::Text("%-18s %6.2f ms", "GPU total", static_cast<double>(total));
    ImGui::Separator();
    ImGui::TextDisabled("F2 play / free camera, F1 hide windows, C no-clip (in play), M mute");
    ImGui::TextDisabled("Free camera: RMB+WASD/QE, Shift, wheel");
    ImGui::TextDisabled("LMB splash, N next island, G new world, T +1 h");
    ImGui::TextDisabled("1-9 cameras, F5 shaders, F12 screenshot");
    ImGui::End();
}

void OceanGame::handOut(uint8_t type) {
    if (!m_server || !m_client || !m_client->playing()) return;
    const ocean::PlayerState p = m_client->predicted();
    m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
        a.spawn(type, p.position + glm::vec3(1.3f * std::sin(m_client->lookYaw()), 0.6f, 1.3f * std::cos(m_client->lookYaw())), p.boat, ocean::itemTypes()[type].treasure || ocean::itemTypes()[type].pet ? static_cast<uint16_t>(60 + 120 * type) : uint16_t{0});
    });
}

void OceanGame::holeShip(int size) {
    m_server->modifyBoats([&](std::vector<ocean::BoatState>& boats) {
        ocean::BoatState& boat = boats.front();
        const auto& sites = boat.spec().leakSites;
        if (!sites.empty()) ocean::springLeak(boat, sites[(m_frameNumber + static_cast<size_t>(ocean::openLeaks(boat)) * 3) % sites.size()].position, size);
    });
}

void OceanGame::fillStore() {
    m_server->modifyAdventure([](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
        for (size_t t = 0; t < ocean::itemTypes().size(); ++t)
            if (ocean::furniturePrice(static_cast<uint8_t>(t)) > 0) a.stow(static_cast<uint8_t>(t));
    });
}

void OceanGame::hireAnybody() {
    m_server->modifyCrew([](ocean::CrewMind& crew, double time) { crew.hire(ocean::anybody(crew.book(), std::random_device{}()), time); });
}

void OceanGame::drawAdventureSettings() {
    const Section section("Treasure and trade", ImGuiTreeNodeFlags_DefaultOpen);
    if (!section.open) return;
    ImGui::Checkbox("Show me on treasure maps", &m_adventureHud.showSelf);
    ImGui::Checkbox("Compass on the screen while aboard", &m_adventureHud.compassAboard);
    if (!hosting() || !m_client || !m_client->playing()) return;
    ImGui::TextDisabled("To try things out:");
    if (ImGui::Button("Give the crew a map"))
        m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>& boats, ocean::SimulationWorld& sim) {
            const glm::vec3 p = ocean::worldPose(m_client->predicted(), boats).position;
            a.giveMap(1, m_client->id(), {p.x, p.z}, sim);
        });
    ImGui::SameLine();
    if (ImGui::Button("500 gold")) m_server->modifyAdventure([](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) { a.earn(500); });
    for (const ocean::Homestead& land : m_client->homesteads()) { // in front of the door of its main building
        const auto island = m_client->world()->islandInCell(land.cellX, land.cellZ);
        if (!island || land.pieces.empty()) continue;
        ImGui::PushID(land.cellX * 4099 + land.cellZ);
        if (ImGui::Button(std::format("Teleport to {}", ocean::islandName(*m_client->world(), *island)).c_str())) {
            const ocean::Built& office = land.pieces.front();
            const float out = (office.spec().house ? office.spec().house->half.y + office.spec().house->porch : 4.0f) + 2.0f;
            glm::vec3 to = office.position + out * glm::vec3(std::sin(office.yaw), 0.0f, std::cos(office.yaw));
            to.y = std::max(m_client->world()->height(glm::vec2(to.x, to.z)), office.position.y) + 0.3f;
            m_server->movePlayer(m_client->id(), to, uint16_t{0});
        }
        ImGui::PopID();
    }
    if (const ocean::Homestead* land = m_client->homestead()) { // for the yard of the island they are on
        const auto stock = [&](std::span<const char* const> items, int count) {
            m_server->modifyLand([&, x = land->cellX, z = land->cellZ](ocean::Homesteads& lands, ocean::SimulationWorld&) { for (const char* item : items) lands.stock(x, z, item, count); });
        };
        constexpr std::array<const char*, 3> kRaw{"timber", "stone", "iron"};
        ImGui::TextUnformatted("For the yard of this island:");
        for (size_t i = 0; i < kRaw.size(); ++i) {
            if (i) ImGui::SameLine();
            if (ImGui::Button(std::format("50 {}", kRaw[i]).c_str())) stock(std::span(kRaw).subspan(i, 1), 50);
        }
        if (ImGui::Button("200 of all three")) stock(kRaw, 200);
        ImGui::SameLine();
        if (ImGui::Button("20 of every good"))
            for (const ocean::ItemType& type : ocean::itemTypes())
                if (type.goods()) stock(std::array{type.id.c_str()}, 20);
    } else ImGui::TextDisabled("Go to an island of your own for buttons that fill its yard");
    const bool full = m_client->crew().hands.size() >= ocean::kMostHands;
    ImGui::BeginDisabled(full);
    if (ImGui::Button(full ? "Crew full" : "Hire anybody")) hireAnybody();
    ImGui::EndDisabled();
    if (ImGui::Button("One of all furniture in the store")) fillStore();
    if (ImGui::Button("Knock a hole in the ship")) holeShip(1 + static_cast<int>(m_frameNumber % 3));
    if (ImGui::Button("A chest at my feet")) handOut(static_cast<uint8_t>(m_frameNumber % 3));
}

void OceanGame::drawSoundSettings() {
    const Section section("Sound", ImGuiTreeNodeFlags_DefaultOpen);
    if (!section.open) return;
    if (m_audio && !m_audio->working()) ImGui::TextDisabled("No sound card found");
    ImGui::SliderFloat("Volume", &m_volume.volume, 0.0f, 1.0f);
    ImGui::SameLine();
    ImGui::Checkbox("Mute (M)", &m_volume.muted);
    for (size_t g = 0; g < ocean::kSoundGroupCount; ++g) ImGui::SliderFloat(ocean::kSoundGroupNames[g], &m_volume.groups[g], 0.0f, 1.5f);
    ImGui::SliderFloat("Echo", &m_volume.reverb, 0.0f, 1.5f);
    ImGui::TextDisabled("%d voices, %.1f %% of a core", m_mixer.voices(), static_cast<double>(m_mixer.load() * 100.0f));
}

void OceanGame::drawSettingsWindow() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({vp->Size.x - 370.0f, 10.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({360.0f, vp->Size.y - 20.0f}, ImGuiCond_FirstUseEver);
    ImGui::Begin("Debugging");

    ocean::PbfSettings& sim = m_ocean->solver().settings();
    ocean::RenderSettings& rs = m_renderer->settings();
    ocean::DayNightSettings& dn = m_dayNight.settings();

    drawMultiplayerSettings();
    drawAdventureSettings();
    drawSoundSettings();
    // World, sea and time are the same for everybody: only the host can change them.
    const bool guest = !hosting();

    if (const Section section("Time of day", ImGuiTreeNodeFlags_DefaultOpen); section.open) {
        ImGui::BeginDisabled(guest);
        const double total = m_config.hoursAt(m_clock);
        float hours = dn.timeOfDay;
        ocean::SessionConfig changed = m_config;
        changed.setHours(m_clock, total); // speed changes count from now
        bool edited = false;
        if (ImGui::SliderFloat("Time (h)", &hours, 0.0f, 24.0f, "%.2f")) {
            changed.setHours(m_clock, std::floor(total / 24.0) * 24.0 + static_cast<double>(hours));
            edited = true;
        }
        edited |= ImGui::Checkbox("Pause clock", &changed.clockPaused);
        edited |= ImGui::SliderFloat("Day length (min)", &changed.dayLengthMinutes, 1.0f, 60.0f);
        if (edited) {
            m_config = changed;
            pushConfig();
        }
        ImGui::EndDisabled();
        ImGui::SliderFloat("Latitude", &dn.latitudeDeg, -60.0f, 60.0f);
        ImGui::SliderFloat("Sun intensity", &dn.sunIntensity, 0.5f, 8.0f);
        ImGui::SliderFloat("Moon intensity", &dn.moonIntensity, 0.0f, 0.5f);
        ImGui::SliderFloat("Exposure bias", &dn.exposureBias, 0.25f, 4.0f);
    }

    if (const Section section("Sea and weather", ImGuiTreeNodeFlags_DefaultOpen); section.open) {
        bool changed = false;
        ImGui::BeginDisabled(guest);
        ocean::WeatherSettings& weather = m_config.sea.weather;
        const char* modes[] = {"Changing", "Clear", "Rain", "Gale", "Storm", "Thick fog"};
        int mode = static_cast<int>(weather.mode);
        if (ImGui::Combo("Weather", &mode, modes, static_cast<int>(std::size(modes)))) {
            weather.change(static_cast<ocean::WeatherMode>(mode), m_clock);
            changed = true;
        }
        changed |= ImGui::SliderFloat("Storms", &weather.storms, 0.0f, 2.0f);
        changed |= ImGui::SliderFloat("Fog areas", &weather.fog, 0.0f, 2.0f);
        changed |= ImGui::SliderFloat("Storm waves (m)", &m_config.sea.waves.stormHeight, 2.0f, 16.0f);
        changed |= ImGui::SliderFloat("Storm wind (m/s)", &weather.stormWind, 12.0f, 40.0f);
        ImGui::SeparatorText("Fair weather");
        changed |= ImGui::SliderFloat("Wind speed (m/s)", &m_config.sea.waves.windSpeed, 1.0f, 20.0f);
        changed |= ImGui::SliderFloat("Wind direction", &m_config.sea.waves.windDirectionDeg, 0.0f, 360.0f);
        changed |= ImGui::SliderFloat("Choppiness", &m_config.sea.waves.choppiness, 0.0f, 1.0f);
        changed |= ImGui::SliderFloat("Wave height", &m_config.sea.waves.amplitudeScale, 0.0f, 3.0f);
        changed |= ImGui::SliderFloat("Swell height (m)", &m_config.sea.waves.swellHeight, 0.0f, 3.0f);
        changed |= ImGui::SliderFloat("Swell length (m)", &m_config.sea.waves.swellWavelength, 20.0f, 150.0f);
        changed |= ImGui::SliderFloat("Surf height", &m_config.sea.surfScale, 0.0f, 2.0f);
        changed |= ImGui::SliderFloat("Surf period (s)", &m_config.sea.surfPeriod, 4.0f, 12.0f);
        ImGui::EndDisabled();
        ImGui::SliderFloat("Spray", &rs.spray, 0.0f, 2.0f);
        if (changed) {
            m_ocean->setWaveSettings(m_config.sea.waves);
            pushConfig();
        }
        ImGui::Text("Hs %.2f m, peak wavelength %.0f m", static_cast<double>(m_ocean->waves().significantHeight()),
                    static_cast<double>(m_ocean->waves().peakWavelength()));
        ImGui::SliderFloat("Whitecaps", &rs.whitecaps, 0.0f, 1.0f);
        ImGui::SeparatorText("Fog");
        ImGui::SliderFloat("Haze", &rs.hazeDensity, 0.0f, 0.01f, "%.4f");
        ImGui::SliderFloat("Fog banks", &rs.fogBankDensity, 0.0f, 0.1f, "%.3f");
        ImGui::SliderFloat("Fog height", &rs.fogBankHeight, 2.0f, 60.0f);
        ImGui::SliderFloat("Fog scale", &rs.fogBankScale, 0.002f, 0.05f, "%.3f");
        ImGui::SliderFloat("Fog speed", &rs.fogSpeed, 0.0f, 5.0f);
    }

    if (const Section section("World"); section.open) {
        // The world is rebuilt between frames, not while this one is being recorded.
        ImGui::BeginDisabled(guest);
        if (drawWorldSettings(m_worldParams)) m_rebuildWorld = true;
        if (ImGui::Button("Generate")) m_rebuildWorld = true;
        ImGui::SameLine();
        if (ImGui::Button("Random (G)")) {
            m_worldParams.seed = std::random_device{}();
            m_rebuildWorld = true;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Next island (N)")) teleportToNextIsland();
        if (ImGui::Button("Home island")) teleportToIsland(m_world->islandInCell(0, 0).value_or(m_homeIsland));
        ImGui::SliderFloat("Fly speed", &m_camera.speed(), 1.0f, 400.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
        ocean::FaunaSettings& fauna = m_fauna->settings();
        ImGui::Checkbox("Wildlife", &fauna.enabled);
        ImGui::SliderFloat("Wildlife density", &fauna.density, 0.0f, 3.0f);
        if (ImGui::BeginCombo("Watch", m_watch.empty() ? "nothing" : m_watch.c_str())) {
            if (ImGui::Selectable("nothing", m_watch.empty())) m_watch.clear();
            if (ImGui::Selectable("fish", m_watch == "fish")) m_watch = "fish";
            for (const ocean::WildlifeSpec& w : m_world->type(m_homeIsland).wildlife)
                if (ImGui::Selectable(w.name.c_str(), m_watch == w.name)) m_watch = w.name;
            ImGui::EndCombo();
        }
    }

    if (const Section section("Simulation"); section.open) {
        ImGui::Checkbox("Particle water (experimental, ignores boats)", &m_ocean->settings().particles);
        ImGui::Checkbox("Follow camera", &m_ocean->settings().followCamera);
        ImGui::SliderInt("Solver iterations", &sim.solverIterations, 1, 10);
        ImGui::SliderFloat("Over-relaxation", &sim.overRelaxation, 0.5f, 1.9f);
        ImGui::SliderFloat("XSPH viscosity", &sim.xsphViscosity, 0.0f, 0.3f);
        ImGui::SliderFloat("Vorticity", &sim.vorticity, 0.0f, 3.0f);
        ImGui::SliderFloat("Ground friction", &sim.terrainFriction, 0.0f, 20.0f);
        ImGui::SliderFloat("Edge coupling width", &sim.boundaryWidth, 1.0f, 12.0f);
        ImGui::SliderFloat("Edge coupling rate", &sim.boundaryStrength, 0.0f, 20.0f);
        if (ImGui::TreeNode("Foam")) {
            ImGui::SliderFloat("Rate", &sim.foamRate, 0.0f, 30.0f);
            ImGui::SliderFloat("Decay", &sim.foamDecay, 0.05f, 3.0f);
            ImGui::SliderFloat("Trapped air min", &sim.foamTrappedAirMin, 0.0f, 20.0f);
            ImGui::SliderFloat("Trapped air max", &sim.foamTrappedAirMax, 1.0f, 60.0f);
            ImGui::SliderFloat("Energy min", &sim.foamEnergyMin, 0.0f, 5.0f);
            ImGui::SliderFloat("Energy max", &sim.foamEnergyMax, 0.5f, 20.0f);
            ImGui::TreePop();
        }
        ImGui::SliderFloat("Splash radius", &m_splashRadius, 0.5f, 6.0f);
        ImGui::SliderFloat("Splash strength", &m_splashStrength, 1.0f, 20.0f);
        ImGui::SeparatorText("Resolution (applies on reset)");
        ImGui::SliderFloat("Particle spacing (m)", &m_pendingSettings.particleSpacing, 0.2f, 0.5f, "%.3f");
        if (ImGui::Button("Reset water (R)")) {
            const float spacing = m_pendingSettings.particleSpacing;
            m_pendingSettings = sim; // keep tuned values
            m_pendingSettings.particleSpacing = spacing;
            m_ocean->resetParticles(m_pendingSettings);
        }
    }

    if (const Section section("Rendering"); section.open) {
        const char* views[] = {"Final", "Particles", "Normals", "Thickness", "Foam"};
        int view = static_cast<int>(rs.debugView);
        if (ImGui::Combo("View", &view, views, IM_ARRAYSIZE(views))) rs.debugView = static_cast<ocean::DebugView>(view);
        if (ImGui::Checkbox("VSync", &m_vsync))
            setPresentMode(m_vsync ? ocean::rhi::PresentMode::Fifo : ocean::rhi::PresentMode::Mailbox);
        ImGui::SliderFloat("Cartoon look", &rs.cartoon, 0.0f, 1.0f);
        ImGui::SliderFloat("Outlines", &rs.outlines, 0.0f, 1.0f);
        ImGui::SliderFloat("Cartoon colour", &rs.cartoonSaturation, 0.8f, 1.6f);
        ImGui::SliderFloat("Sky intensity", &rs.skyIntensity, 0.0f, 3.0f);
        ImGui::SliderFloat("Shadow distance", &rs.shadowDistance, 50.0f, 800.0f);
        ImGui::Checkbox("Caustics", &rs.caustics);
        ImGui::SliderFloat("Caustics intensity", &rs.causticsIntensity, 0.0f, 3.0f);
        ImGui::SliderInt("Max point lights", &rs.maxPointLights, 0, 256);
        ImGui::SliderFloat("Bloom", &rs.bloomStrength, 0.0f, 0.3f);
        ImGui::SliderFloat("Bloom threshold", &rs.bloomThreshold, 0.2f, 5.0f);
        ImGui::SliderFloat("Vignette", &rs.vignette, 0.0f, 1.0f);
        ImGui::SeparatorText("Water");
        ImGui::ColorEdit3("Absorption /m", &rs.waterAbsorption.x, ImGuiColorEditFlags_Float);
        ImGui::ColorEdit3("Scattering", &rs.waterScatter.x, ImGuiColorEditFlags_Float);
        ImGui::SliderFloat("Thickness scale", &rs.thicknessScale, 0.05f, 2.0f);
        ImGui::SliderFloat("Refraction", &rs.refraction, 0.0f, 4.0f);
        ImGui::SliderFloat("Foam intensity", &rs.foamIntensity, 0.0f, 10.0f);
        ImGui::SliderFloat("Sim blend band", &rs.simBlendBand, 0.5f, 12.0f);
        ImGui::SeparatorText("Surface reconstruction");
        ImGui::SliderFloat("Particle radius", &rs.particleRadiusScale, 0.4f, 2.0f);
        ImGui::SliderInt("Smoothing passes", &rs.smoothingIterations, 0, 8);
        ImGui::SliderFloat("Smoothing radius", &rs.smoothingRadius, 0.5f, 6.0f);
        ImGui::SliderFloat("Depth falloff", &rs.depthFalloff, 0.5f, 8.0f);
        ImGui::SliderInt("Max filter pixels", &rs.maxSmoothingPixels, 4, 48);
        ImGui::SliderFloat("Spray density", &rs.sprayDensity, 0.0f, 0.9f);
    }
    ImGui::End();
}

// LaunchOptions::dive: in from open water, and to the chest
void OceanGame::goDiving(ocean::PlayerControls& controls) {
    const ocean::PlayerState& p = m_client->predicted();
    const ocean::SimulationWorld& sim = *m_client->simulation();
    if (!m_diveAt) {
        const auto layout = sim.colliders->layoutIfReady(m_homeIsland);
        if (!layout) return void(sim.colliders->layoutSoon(m_homeIsland));
        for (const ocean::SunkenSite& site : layout->sunken)
            if ((site.kind == ocean::SunkenSite::Kind::Wreck) == (m_options.dive == "wreck")) m_diveAt = site;
        if (!m_diveAt) return ocean::log::warn("There is no {} at this island", m_options.dive), m_options.dive.clear();
    }
    const auto way = wayIn(m_diveAt->kind);
    const glm::vec3 begin = m_diveAt->toWorld(way.front());
    if (p.boat) {
        m_diveStep = 0;
        if (++m_diveWait % 60 != 1) return;
        const ocean::BoatState* ship = ocean::findBoat(m_client->boats(), p.boat);
        const glm::vec3 from{begin.x, -1.4f, begin.z};
        return m_server->movePlayer(m_client->id(), ship ? ship->toLocal(from) : from);
    }
    const glm::vec3 to = m_diveAt->toWorld(way[std::min(m_diveStep, way.size() - 1)]) - p.position;
    if (glm::length(to) < 0.45f || (!p.under && to.y > -0.3f && glm::length(glm::vec2(to.x, to.z)) < 0.5f)) {
        if (m_diveStep < way.size()) ++m_diveStep;
    }
    const glm::vec3 look = m_diveStep < way.size() ? to : m_diveAt->chest() + glm::vec3(0.0f, 0.2f, 0.0f) - p.position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
    const float turn = std::remainder(std::atan2(look.x, look.z) - m_client->lookYaw(), glm::two_pi<float>());
    controls.look = 0.08f * glm::vec2(turn, std::atan2(look.y, glm::length(glm::vec2(look.x, look.z))) - m_client->lookPitch());
    if (m_diveStep < way.size() && std::abs(turn) < 0.6f) controls.move.y = 1.0f;
    if (m_diveStep + 1 < way.size() && !p.under) controls.dive = true;
}

// LaunchOptions::gather: from one to the next, picking them up
void OceanGame::goGathering(ocean::PlayerControls& controls) {
    const ocean::PlayerState& p = m_client->predicted();
    const ocean::SimulationWorld& sim = *m_client->simulation();
    const auto kind = std::ranges::find_if(std::views::iota(size_t{0}, ocean::kFindKindCount), [&](size_t k) { return ocean::findType(static_cast<ocean::FindKind>(k)).id == m_options.gather; });
    std::vector<ocean::FindSpot> spots;
    if (!m_gatherAt) { // the nearest one anywhere on the island
        for (float reach = 100.0f; reach <= m_homeIsland.radius + 100.0f && !m_gatherAt; reach += 100.0f) {
            spots.clear();
            sim.forage->near(sim, m_homeIsland.square, reach, spots);
            const auto it = std::ranges::find(spots, static_cast<ocean::FindKind>(*kind), &ocean::FindSpot::kind);
            if (it != spots.end()) m_gatherAt = *it;
        }
        return;
    }
    const bool net = ocean::findType(m_gatherAt->kind).net;
    const glm::vec3 at = net ? ocean::findNow(sim, *m_gatherAt, m_clock).position : m_gatherAt->position, away = 1.5f * glm::vec3(std::sin(m_gatherAt->yaw), 0.0f, std::cos(m_gatherAt->yaw)) + glm::vec3(0.0f, m_gatherAt->hive ? -0.3f : 0.2f, 0.0f);
    if (++m_gatherStep % 60 == 1 && glm::length(ocean::worldPose(p, m_client->boats()).position - at) > (net ? 3.4f : 2.6f)) {
        const ocean::BoatState* ship = p.boat ? ocean::findBoat(m_client->boats(), p.boat) : nullptr;
        m_server->movePlayer(m_client->id(), ship ? ship->toLocal(at + away) : at + away);
    }
    if (p.boat) return;
    const glm::vec3 to = at + glm::vec3(0.0f, 0.1f, 0.0f) - p.position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
    controls.look = {std::remainder(std::atan2(to.x, to.z) - m_client->lookYaw(), glm::two_pi<float>()), std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))) - m_client->lookPitch()};
    if (net) controls.tool = m_tool = ocean::Tool::Net, controls.act = m_gatherStep % 130 == 100;
    else if (m_gatherStep == 420) controls.use = true;
}

// LaunchOptions::use: a piece of that kind on the deck, and our player in front of it
void OceanGame::startUsing(ocean::PlayerControls& controls) {
    const ocean::PlayerState& p = m_client->predicted();
    const ocean::BoatState* ship = ocean::findBoat(m_client->boats(), p.boat);
    if (!ship && !p.use && !m_options.useAshore) return;
    const auto colon = m_options.use.find(':'), at2 = m_options.use.find('@');
    if (p.use) { // seen from there
        float degrees = 0.0f;
        if (at2 != std::string::npos && parseNumber(m_options.use.substr(at2 + 1), degrees) ) controls.look = {std::remainder(p.useYaw + glm::radians(degrees) - m_client->lookYaw(), glm::two_pi<float>()), -0.32f - m_client->lookPitch()};
        return;
    }
    ++m_useStep;
    if (m_options.useAshore && m_options.use.starts_with("hot-spring")) {
        const auto town = m_client->colliders() ? m_client->colliders()->layoutIfReady(m_homeIsland) : nullptr;
        const auto pool = town ? std::ranges::find(town->props, ocean::PropKind::HotSpring, &ocean::PlacedProp::kind) : decltype(town->props.begin()){};
        if (!town || pool == town->props.end()) return;
        const glm::vec3 at{pool->instance.positionScale};
        if (m_useStep == 60 && ship) m_server->movePlayer(m_client->id(), ship->toLocal(at + glm::vec3(2.7f, 0.4f, 0.0f)));
        const glm::vec3 to = at + glm::vec3(0.9f, 0.3f, 0.3f) - ocean::worldPose(p, m_client->boats()).position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
        if (!p.boat) controls.look = {std::remainder(std::atan2(to.x, to.z) - m_client->lookYaw(), glm::two_pi<float>()), std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))) - m_client->lookPitch()};
        if (!p.boat && m_useStep % 20 == 0) controls.use = true;
        return;
    }
    const uint8_t type = ocean::itemType(m_options.use.substr(0, std::min(colon, at2)));
    const auto& row = ocean::uses();
    const auto kind = ocean::kPieces[static_cast<size_t>(ocean::itemTypes()[type].piece)].kind;
    auto u = std::ranges::find(row, std::optional(kind), &ocean::FurnitureUse::kind);
    if (u == row.end()) return;
    if (colon != std::string::npos) u += std::min<ptrdiff_t>(m_options.use[colon + 1] - '0', row.end() - u - 1);
    if (m_options.useAshore) { // a real one, in a house at home
        const auto town = m_client->colliders() ? m_client->colliders()->layoutIfReady(m_homeIsland) : nullptr;
        if (!town) return;
        const auto turned = [](glm::vec3 v, float a) { return glm::vec3(std::cos(a) * v.x + std::sin(a) * v.z, v.y, -std::sin(a) * v.x + std::cos(a) * v.z); };
        for (const ocean::PlacedProp& prop : town->props)
            if (const ocean::HouseType* house = ocean::houseType(prop.kind))
                for (const ocean::Furnishing& f : house->furniture) {
                    if (f.kind != kind) continue;
                    const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
                    const glm::vec3 at = glm::vec3(prop.instance.positionScale) + turned(f.at, yaw), size = ocean::furnitureExtent(kind, f.variant), focus = at + turned(ocean::useFocus(*u, size), yaw + f.yaw);
                    const bool beside = u->stance == ocean::Stance::Lie;
                    const float edge = beside ? std::copysign(size.x + 0.4f, u->at.x) : size.z + 0.4f;
                    if (m_useStep == 60 && ship) m_server->movePlayer(m_client->id(), ship->toLocal(at + turned(beside ? glm::vec3(edge, 0.1f, 0.0f) : glm::vec3(u->at.x, 0.1f, edge), yaw + f.yaw)));
                    const glm::vec3 to = focus - ocean::worldPose(p, m_client->boats()).position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f);
                    if (!p.boat) controls.look = {std::remainder(std::atan2(to.x, to.z) - m_client->lookYaw(), glm::two_pi<float>()), std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))) - m_client->lookPitch()};
                    if (!p.boat && m_useStep % 20 == 0) controls.use = true;
                    return;
                }
        return;
    }
    const glm::vec3 at = ship->spec().spawns[0];
    const glm::vec3 side = u->stance == ocean::Stance::Foot || u->stool ? u->at * glm::vec3(1.0f, 0.0f, 1.0f) + glm::vec3(0.0f, 0.0f, u->at.z < 0.0f ? -0.3f : 0.3f) : u->at * glm::vec3(1.0f, 0.0f, 0.0f) + glm::vec3(0.0f, 0.0f, ocean::furnitureSize(kind).z + 0.35f);
    if (m_useStep == 5) {
        m_server->modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>& boats, ocean::SimulationWorld&) { 
            a.fit(boats.front().id, type, at, 0.0f);
            const auto given = std::ranges::find(ocean::itemTypes(), m_options.give, &ocean::ItemType::id); // a fish to cook, for one
            if (given != ocean::itemTypes().end() && given->isFish()) a.hand(m_client->id(), static_cast<uint8_t>(given - ocean::itemTypes().begin()), ocean::packFish(ocean::middlingWeight(static_cast<ocean::FishKind>(given->fish))));
        });
        m_server->movePlayer(m_client->id(), at + side);
    }
    const glm::vec3 focus = at + ocean::useFocus(*u, ocean::furnitureExtent(kind, 0));
    const glm::vec3 to = ship->rotation * (focus - p.position - glm::vec3(0.0f, ocean::kEyeHeight, 0.0f));
    controls.look = {std::remainder(std::atan2(to.x, to.z) - ship->heading() - m_client->lookYaw(), glm::two_pi<float>()), std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))) - m_client->lookPitch()};
    if (m_useStep > 40 && m_useStep % 20 == 0) controls.use = true;
}

} // namespace game
