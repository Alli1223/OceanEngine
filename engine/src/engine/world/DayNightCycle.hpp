#pragma once

#include <glm/vec3.hpp>

namespace ocean {

// Sky and lighting state for one moment of the day.
struct SkyState {
    glm::vec3 sunDirection{0.0f, 1.0f, 0.0f};  // towards the sun
    glm::vec3 moonDirection{0.0f, -1.0f, 0.0f};
    glm::vec3 sunRadiance{1.0f};   // colour * intensity after atmospheric extinction
    glm::vec3 moonRadiance{0.0f};
    // The shadow-casting directional light (sun by day, moon by night).
    glm::vec3 lightDirection{0.0f, 1.0f, 0.0f};
    glm::vec3 lightRadiance{1.0f};
    float nightFactor = 0.0f;   // 0 = full day, 1 = deep night
    float starVisibility = 0.0f;
    float moonPhase = 1.0f;     // 0 = new moon, 1 = full moon
    float exposure = 1.0f;
    float lampFactor = 0.0f;    // how strongly lanterns and windows glow (on at dusk)
    float mistFactor = 0.0f;    // extra ground fog around dawn
};

struct DayNightSettings {
    float timeOfDay = 9.5f;         // hours, 0..24
    float dayLengthMinutes = 12.0f; // real minutes per in-game day
    bool paused = false;
    float latitudeDeg = 28.0f;      // sun path tilt (subtropical islands)
    float sunIntensity = 3.0f;
    float moonIntensity = 0.11f;
    float exposureBias = 1.0f;
};

// Advances the in-game clock and derives sun/moon positions, light colours
// (with air-mass extinction for red sunsets) and exposure.
class DayNightCycle {
public:
    void update(float dt);
    void setHours(double total); // hours since the first midnight, instead of update()
    SkyState state() const;

    DayNightSettings& settings() { return m_settings; }
    const DayNightSettings& settings() const { return m_settings; }
    double totalDays() const { return m_days; }

private:
    DayNightSettings m_settings;
    double m_days = 0.0;
};

} // namespace ocean
