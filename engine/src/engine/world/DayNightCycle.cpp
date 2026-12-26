#include "engine/world/DayNightCycle.hpp"

#include "engine/world/Noise.hpp"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

// Direction of a body that is at its highest at `noonHour`, on a circle tilted
// by the latitude (rises in the east (+X), culminates towards -Z (south)).
glm::vec3 celestialDirection(float hours, float noonHour, float latitude, float declination) {
    const float hourAngle = (hours - noonHour) / 24.0f * glm::two_pi<float>();
    // Equatorial -> horizontal coordinates.
    const float sinAlt = std::sin(latitude) * std::sin(declination) +
                         std::cos(latitude) * std::cos(declination) * std::cos(hourAngle);
    const float alt = std::asin(std::clamp(sinAlt, -1.0f, 1.0f));
    const float cosAz = (std::sin(declination) - std::sin(alt) * std::sin(latitude)) /
                        std::max(std::cos(alt) * std::cos(latitude), 1e-4f);
    float az = std::acos(std::clamp(cosAz, -1.0f, 1.0f)); // from north
    if (std::sin(hourAngle) > 0.0f) az = glm::two_pi<float>() - az;
    // North = +Z, east = +X.
    return glm::normalize(glm::vec3(std::sin(az) * std::cos(alt), std::sin(alt), std::cos(az) * std::cos(alt)));
}

// Sunlight colour after passing through the atmosphere (Rayleigh + aerosols),
// using the Kasten-Young air-mass formula.
glm::vec3 transmittance(float elevation) {
    const float zenithDeg = 90.0f - glm::degrees(elevation);
    if (zenithDeg >= 93.0f) return glm::vec3(0.0f);
    const float cosZ = std::cos(glm::radians(std::min(zenithDeg, 92.9f)));
    const float airMass = 1.0f / (std::max(cosZ, 0.0f) + 0.50572f * std::pow(std::max(96.07995f - zenithDeg, 0.01f), -1.6364f));
    const glm::vec3 tau = glm::vec3(0.046f, 0.108f, 0.265f) + glm::vec3(0.06f);
    return glm::exp(-tau * airMass);
}

} // namespace

void DayNightCycle::update(float dt) {
    if (m_settings.paused || m_settings.dayLengthMinutes <= 0.0f) return;
    const float hoursPerSecond = 24.0f / (m_settings.dayLengthMinutes * 60.0f);
    m_settings.timeOfDay += dt * hoursPerSecond;
    while (m_settings.timeOfDay >= 24.0f) {
        m_settings.timeOfDay -= 24.0f;
        m_days += 1.0;
    }
    m_days = std::floor(m_days) + static_cast<double>(m_settings.timeOfDay) / 24.0;
}

void DayNightCycle::setHours(double total) {
    m_days = std::max(total, 0.0) / 24.0;
    m_settings.timeOfDay = static_cast<float>((m_days - std::floor(m_days)) * 24.0);
}

SkyState DayNightCycle::state() const {
    const DayNightSettings& s = m_settings;
    SkyState st;
    const float lat = glm::radians(s.latitudeDeg);
    const float hours = s.timeOfDay;

    st.sunDirection = celestialDirection(hours, 12.0f, lat, glm::radians(12.0f));
    // The moon trails the sun by ~half a day, drifting with the lunar phase.
    const float lunarCycle = static_cast<float>(std::fmod(m_days / 29.5 + 0.45, 1.0));
    st.moonPhase = 0.5f - 0.5f * std::cos(lunarCycle * glm::two_pi<float>());
    st.moonPhase = std::max(st.moonPhase, 0.55f); // keep nights readable
    st.moonDirection = celestialDirection(hours, 12.0f + 24.0f * lunarCycle + 12.0f, lat, glm::radians(-8.0f));
    if (glm::dot(st.moonDirection, st.sunDirection) > 0.95f) st.moonDirection = -st.sunDirection;

    const float sunEl = std::asin(std::clamp(st.sunDirection.y, -1.0f, 1.0f));
    const float moonEl = std::asin(std::clamp(st.moonDirection.y, -1.0f, 1.0f));
    const glm::vec3 sunTint{1.0f, 0.96f, 0.90f};
    st.sunRadiance = sunTint * transmittance(sunEl) * s.sunIntensity *
                     smoothstep(-0.05f, 0.02f, st.sunDirection.y);
    st.moonRadiance = glm::vec3(0.62f, 0.72f, 1.0f) * s.moonIntensity * st.moonPhase *
                      smoothstep(-0.03f, 0.12f, st.moonDirection.y) * glm::length(transmittance(moonEl)) * 0.75f;

    st.nightFactor = 1.0f - smoothstep(-0.18f, 0.08f, st.sunDirection.y);
    st.starVisibility = 1.0f - smoothstep(-0.16f, -0.02f, st.sunDirection.y);
    st.lampFactor = 1.0f - smoothstep(0.02f, 0.18f, st.sunDirection.y);
    // Mist gathers in the cool hours before sunrise and burns off by mid-morning.
    const float dawn = std::exp(-std::pow((hours - 6.3f) / 1.8f, 2.0f));
    const float night = 0.35f * st.nightFactor;
    st.mistFactor = std::max(dawn, night);

    // Main light: whichever of sun and moon is brighter (they cross near dusk,
    // when both are dim, so the shadow direction switch is not noticeable).
    const float sunLum = glm::dot(st.sunRadiance, glm::vec3(0.2126f, 0.7152f, 0.0722f));
    const float moonLum = glm::dot(st.moonRadiance, glm::vec3(0.2126f, 0.7152f, 0.0722f));
    if (sunLum >= moonLum || st.sunDirection.y > 0.0f) {
        st.lightDirection = st.sunDirection;
        st.lightRadiance = st.sunRadiance;
    } else {
        st.lightDirection = st.moonDirection;
        st.lightRadiance = st.moonRadiance;
    }
    if (st.lightDirection.y < 0.02f) {
        // Keep shadow maps well-defined when the light grazes the horizon.
        st.lightDirection = glm::normalize(glm::vec3(st.lightDirection.x, 0.02f, st.lightDirection.z));
    }

    // Exposure: compensate most (not all) of the brightness change, so nights read
    // as night but remain visible.
    const float dayExposure = 0.72f, nightExposure = 6.5f;
    const float twilight = smoothstep(-0.2f, 0.25f, st.sunDirection.y);
    st.exposure = s.exposureBias * std::exp(glm::mix(std::log(nightExposure), std::log(dayExposure), twilight));
    return st;
}

} // namespace ocean
