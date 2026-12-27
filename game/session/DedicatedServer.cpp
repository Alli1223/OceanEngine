#include "DedicatedServer.hpp"

#include <engine/core/Log.hpp>
#include <engine/multiplayer/GameServer.hpp>

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <thread>

namespace game {

namespace {
volatile std::sig_atomic_t stopRequested = 0;
}

int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions) {
    std::signal(SIGINT, [](int) { stopRequested = 1; });
    std::signal(SIGTERM, [](int) { stopRequested = 1; });
    ocean::SessionConfig config = makeSessionConfig(options);
    config.docked = true; // as in a game hosted at home
    ocean::GameServer server(config);
    server.setConditions(conditions);
    server.setPauseWhenEmpty(true);
    if (!server.start(options.port)) return EXIT_FAILURE;
    ocean::log::info("Server: world seed {}, ship {}, weather {}, room for {} players", config.world.seed, options.ship, ocean::weatherModeName(options.weather), ocean::kMaxPlayers);
    while (!stopRequested) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    ocean::log::info("Server: stopping");
    return EXIT_SUCCESS;
}

} // namespace game
