#include "Preferences.hpp"

#include "UserFolder.hpp"

#include <engine/multiplayer/Protocol.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <fstream>
#include <string_view>
#include <system_error>

namespace game {

namespace {
constexpr std::string_view kSetting = "set-";
}

std::string trimmed(const std::string& text) {
    constexpr const char* kSpace = " \t\r\n";
    const auto begin = text.find_first_not_of(kSpace);
    return begin == std::string::npos ? std::string{} : text.substr(begin, text.find_last_not_of(kSpace) - begin + 1);
}

void Preferences::remember(const std::string& server) {
    if (server.empty()) return;
    forget(server);
    servers.insert(servers.begin(), server);
    if (servers.size() > kMaxServers) servers.resize(kMaxServers);
}

void Preferences::forget(const std::string& server) { std::erase(servers, server); }

std::filesystem::path Preferences::defaultPath() {
#if defined(_WIN32)
    if (const wchar_t* data = _wgetenv(L"APPDATA"); data && *data) return userFolder(data, "menu.conf") / "menu.conf";
#else
    if (const char* config = std::getenv("XDG_CONFIG_HOME"); config && *config) return userFolder(config, "menu.conf") / "menu.conf";
    if (const char* home = std::getenv("HOME"); home && *home) return userFolder(std::filesystem::path(home) / ".config", "menu.conf") / "menu.conf";
#endif
    return {};
}

Preferences Preferences::load(const std::filesystem::path& path) {
    Preferences p;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
        if (value.empty() || value.size() > 255) continue;
        if (key == "name") p.name = value.substr(0, ocean::kMaxNameLength);
        else if (key == "look") p.look = ocean::fromText(value);
        else if (key == "server" && p.servers.size() < kMaxServers && std::ranges::find(p.servers, value) == p.servers.end()) p.servers.push_back(value);
        else if (key.starts_with(kSetting) && p.settings.size() < 100)
            if (float x = 0.0f; std::from_chars(value.data(), value.data() + value.size(), x).ec == std::errc{} && std::isfinite(x)) p.settings[key.substr(kSetting.size())] = x;
    }
    return p;
}

bool Preferences::save(const std::filesystem::path& path) const {
    if (path.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    // Written aside and moved into place, so that a crash cannot leave half a file.
    std::filesystem::path fresh = path;
    fresh += ".new";
    {
        std::ofstream file(fresh);
        if (!name.empty()) file << "name = " << name << '\n';
        if (look) file << "look = " << ocean::toText(*look) << '\n';
        for (const std::string& s : servers) file << "server = " << s << '\n';
        for (const auto& [key, value] : settings) file << kSetting << key << " = " << std::format("{}", value) << '\n';
        if (!file.flush()) return false;
    }
    std::filesystem::rename(fresh, path, error);
    return !error;
}

} // namespace game
