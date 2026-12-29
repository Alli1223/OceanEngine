#include "DedicatedServer.hpp"

#include <engine/core/Log.hpp>
#include <engine/multiplayer/GameServer.hpp>

#include <atomic>
#include <chrono>
#include <csignal>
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
std::atomic<bool> stopRequested{false}; // lock-free, so a signal handler may set it

std::string jsonText(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 32) {
            out += std::format("\\u{:04x}", static_cast<unsigned>(static_cast<unsigned char>(c)));
            continue;
        }
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + '"';
}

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

// Keeps the world in a file, from one run to the next.
class Keeper {
public:
    explicit Keeper(const SessionOptions& options) : m_path(options.saveFile), m_interval(options.saveInterval) {}

    // Before the server starts. False: there is a save, but it cannot be read right now. Starting
    // without it would be starting over, and then writing over it.
    bool load(ocean::GameServer& server, uint32_t seed) {
        if (m_path.empty()) {
            ocean::log::info("Server: the world is not saved (--save-file)");
            return true;
        }
        ocean::WorldSave save;
        switch (ocean::readWorldSave(m_path, save)) {
        case ocean::LoadResult::Missing: ocean::log::info("Server: a new world, to be kept in {}", m_path); return true;
        case ocean::LoadResult::Unreadable: ocean::log::error("Server: cannot read {}. Not starting, so as not to lose it", m_path); return false;
        case ocean::LoadResult::Damaged:
            m_aside = "damaged";
            ocean::log::warn("Server: {} is damaged: starting over", m_path);
            return true;
        case ocean::LoadResult::OtherVersion:
            m_aside = "newer";
            ocean::log::warn("Server: {} is from a newer version of the server: starting over", m_path);
            return true;
        case ocean::LoadResult::Loaded: break;
        }
        const uint32_t before = save.seed;
        const double time = save.time;
        if (server.resume(std::move(save))) {
            ocean::log::info("Server: going on with the world in {}, {:.0f} minutes old", m_path, time / 60.0);
            return true;
        }
        m_aside = std::format("seed-{}", before);
        ocean::log::warn("Server: {} is of another world (seed {}, now {}): only the gold and the furniture come along", m_path, before, seed);
        return true;
    }

    // Once the server runs, and not before: one that fails to start again and again would fill the
    // folder with copies. False: the old file would be lost.
    bool begin(const ocean::GameServer& server) {
        if (!m_aside.empty()) {
            const auto copy = ocean::keepCopy(m_path, m_aside);
            if (!copy) {
                ocean::log::error("Server: cannot keep {} under another name. Stopping, so as not to lose it", m_path);
                return false;
            }
            ocean::log::info("Server: the old file stays as {}", copy->string());
        }
        save(server, true); // see at once whether it works
        return true;
    }

    // Now and then, or at once
    bool save(const ocean::GameServer& server, bool now) {
        if (m_path.empty()) return true;
        const auto time = Clock::now();
        if (!now && std::chrono::duration<float>(time - m_last).count() < m_interval) return true;
        m_last = time;
        std::vector<uint8_t> data = ocean::encodeWorldSave(server.save());
        if (data == m_written) return true; // nobody is there: nothing changes
        const bool written = ocean::writeWorldSave(m_path, data);
        if (written) m_written = std::move(data);
        if (!written && !m_complained) ocean::log::error("Server: cannot save the world to {}", m_path);
        if (written && m_complained) ocean::log::info("Server: the world is saved again");
        m_complained = !written;
        return written;
    }

private:
    using Clock = std::chrono::steady_clock;

    std::string m_path;
    std::string m_aside; // why the file that is there must be kept under another name
    float m_interval;
    Clock::time_point m_last{};
    std::vector<uint8_t> m_written;
    bool m_complained = false;
};
}

std::string statusJson(const ocean::GameServer::Stats& s, double ticksPerSecond, double uptime, const SessionOptions& options, uint32_t seed) {
    std::string players;
    for (const std::string& name : s.players) players += (players.empty() ? "" : ",") + jsonText(name);
    return std::format("{{\"tick_rate\":{:.2f},\"tick_target\":{:.0f},\"step_ms\":{:.3f},\"slowest_step_ms\":{:.3f},\"uptime\":{:.0f},\"paused\":{},\"world_time\":{:.0f},\"hour\":{:.2f},"
                       "\"ships\":{},\"players\":[{}],\"max_players\":{},\"seed\":{},\"ship\":{},\"weather\":{},\"port\":{},\"protocol\":{}}}\n",
                       ticksPerSecond, 1.0 / ocean::kServerStep, s.stepMs, s.slowestStepMs, uptime, s.paused, s.time, s.hours, s.ships, players, ocean::kMaxPlayers, seed, jsonText(s.ship),
                       jsonText(ocean::weatherModeName(options.weather)), options.port, ocean::kProtocolMagic);
}

int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions) {
    stopRequested = false;
    std::signal(SIGINT, [](int) { stopRequested = true; });
    std::signal(SIGTERM, [](int) { stopRequested = true; });
    ocean::SessionConfig config = makeSessionConfig(options);
    config.docked = true; // as in a game hosted at home
    ocean::GameServer server(config);
    server.setConditions(conditions);
    server.setPauseWhenEmpty(true);
    Keeper keeper(options);
    if (!keeper.load(server, config.world.seed)) return EXIT_FAILURE;
    if (!server.start(options.port)) return EXIT_FAILURE;
    if (!keeper.begin(server)) return EXIT_FAILURE;
    ocean::log::info("Server: world seed {}, ship {}, weather {}, room for {} players", config.world.seed, options.ship.empty() ? "of the first player's choice" : options.ship, ocean::weatherModeName(options.weather), ocean::kMaxPlayers);
    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now();
    auto last = began;
    uint64_t steps = server.takeStats().steps;
    bool complained = false;
    while (!stopRequested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        keeper.save(server, false);
        const auto now = Clock::now();
        const double passed = std::chrono::duration<double>(now - last).count();
        if (options.statusFile.empty() || passed < 1.0) continue;
        const ocean::GameServer::Stats stats = server.takeStats();
        const double rate = static_cast<double>(stats.steps - std::exchange(steps, stats.steps)) / passed;
        last = now;
        const bool written = replaceFile(options.statusFile, statusJson(stats, rate, std::chrono::duration<double>(now - began).count(), options, config.world.seed));
        if (!written && !complained) ocean::log::error("Server: cannot write {}", options.statusFile);
        complained = !written;
    }
    ocean::log::info("Server: stopping");
    return keeper.save(server, true) ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace game
