#pragma once

#include "SessionOptions.hpp"

#include <engine/multiplayer/GameServer.hpp>
#include <engine/net/UdpSocket.hpp>

#include <cstdint>
#include <string>

namespace game {

// Runs a server without a window until SIGINT or SIGTERM. SIGUSR1 saves the world at once.
// Returns the exit code.
int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions = {});

// What --status-file writes: one JSON object. savedAt: Unix time, 0 = not saved. more: further members, each after a comma.
std::string statusJson(const ocean::GameServer::Stats& stats, double ticksPerSecond, double uptime, const SessionOptions& options, uint32_t seed, int64_t savedAt = 0, const std::string& more = {});

} // namespace game
