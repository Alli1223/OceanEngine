#pragma once

#include "Preferences.hpp"

#include <engine/audio/Mixer.hpp>

namespace game {

// What players can set for themselves, on the menu's settings page. Kept in the preferences.
struct PlayerSettings {
    ocean::MixerSettings sound;
    float interfaceSize = 1.0f;
    float fieldOfView = 57.3f; // degrees, from top to bottom
    float brightness = 1.0f;
    float cartoon = 1.0f, outlines = 0.8f;
    float mouse = 1.0f;        // speed
    bool vsync = true;
    float quality = 2.0f;     // ocean::GraphicsQuality: 0 low, 1 medium, 2 high
    float renderScale = 1.0f; // the world's resolution, relative to the window's
    bool compassAboard = false, showSelf = true;

    // `*this` holds what to use for anything that is missing.
    void load(const Preferences& from);
    void store(Preferences& to) const;
};

} // namespace game
