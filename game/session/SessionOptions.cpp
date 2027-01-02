#include "SessionOptions.hpp"

#include <engine/core/Log.hpp>
#include <engine/world/DayNightCycle.hpp>

#include <algorithm>
#include <cmath>

namespace game {

using ocean::kIslandCovers;

ArgResult parseSessionArg(std::string_view arg, const std::function<std::string_view()>& next, SessionOptions& options) {
    if (arg == "--seed") {
        uint32_t seed = 0;
        if (!parseNumber(next(), seed)) return ArgResult::Bad;
        options.seed = seed;
    } else if (arg == "--time") {
        float hours = 0.0f;
        if (!parseNumber(next(), hours)) return ArgResult::Bad;
        options.timeOfDay = hours;
    } else if (arg == "--freeze-time") {
        options.freezeTime = true;
    } else if (arg == "--sim") {
        const std::string_view kv = next();
        const auto eq = kv.find('=');
        float value = 0.0f;
        if (eq == std::string_view::npos || !parseNumber(kv.substr(eq + 1), value)) return ArgResult::Bad;
        options.simOverrides.emplace_back(std::string(kv.substr(0, eq)), value);
    } else if (arg == "--world") {
        const std::string_view kv = next();
        const auto eq = kv.find('=');
        if (eq == std::string_view::npos) return ArgResult::Bad;
        options.worldOverrides.emplace_back(std::string(kv.substr(0, eq)), std::string(kv.substr(eq + 1)));
    } else if (arg == "--port") {
        if (!parseNumber(next(), options.port)) return ArgResult::Bad;
    } else if (arg == "--status-file") {
        options.statusFile = next();
        if (options.statusFile.empty()) return ArgResult::Bad;
    } else if (arg == "--command-file") {
        options.commandFile = next();
        if (options.commandFile.empty()) return ArgResult::Bad;
    } else if (arg == "--save-file") {
        options.saveFile = next();
        if (options.saveFile.empty()) return ArgResult::Bad;
    } else if (arg == "--save-interval") {
        if (!parseNumber(next(), options.saveInterval) || !(options.saveInterval > 0.0f)) return ArgResult::Bad;
    } else if (arg == "--clock") {
        float seconds = 0.0f;
        if (!parseNumber(next(), seconds)) return ArgResult::Bad;
        options.startTime = static_cast<double>(seconds);
    } else if (arg == "--traders") {
        if (!parseNumber(next(), options.traders) || options.traders < 0 || options.traders > static_cast<int>(ocean::kMaxTraders)) return ArgResult::Bad;
    } else if (arg == "--ship") {
        options.ship = next();
        const auto ships = ocean::shipTypes();
        if (std::ranges::find(ships, options.ship, &ocean::BoatType::id) == ships.end()) return ArgResult::Bad;
    } else if (arg == "--weather") {
        const std::string_view wanted = next();
        size_t mode = 0;
        while (mode < static_cast<size_t>(ocean::WeatherMode::Count) && wanted != ocean::weatherModeName(static_cast<ocean::WeatherMode>(mode))) ++mode;
        if (mode == static_cast<size_t>(ocean::WeatherMode::Count)) return ArgResult::Bad;
        options.weather = static_cast<ocean::WeatherMode>(mode);
    } else {
        return ArgResult::Unknown;
    }
    return ArgResult::Ok;
}

ocean::SessionConfig makeSessionConfig(const SessionOptions& options) {
    ocean::SessionConfig c;
    ocean::WaveSpectrumSettings& waves = c.sea.waves;
    for (const auto& [name, value] : options.simOverrides) {
        if (name == "wind") waves.windSpeed = value;
        else if (name == "winddir") waves.windDirectionDeg = value;
        else if (name == "swell") waves.swellHeight = value;
        else if (name == "surf") c.sea.surfScale = value;
        else if (name == "waves") waves.amplitudeScale = value;
        else if (name == "chop") waves.choppiness = value;
        else if (name == "stormwaves") waves.stormHeight = value;
        else if (name == "period") c.sea.surfPeriod = std::max(value, 2.0f);
    }
    c.sea.weather.mode = c.sea.weather.previous = options.weather;
    const auto ships = ocean::shipTypes();
    for (size_t i = 0; i < ships.size(); ++i)
        if (ships[i].id == (options.ship.empty() ? "galleon" : options.ship)) c.ship = static_cast<uint16_t>(i);
    c.chooseShip = options.ship.empty();
    c.world.homeRadius = 620.0f, c.world.homeHouses = 50; // they start at one of the largest towns there are
    c.fleet = true;
    c.traders = options.traders;
    for (const auto& [name, value] : options.worldOverrides)
        if (!setWorldParam(c.world, name, value)) ocean::log::warn("Unknown --world setting '{}={}'", name, value);
    c.world.seed = options.seed.value_or(c.world.seed);
    c.hoursAtBase = std::fmod(std::max(static_cast<double>(options.timeOfDay.value_or(9.5f)), 0.0), 24.0);
    c.dayLengthMinutes = ocean::DayNightSettings{}.dayLengthMinutes;
    c.clockPaused = options.freezeTime;
    c.startTime = c.clockBase = options.startTime;
    return c;
}

bool setWorldParam(ocean::WorldParams& p, std::string_view name, std::string_view value) {
    // Named choices for the home island
    if (name == "home") {
        for (size_t i = 0; i < p.types.size(); ++i)
            if (p.types[i].id == value) {
                p.homeType = static_cast<int>(i);
                return true;
            }
        return false;
    }
    auto coverFrom = [](std::string_view s) -> std::optional<size_t> {
        for (size_t i = 0; i < kIslandCovers.size(); ++i)
            if (s == kIslandCovers[i].name || (s == "forest" && i == static_cast<size_t>(ocean::IslandCover::Forest))) return i;
        return std::nullopt;
    };
    if (name == "cover") {
        const auto c = coverFrom(value);
        if (c) p.homeCover = static_cast<ocean::IslandCover>(*c);
        return c.has_value();
    }

    float number = 0.0f;
    if (!parseNumber(value, number)) return false;
    const float v = std::max(number, 0.0f);
    if (const auto c = coverFrom(name)) {
        p.coverWeights[*c] = v;
        return true;
    }
    for (ocean::IslandType& t : p.types)
        if (t.id == name) {
            t.weight = v;
            return true;
        }
    if (name == "village") p.homeVillage = v != 0.0f;
    else if (name == "size") p.homeRadius = std::max(v, 30.0f);
    else if (name == "villages") p.villageChance = v;
    else if (name == "houses-min") p.villageHouses.min = static_cast<int>(v);
    else if (name == "houses-max") p.villageHouses.max = static_cast<int>(v);
    else if (name == "trees") p.treeDensity = v;
    else if (name == "plants") p.plantDensity = v;
    else if (name == "rocks") p.rockDensity = v;
    else if (name == "marine") p.marineDensity = v;
    else if (name == "landmarks") p.featureChance = v;
    else if (name == "coast") p.coastDetail = v;
    else if (name == "chance") p.islandChance = v;
    else if (name == "spacing") p.cellSize = std::max(v, 300.0f);
    else if (name == "giants") p.giantChance = v;
    else if (name == "size-min") p.radius.min = std::max(v, 30.0f);
    else if (name == "size-max") p.radius.max = std::max(v, 30.0f);
    else return false;
    return true;
}

} // namespace game
