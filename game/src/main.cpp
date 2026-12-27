#include "OceanGame.hpp"

#include <engine/core/Assert.hpp>
#include <engine/core/Log.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>
#include <thread>

namespace {

void printUsage() {
    ocean::log::info("usage: ocean [--validation] [--seed N] [--spacing METRES] [--camera 0-9] [--watch SPECIES] [--view 0-4]\n"
                     "             [--time HOURS] [--freeze-time] [--fly M/S] [--probe] [--sim name=value] [--world name=value]\n"
                     "             [--join HOST[:PORT] | --server] [--port N] [--name NAME] [--third-person] [--noclip] [--tool 0-5] [--gold N] [--full-store] [--holes N] [--flood 0-1] [--give ITEM] [--treasure-map] [--mute] [--record-audio FILE.wav] [--autosail] [--at-anchor] [--crew N] [--lag MS] [--loss PERCENT]\n"
                     "             [--clock SECONDS] [--ship galleon|galleon-80s|sloop] [--ship-angle DEGREES] [--aboard X Y Z DEGREES] [--house NAME X Y Z DEGREES TILT] [--ship-at X Z] [--weather dynamic|clear|rain|gale|storm|fog]\n"
                     "             [--screenshot FILE.png [--frames N] [--shots N] [--shot-interval FRAMES] [--hide-ui]]");
}

template <typename T> bool parseNumber(std::string_view text, T& out) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parseArgs(int argc, char** argv, game::LaunchOptions& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        auto next = [&]() -> std::string_view { return i + 1 < argc ? std::string_view(argv[++i]) : std::string_view{}; };
        if (arg == "--validation") {
            options.validation = true;
        } else if (arg == "--seed") {
            uint32_t seed = 0;
            if (!parseNumber(next(), seed)) return false;
            options.seed = seed;
        } else if (arg == "--spacing") {
            float spacing = 0.0f;
            if (!parseNumber(next(), spacing)) return false;
            options.particleSpacing = spacing;
        } else if (arg == "--time") {
            float hours = 0.0f;
            if (!parseNumber(next(), hours)) return false;
            options.timeOfDay = hours;
        } else if (arg == "--fly") {
            if (!parseNumber(next(), options.flySpeed)) return false;
        } else if (arg == "--freeze-time") {
            options.freezeTime = true;
        } else if (arg == "--camera") {
            int preset = 0;
            if (!parseNumber(next(), preset)) return false;
            options.cameraPreset = preset;
        } else if (arg == "--watch") {
            options.watch = std::string(next());
        } else if (arg == "--view") {
            if (!parseNumber(next(), options.debugView)) return false;
        } else if (arg == "--screenshot") {
            const std::string_view path = next();
            if (path.empty()) return false;
            options.screenshotPath = std::filesystem::path(path);
        } else if (arg == "--frames") {
            if (!parseNumber(next(), options.screenshotFrame)) return false;
        } else if (arg == "--shots") {
            if (!parseNumber(next(), options.screenshotCount) || options.screenshotCount < 1) return false;
        } else if (arg == "--shot-interval") {
            if (!parseNumber(next(), options.screenshotInterval) || options.screenshotInterval < 1) return false;
        } else if (arg == "--sim") {
            const std::string_view kv = next();
            const auto eq = kv.find('=');
            float value = 0.0f;
            if (eq == std::string_view::npos || !parseNumber(kv.substr(eq + 1), value)) return false;
            options.simOverrides.emplace_back(std::string(kv.substr(0, eq)), value);
        } else if (arg == "--world") {
            const std::string_view kv = next();
            const auto eq = kv.find('=');
            if (eq == std::string_view::npos) return false;
            options.worldOverrides.emplace_back(std::string(kv.substr(0, eq)), std::string(kv.substr(eq + 1)));
        } else if (arg == "--server") {
            options.dedicated = true;
        } else if (arg == "--join") {
            options.join = std::string(next());
            if (options.join.empty()) return false;
        } else if (arg == "--port") {
            if (!parseNumber(next(), options.port)) return false;
        } else if (arg == "--name") {
            options.name = std::string(next());
        } else if (arg == "--third-person") {
            options.thirdPerson = true;
        } else if (arg == "--noclip") {
            options.noClip = true;
        } else if (arg == "--tool") {
            if (!parseNumber(next(), options.tool)) return false;
        } else if (arg == "--gold") {
            if (!parseNumber(next(), options.gold)) return false;
        } else if (arg == "--holes") {
            if (!parseNumber(next(), options.holes)) return false;
        } else if (arg == "--flood") {
            if (!parseNumber(next(), options.flood)) return false;
        } else if (arg == "--full-store") {
            options.fullStore = true;
        } else if (arg == "--give") {
            options.give = std::string(next());
            if (std::ranges::find(ocean::itemTypes(), options.give, &ocean::ItemType::id) == ocean::itemTypes().end()) return false;
        } else if (arg == "--treasure-map") {
            options.treasureMap = true;
        } else if (arg == "--mute") {
            options.mute = true;
        } else if (arg == "--record-audio") {
            options.recordAudio = std::filesystem::path(next());
        } else if (arg == "--autosail") {
            options.autosail = true;
        } else if (arg == "--at-anchor") {
            options.atAnchor = true;
        } else if (arg == "--clock") {
            float seconds = 0.0f;
            if (!parseNumber(next(), seconds)) return false;
            options.startTime = static_cast<double>(seconds);
        } else if (arg == "--ship-angle") {
            if (!parseNumber(next(), options.shipAngle)) return false;
        } else if (arg == "--aboard") {
            glm::vec4 at{0.0f};
            for (int k = 0; k < 4; ++k)
                if (!parseNumber(next(), at[k])) return false;
            options.aboard = at;
            options.cameraPreset = 9;
        } else if (arg == "--house") {
            options.house = next();
            if (std::ranges::find(ocean::houseTypes(), options.house, &ocean::HouseType::id) == ocean::houseTypes().end()) return false;
            for (float& value : options.houseEye)
                if (!parseNumber(next(), value)) return false;
            options.cameraPreset = 10;
        } else if (arg == "--ship") {
            options.ship = next();
            const auto& ships = ocean::boatTypes();
            if (std::ranges::find(ships, options.ship, &ocean::BoatType::id) == ships.end()) return false;
        } else if (arg == "--ship-at") {
            glm::vec2 at{0.0f};
            if (!parseNumber(next(), at.x) || !parseNumber(next(), at.y)) return false;
            options.shipAt = at;
        } else if (arg == "--weather") {
            const std::string_view wanted = next();
            size_t mode = 0;
            while (mode < static_cast<size_t>(ocean::WeatherMode::Count) && wanted != ocean::weatherModeName(static_cast<ocean::WeatherMode>(mode))) ++mode;
            if (mode == static_cast<size_t>(ocean::WeatherMode::Count)) return false;
            options.weather = static_cast<ocean::WeatherMode>(mode);
        } else if (arg == "--crew") {
            if (!parseNumber(next(), options.crew)) return false;
        } else if (arg == "--lag") {
            float ms = 0.0f;
            if (!parseNumber(next(), ms)) return false;
            options.net.latency = ms * 0.0005f; // there and back
            options.net.jitter = ms * 0.0002f;
        } else if (arg == "--loss") {
            float percent = 0.0f;
            if (!parseNumber(next(), percent)) return false;
            options.net.loss = percent * 0.01f;
        } else if (arg == "--probe") {
            options.probe = true;
        } else if (arg == "--hide-ui") {
            options.hideUI = true;
        } else {
            return false;
        }
    }
    return true;
}

volatile std::sig_atomic_t stopRequested = 0;

int runServer(const game::LaunchOptions& options) {
    ocean::GameServer server(game::makeSessionConfig(options));
    server.setConditions(options.net);
    if (!server.start(options.port)) return EXIT_FAILURE;
    std::signal(SIGINT, [](int) { stopRequested = 1; });
    std::signal(SIGTERM, [](int) { stopRequested = 1; });
    while (!stopRequested) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    ocean::log::info("Server: stopping");
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char** argv) {
    game::LaunchOptions options;
    if (!parseArgs(argc, argv, options)) {
        printUsage();
        return EXIT_FAILURE;
    }
    try {
        if (options.dedicated) return runServer(options);
        game::OceanGame game(options);
        game.run();
    } catch (const std::exception& e) {
        ocean::log::error("Fatal: {}", e.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
