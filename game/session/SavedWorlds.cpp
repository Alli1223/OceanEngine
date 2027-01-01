#include "SavedWorlds.hpp"

#include "UserFolder.hpp"

#include <engine/boats/BoatType.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <system_error>
#include <utility>

namespace game {

namespace {
constexpr const char* kEnding = ".sav";
}

std::filesystem::path worldsFolder() {
#if defined(_WIN32)
    if (const wchar_t* data = _wgetenv(L"APPDATA"); data && *data) return userFolder(data, "worlds") / "worlds";
#else
    if (const char* data = std::getenv("XDG_DATA_HOME"); data && *data) return userFolder(data, "worlds") / "worlds";
    if (const char* home = std::getenv("HOME"); home && *home) return userFolder(std::filesystem::path(home) / ".local" / "share", "worlds") / "worlds";
#endif
    return {};
}

std::vector<SavedWorld> savedWorlds(const std::filesystem::path& folder) {
    std::vector<SavedWorld> all;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::filesystem::path& path = it->path();
        if (path.extension() != kEnding) continue;
        SavedWorld w{.path = path};
        ocean::WorldSave save;
        w.state = ocean::readWorldSave(path, save);
        if (w.state == ocean::LoadResult::Missing) continue;
        w.name = save.name.empty() ? path.stem().string() : save.name;
        if (w.state == ocean::LoadResult::Loaded) {
            if (save.shipChosen && !save.boats.empty()) w.ship = save.boats.front().spec().name;
            w.time = save.time;
            w.gold = save.adventure.state.gold;
        }
        std::error_code unknown;
        if (const auto written = std::filesystem::last_write_time(path, unknown); !unknown) w.age = std::max(std::chrono::duration<double>(std::filesystem::file_time_type::clock::now() - written).count(), 0.0);
        all.push_back(std::move(w));
    }
    std::ranges::stable_sort(all, {}, &SavedWorld::age);
    return all;
}

std::filesystem::path pathForWorld(const std::filesystem::path& folder, const std::string& name) { return freePath(folder, name, "world", kEnding); }

std::filesystem::path freePath(const std::filesystem::path& folder, const std::string& name, const std::string& spare, const std::string& ending) {
    std::string plain;
    for (const char c : name) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (letter) plain += c;
        else if (c >= 'A' && c <= 'Z') plain += static_cast<char>(c - 'A' + 'a');
        else if (!plain.empty() && plain.back() != '-') plain += '-';
    }
    while (!plain.empty() && plain.back() == '-') plain.pop_back();
    if (plain.size() < 5) plain = plain.empty() ? spare : spare + "-" + plain; // Windows has its own ideas about "con" and "aux"
    std::error_code error;
    for (int n = 1;; ++n) {
        std::filesystem::path path = folder / (plain + (n > 1 ? "-" + std::to_string(n) : "") + ending);
        if (!std::filesystem::exists(path, error)) return path;
    }
}

std::string freeWorldName(const std::vector<SavedWorld>& worlds) {
    for (int n = 1;; ++n) {
        std::string name = n > 1 ? std::format("New world {}", n) : "New world";
        if (std::ranges::find(worlds, name, &SavedWorld::name) == worlds.end()) return name;
    }
}

std::string ageText(double seconds) {
    const auto some = [](double n, const char* what) { return std::format("{:.0f} {}{} ago", std::floor(n), what, n >= 2.0 ? "s" : ""); };
    if (seconds < 60.0) return "just now";
    if (seconds < 3600.0) return some(seconds / 60.0, "minute");
    if (seconds < 86400.0) return some(seconds / 3600.0, "hour");
    return some(seconds / 86400.0, "day");
}

std::string timeText(double seconds) {
    const auto minutes = static_cast<long long>(seconds / 60.0);
    return minutes < 60 ? std::format("{} min", minutes) : std::format("{} h {} min", minutes / 60, minutes % 60);
}

} // namespace game
