#pragma once

#include "engine/fishing/Fishing.hpp"
#include "engine/world/Props.hpp"

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <functional>
#include <map>
#include <span>
#include <vector>

// Draws what Fishing works out: rods that bend, the line (a chain of points that swings, sags, floats and
// pulls tight), bobbers, and the fish in the water. Every client does this for itself.
namespace ocean {

class FishingView {
public:
    using Add = std::function<void(PropKind, glm::vec3, const glm::quat&, glm::vec4 params, float scale)>;
    struct Angler {
        uint8_t id = 0;
        RodKind rod = RodKind::Stick;
        BobberKind bobber = BobberKind::Cork;
        glm::vec3 grip{0.0f};                       // in the world
        glm::quat facing{1.0f, 0.0f, 0.0f, 0.0f};   // of the body, or of the eyes: the rod points up and away from there
        float scale = 1.0f, charge = 0.0f;
        bool reeling = false;
        const FishingLine* line = nullptr; // if it is out
    };
    struct Glow {
        glm::vec3 at;
        BobberKind kind;
    };
    void begin(); // of a frame
    void rod(const Angler& who, const SimulationWorld& sim, glm::vec3 eye, float dt, const Add& add);
    // Fish near the eye, all but those with somebody's hook in their mouth or on their mind; and the splashes.
    void water(std::span<const FishingLine> lines, std::span<const uint32_t> strays, const SimulationWorld& sim, glm::vec3 eye, double time, float dt, const Add& add);
    void end() { std::erase_if(m_poles, [](const auto& p) { return !p.second.seen; }); }
    void clear() { m_poles.clear(), m_hooked.clear(), m_drops.clear(), m_shoals.clear(); }
    float sinceCast(uint8_t id) const; // seconds
    const std::vector<Glow>& glows() const { return m_glows; }

    std::span<const Swimmer> swimmers() const { return m_swimmers; } // those near the eye
private:
    static constexpr size_t kPoints = 24;
    struct Pole {
        float lift = 0.6f, speed = 0.0f; // elevation, and how fast it changes
        float bend = 0.05f, bendSpeed = 0.0f, side = 0.0f;
        float sinceCast = 9.0f, out = 0.5f; // of the line
        bool cast = false, fresh = true, seen = false;
        std::array<glm::vec3, kPoints> at{}, before{};
        glm::vec3 bobber{0.0f};
        LinePhase phase = LinePhase::Flight;
    };
    struct Hooked { // or on its way to be
        glm::vec3 last{0.0f};
        glm::vec3 way{0.0f, 0.0f, 1.0f};
        float beat = 0.0f, spray = 0.0f;
        bool wet = true, seen = false;
    };
    struct Drop {
        glm::vec3 at, velocity;
        float age, life, size;
    };
    void splash(glm::vec3 at, float size, int count);

    std::map<uint8_t, Pole> m_poles;
    std::map<uint8_t, Hooked> m_hooked;
    std::vector<Drop> m_drops;
    std::vector<Glow> m_glows;
    Shoals m_shoals;
    std::vector<Swimmer> m_swimmers;
    Rng m_rng{0xb0bbe5u};
};

} // namespace ocean
