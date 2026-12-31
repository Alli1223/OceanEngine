#include "engine/audio/Soundscape.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

// Things: picked up, set down, dropped in the water, sliding over the deck; digging, and maps being unrolled.
namespace ocean {
namespace {

class ItemLayer final : public SoundLayer {
public:
    void reset() override { m_things.clear(), m_hands.clear(), m_placed.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const ItemState& item : scene.items) {
            const auto [it, fresh] = m_things.try_emplace(item.id);
            Thing& t = it->second;
            const glm::vec3 p = worldPosition(item, scene.boats);
            const bool wet = !item.boat && !item.holder && scene.sea.height({p.x, p.z}) > p.y + 0.03f;
            const bool wagon = item.spec().wagon;
            const float slide = item.holder && !wagon ? 0.0f : glm::length(glm::vec2(item.velocity.x, item.velocity.z));
            if (!fresh && stage.distance(p) < 70.0f) {
                const float weight = item.spec().treasure ? 1.0f : 0.35f, pitch = (item.spec().treasure ? 1.25f - 0.6f * (item.spec().radius - 0.25f) / 0.11f * 0.5f : 1.9f);
                const glm::vec3 at = item.boat ? item.position : p;
                if (item.holder && !t.before.holder) stage.play(Sound::Bump, at, 0.7f * weight, pitch, item.boat);
                const float hit = item.velocity.y - t.falling;
                if (!item.holder && t.falling < -0.8f && hit > 0.7f && !wet) stage.play(Sound::ChestThud, at, weight * std::clamp(0.25f + 0.16f * -t.falling, 0.3f, 1.1f), pitch, item.boat);
                if (item.load.size() != t.before.load.size()) stage.play(Sound::ChestThud, at, 0.45f, item.load.size() > t.before.load.size() ? 1.5f : 1.8f, item.boat);
                if (wet && !t.wet && item.velocity.y < -0.8f) stage.play(weight > 0.5f ? Sound::SplashBig : Sound::SplashSmall, p, 0.35f + 0.35f * weight);
            }
            const bool grounded = std::abs(item.velocity.y) < 0.25f && !wet && (!item.holder || wagon);
            t.sliding += ((grounded ? glm::smoothstep(0.12f, 1.4f, slide) : 0.0f) - t.sliding) * (1.0f - std::exp(-10.0f * scene.dt));
            stage.source(t.scrape, p, (wagon ? 0.16f : 0.45f) * t.sliding, wagon ? 2.3f : 1.7f);
            if (wagon && t.sliding > 0.5f && stage.distance(p) < 25.0f && stage.chance(0.5f)) stage.play(Sound::WheelCreak, item.boat ? item.position : p, 0.25f, 1.6f, item.boat);
            t.falling = item.holder ? 0.0f : item.velocity.y;
            t.wet = wet;
            t.before = item;
            if (item.spec().mesh == PropKind::HenCrate && stage.distance(p) < 25.0f && stage.chance(item.holder || slide > 0.3f || !grounded ? 0.7f : 0.14f)) stage.play(Sound::Cluck, item.boat ? item.position : p, 1.0f, 1.0f, item.boat);
        }
        std::erase_if(m_things, [&](auto& entry) {
            if (std::ranges::any_of(scene.items, [&](const ItemState& i) { return i.id == entry.first; })) return false;
            stage.stop(entry.second.scrape);
            return true;
        });

        for (const FittedBoat& ship : scene.ships) { // put in their place, or taken from it
            for (const Fitting& f : ship.fittings)
                if (f.spec().mesh == PropKind::HenCrate)
                    if (const BoatState* boat = findBoat(scene.boats, ship.boat); boat && stage.distance(boat->toWorld(f.position)) < 25.0f && stage.chance(0.14f)) stage.play(Sound::Cluck, f.position, 1.0f, 1.0f, ship.boat);
            auto& [revision, ids] = m_placed[ship.boat];
            if (revision == ship.revision) continue;
            const BoatState* boat = findBoat(scene.boats, ship.boat);
            std::set<uint16_t> now;
            for (const Fitting& f : ship.fittings) {
                now.insert(f.id);
                if (revision == 0 || ids.contains(f.id) || !boat || stage.distance(boat->toWorld(f.position)) > 30.0f) continue;
                const glm::vec3 size = f.spec().extent();
                const float bulk = std::clamp(4.0f * size.x * size.z * std::max(size.y, 0.1f), 0.0f, 1.0f);
                stage.play(size.y < 0.05f ? Sound::Paper : Sound::ChestThud, f.position, 0.35f + 0.55f * bulk, 1.7f - 0.9f * bulk, ship.boat);
            }
            revision = ship.revision;
            ids = std::move(now);
        }

