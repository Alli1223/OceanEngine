#pragma once

#include "engine/items/Adventure.hpp"
#include "engine/world/Props.hpp"

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <optional>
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
        bool placing = false;          // what they carry is shown where it would go
    };
    struct Eye {
        glm::vec3 position{0.0f}, forward{0.0f, 0.0f, 1.0f}, up{0.0f, 1.0f, 0.0f};
    };
    void update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    void clear();
    // The people of the village, and their hens. After update().
    void villagers(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    // Things in their place aboard. held: what the player at this camera carries and where it would go.
    struct Preview {
        const ItemType* type = nullptr;
        uint16_t boat = 0;
        Placement where;
    };
    void furnish(std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye, const std::optional<Preview>& held);
    // The crew's chart on the tables that have one. After furnish().
    void chart(const SeaChart& chart, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const WorldGenerator& world, const Eye& eye);
    void show(uint8_t type, const Eye& eye, double time); // turning in front of the camera, as in a shop
    const std::vector<PointLight>& lights() const { return m_lights; }
    size_t shadowCasters(PropKind kind) const { return m_casters[static_cast<size_t>(kind)]; }
    std::span<const PropInstance> instances(PropKind kind) const { return m_instances[static_cast<size_t>(kind)]; }

private:
    void add(PropKind kind, glm::vec3 position, const glm::quat& rotation, glm::vec4 params = {0.5f, 0.0f, 1.0f, 0.0f}, float scale = 1.0f);
    void inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const Eye& eye, double time, float dt);

    std::array<std::vector<PropInstance>, kPropKindCount> m_instances;
    std::array<size_t, kPropKindCount> m_casters{}; // the first so many of each kind stand in the open
    std::vector<PointLight> m_lights;
    void shine(const ItemType& type, glm::vec3 position, const glm::quat& rotation, bool indoors, float seed);
    struct Splash { // out of a bucket
        glm::vec3 from, velocity;
        double when;
    };
    std::vector<Splash> m_splashes;
    std::map<uint8_t, bool> m_buckets; // were they full?
    std::map<uint8_t, float> m_swing;  // seconds since a bucket was filled or emptied
    std::map<uint8_t, float> m_dig;  // how far into a stroke somebody is, 0..1
    std::map<uint64_t, std::vector<float>> m_coasts; // islands as they lie on the chart
    const WorldGenerator* m_coastsOf = nullptr;
    std::map<uint32_t, float> m_turned; // which way townspeople face, and by how much villagers have turned towards somebody
};

} // namespace ocean
