#pragma once

#include "engine/items/AnimalVoice.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/boats/Boat.hpp"
#include "engine/core/Hash.hpp"
#include "engine/player/Player.hpp"
#include "engine/render/HullWater.hpp"
#include "engine/weather/Weather.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ocean {

struct ItemState;
struct Shot;
struct FittedBoat;
class Fauna;
class SeaLifeView;
class SeaSurface;
class WorldColliders;
class WorldGenerator;

struct Listener {
    glm::vec3 position{0.0f}, forward{0.0f, 0.0f, 1.0f};
};

struct FishingLine;
struct Swarm;
struct SoundPerson {
    uint8_t id = 0;
    PlayerState state;
    bool self = false;
    bool dances = false;
    bool hits = false; // something to fell or to break is in reach of their axe or pickaxe
    int instrument = -1; // that they play: index into instruments() (items/Music.hpp)
    uint8_t tune = 0;
    double since = 0.0;
};

// What there is to hear about, this frame. Everything is read off the state the
// game shows anyway, so nothing about sound goes over the network.
struct SoundScene {
    Listener ear;
    double time = 0.0; // sea clock
    float dt = 0.0f;
    const WorldGenerator& world;
    const SeaSurface& sea;
    const WorldColliders& colliders;
    std::span<const BoatState> boats;
    std::span<const HullWater> hulls;
    std::span<const SoundPerson> people;
    std::span<const ItemState> items;
    std::span<const FittedBoat> ships; // the furniture aboard
    std::span<const Shot> shots{};
    std::span<const FishingLine> lines = {};
    std::span<const Swarm> swarms = {}; // of angry bees
    std::optional<glm::vec3> hive;      // the nearest one with bees about
    const Fauna* fauna = nullptr;
    const SeaLifeView* seaLife = nullptr;
    WeatherAmounts weather{0.0f};
    float windSpeed = 7.5f;
    glm::vec2 windDirection{1.0f, 0.0f};
    Lightning lightning;
    float night = 0.0f; // 0..1
    std::span<const NearAnimal> animals = {}; // in their pens, and pets
    std::optional<glm::vec3> music; // the gramophone of a festival nearby

    // --- Worked out by the Soundscape, for the layers to share
    float gust = 0.5f;     // the wind now, 0..1: everything that moves in it goes along
    float roughness = 0.0f; // of the sea, 0..1
    float ground = 0.0f;   // height of the land (or sea bed) at the listener
    float shore = 1000.0f; // metres to the nearest coast, about
    float trees = 0.0f, land = 0.0f; // of the surroundings, 0..1
    bool tropical = false;
    bool frozen = false; // snow lies on the island nearby
    bool submerged = false; // the listener
};

// An enclosed space: sounds from another one come through the walls.
struct Space {
    uint32_t id = 0;    // 0 = outdoors
    float walls = 0.0f; // how well it is closed off, 0..1
};
Space spaceAt(glm::vec3 p, const SoundScene& scene);

// A continuous sound a layer keeps going, louder and softer.
struct Loop {
    Sound id;
    VoiceId voice = 0;
    float quiet = 0.0f; // seconds
    int variant = 0;
    float from = -1.0f; // seconds into it, where it begins; < 0: anywhere
};

// What layers play on. Takes care of distance, direction, walls, and of picking
// a different take every time.
class Stage {
public:
    explicit Stage(Mixer& mixer) : m_mixer(mixer) {}

    void begin(const SoundScene& scene);
    void end();

    // Once. boat: the position is in that boat's space and moves along with it. delay in seconds.
    // May be called at any time; between updates it is heard with the next one.
    void play(Sound id, glm::vec3 position, float gain = 1.0f, float pitch = 1.0f, uint16_t boat = 0, float delay = 0.0f);
    // All around the listener, outdoors; balance -1..1 leans it to one side. Call every frame.
    void ambience(Loop& loop, float gain, float pitch = 1.0f, float balance = 0.0f, bool indoors = false);
    // From a place. Call every frame.
    void source(Loop& loop, glm::vec3 position, float gain, float pitch = 1.0f);
    void stop(Loop& loop);
    void clear();

    Rng& rng() { return m_rng; }
    bool chance(float perSecond) { return m_rng.uniform() < perSecond * m_scene->dt; } // did it happen this frame?
    float distance(glm::vec3 p) const;
    const Space& around() const { return m_space; } // the listener
    float inside() const { return m_inside; }       // 0..1, smoothly
    size_t playing() const { return m_playing.size(); }
    uint32_t plays(Sound id) const { return m_plays[static_cast<size_t>(id)]; } // how often so far, not counting loops

private:
    struct Playing {
        VoiceId voice;
        const SoundDef* def;
        glm::vec3 position;
        float gain, pitch, left; // seconds
        uint16_t boat;
        Space space;
    };
    struct Later {
        float delay;
        Sound id;
        glm::vec3 position;
        float gain, pitch;
        uint16_t boat;
    };
    bool place(const SoundDef& def, glm::vec3 world, Space space, float gain, float pitch, VoiceState& out) const; // false: too far to hear
    void muffle(VoiceState& state, float walls) const;
    int pick(Sound id);

    Mixer& m_mixer;
    const SoundScene* m_scene = nullptr;
    std::vector<Playing> m_playing;
    std::vector<Later> m_later;
    std::array<int, kSoundCount> m_last{};
    std::array<uint32_t, kSoundCount> m_plays{};
    Space m_space;
    float m_inside = 0.0f;
    glm::vec3 m_right{1.0f, 0.0f, 0.0f}, m_up{0.0f, 1.0f, 0.0f}, m_ahead{0.0f, 0.0f, 1.0f};
    Rng m_rng{0x50047u};
};

// One part of the soundscape. To add another: derive from this (layers/) and
// list it in Soundscape's constructor.
class SoundLayer {
public:
    virtual ~SoundLayer() = default;
    virtual void update(const SoundScene& scene, Stage& stage) = 0;
    virtual void reset() {} // another world
};

} // namespace ocean
