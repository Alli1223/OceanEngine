#include "Keeper.hpp"

#include <engine/core/Log.hpp>
#include <engine/multiplayer/WorldSave.hpp>

#include <ctime>
#include <format>
#include <utility>

namespace game {

bool Keeper::load(ocean::GameServer& server, uint32_t seed) {
    if (m_path.empty()) {
        ocean::log::info("Server: the world is not saved (--save-file)");
        return true;
    }
    const std::string path = m_path.string();
    ocean::WorldSave save;
    switch (ocean::readWorldSave(m_path, save)) {
    case ocean::LoadResult::Missing: ocean::log::info("Server: a new world, to be kept in {}", path); return true;
    case ocean::LoadResult::Unreadable: ocean::log::error("Server: cannot read {}. Not starting, so as not to lose it", path); return false;
    case ocean::LoadResult::Damaged:
        m_aside = "damaged";
        ocean::log::warn("Server: {} is damaged: starting over", path);
        return true;
    case ocean::LoadResult::OtherVersion:
        m_aside = "newer";
        ocean::log::warn("Server: {} is from a newer version of the server: starting over", path);
        return true;
    case ocean::LoadResult::Loaded: break;
    }
    if (m_name.empty()) m_name = save.name;
    const uint32_t before = save.seed;
    const double time = save.time;
    if (server.resume(std::move(save))) {
        ocean::log::info("Server: going on with the world in {}, {:.0f} minutes old", path, time / 60.0);
        return true;
    }
    m_aside = std::format("seed-{}", before);
    ocean::log::warn("Server: {} is of another world (seed {}, now {}): only the gold and the furniture come along", path, before, seed);
    return true;
}

bool Keeper::begin(const ocean::GameServer& server) {
    if (!m_aside.empty()) {
        const auto copy = ocean::keepCopy(m_path, m_aside);
        if (!copy) {
            ocean::log::error("Server: cannot keep {} under another name. Stopping, so as not to lose it", m_path.string());
            return false;
        }
        ocean::log::info("Server: the old file stays as {}", copy->string());
    }
    save(server, true); // see at once whether it works
    return true;
}

bool Keeper::save(const ocean::GameServer& server, bool now) {
    if (m_path.empty()) return true;
    const auto time = Clock::now();
    if (!now && std::chrono::duration<float>(time - m_last).count() < m_interval) return true;
    m_last = time;
    ocean::WorldSave world = server.save();
    world.name = m_name;
    std::vector<uint8_t> data = ocean::encodeWorldSave(world);
    const bool written = data == m_written || ocean::writeWorldSave(m_path, data); // the same while nobody is there
    if (written) m_saved = std::time(nullptr);
    if (written) m_written = std::move(data);
    if (!written && !m_failing) ocean::log::error("Server: cannot save the world to {}", m_path.string());
    if (written && m_failing) ocean::log::info("Server: the world is saved again");
    m_failing = !written;
    return written;
}

KeeperThread::KeeperThread(std::unique_ptr<Keeper> keeper, const ocean::GameServer& server)
    : m_keeper(std::move(keeper)), m_server(server), m_thread([this](std::stop_token stop) {
          while (!stop.stop_requested()) {
              std::this_thread::sleep_for(std::chrono::milliseconds(50));
              m_keeper->save(m_server, false);
          }
      }) {}

KeeperThread::~KeeperThread() {
    m_thread.request_stop();
    m_thread.join();
    m_keeper->save(m_server, true);
}

} // namespace game
