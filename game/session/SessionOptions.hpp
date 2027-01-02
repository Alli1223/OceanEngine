#pragma once

#include <engine/multiplayer/Protocol.hpp>

#include <charconv>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace game {

// The part of the command line that describes a session: the same for the game
// (which hosts one) and the dedicated server.
struct SessionOptions {
    std::optional<uint32_t> seed;
    std::optional<float> timeOfDay; // hours
    bool freezeTime = false;
    uint16_t port = ocean::kDefaultPort;
    std::string ship;             // boat type to start on; empty = the first player chooses
    int traders = 6;              // trading ships that sail between the villages near the crew
    std::string statusFile;       // the dedicated server writes its state here every second, as JSON
    std::string commandFile;      // and looks here for what to do: see HostTools.hpp
    std::string saveFile;         // the dedicated server keeps its world here; empty = nowhere
    float saveInterval = 30.0f;   // seconds
    double startTime = 0.0;       // seconds the sea clock starts at (tests)
    ocean::WeatherMode weather = ocean::WeatherMode::Dynamic;
    std::vector<std::pair<std::string, float>> simOverrides;         // --sim name=value
    std::vector<std::pair<std::string, std::string>> worldOverrides; // --world name=value
};

// Whole text or nothing.
template <typename T> bool parseNumber(std::string_view text, T& out) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

enum class ArgResult : uint8_t { Unknown, Ok, Bad };
// Handles one argument; next() fetches its value (empty when there is none).
ArgResult parseSessionArg(std::string_view arg, const std::function<std::string_view()>& next, SessionOptions& options);

// World, sea and clock as the command line asks for them.
ocean::SessionConfig makeSessionConfig(const SessionOptions& options);

// Command line: --world name=value. Returns false for unknown names or bad values.
//   home=temperate  cover=forest  village=1  size=200     the island at the start
//   barren=1 sparse=0 wooded=2 forest=5                   how common each cover is
//   tropical=1 temperate=0                                how common each type is
//   villages houses-min houses-max trees plants rocks marine landmarks coast chance spacing giants size-min size-max
bool setWorldParam(ocean::WorldParams& params, std::string_view name, std::string_view value);

} // namespace game
