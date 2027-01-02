#pragma once

#include "engine/fishing/FishingView.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/items/AnimalVoice.hpp"
#include "engine/items/OwnArms.hpp"
#include "engine/items/PeopleView.hpp"
#include "engine/world/Props.hpp"
#include "engine/world/Volcano.hpp"
#include "engine/world/WorldEdits.hpp"

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <optional>
#include <map>
#include <span>
#include <vector>

namespace ocean {

struct Buildable;
struct Homestead;
struct CrewBook;
struct Hand;
struct PlayerSnapshot;
class WorldGenerator;
struct Island;
struct IslandLayout;
struct Site;

// Turns items, holes, people and what they have in their hands into things to draw.
class ItemView {
public:
    struct Person {
        uint8_t id = 0;
        PlayerState state;
        Appearance look;
        bool throughTheirEyes = false; // the camera is their head
        bool placing = false;          // what they carry is shown where it would go
        bool talking = false;
        bool eating = false;
        Motion pose = Motion::None;    // with free hands: what they do meanwhile
        int instrument = -1;           // that they play: index into instruments() (Music.hpp)
        Motion performs = Motion::None; // that, or a gesture
        uint8_t tune = 0;
        double since = 0.0;
        bool still = false;
    };
    struct Eye {
        glm::vec3 position{0.0f}, forward{0.0f, 0.0f, 1.0f}, up{0.0f, 1.0f, 0.0f};
    };
    void update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    void clear();
    // Before update(): what everybody makes of music and gestures. Whoever is not a player and has an instrument plays it
    void concert(std::vector<Person>& people, const AdventureState& adventure, std::span<const BoatState> boats, double time);
    std::span<const MusicAt> music() const { return m_music; }
    // Those who live in the village, and their hens. After update().
    const FishingView& fishing() const { return m_fishing; }
    void villagers(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    // The plank, while one of the hired hands has to walk it. After update().
    void plank(const CrewBook& crew, std::span<const PlayerSnapshot> people, std::span<const BoatState> boats);
    // What the hired hands have brought with them, at their bunks. After update().
    void belongings(const CrewBook& crew, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye);
    // Those who sail the islanders' ships, and the goods they carry aboard and ashore (CrewView.cpp). After update().
    void crews(std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    // What there is to gather around the camera, and the bees (ForageView.cpp). After update().
    std::optional<glm::vec3> hive() const { return m_hive; } // the nearest with bees about
    void forage(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time);
    void wonders(const SimulationWorld& sim, const Eye& eye, double time); // rocks out of a volcano, fish in the ponds (WonderView.cpp). After update().
    // Islands of the crew's own (HomesteadView.cpp): furniture and goods; something that is being planned; trees that
    // fall and chips that fly. After update().
    void homesteads(const SimulationWorld& sim, const Eye& eye, double time);
    void plan(const Buildable& what, const Site& at, bool fits, const WorldGenerator& world, const Island& island, float scale = 1.0f);
    void felling(std::span<const Person> people, const SimulationWorld& sim, const Eye& eye, double time);
    // Things in their place aboard. held: what the player at this camera carries and where it would go.
    struct Preview {
        const ItemType* type = nullptr;
        uint16_t boat = 0;
        Placement where;
        uint16_t worth = 0;
    };
    void furnish(std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye, const std::optional<Preview>& held, const std::array<uint8_t, kRodCount>& rack, const Stores& stores = {});
    // The crew's chart on the tables that have one. After furnish().
    void chart(const SeaChart& chart, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const WorldGenerator& world, const Eye& eye);
    void show(uint8_t type, const Eye& eye, double time); // turning in front of the camera, as in a shop
    std::span<const NearAnimal> animals() const { return m_animals; } // that are to be heard
    const std::vector<PointLight>& lights() const { return m_lights; }
    size_t shadowCasters(PropKind kind) const { return m_casters[static_cast<size_t>(kind)]; }
    PeopleView& people() { return m_people; }
    const OwnArms& ownArms() const { return m_ownArms; } // whose eyes the camera is, if their hands are to be seen
    void display(PropKind kind, float reach, const Eye& eye, double time, float roll = 0.0f); // likewise, anything
    std::span<const PropInstance> instances(PropKind kind) const { return m_instances[static_cast<size_t>(kind)]; }

private:
    void add(PropKind kind, glm::vec3 position, const glm::quat& rotation, glm::vec4 params = {0.5f, 0.0f, 1.0f, 0.0f}, float scale = 1.0f);
    void decorate(const Island& island, const IslandLayout& layout, const VillageLife& life, const WorldGenerator& world, float clock); // the square, for a festival
    void inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt);
    void weapon(const Person& person, const Actor& body, glm::vec3 at, const glm::quat& view, bool own, double time);
    void add(PropKind kind, const Held& at, float scale = 1.0f) { add(kind, at.position, at.rotation, {0.5f, 0.0f, 1.0f, 0.0f}, scale); }

    PeopleView m_people;
    std::vector<LavaBomb> m_bombs; // of this eruption
    uint32_t m_eruption = 0;
    OwnArms m_ownArms;
    glm::vec3 m_ownRight{0.0f}; // where that hand was, in the view: it lets go of a bowstring and comes back with an arrow
    FishingView m_fishing;
    void addFish(const ItemType& type, uint16_t worth, glm::vec3 position, const glm::quat& rotation, float struggle, double time);
    void atUse(const PlayerState& p, const Actor& body, std::span<const BoatState> boats, bool own, double time); // what goes with what they are doing at a piece of furniture
    struct Swinging {
        uint16_t boat;
        glm::vec3 pivot;
        float angle;
    };
    std::vector<Swinging> m_swinging; // hammocks with somebody in them
    std::optional<glm::vec3> m_hive;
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
    std::map<uint8_t, std::pair<bool, float>> m_nets; // is the button down, and seconds since the net was swung
    std::map<uint8_t, float> m_swing;  // seconds since a bucket was filled or emptied
    struct Swish { // where a blade has just been
        double when;
        glm::vec3 guard, tip;
    };
    std::map<uint8_t, std::vector<Swish>> m_swishes;
    std::map<uint8_t, float> m_aimed; // how far a weapon has come up to the eye
    float m_ease = 1.0f;              // of that, in this frame
    bool m_helmets = false; // the crew has diving helmets
    bool m_arrows = false;            // are there any left?
    // Animals and pets (AnimalView.cpp)
    struct Walker {
        double seen = -1e9, loved = -1e9;
        glm::vec3 at{0.0f};
        float yaw = 0.0f, phase = 0.0f, stride = 0.0f, graze = 0.0f, pace = 0.0f, still = 0.0f;
    };
    std::map<uint64_t, Walker> m_beasts;
    std::map<uint16_t, Walker> m_petWalks; // by item
    std::vector<NearAnimal> m_animals;
    uint16_t m_lastLove = 0;
    glm::vec3 m_eye{0.0f};
    void beasts(const Homestead& h, const SimulationWorld& sim, const Eye& eye, double time);
    void pet(const ItemState& item, const Held& at, std::span<const Hunt> hunts, const glm::vec3& eye, double time, float dt);
    void love(const AdventureState& adventure, double time);
    std::vector<MusicAt> m_music;
    std::vector<Gesture> m_gestures;
    struct Lie { // of a tool on the ground
        glm::quat rotation{1, 0, 0, 0};
        glm::vec3 size{0.1f}, middle{0.0f}; // of its mesh
        float half = 0.0f;                  // of its height as it lies
    };
    std::map<PropKind, Lie> m_lies;
    const Lie& lie(const ItemType& type);
    void showGear(const ItemType& type, const Eye& eye, double time);
    void lantern(const Person& person, const Actor& body, glm::vec3 at, const Eye& eye, double time);
    void play(const Person& person, const Actor& body); // draws the instrument in their hands
    void hearts(glm::vec3 from, double since, double time);
    void wagon(const ItemState& item, const Held& at); // its wheels, and what is in it
    struct Rolling {
        glm::vec3 last{0.0f};
        float angle = 0.0f;
    };
    std::map<uint16_t, Rolling> m_wagons;
    std::map<uint8_t, float> m_tipped; // a watering can, 0..1
    std::map<uint8_t, float> m_dig;  // how far into a stroke somebody is, 0..1
    struct Falling {
        Felled tree;
        glm::vec2 away;
        double since;
    };
    std::vector<Falling> m_falling;
    std::shared_ptr<const FelledMap> m_felledSeen;
    const WorldGenerator* m_felledOf = nullptr;
    struct Chip {
        glm::vec3 from, velocity;
        double when;
        float turned;
        bool stone;
    };
    std::vector<Chip> m_chips;
    std::map<uint8_t, float> m_chop; // as m_dig, a frame ago
    struct Errand { // of the porters of a ship at an island of the crew's own
        const IslandLayout* layout = nullptr;
        uint8_t good = 0;
        std::vector<glm::vec3> way; // from the yard to the gangplank
    };
    std::map<uint16_t, Errand> m_errands;
    std::map<uint64_t, std::vector<float>> m_coasts; // islands as they lie on the chart
    const WorldGenerator* m_coastsOf = nullptr;
};

Motion poseOf(const Hand& hand, double time); // of the hired hands, while their hands are free (CrewView.cpp)

} // namespace ocean
