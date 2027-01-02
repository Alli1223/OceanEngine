#pragma once

#include <engine/multiplayer/GameServer.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace game {

// Keeps a server's world in a file, from one run to the next.
class Keeper {
public:
    // No path: nothing is saved. The name goes into the file.
    Keeper(std::filesystem::path path, float interval, std::string name = {}) : m_path(std::move(path)), m_name(std::move(name)), m_interval(interval) {}

    // Before the server starts. False: there is a save, but it cannot be read right now. Starting
    // without it would be starting over, and then writing over it.
    bool load(ocean::GameServer& server, uint32_t seed);
    // Once the server runs, and not before: one that fails to start again and again would fill the
    // folder with copies. False: the old file would be lost.
    bool begin(const ocean::GameServer& server);
    bool save(const ocean::GameServer& server, bool now); // now and then, or at once
    int64_t saved() const { return m_saved; }             // when the file was last known to hold the world as it is; 0 = never
    bool failing() const { return m_failing; }            // from any thread

private:
    using Clock = std::chrono::steady_clock;

    std::filesystem::path m_path;
    std::string m_name, m_aside; // m_aside: why the file that is there must be kept under another name
    float m_interval;
    Clock::time_point m_last{};
    std::vector<uint8_t> m_written;
    int64_t m_saved = 0; // Unix time
    std::atomic<bool> m_failing{false};
};

// For a server inside the game: saves on a thread of its own, since waiting for the disk
// would be seen, and once more when it is destroyed. That has to happen before the server is.
class KeeperThread {
public:
    KeeperThread(std::unique_ptr<Keeper> keeper, const ocean::GameServer& server); // begin() has been called
    ~KeeperThread();
    KeeperThread(const KeeperThread&) = delete;
    KeeperThread& operator=(const KeeperThread&) = delete;
    bool failing() const { return m_keeper->failing(); }

private:
    std::unique_ptr<Keeper> m_keeper;
    const ocean::GameServer& m_server;
    std::jthread m_thread;
};

} // namespace game
