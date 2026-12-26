#include "engine/audio/Soundscape.hpp"

#include "engine/items/Adventure.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <map>

// Things: picked up, set down, dropped in the water, sliding over the deck; digging, and maps being unrolled.
namespace ocean {
namespace {

class ItemLayer final : public SoundLayer {
public:
    void reset() override { m_things.clear(), m_hands.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const ItemState& item : scene.items) {
            const auto [it, fresh] = m_things.try_emplace(item.id);
            Thing& t = it->second;
            const glm::vec3 p = worldPosition(item, scene.boats);
            const bool wet = !item.boat && !item.holder && scene.sea.height({p.x, p.z}) > p.y + 0.03f;
            const float slide = item.holder ? 0.0f : glm::length(glm::vec2(item.velocity.x, item.velocity.z));
            if (!fresh && stage.distance(p) < 70.0f) {
                const float weight = item.spec().treasure ? 1.0f : 0.35f, pitch = (item.spec().treasure ? 1.25f - 0.6f * (item.spec().radius - 0.25f) / 0.11f * 0.5f : 1.9f);
                const glm::vec3 at = item.boat ? item.position : p;
                if (item.holder && !t.before.holder) stage.play(Sound::Bump, at, 0.7f * weight, pitch, item.boat);
                const float hit = item.velocity.y - t.falling;
                if (!item.holder && t.falling < -0.8f && hit > 0.7f && !wet) stage.play(Sound::ChestThud, at, weight * std::clamp(0.25f + 0.16f * -t.falling, 0.3f, 1.1f), pitch, item.boat);
                if (wet && !t.wet && item.velocity.y < -0.8f) stage.play(weight > 0.5f ? Sound::SplashBig : Sound::SplashSmall, p, 0.35f + 0.35f * weight);
            }
            const bool grounded = std::abs(item.velocity.y) < 0.25f && !wet && !item.holder;
            t.sliding += ((grounded ? glm::smoothstep(0.12f, 1.4f, slide) : 0.0f) - t.sliding) * (1.0f - std::exp(-10.0f * scene.dt));
            stage.source(t.scrape, p, 0.45f * t.sliding, 1.7f);
            t.falling = item.holder ? 0.0f : item.velocity.y;
            t.wet = wet;
            t.before = item;
        }
        std::erase_if(m_things, [&](auto& entry) {
            if (std::ranges::any_of(scene.items, [&](const ItemState& i) { return i.id == entry.first; })) return false;
            stage.stop(entry.second.scrape);
            return true;
        });

        for (const SoundPerson& person : scene.people) {
            Hands& h = m_hands[person.id];
            const PlayerState& p = person.state;
            const glm::vec3 at = p.position + glm::vec3(std::sin(p.yaw), 0.4f, std::cos(p.yaw));
            if (p.tool == Tool::Map && h.tool != Tool::Map) stage.play(Sound::Paper, at, 1.0f, 1.0f, p.boat);
            h.tool = p.tool;
            const bool dig = p.acting && p.tool == Tool::Shovel && !p.boat;
            const float before = h.dig;
            h.dig = dig ? h.dig + scene.dt / kDigSeconds : 0.0f;
            if (dig && before < 0.36f && h.dig >= 0.36f) stage.play(Sound::Dig, at);
            if (h.dig >= 1.0f) h.dig -= 1.0f;
        }
    }

private:
    struct Thing {
        ItemState before;
        Loop scrape{Sound::HullScrape};
        float falling = 0.0f, sliding = 0.0f;
        bool wet = false;
    };
    struct Hands {
        Tool tool = Tool::Hands;
        float dig = 0.0f;
    };
    std::map<uint16_t, Thing> m_things;
    std::map<uint8_t, Hands> m_hands;
};

} // namespace

std::unique_ptr<SoundLayer> makeItemLayer() { return std::make_unique<ItemLayer>(); }

} // namespace ocean
