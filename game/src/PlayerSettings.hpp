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
    bool compassAboard = false, showSelf = true;

    // `*this` holds what to use for anything that is missing.
    void load(const Preferences& from);
    void store(Preferences& to) const;
};

} // namespace game
