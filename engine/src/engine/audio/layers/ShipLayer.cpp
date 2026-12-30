#include "engine/audio/Soundscape.hpp"

#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/boats/Tender.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

// Ships: water along the hull, timbers that work in the waves, sails, gear, and
// what she runs into.
namespace ocean {
namespace {

class ShipLayer final : public SoundLayer {
public:
    void reset() override { m_ships.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const BoatState& boat : scene.boats) {
            if (stage.distance(boat.position) > 260.0f) {
                if (const auto it = m_ships.find(boat.id); it != m_ships.end()) silence(it->second, stage), m_ships.erase(it);
                continue;
            }
            const auto [it, fresh] = m_ships.try_emplace(boat.id);
            Ship& ship = it->second;
            if (fresh || ship.before.type != boat.type || glm::length(ship.before.position - boat.position) > 15.0f) ship.before = boat; // new, or put somewhere else
            sound(scene, stage, boat, ship);
            ship.before = boat;
        }
        std::erase_if(m_ships, [&](auto& entry) {
            if (findBoat(scene.boats, entry.first)) return false;
            silence(entry.second, stage);
            return true;
        });
        slams(scene, stage);
    }

private:
    struct Ship {
        BoatState before;
        Loop wash{Sound::HullWash}, halyard{Sound::Halyard}, chain{Sound::ChainRun}, scrape{Sound::HullScrape}, stove{Sound::Fire, 0, 0.0f, 1}, gush{Sound::LeakGush};
        float hoisting = 0.0f, paying = 0.0f, sliding = 0.0f; // 0..1, smoothed
        float wheel = 0.0f, cable = 0.0f, yard = 0.0f;         // moved since the last creak or clank
        std::array<bool, kMaxSails> drawing{}; // which sails are set just right
        float stress = 0.0f;
        bool touching = false;
        float sinceCrash = 10.0f;
        size_t probe = 0;
        glm::vec3 contact{0.0f};
    };
    static void silence(Ship& s, Stage& stage) {
        for (Loop* l : {&s.wash, &s.halyard, &s.chain, &s.scrape, &s.stove, &s.gush}) stage.stop(*l);
    }

    void sound(const SoundScene& scene, Stage& stage, const BoatState& boat, Ship& ship) {
        const BoatType& type = boat.spec();
        const BoatModel& model = boatModel(boat.type);
        const BoatState& old = ship.before;
        const float dt = std::max(scene.dt, 1e-4f), size = std::clamp(model.halfLength / 16.0f, 0.4f, 1.1f); // small boats sound lighter
        const auto ease = [&](float& value, float target, float rate) { value += (target - value) * (1.0f - std::exp(-rate * dt)); };
        Rng& rng = stage.rng();

        // --- Through the water
        const glm::vec3 bow = boat.rotation * glm::vec3(0, 0, 1);
        const float speed = std::abs(glm::dot(boat.velocity, bow));
        const float rush = glm::smoothstep(0.3f, 8.0f, speed), bob = std::min(0.35f * std::abs(boat.velocity.y), 0.6f);
        stage.source(ship.wash, boat.toWorld({0.0f, 0.0f, 0.55f * type.hull.zMax()}), size * (rush + 0.12f * bob) * (0.8f + 0.35f * bob), 1.12f - 0.2f * size + 0.22f * rush);
        if (speed < 1.5f && stage.chance(0.55f + 0.5f * bob)) { // lapping at the planks
            const float z = rng.range(0.8f * type.hull.zMin(), 0.8f * type.hull.zMax()), side = rng.chance(0.5f) ? 1.0f : -1.0f;
            stage.play(Sound::WaveLap, {side * type.hull.at(z).halfBeam, 0.0f, z}, 0.75f, 1.0f, boat.id);
        }

        // --- Wood and rope: the more she is thrown about, the more they complain
        const float shaken = glm::length(boat.spin) + 0.35f * std::abs(boat.velocity.y - old.velocity.y) / dt * 0.1f;
        ease(ship.stress, std::min(shaken * 1.6f + 0.012f * scene.windSpeed, 1.6f), 2.0f);
        const glm::vec3 local = boat.toLocal(scene.ear.position);
        auto somewhere = [&]() -> glm::vec3 { // around the listener, when aboard
            const float middle = std::clamp(local.z, 0.8f * type.hull.zMin(), 0.8f * type.hull.zMax()), z = std::clamp(middle + rng.range(-6.0f, 6.0f) * size, 0.85f * type.hull.zMin(), 0.85f * type.hull.zMax());
            const HullSection s = type.hull.at(z);
            return {rng.range(-0.95f, 0.95f) * s.halfBeam, rng.range(0.3f * s.keel, s.rim), z};
        };
        if (stage.chance(0.13f + 0.9f * ship.stress)) stage.play(Sound::HullCreak, somewhere(), (0.4f + 0.6f * std::min(ship.stress, 1.0f)) * std::sqrt(size), 1.25f - 0.28f * size, boat.id);
        if (stage.chance(0.015f + 0.22f * ship.stress * ship.stress)) stage.play(Sound::TimberGroan, somewhere(), (0.45f + 0.6f * std::min(ship.stress, 1.0f)) * size, 1.3f - 0.32f * size, boat.id);
        if (!type.sails.empty() && stage.chance(0.05f + 0.5f * ship.stress * (0.4f + scene.gust))) {
            const glm::vec3 mast = type.sails[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(type.sails.size()) - 1))].mast;
            stage.play(Sound::RopeCreak, mast * glm::vec3(1.0f, rng.range(0.35f, 0.9f), 1.0f), 0.9f, 1.0f, boat.id);
        }
        for (size_t i = 0; i < type.cleats.size(); ++i) { // mooring lines working in the cleats
            if (boat.lines[i].tied && stage.chance(0.06f + 0.5f * ship.stress)) stage.play(Sound::RopeCreak, type.cleats[i], 1.0f, 0.88f, boat.id);
            if (boat.lines[i].tied != old.lines[i].tied) stage.play(Sound::RopeTie, type.cleats[i], boat.lines[i].tied ? 1.0f : 0.7f, boat.lines[i].tied ? 1.0f : 1.12f, boat.id);
        }

