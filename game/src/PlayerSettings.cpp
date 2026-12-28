#include "PlayerSettings.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <type_traits>

namespace game {

namespace {

std::string soundKey(size_t group) {
    std::string key = std::string("sound-") + ocean::kSoundGroupNames[group];
    std::ranges::transform(key, key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return key;
}

// Calls f(key, value, lowest, highest) for each of them.
template <typename Settings, typename F> void forEach(Settings& s, F&& f) {
    f("volume", s.sound.volume, 0.0f, 1.0f);
    for (size_t g = 0; g < ocean::kSoundGroupCount; ++g) f(soundKey(g), s.sound.groups[g], 0.0f, 1.5f);
    f("interface-size", s.interfaceSize, 0.8f, 1.3f);
    f("field-of-view", s.fieldOfView, 45.0f, 90.0f);
    f("brightness", s.brightness, 0.5f, 2.0f);
    f("cartoon", s.cartoon, 0.0f, 1.0f);
    f("outlines", s.outlines, 0.0f, 1.0f);
    f("mouse-speed", s.mouse, 0.2f, 3.0f);
    f("vsync", s.vsync, 0.0f, 1.0f);
    f("graphics-quality", s.quality, 0.0f, 2.0f);
    f("resolution", s.renderScale, 0.5f, 1.0f);
    f("compass-aboard", s.compassAboard, 0.0f, 1.0f);
    f("show-self-on-maps", s.showSelf, 0.0f, 1.0f);
}

} // namespace

void PlayerSettings::load(const Preferences& from) {
    forEach(*this, [&]<typename T>(const std::string& key, T& value, float lo, float hi) {
        const auto it = from.settings.find(key);
        if (it == from.settings.end()) return;
        const float x = std::clamp(it->second, lo, hi);
        if constexpr (std::is_same_v<T, bool>) value = x > 0.5f;
        else value = x;
    });
}

void PlayerSettings::store(Preferences& to) const {
    forEach(*this, [&](const std::string& key, const auto& value, float, float) { to.settings[key] = static_cast<float>(value); });
}

} // namespace game
