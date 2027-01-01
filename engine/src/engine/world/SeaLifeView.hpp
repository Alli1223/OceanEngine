#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/world/Props.hpp"
#include "engine/world/SeaLife.hpp"

#include <glm/vec4.hpp>

#include <array>
#include <map>
#include <span>
#include <vector>

namespace ocean {

class SeaSurface;
class WorldGenerator;

// The whales and dolphins near the camera: their bodies, breath and splashes. Now and then
// dolphins come to ride the bow wave of a ship under way.
class SeaLifeView {
public:
    void update(const WorldGenerator& world, const SeaSurface* sea, std::span<const BoatState> boats, glm::vec3 camera, double time, float dt, float night);
    void clear();

    std::span<const PropInstance> instances(PropKind kind) const { return static_cast<size_t>(kind) < kWorldKindCount ? std::span<const PropInstance>(m_instances[static_cast<size_t>(kind)]) : std::span<const PropInstance>{}; }
    struct Splash { // rings and foam on the water
        glm::vec2 position{0.0f};
        double time = 0.0;
        float strength = 0.0f;
    };
    const std::vector<Splash>& splashes() const { return m_splashes; } // since the last update
    const std::vector<glm::vec4>& spouts() const { return m_spouts; } // breath and spray, the nearest first (frame.glsl)
    enum class Deed : uint8_t { Blow, Breach, Leap };
    struct Heard {
        Deed deed = Deed::Blow;
        glm::vec3 position{0.0f};
        float size = 1.0f; // 1 = a humpback
    };
    const std::vector<Heard>& heard() const { return m_heard; } // since the last update
    struct Singer {
        SeaCreature kind = SeaCreature::Humpback;
        glm::vec3 position{0.0f};
    };
    const std::vector<Singer>& singers() const { return m_singers; } // one of each group

private:
    void add(PropKind kind, glm::vec3 position, glm::vec3 forward, float roll, float scale, glm::vec4 params);
    void show(SeaCreature kind, SwimPose pose, uint32_t seed, std::span<const BoatState> boats, const SeaSurface* sea, double time, float dt);
    void escort(const WorldGenerator& world, const BoatState& boat, const SeaSurface* sea, double time, float dt, float night);

    std::array<std::vector<PropInstance>, kWorldKindCount> m_instances;
    std::vector<Splash> m_splashes;
    std::vector<glm::vec4> m_spouts;
    std::vector<Heard> m_heard;
    std::vector<Singer> m_singers;
    std::map<uint16_t, float> m_company; // of a ship: 0 = nobody there, 1 = they ride her bow wave
    std::vector<Pod> m_pods; // scratch
};

} // namespace ocean