        // --- Oars, the rope to a ship, and the falls
        if (type.tender) {
            for (size_t i = 0; i < kMaxRowers; ++i) {
                const Stroke& s = boat.strokes[i];
                if (s.manned && std::sin(s.phase) > 0.0f && std::sin(old.strokes[i].phase) <= 0.0f && std::abs(s.port) + std::abs(s.starboard) > 0.2f)
                    for (size_t side = 0; side < 2; ++side) {
                        const OarPose oar = oarPose(type, s, i, side, 1.0f);
                        stage.play(Sound::SplashSmall, oar.lock + oar.along * kOarOut, 0.45f, side == 0 ? 1.1f : 1.2f, boat.id);
                    }
            }
            if ((boat.tow.ship != 0) != (old.tow.ship != 0)) stage.play(Sound::RopeTie, type.ring, 1.0f, boat.tow.ship ? 1.0f : 1.12f, boat.id);
            const bool working = boat.hang.ship && std::abs(boat.hang.out - old.hang.out) > 1e-4f;
            if (stage.chance(working ? 1.6f : boat.tow.ship ? 0.04f + 0.02f * speed : 0.0f)) stage.play(Sound::RopeCreak, type.ring, 0.8f, 1.1f, boat.id);
        }

        // --- Sails
        float hoist = 0.0f;
        for (size_t i = 0; i < type.sails.size(); ++i) {
            const SailState &sail = boat.sails[i], &was = old.sails[i];
            hoist = std::max(hoist, std::abs(sail.lowered - was.lowered) / dt / type.sails[i].hoistSpeed);
            ship.yard += std::abs(sail.angle - was.angle);
            if (sail.lowered < 0.05f) continue;
            const bool set = sailTrim(boat, i, scene.windDirection).set > (ship.drawing[i] ? 0.5f : 0.9f);
            if (set && !ship.drawing[i] && sail.angle != was.angle) stage.play(Sound::SailFlap, type.sails[i].mast * glm::vec3(1.0f, 0.75f, 1.0f), 1.1f, 0.72f, boat.id); // fills with a clap
            ship.drawing[i] = set;
            const float yaw = boat.heading() + sail.angle, filled = glm::dot(scene.windDirection, glm::vec2(std::sin(yaw), std::cos(yaw)));
            // Full of wind they are quiet, but for a gust; spilling it they thrash.
            const float loose = 1.0f - glm::smoothstep(0.0f, 0.45f, filled), force = std::clamp(scene.windSpeed / 13.0f, 0.2f, 1.6f);
            if (stage.chance(sail.lowered * (0.03f + 0.1f * scene.gust * force + 1.5f * loose * force * (0.3f + scene.gust))))
                stage.play(Sound::SailFlap, type.sails[i].mast * glm::vec3(1.0f, 0.75f, 1.0f), (0.3f + 0.5f * loose) * std::min(force, 1.2f) * (0.6f + 0.4f * size), 1.15f - 0.2f * size, boat.id);
        }
        ease(ship.hoisting, std::min(hoist, 1.0f), 9.0f);
        const glm::vec3 mast = type.sails.empty() ? glm::vec3(0.0f, 3.0f, 0.0f) : type.sails.front().mast * glm::vec3(1.0f, 0.4f, 1.0f);
        stage.source(ship.halyard, boat.toWorld(mast), ship.hoisting, 0.94f + 0.1f * ship.hoisting);
        if (ship.yard > 0.16f) ship.yard = 0.0f, stage.play(Sound::RopeCreak, mast, 1.0f, 0.85f, boat.id);

