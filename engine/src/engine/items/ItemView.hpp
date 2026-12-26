#pragma once

#include "engine/items/Adventure.hpp"
#include "engine/world/Props.hpp"

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <map>
#include <span>
#include <vector>

namespace ocean {

class WorldGenerator;

// Turns items, holes, what people have in their hands, and the people of the
// village into mesh instances.
class ItemView {
public:
    struct Person {
        uint8_t id = 0;
        PlayerState state;
        bool throughTheirEyes = false; // the camera is their head
    };
    struct Eye {
        glm::vec3 position{0.0f}, forward{0.0f, 0.0f, 1.0f}, up{0.0f, 1.0f, 0.0f};
    };
    void update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    void clear();
    std::span<const PropInstance> instances(PropKind kind) const { return m_instances[static_cast<size_t>(kind)]; }

private:
    void add(PropKind kind, glm::vec3 position, const glm::quat& rotation, glm::vec4 params = {0.5f, 0.0f, 1.0f, 0.0f}, float scale = 1.0f);
    void inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const Eye& eye, float dt);

    std::array<std::vector<PropInstance>, kPropKindCount> m_instances;
    std::map<uint8_t, float> m_dig;  // how far into a stroke somebody is, 0..1
    std::map<uint32_t, float> m_turned; // which way townspeople face
};

} // namespace ocean
