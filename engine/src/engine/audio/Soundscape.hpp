#pragma once

#include "engine/audio/SoundScene.hpp"

#include <memory>
#include <vector>

namespace ocean {

// Listens to the game: looks at the state of the sea, the weather, ships,
// people and animals every frame and plays what belongs to it. Each layer
// (layers/) looks after one subject.
class Soundscape : NonMovable {
public:
    explicit Soundscape(Mixer& mixer);
    ~Soundscape();

    void update(SoundScene scene);
    void configure(const MixerSettings& settings) { m_settings = settings; }
    void reset(); // another world: forget everything
    Stage& stage() { return m_stage; }

private:
    void survey(SoundScene& scene);

    Mixer& m_mixer;
    Stage m_stage;
    MixerSettings m_settings;
    Acoustics m_acoustics;
    std::vector<std::unique_ptr<SoundLayer>> m_layers;
    // The land around the listener, looked at one direction per frame
    static constexpr size_t kDirections = 16;
    struct Sight {
        float shore = 1000.0f, land = 0.0f, trees = 0.0f, hill = 0.0f;
    };
    std::array<Sight, kDirections> m_sights;
    size_t m_next = 0;
    float m_shore = 1000.0f, m_land = 0.0f, m_trees = 0.0f, m_hills = 0.0f;
    bool m_fresh = true;
};

// layers/
std::unique_ptr<SoundLayer> makeSeaLayer();
std::unique_ptr<SoundLayer> makeWeatherLayer();
std::unique_ptr<SoundLayer> makeShipLayer();
std::unique_ptr<SoundLayer> makeShotLayer();
std::unique_ptr<SoundLayer> makePeopleLayer();
std::unique_ptr<SoundLayer> makeUseLayer();
std::unique_ptr<SoundLayer> makeFishingLayer();
std::unique_ptr<SoundLayer> makeBeeLayer();
std::unique_ptr<SoundLayer> makeItemLayer();
std::unique_ptr<SoundLayer> makeWildlifeLayer();
std::unique_ptr<SoundLayer> makeVillageLayer();
std::unique_ptr<SoundLayer> makeVolcanoLayer();
std::unique_ptr<SoundLayer> makeAnimalLayer();
std::unique_ptr<SoundLayer> makeMusicLayer();

} // namespace ocean