        // --- Wheel, anchor and capstan
        const auto stationAt = [&](StationKind kind) {
            for (const StationSpec& s : type.stations)
                if (s.kind == kind) return s.stand + glm::vec3(0.0f, 0.9f, 0.0f);
            return glm::vec3(0.0f, 1.5f, 0.0f);
        };
        const glm::vec3 bell = type.bell.value_or(stationAt(StationKind::Helm) + glm::vec3(0.0f, 1.0f, 0.0f));
        if (boat.bell != old.bell) stage.play(Sound::BellStroke, bell, 1.0f, 1.0f, boat.id);
        ship.wheel += std::abs(boat.wheel - old.wheel);
        if (ship.wheel > 0.13f) ship.wheel = 0.0f, stage.play(Sound::WheelCreak, stationAt(StationKind::Helm), 0.8f, 1.0f, boat.id);
        const float out = (boat.cable - old.cable) / dt;
        ease(ship.paying, out > 0.5f ? std::min(out / type.cableSpeed, 1.0f) : 0.0f, 12.0f);
        stage.source(ship.chain, boat.toWorld(type.hawse), ship.paying * (0.5f + 0.5f * size), 1.15f - 0.2f * size);
        if (out < -0.05f) ship.cable -= out * dt;
        if (ship.cable > 0.45f) ship.cable = 0.0f, stage.play(Sound::CapstanClank, stationAt(StationKind::Anchor), 0.9f, 1.0f, boat.id);
        const glm::vec3 hawse = boat.toWorld(type.hawse);
        const float drop = hawse.y - scene.sea.height({hawse.x, hawse.z});
        if (old.cable <= drop && boat.cable > drop && boat.dropping) stage.play(Sound::SplashBig, {hawse.x, 0.0f, hawse.z}, 0.8f * size);
        if (boat.holding && !old.holding && boat.dropping != old.dropping) stage.play(Sound::AnchorThud, boat.anchor, 1.0f);

        // --- The galley stove
        for (const CabinLight& l : type.cabinLights)
            if (l.flicker > 0.5f) stage.source(ship.stove, boat.toWorld(l.position), 0.4f, 1.1f);

        // --- Holes and the pump. The bell calls all hands.
        float spouting = 0.0f, nearest = 1e9f;
        glm::vec3 where{0.0f};
        for (size_t i = 0; i < std::min(type.leakSites.size(), kMaxLeaks); ++i) {
            const uint8_t leak = boat.leaks[i], was = old.leaks[i];
            const bool open = leak > 0 && leak < kPatched;
            if (open && (was == 0 || was == kPatched || leak > was)) {
                stage.play(Sound::HullCrash, type.leakSites[i].position, 0.55f, 1.35f, boat.id);
                stage.play(Sound::ShipBell, bell, 1.0f, 1.0f, boat.id, 0.6f);
            }
            if (!open) continue;
            spouting += 0.45f + 0.25f * static_cast<float>(leak);
            const glm::vec3 p = boat.toWorld(type.leakSites[i].position);
            if (const float d = glm::length(p - scene.ear.position); d < nearest) nearest = d, where = p;
        }
        stage.source(ship.gush, where, std::min(spouting, 1.4f), 1.1f - 0.08f * std::min(spouting, 2.0f));
        if (boat.water >= 1.0f && old.water < 1.0f) stage.play(Sound::ShipBell, bell, 1.2f, 1.0f, boat.id), stage.play(Sound::TimberGroan, {0.0f, 0.0f, 0.0f}, 1.3f, 0.8f, boat.id);
        if (boat.water >= 1.0f && stage.chance(1.3f)) stage.play(Sound::TimberGroan, somewhere(), 1.1f, 0.85f, boat.id);
        if (std::floor(boat.pump / 6.2831853f) != std::floor(old.pump / 6.2831853f)) stage.play(Sound::PumpStroke, stationAt(StationKind::Pump), 0.9f, 1.0f, boat.id);

        // --- Loading the guns: a thump for every step of it
        for (size_t i = 0; i < std::min(type.guns.size(), kMaxGuns); ++i)
            if (const float load = boat.guns[i].load; load > old.guns[i].load && std::floor(load * 6.0f) != std::floor(old.guns[i].load * 6.0f)) stage.play(Sound::CannonLoad, type.guns[i].trunnion, load >= 1.0f ? 1.3f : 0.9f, load >= 1.0f ? 0.8f : 1.0f, boat.id);

