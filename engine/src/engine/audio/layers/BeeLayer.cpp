#include "engine/audio/Soundscape.hpp"

#include "engine/foraging/Foraging.hpp"

#include <algorithm>
#include <map>

// Bees: about their hives, and after whoever has robbed them.
namespace ocean {
namespace {

class BeeLayer final : public SoundLayer {
public:
    void reset() override { m_angry.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        if (scene.hive) stage.source(m_calm, *scene.hive, 0.8f);
        else stage.stop(m_calm);
        for (const SoundPerson& person : scene.people) {
            if (std::ranges::find(scene.swarms, person.id, &Swarm::player) == scene.swarms.end()) continue;
            stage.source(m_angry.try_emplace(person.id, Loop{Sound::Bees}).first->second, worldPose(person.state, scene.boats).position + glm::vec3(0.0f, 1.5f, 0.0f), 2.2f, 1.28f);
        }
        std::erase_if(m_angry, [&](auto& entry) {
            const bool gone = std::ranges::find(scene.swarms, entry.first, &Swarm::player) == scene.swarms.end() || std::ranges::find(scene.people, entry.first, &SoundPerson::id) == scene.people.end();
            if (gone) stage.stop(entry.second);
            return gone;
        });
    }

private:
    Loop m_calm{Sound::Bees};
    std::map<uint8_t, Loop> m_angry;
};

} // namespace

std::unique_ptr<SoundLayer> makeBeeLayer() { return std::make_unique<BeeLayer>(); }

} // namespace ocean
