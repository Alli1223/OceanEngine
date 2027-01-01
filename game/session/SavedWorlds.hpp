#pragma once

#include <engine/multiplayer/WorldSave.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// The worlds that are hosted from the menu: one file each, in a folder.
namespace game {

inline constexpr size_t kMaxWorldName = 28;

struct SavedWorld {
    std::filesystem::path path;
    std::string name;
    ocean::LoadResult state = ocean::LoadResult::Loaded; // the rest is only known if it is Loaded
    std::string ship;     // empty: not chosen yet
    double time = 0.0;    // seconds sailed
    uint32_t gold = 0;
    double age = 0.0;     // seconds since it was last saved
};

std::filesystem::path worldsFolder(); // empty if there is no home directory
std::vector<SavedWorld> savedWorlds(const std::filesystem::path& folder); // the latest first
// A file that is not there yet, called something like the world.
std::filesystem::path pathForWorld(const std::filesystem::path& folder, const std::string& name);
// The same for anything else. spare: for names that leave nothing to call a file
std::filesystem::path freePath(const std::filesystem::path& folder, const std::string& name, const std::string& spare, const std::string& ending);
std::string freeWorldName(const std::vector<SavedWorld>& worlds); // for players who don't type one
std::string ageText(double seconds); // "3 hours ago"
std::string timeText(double seconds); // "2 h 5 min"

} // namespace game