        for (const SoundPerson& person : scene.people) {
            Hands& h = m_hands[person.id];
            const PlayerState& p = person.state;
            const glm::vec3 at = p.position + glm::vec3(std::sin(p.yaw), 0.4f, std::cos(p.yaw));
            if (p.tool == Tool::Map && h.tool != Tool::Map) stage.play(Sound::Paper, at, 1.0f, 1.0f, p.boat);
            h.tool = p.tool;
            h.net -= scene.dt;
            if (const bool down = p.acting && p.tool == Tool::Net; std::exchange(h.netDown, down) != down && down && h.net <= 0.0f) stage.play(Sound::RodSwish, at + glm::vec3(0.0f, 0.8f, 0.0f), 0.8f, 0.82f), h.net = kNetSeconds;
            if (p.bucketFull != h.bucket) stage.play(p.bucketFull ? Sound::SplashSmall : Sound::SplashBig, at, p.bucketFull ? 0.8f : 0.35f, p.bucketFull ? 1.1f : 1.5f, p.boat);
            h.bucket = p.bucketFull;
            const BoatState* ship = p.boat ? findBoat(scene.boats, p.boat) : nullptr;
            const bool nailing = p.acting && p.tool == Tool::Hammer && ship && leakInReach(p, *ship) >= 0;
            const float raised = h.nail;
            h.nail = nailing ? h.nail + scene.dt / kNailSeconds : 0.0f;
            if (nailing && raised < 0.96f && h.nail >= 0.96f) stage.play(Sound::NailBlow, at + glm::vec3(0.0f, 0.5f, 0.0f), 1.0f, 1.0f, p.boat);
            if (h.nail >= 1.0f) h.nail -= 1.0f;
            const bool dig = p.acting && p.tool == Tool::Shovel && !p.boat;
            const float before = h.dig;
            h.dig = dig ? h.dig + scene.dt / kDigSeconds : 0.0f;
            if (dig && before < 0.36f && h.dig >= 0.36f) stage.play(Sound::Dig, at);
            if (h.dig >= 1.0f) h.dig -= 1.0f;
            const bool chop = p.acting && chops(p.tool) && !p.boat && !p.carrying;
            const float raisedAxe = h.chop;
            h.chop = chop ? h.chop + scene.dt : 0.0f;
            if (chop && raisedAxe < 0.6f * kChopLands && h.chop >= 0.6f * kChopLands) stage.play(Sound::BladeSwing, at + glm::vec3(0.0f, 0.9f, 0.0f), 0.35f, 0.75f);
            if (chop && raisedAxe < kChopLands && h.chop >= kChopLands && person.hits) {
                if (p.tool == Tool::Axe) stage.play(Sound::NailBlow, at + glm::vec3(0.0f, 0.5f, 0.0f), 1.0f, 0.52f), stage.play(Sound::ChestThud, at, 0.5f, 1.5f);
                else stage.play(Sound::CapstanClank, at + glm::vec3(0.0f, 0.3f, 0.0f), 0.9f, 1.7f), stage.play(Sound::StepStone, at, 0.8f, 0.7f);
            }
            if (h.chop >= kChopSeconds) h.chop -= kChopSeconds;
            const bool pours = p.acting && p.tool == Tool::WateringCan && p.canful && !p.carrying && !p.boat;
            if (p.canful > h.canful) stage.play(Sound::SplashSmall, at, 0.8f, 0.9f), stage.play(Sound::Plop, at, 0.6f, 0.8f); // filled
            h.canful = p.canful;
            h.pour = pours ? h.pour - scene.dt : 0.12f;
            if (pours && h.pour <= 0.0f) stage.play(Sound::StepWater, at, 0.35f, stage.chance(0.5f) ? 1.7f : 1.95f), h.pour = 0.16f;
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
        float dig = 0.0f, nail = 0.0f, chop = 0.0f;
        bool bucket = false, netDown = false;
        float net = 0.0f, pour = 0.0f;
        uint8_t canful = 0;
    };
    std::map<uint16_t, Thing> m_things;
    std::map<uint16_t, std::pair<uint32_t, std::set<uint16_t>>> m_placed; // by boat: revision and what stood there
    std::map<uint8_t, Hands> m_hands;
};

} // namespace

std::unique_ptr<SoundLayer> makeItemLayer() { return std::make_unique<ItemLayer>(); }

} // namespace ocean
