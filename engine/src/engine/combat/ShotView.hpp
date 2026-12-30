#pragma once

#include "engine/combat/Shots.hpp"

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <span>
#include <vector>

namespace ocean {

class SeaSurface;

// Everything to be seen of what is fired: the flash and the smoke, the shot, and what it does where
// it ends. All of it follows from the shots and the time, so nothing is kept from frame to frame.
class ShotView {
public:
    void update(std::span<const Shot> shots, std::span<const BoatState> boats, double time, glm::vec2 wind, const SeaSurface* sea);

    std::span<const PropInstance> instances(PropKind kind) const { return static_cast<size_t>(kind) < kWorldKindCount ? std::span<const PropInstance>(m_instances[static_cast<size_t>(kind)]) : std::span<const PropInstance>{}; }
    const std::vector<PointLight>& lights() const { return m_lights; }
    struct Splash { // where the water has been hit: rings and foam on the surface
        glm::vec2 position{0.0f};
        double time = 0.0;
        float strength = 0.0f;
    };
    const std::vector<Splash>& splashes() const { return m_splashes; } // since the last update

private:
    void add(PropKind kind, glm::vec3 position, const glm::quat& rotation, float scale, float shade = 0.5f);
    void smoke(const Shot& shot, const ShotType& type, glm::vec3 muzzle, float age, float shown, glm::vec2 wind); // shown: seconds since its flash began
    void chips(glm::vec3 at, glm::vec3 out, float size, uint32_t seed, float age, float floor);
    void sparks(glm::vec3 at, glm::vec3 out, float size, uint32_t seed, float age);
    void column(glm::vec3 at, float size, uint32_t seed, float age);

    std::array<std::vector<PropInstance>, kWorldKindCount> m_instances;
    std::vector<PointLight> m_lights;
    std::vector<Splash> m_splashes;
    double m_last = -1e9;
};

} // namespace ocean
