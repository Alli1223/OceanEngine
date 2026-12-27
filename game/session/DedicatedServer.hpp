#pragma once

#include "SessionOptions.hpp"

#include <engine/multiplayer/GameServer.hpp>
#include <engine/net/UdpSocket.hpp>

#include <string>

namespace game {

// Runs a server without a window until SIGINT or SIGTERM. Returns the exit code.
int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions = {});

// What --status-file writes: one JSON object.
std::string statusJson(const ocean::GameServer::Stats& stats, double ticksPerSecond, double uptime, const SessionOptions& options, uint32_t seed);

} // namespace game
