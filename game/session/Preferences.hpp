#pragma once

#include <engine/characters/Appearance.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace game {

// What the menu remembers between runs. A small text file, one "key = value" per line.
struct Preferences {
    static constexpr size_t kMaxServers = 6;

    std::string name;
    std::optional<ocean::Appearance> look; // of our sailor; none = not chosen yet
    std::vector<std::string> servers; // addresses as typed, the latest first
    std::map<std::string, float> settings; // by name, such as "volume"; see PlayerSettings

    void remember(const std::string& server); // moves it to the front
    void forget(const std::string& server);

    // Missing or damaged files yield defaults: nothing here is worth failing for.
    static Preferences load(const std::filesystem::path& path = defaultPath());
    bool save(const std::filesystem::path& path = defaultPath()) const;
    static std::filesystem::path defaultPath(); // empty if there is no home directory
};

std::string trimmed(const std::string& text);

} // namespace game
