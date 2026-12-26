#pragma once

#include "SessionOptions.hpp"

#include <engine/net/UdpSocket.hpp>

namespace game {

// Runs a server without a window until SIGINT or SIGTERM. Returns the exit code.
int runDedicatedServer(const SessionOptions& options, const ocean::NetConditions& conditions = {});

} // namespace game