        collisions(scene, stage, boat, ship, size);
    }

    // The same contacts the physics works with (Boat.cpp): the bottom against the sea bed, the sides against piers, rocks and other ships.
    void collisions(const SoundScene& scene, Stage& stage, const BoatState& boat, Ship& ship, float size) {
        const BoatModel& model = boatModel(boat.type);
        ship.sinceCrash += scene.dt;
        bool touching = false;
        auto touch = [&](glm::vec3 p) {
            touching = true;
            ship.contact = p;
        };
        const float bed = scene.world.height({boat.position.x, boat.position.z});
        if (bed > -9.0f)
            for (const glm::vec3& k : model.keelPoints) {
                const glm::vec3 p = boat.toWorld(k);
                if (scene.world.height({p.x, p.z}) > p.y) {
                    touch(p);
                    break;
                }
            }
        m_solids.clear();
        if (bed > -20.0f) scene.colliders.gather({boat.position.x, boat.position.z}, model.halfLength + 1.0f, m_solids);
        for (const BoatState& other : scene.boats)
            if (other.id != boat.id && glm::length(other.position - boat.position) < model.halfLength + boatModel(other.type).halfLength) appendHullBoxes(other, m_solids);
        for (const Solid& s : m_solids) {
            if (touching) break;
            for (const glm::vec3& k : model.sidePoints) {
                const glm::vec3 p = boat.toWorld(k);
                if (p.y > s.top() + 0.8f || p.y < s.bottom()) continue;
                const glm::vec2 q = glm::abs(s.toLocal({p.x, p.z}));
                if (q.x < s.half.x + 0.05f && q.y < s.half.z + 0.05f) {
                    touch(p);
                    break;
                }
            }
        }
        const float speed = std::max(glm::length(boat.velocity), glm::length(ship.before.velocity));
        // A blow also shows as a jolt while already in contact
        const float jolt = glm::length(glm::vec2(boat.velocity.x - ship.before.velocity.x, boat.velocity.z - ship.before.velocity.z));
        const float hit = !ship.touching ? speed : jolt > 0.35f ? 3.0f * jolt : 0.0f;
        if (touching && hit > 0.45f && ship.sinceCrash > 0.7f) {
            ship.sinceCrash = 0.0f;
            stage.play(Sound::HullCrash, boat.toLocal(ship.contact), std::clamp(0.12f + hit / 5.0f, 0.15f, 1.2f) * (0.5f + 0.5f * size), 1.2f - 0.25f * size, boat.id);
            if (hit > 2.5f) stage.play(Sound::TimberGroan, {0.0f, 0.5f, 0.0f}, 1.0f, 0.9f, boat.id, 0.35f);
        }
        ship.touching = touching;
        const float slide = touching ? glm::smoothstep(0.25f, 4.0f, glm::length(boat.velocity)) : 0.0f;
        ship.sliding += (slide - ship.sliding) * (1.0f - std::exp(-(slide > ship.sliding ? 12.0f : 5.0f) * scene.dt));
        stage.source(ship.scrape, ship.contact, ship.sliding * (0.5f + 0.5f * size), 0.8f + 0.35f * ship.sliding);
    }

    // The bow falling into a wave: the moments the spray is drawn.
    void slams(const SoundScene& scene, Stage& stage) {
        for (const HullWater& hull : scene.hulls)
            for (size_t i = 0; i < kHullSlams; ++i) {
                const glm::vec4& s = hull.slams[i];
                if (s.w < 0.0f || s.w > 0.3f) continue;
                const double when = scene.time - static_cast<double>(s.w);
                const glm::vec2 at{s.x, s.z};
                if (std::ranges::any_of(m_slams, [&](const Slam& known) { return std::abs(known.when - when) < 0.35 && glm::length(known.at - at) < 12.0f; })) continue;
                m_slams[m_nextSlam++ % m_slams.size()] = {when, at};
                const float strength = hull.slamMotion[i].y;
                stage.play(Sound::BowSlam, {s.x, s.y, s.z}, 0.25f + 0.95f * strength, 1.12f - 0.2f * strength);
            }
    }

    struct Slam {
        double when = -1e9;
        glm::vec2 at{0.0f};
    };
    std::map<uint16_t, Ship> m_ships;
    std::array<Slam, 16> m_slams{};
    size_t m_nextSlam = 0;
    std::vector<Solid> m_solids; // scratch
};

} // namespace

std::unique_ptr<SoundLayer> makeShipLayer() { return std::make_unique<ShipLayer>(); }

} // namespace ocean
