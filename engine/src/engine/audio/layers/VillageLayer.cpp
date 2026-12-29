#include "engine/audio/Soundscape.hpp"

#include "engine/world/HouseType.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

// Villages: the fires that burn in and between the houses, the cats in front of them, and the music of a festival.
namespace ocean {
namespace {

class VillageLayer final : public SoundLayer {
public:
    void reset() override {
        m_sources.clear();
        m_island = kNone;
        m_music = Loop{Sound::Gramophone};
    }

    void update(const SoundScene& scene, Stage& stage) override {
        const auto island = scene.world.nearestIsland({scene.ear.position.x, scene.ear.position.z}, 120.0f);
        if (const uint64_t id = island ? island->id() : kNone; id != m_island) {
            for (Source& s : m_sources) stage.stop(s.loop);
            m_sources.clear();
            m_island = kNone;
            if (const auto layout = island ? scene.colliders.layoutIfReady(*island) : nullptr) {
                collect(*layout);
                m_island = id;
            }
        }
        for (Source& s : m_sources) stage.source(s.loop, s.position, s.gain, s.pitch);
        if (scene.music) stage.source(m_music, *scene.music + glm::vec3(0.0f, 1.0f, 0.0f), 1.6f);
        else stage.stop(m_music);
    }

private:
    static constexpr uint64_t kNone = ~uint64_t{0};
    struct Source {
        Loop loop;
        glm::vec3 position;
        float gain, pitch;
    };
    void add(Sound id, glm::vec3 position, float gain, float pitch) {
        const auto n = static_cast<int>(m_sources.size());
        m_sources.push_back({Loop{id, 0, 0.0f, n}, position, gain, pitch * (0.94f + 0.03f * static_cast<float>(n % 5))}); // no two alike
    }
    void collect(const IslandLayout& layout) {
        for (const PlacedProp& prop : layout.props) {
            const glm::vec3 at{prop.instance.positionScale};
            if (prop.kind == PropKind::Campfire) add(Sound::Fire, at + glm::vec3(0.0f, 0.4f, 0.0f), 1.0f, 0.95f);
            if (prop.kind == PropKind::Torch) add(Sound::Fire, at + glm::vec3(0.0f, 1.7f, 0.0f), 0.28f, 1.2f);
            if (prop.kind == PropKind::HotSpring) add(Sound::LavaBubble, at + glm::vec3(0.0f, 0.4f, 0.0f), 0.30f, 1.9f);
            const HouseType* house = houseType(prop.kind);
            if (!house) continue;
            const glm::quat turn{prop.instance.rotation.w, prop.instance.rotation.x, prop.instance.rotation.y, prop.instance.rotation.z};
            for (const Furnishing& f : house->furniture) {
                const glm::vec3 p = at + turn * (f.at + glm::vec3(0.0f, 0.4f, 0.0f));
                if (f.kind == Furniture::Hearth) add(Sound::Fire, p, 0.8f, 1.0f);
                if (f.kind == Furniture::Stove) add(Sound::Fire, p, 0.35f, 1.12f);
                if (f.kind == Furniture::Cat) add(Sound::CatPurr, p, 1.0f, 1.0f);
            }
        }
    }

    std::vector<Source> m_sources;
    uint64_t m_island = kNone;
    Loop m_music{Sound::Gramophone};
};

} // namespace

std::unique_ptr<SoundLayer> makeVillageLayer() { return std::make_unique<VillageLayer>(); }

} // namespace ocean
