#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/boats/RopeView.hpp"
#include "engine/render/HullWater.hpp"
#include "engine/world/Props.hpp"

#include <array>
#include <deque>
#include <map>
#include <span>
#include <vector>

namespace ocean {

class SeaSurface;

// Turns the state of boats into things to draw: mesh instances for
// every moving part, lanterns, and what the hulls do to the water.
class BoatView {
public:
    void update(std::span<const BoatState> boats, double time, float dt, glm::vec2 windDirection,
                const SeaSurface* sea, glm::vec3 eye);
    void setYard(const Shipyard& yard) { m_yard = yard; } // how the crew's own ships and boats look
    void setCourse(std::optional<glm::vec2> mark) { m_course = mark; } // what the pointers on the compasses show

    std::span<const PropInstance> instances(PropKind kind) const { return static_cast<size_t>(kind) < kWorldKindCount ? std::span<const PropInstance>(m_instances[static_cast<size_t>(kind)]) : std::span<const PropInstance>{}; }
    const std::vector<PointLight>& lights() const { return m_lights; }
    std::span<const HullWater> hulls() const { return m_hulls; }

private:
    std::optional<glm::vec2> m_course;
    Shipyard m_yard;
    struct Wake {
        struct Point {
            glm::vec2 position;
            double time;
            float strength;
        };
        std::deque<Point> points; // newest first
    };
    // How the water at one boat has been disturbed lately.
    struct Contact {
        static constexpr size_t kPlaces = 8; // along the hull, stern to bow
        std::array<float, kPlaces> depth{}, piled{};
        double time = -1.0;
        struct Slam {
            glm::vec3 position{0.0f};
            glm::vec2 heading{0.0f, 1.0f};
            float strength = 0.0f, speed = 0.0f;
            double time = -100.0;
        };
        std::array<Slam, kHullSlams> slams;
        size_t next = 0;
    };
    void addBoat(const BoatState& boat, glm::vec2 windDirection);
    void swingBooms(const BoatState& boat, glm::vec2 windDirection, float dt);
    void addDamage(const BoatState& boat, double time, float dt); // DamageView.cpp
    void addJet(glm::vec3 from, glm::vec3 velocity, float width, float life, size_t drops, double time, float floor);
    void addRopes(std::span<const BoatState> boats);
    void addFalls(std::span<const BoatState> boats, float dt);
    void addWater(const BoatState& boat, double time);
    void disturb(const BoatState& boat, double time, const SeaSurface& sea, HullWater& hull);
    void add(PropKind kind, glm::vec3 position, const glm::quat& rotation, glm::vec4 params, float scale = 1.0f);

    std::array<std::vector<PropInstance>, kWorldKindCount> m_instances;
    std::vector<PointLight> m_lights;
    std::vector<HullWater> m_hulls;
    RopeView m_ropes;
    struct Bell {
        uint8_t strokes = 0;
        float angle = 0.0f, speed = 0.0f;
    };
    std::map<uint16_t, Bell> m_bells;
    std::map<uint16_t, std::array<float, kMaxSails>> m_booms; // radians from dead aft, positive = to port
    std::map<std::pair<uint16_t, size_t>, float> m_oars;   // boat and rower: 0 = laid in the boat, 1 = in the rowlocks
    std::map<std::pair<uint16_t, size_t>, float> m_davits; // ship and pair: how far they are swung out, radians
    std::map<uint16_t, Wake> m_wakes;
    std::map<uint16_t, Contact> m_contacts;
    std::map<uint16_t, std::pair<float, float>> m_pumps; // where the handle was, how much comes out
};

} // namespace ocean
