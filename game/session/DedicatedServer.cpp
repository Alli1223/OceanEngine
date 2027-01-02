#include "DedicatedServer.hpp"

#include "HostTools.hpp"
#include "Keeper.hpp"

#include <engine/core/Log.hpp>
#include <engine/multiplayer/GameServer.hpp>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace game {

namespace {
std::atomic<bool> stopRequested{false}, saveRequested{false}; // lock-free, so a signal handler may set them

// Whoever reads it sees the old state or the new one, never half of one.
bool replaceFile(const std::string& path, const std::string& text) {
    const std::string fresh = path + ".new";
    std::ofstream file(fresh, std::ios::trunc);
    file << text;
    file.close();
    std::error_code error;
    if (file) std::filesystem::rename(fresh, path, error);
    return file && !error;
}
} // namespace

std::string statusJson(const ocean::GameServer::Stats& s, double ticksPerSecond, double uptime, const SessionOptions& options, uint32_t seed, int64_t savedAt, const std::string& more) {
    std::string players;
    for (const std::string& name : s.players) players += (players.empty() ? "" : ",") + jsonText(name);
    return std::format("{{\"tick_rate\":{:.2f},\"tick_target\":{:.0f},\"step_ms\":{:.3f},\"slowest_step_ms\":{:.3f},\"uptime\":{:.0f},\"paused\":{},\"world_time\":{:.0f},\"hour\":{:.2f},"
                       "\"ships\":{},\"players\":[{}],\"max_players\":{},\"seed\":{},\"ship\":{},\"weather\":{},\"port\":{},\"protocol\":{},\"saved_at\":{}{}}}\n",
                       ticksPerSecond, 1.0 / ocean::kServerStep, s.stepMs, s.slowestStepMs, uptime, s.paused, s.time, s.hours, s.ships, players, ocean::kMaxPlayers, seed, jsonText(s.ship),
                       jsonText(ocean::weatherModeName(s.weather)), options.port, ocean::kProtocolMagic, savedAt, more);
}

int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions) {
    stopRequested = saveRequested = false;
    std::signal(SIGINT, [](int) { stopRequested = true; });
    std::signal(SIGTERM, [](int) { stopRequested = true; });
#ifdef SIGUSR1 // not on Windows
    std::signal(SIGUSR1, [](int) { saveRequested = true; });
#endif
    ocean::SessionConfig config = makeSessionConfig(options);
    config.docked = true; // as in a game hosted at home
    ocean::GameServer server(config);
    server.setConditions(conditions);
    server.setPauseWhenEmpty(true);
    Keeper keeper(options.saveFile, options.saveInterval);
    if (!keeper.load(server, config.world.seed)) return EXIT_FAILURE;
    if (!server.start(options.port)) return EXIT_FAILURE;
    if (!keeper.begin(server)) return EXIT_FAILURE;
    ocean::log::info("Server: world seed {}, ship {}, weather {}, room for {} players", config.world.seed, options.ship.empty() ? "of the first player's choice" : options.ship, ocean::weatherModeName(options.weather), ocean::kMaxPlayers);
    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now();
    auto last = began;
    uint64_t steps = server.takeStats().steps;
    bool complained = false;
    HostCommands commands(options.commandFile);
    double rate = 0.0;
    while (!stopRequested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        keeper.save(server, saveRequested.exchange(false));
        const bool told = commands.look(server); // the answer goes out at once
        const auto now = Clock::now();
        const double passed = std::chrono::duration<double>(now - last).count();
        if (options.statusFile.empty() || (passed < 1.0 && !told)) continue;
        const ocean::GameServer::Stats stats = server.takeStats();
        if (passed >= 1.0) rate = static_cast<double>(stats.steps - std::exchange(steps, stats.steps)) / passed, last = now;
        std::string more;
        if (!options.commandFile.empty()) more = ",\"answer\":" + commands.answerJson() + ",\"host\":" + hostJson(server);
        const bool written = replaceFile(options.statusFile, statusJson(stats, rate, std::chrono::duration<double>(now - began).count(), options, config.world.seed, keeper.saved(), more));
        if (!written && !complained) ocean::log::error("Server: cannot write {}", options.statusFile);
        complained = !written;
    }
    ocean::log::info("Server: stopping");
    return keeper.save(server, true) ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace game
