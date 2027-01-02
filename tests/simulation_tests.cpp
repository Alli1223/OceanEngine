// Tests of the shared simulation: boats on the waves, people on boats, and
// several clients seeing the same thing over a bad network.
#include <engine/items/ItemView.hpp>
#include <engine/items/Lantern.hpp>
#include <engine/items/Music.hpp>
#include <engine/audio/Scores.hpp>
#include "engine/items/Pet.hpp"
#include "engine/world/RicePaddy.hpp"
#include "engine/boats/types/GreatBritainLayout.hpp"
#include "engine/boats/types/RoyalClipperLayout.hpp"
#include "engine/boats/Damage.hpp"
#include <DedicatedServer.hpp>
#include <HostTools.hpp>
#include <Keeper.hpp>
#include <SavedWorlds.hpp>
#include <ShipDesigns.hpp>
#include <UserFolder.hpp>
#include <Preferences.hpp>

#include <engine/characters/Actor.hpp>
#include <engine/characters/Outfits.hpp>
#include <engine/audio/Mixer.hpp>
#include <engine/audio/SoundBank.hpp>
#include <engine/audio/Soundscape.hpp>
#include <engine/boats/Boat.hpp>
#include <engine/boats/Gunnery.hpp>
#include <engine/boats/Stranding.hpp>
#include <engine/boats/Mooring.hpp>
#include <engine/combat/ShotView.hpp>
#include <engine/combat/Weapons.hpp>
#include <engine/core/JobSystem.hpp>
#include <engine/core/Time.hpp>
#include <engine/homestead/Berths.hpp>
#include <engine/homestead/Town.hpp>
#include <engine/homestead/HarbourPlan.hpp>
#include <engine/homestead/Office.hpp>
#include <engine/homestead/Showcase.hpp>
#include <engine/world/Quay.hpp>
#include <engine/items/OwnArms.hpp>
#include <engine/items/PeopleView.hpp>
#include <engine/multiplayer/GameClient.hpp>
#include <engine/multiplayer/GameServer.hpp>
#include <engine/multiplayer/WorldSave.hpp>
#include <engine/net/UdpSocket.hpp>
#include <engine/traffic/TradeFleet.hpp>
#include <engine/world/Heightfield.hpp>
#include <engine/world/DayNightCycle.hpp>
#include <engine/world/SeaLife.hpp>
#include <engine/world/SeaLifeView.hpp>
#include <engine/world/Fauna.hpp>
#include <engine/world/HousePlan.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/ProceduralMeshes.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/Volcano.hpp>
#include <engine/world/WorldColliders.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <format>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>

using namespace ocean;

namespace {

int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

// Waits for the next hundredth of a second, on average exactly: a sleep takes longer than it says, on Windows above
// all. Clients who are told that less time has passed than really has show the world ever later.
void nextStep() {
    using Clock = std::chrono::steady_clock;
    thread_local Clock::time_point next{};
    const auto now = Clock::now();
    next += std::chrono::milliseconds(10);
    if (now - next > std::chrono::milliseconds(50) || next - now > std::chrono::milliseconds(10)) next = now + std::chrono::milliseconds(10); // something else came between
    std::this_thread::sleep_until(next);
}
double d(float v) { return static_cast<double>(v); }

// One boat in the open sea (no islands) unless a config says otherwise.
struct Tank {
    explicit Tank(const SessionConfig& c, glm::vec3 position = {4000.0f, 0.0f, 4000.0f}) : config(c), sim(c, jobs) {
        boat.id = 1;
        boat.position = position;
        sim.prefetch(position, true);
    }
    void run(float seconds, const std::function<void()>& each = {}) {
        for (int i = 0; i < static_cast<int>(seconds / kBoatStep); ++i) {
            time += static_cast<double>(kBoatStep);
            sim.sea->setTime(time);
            solids.clear();
            sim.colliders->gather({boat.position.x, boat.position.z}, boatModel(boat.type).halfLength + 2.0f, solids);
            stepBoat(boat, {*sim.sea, *sim.world, solids}, kBoatStep);
            if (each) each();
        }
    }
    float speed() const { return glm::dot(boat.velocity, boat.rotation * glm::vec3(0, 0, 1)); }
    float tilt() const { return glm::degrees(std::acos(std::clamp((boat.rotation * glm::vec3(0, 1, 0)).y, -1.0f, 1.0f))); }

    JobSystem jobs{2};
    SessionConfig config;
    SimulationWorld sim;
    BoatState boat;
    std::vector<Solid> solids;
    double time = 0.0;
};
BoatState makeBoat(uint16_t type, uint16_t id, glm::vec3 position, float heading) {
    BoatState b;
    b.type = type;
    b.id = id;
    b.position = position;
    b.rotation = glm::angleAxis(heading, glm::vec3(0, 1, 0));
    return b;
}
SessionConfig openSea(float waves) {
    SessionConfig c;
    c.world.islandChance = 0.0f;
    c.sea.waves.amplitudeScale = waves;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    return c;
}

void floating() {
    Tank calm(openSea(0.0f));
    calm.boat.position.y = 1.0f;
    calm.run(20.0f);
    std::printf("  calm: y %.3f, tilt %.2f deg, mass %.0f kg\n", d(calm.boat.position.y), d(calm.tilt()), d(boatModel(0).mass));
    check(std::abs(calm.boat.position.y) < 0.08f, "rests at its waterline");
    check(calm.tilt() < 1.0f, "floats level");
    check(glm::length(calm.boat.velocity) < 0.05f, "comes to rest");
    calm.boat.rotation = glm::angleAxis(glm::radians(50.0f), glm::vec3(0, 0, 1));
    calm.run(20.0f);
    std::printf("  20 s after a knock-down: %.1f deg\n", d(calm.tilt()));
    check(calm.tilt() < 2.0f, "rights itself after a 50 degree heel");

    for (const float waves : {1.0f, 2.0f}) {
        Tank sea(openSea(waves));
        float maxTilt = 0, low = 1e9f, high = -1e9f, worst = 0, deckWet = 0, jerk = 0;
        glm::vec3 last = sea.boat.velocity;
        double error = 0;
        int n = 0;
        sea.run(10.0f);
        last = sea.boat.velocity;
        sea.run(120.0f, [&] {
            const float surface = sea.sim.sea->height({sea.boat.position.x, sea.boat.position.z});
            const float off = sea.boat.position.y - surface;
            maxTilt = std::max(maxTilt, sea.tilt());
            low = std::min(low, sea.boat.position.y), high = std::max(high, sea.boat.position.y);
            worst = std::max(worst, std::abs(off));
            const glm::vec3 bow = sea.boat.toWorld({0, 1.25f, 5.0f});
            deckWet = std::max(deckWet, sea.sim.sea->height({bow.x, bow.z}) - bow.y);
            jerk = std::max(jerk, glm::length(sea.boat.velocity - last) / kBoatStep);
            last = sea.boat.velocity;
            error += static_cast<double>(off * off);
            ++n;
        });
        std::printf("  waves x%.0f: heave %.2f..%.2f m, tilt up to %.1f deg, off the surface rms %.2f max %.2f m, bow under %.2f m, accel max %.1f\n", d(waves), d(low),
                    d(high), d(maxTilt), std::sqrt(error / n), d(worst), d(deckWet), d(jerk));
        check(high - low > 0.6f * waves, "rides up and down the waves");
        check(jerk < 15.0f * waves, "without jolts");
        check(maxTilt > 2.0f && maxTilt < 24.0f * waves, "rolls and pitches, but stays upright");
        check(std::sqrt(error / n) < 0.45 * d(waves), "follows the surface");
    }
}

uint16_t shipType(std::string_view id) { return static_cast<uint16_t>(std::ranges::find(boatTypes(), id, &BoatType::id) - boatTypes().begin()); }

// How a big ship floats, sails, anchors and takes a storm.
void seaworthy(std::string_view id) {
    const uint16_t type = shipType(id);
    const BoatModel& model = boatModel(type);
    const HullShape& hull = boatTypes()[type].hull;
    auto run = [&](const char* name, SessionConfig config, float degrees, float seconds, const std::function<void(Tank&)>& before, const std::function<void(Tank&, float over, float jolt)>& after) {
        Tank t(config);
        t.boat = makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, glm::radians(degrees));
        before(t);
        glm::vec3 last = t.boat.velocity;
        float over = -10.0f, jolt = 0.0f, tilt = 0.0f, time = 0.0f;
        t.run(seconds, [&] {
            time += kBoatStep;
            if (time > 10.0f) {
                for (float z = hull.zMin() + 1.5f; z < hull.zMax(); z += 4.0f) {
                    const glm::vec3 rim = t.boat.toWorld({0.0f, hull.at(z).rim, z});
                    over = std::max(over, t.sim.sea->height({rim.x, rim.z}) - rim.y);
                }
                jolt = std::max(jolt, glm::length(t.boat.velocity - last) / kBoatStep);
                tilt = std::max(tilt, t.tilt());
            }
            last = t.boat.velocity;
        });
        std::printf("  %-10s y %+.2f, tilt now %.1f, at most %.1f deg, sea at most %+.2f m relative to the rail, accel %.1f, %.1f m/s\n", name, d(t.boat.position.y), d(t.tilt()), d(tilt), d(over), d(jolt), d(t.speed()));
        after(t, over, jolt);
    };
    std::printf("  mass %.0f t, half length %.1f m\n", d(model.mass) / 1000.0, d(model.halfLength));
    auto sails = [](Tank& t) { for (auto& s : t.boat.sails) s.lowered = 1.0f; };
    auto nothing = [](Tank&) {};
    std::mutex mutex; // outlives the threads
    std::vector<std::jthread> threads;
    auto start = [&](auto... args) { threads.emplace_back([=, &run] { run(args...); }); };
    auto expect = [&](bool ok, const char* what) { std::scoped_lock lock(mutex); check(ok, what); };
    start("calm", openSea(0.0f), 0.0f, 40.0f, nothing, [=](Tank& t, float, float) { expect(std::abs(t.boat.position.y) < 0.12f && t.tilt() < 1.0f, "she floats level at her waterline"); });
    start("heeled", openSea(0.0f), 0.0f, 40.0f, [](Tank& t) { t.boat.rotation = glm::angleAxis(glm::radians(45.0f), glm::vec3(0, 0, 1)); }, [=](Tank& t, float, float) { expect(t.tilt() < 3.0f, "she rights herself"); });
    start("downwind", openSea(0.4f), 70.0f, 90.0f, sails, [=](Tank& t, float, float) { expect(t.speed() > 7.0f && t.speed() < 13.0f, "she reaches her speed"); });
    start("turning", openSea(0.4f), 70.0f, 60.0f, [=](Tank& t) { sails(t); t.boat.wheel = 1.0f; }, [=](Tank& t, float, float) { expect(glm::length(t.boat.spin) > 0.05f, "she answers the helm"); });
    start("anchored", openSea(1.0f), 70.0f, 90.0f, [=](Tank& t) { sails(t); t.boat.dropping = true; }, [=](Tank& t, float, float) { expect(t.boat.holding && glm::length(glm::vec2(t.boat.velocity.x, t.boat.velocity.z)) < 2.0f, "her anchor holds"); });
    for (const float degrees : {-110.0f, 160.0f}) {
        SessionConfig storm = openSea(1.0f);
        storm.sea.weather.mode = storm.sea.weather.previous = WeatherMode::Storm;
        start("storm", storm, degrees, 75.0f, sails, [=](Tank& t, float over, float jolt) { expect(over < 1.5f && jolt < 40.0f && t.tilt() < 60.0f, "she rides out a storm"); });
    }
}
void bigShip() { seaworthy("galleon"); }
void bargeAtSea() { seaworthy("barge"); }
void junkAtSea() { seaworthy("junk"); }
void greatBritainAtSea() { seaworthy("great-britain"); }
void royalClipperAtSea() { seaworthy("royal-clipper"); }

// Sailing hard into and across big waves: how far does the sea climb up the hull?
void slamming() {
    struct Result {
        float waves, degrees;
        SessionConfig config;
        const char* name = "waves";
        float over = -10.0f, jolt = 0.0f, pitch = 0.0f, tilt = 0.0f, highest = 0.0f, lowest = 0.0f, speed = 0.0f, wet = 0.0f;
    };
    std::vector<Result> results;
    for (const float waves : {1.0f, 1.6f, 2.2f})
        for (const float degrees : {-110.0f, 70.0f, 160.0f}) results.push_back({waves, degrees, openSea(waves)});
    // Everything as wild as the sliders go, and storms, up to the wildest.
    SessionConfig steep = openSea(2.0f), storm = openSea(1.0f), hurricane;
    steep.sea.waves.windSpeed = 14.0f;
    steep.sea.waves.choppiness = 1.0f;
    steep.sea.waves.swellHeight = 3.0f;
    storm.sea.weather.mode = storm.sea.weather.previous = WeatherMode::Storm;
    hurricane = storm;
    hurricane.sea.waves.stormHeight = 14.0f;
    hurricane.sea.waves.choppiness = 1.0f;
    hurricane.sea.weather.stormWind = 35.0f;
    for (const float degrees : {-110.0f, 70.0f, 160.0f}) {
        results.push_back({2.0f, degrees, steep, "steep"});
        results.push_back({3.0f, degrees, storm, "storm"});
        results.push_back({4.0f, degrees, hurricane, "hurricane"});
    }
    auto sail = [](Result& r) {
        Tank t(r.config);
        t.boat.rotation = glm::angleAxis(glm::radians(r.degrees), glm::vec3(0, 1, 0));
        t.boat.sails[0].lowered = 1.0f;
        t.run(15.0f);
        const HullShape& hull = t.boat.spec().hull;
        glm::vec3 last = t.boat.velocity;
        int wet = 0, n = 0;
        t.run(90.0f, [&] {
            float highest = -10.0f;
            for (const float z : {-7.0f, -3.0f, 0.0f, 3.0f, 5.5f, 7.5f}) {
                const glm::vec3 rim = t.boat.toWorld({0.0f, hull.at(z).rim, z});
                highest = std::max(highest, t.sim.sea->height({rim.x, rim.z}) - rim.y);
            }
            r.over = std::max(r.over, highest);
            wet += highest > 0.0f;
            ++n;
            r.pitch = std::max(r.pitch, std::abs(glm::degrees(std::asin((t.boat.rotation * glm::vec3(0, 0, 1)).y))));
            r.tilt = std::max(r.tilt, t.tilt());
            r.highest = std::max(r.highest, t.boat.position.y);
            r.lowest = std::min(r.lowest, t.boat.position.y);
            r.jolt = std::max(r.jolt, glm::length(t.boat.velocity - last) / kBoatStep);
            last = t.boat.velocity;
        });
        r.wet = 100.0f * static_cast<float>(wet) / static_cast<float>(n);
        r.speed = t.speed();
    };
    for (size_t i = 0; i < results.size(); i += 6) { // six at a time
        std::vector<std::jthread> threads;
        for (size_t k = i; k < i + 6; ++k) threads.emplace_back(sail, std::ref(results[k]));
    }
    for (const Result& r : results) {
        std::printf("  %-9s x%.1f, course %4.0f: rides %+.1f..%+.1f m, sea at most %+.2f m relative to the rail, over it %.1f %% of the time, pitch %.0f, tilt %.0f deg, %.1f m/s, accel %.1f\n", r.name, d(r.waves), d(r.degrees), d(r.lowest), d(r.highest), d(r.over), d(r.wet), d(r.pitch), d(r.tilt), d(r.speed), d(r.jolt));
        if (r.waves < 2.0f) check(r.over < 0.0f, "the bow does not dive under");
        check(r.jolt < 40.0f, "without jolts");
    }
}

void sailing() {
    Tank t(openSea(0.4f));
    t.boat.rotation = glm::angleAxis(glm::radians(70.0f), glm::vec3(0, 1, 0)); // downwind
    t.boat.sails[0].lowered = 1.0f;
    float at10 = 0;
    t.run(10.0f);
    at10 = t.speed();
    t.run(50.0f);
    std::printf("  speed after 10 s %.1f, 60 s %.1f m/s\n", d(at10), d(t.speed()));
    check(at10 > 3.0f, "gathers way");
    check(t.speed() > 7.0f && t.speed() < 12.5f, "reaches about its top speed");
    const float before = t.boat.heading();
    t.boat.wheel = 1.0f;
    t.run(5.0f);
    const float turned = std::remainder(t.boat.heading() - before, 6.2831853f);
    std::printf("  wheel to starboard for 5 s: %.0f deg, speed %.1f\n", d(glm::degrees(-turned)), d(t.speed()));
    check(turned < -0.6f, "turns to starboard");
    t.boat.wheel = 0.0f;
    t.boat.sails[0].lowered = 0.0f;
    t.run(45.0f);
    std::printf("  45 s after furling: %.1f m/s\n", d(t.speed()));
    check(std::abs(t.speed()) < 2.0f, "slows down with the sails up");
    Tank up(openSea(0.4f));
    up.boat.rotation = glm::angleAxis(glm::radians(-110.0f), glm::vec3(0, 1, 0)); // into the wind
    up.boat.sails[0].lowered = 1.0f;
    up.run(60.0f);
    std::printf("  into the wind: %.1f m/s\n", d(up.speed()));
    check(up.speed() > 2.0f && up.speed() < t.config.sea.waves.windSpeed * 0.8f, "is slow into the wind, but gets there");
}

void anchor() {
    Tank t(openSea(1.0f));
    t.boat.sails[0].lowered = 1.0f;
    t.boat.rotation = glm::angleAxis(glm::radians(70.0f), glm::vec3(0, 1, 0));
    t.run(30.0f);
    const float speed = t.speed();
    t.boat.dropping = true;
    float when = 0;
    t.run(12.0f, [&] { when += t.boat.holding ? 0.0f : kBoatStep; });
    std::printf("  dropped at %.1f m/s, bites after %.1f s, cable %.1f m, speed 12 s later %.1f\n", d(speed), d(when), d(t.boat.cable), d(glm::length(t.boat.velocity)));
    check(t.boat.holding, "reaches the bottom");
    t.run(20.0f);
    const glm::vec3 there = t.boat.position;
    float drift = 0;
    t.run(60.0f, [&] { drift = std::max(drift, glm::length(glm::vec2(t.boat.position.x - there.x, t.boat.position.z - there.z))); });
    std::printf("  held for 60 s under full sail: moved at most %.1f m\n", d(drift));
    check(drift < 9.0f, "holds the boat");
    const StationSpec capstan{StationKind::Anchor, {}, 0, 0};
    float raising = 0;
    t.run(60.0f, [&] {
        if (t.boat.cable <= 0.0f) return;
        operateStation(t.boat, capstan, {0, 1}, kBoatStep);
        raising += kBoatStep;
    });
    std::printf("  raised in %.1f s\n", d(raising));
    check(!t.boat.holding && t.boat.cable == 0.0f && t.speed() > 4.0f, "weighs anchor and sails on");
}

// Every village pier: deep water at its head, room for a ship, bollards, and no boats in the way.
void piers() {
    int villages = 0, shallow = 0, blocked = 0, bare = 0, boats = 0, more = 0;
    float shallowest = -100.0f;
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        SessionConfig c;
        c.world.seed = seed * 977;
        JobSystem jobs{2};
        SimulationWorld sim(c, jobs);
        for (int x = -2; x <= 2; ++x)
            for (int z = -2; z <= 2; ++z) {
                const auto island = sim.world->islandInCell(x, z);
                if (!island || !island->village) continue;
                ++villages;
                const auto layout = sim.colliders->layout(*island);
                if (!layout->berth) {
                    ++blocked;
                    continue;
                }
                const Berth berth = *layout->berth;
                sim.prefetch(berth.edge, true);
                BoatState ship = makeBoat(1, 1, {}, 0.0f);
                moorAlongside(ship, berth, *sim.colliders);
                if (linesTied(ship) != 2) ++bare;
                float bed = -100.0f;
                for (const glm::vec3& k : boatModel(1).keelPoints) {
                    const glm::vec3 p = ship.toWorld(k);
                    bed = std::max(bed, sim.world->height(glm::vec2(p.x, p.z)));
                }
                shallowest = std::max(shallowest, bed);
                if (bed > -4.0f) ++shallow;
                for (size_t i = 1; i < layout->berths.size(); ++i) { // at the other piers as well
                    ++more;
                    sim.prefetch(layout->berths[i].edge, true);
                    BoatState other = makeBoat(1, 2, {}, 0.0f);
                    moorAlongside(other, layout->berths[i], *sim.colliders);
                    float under = -100.0f;
                    for (const glm::vec3& k : boatModel(1).keelPoints) under = std::max(under, sim.world->height(glm::vec2(other.toWorld(k).x, other.toWorld(k).z)));
                    if (linesTied(other) != 2) ++bare;
                    if (under > -4.0f) ++shallow;
                    if (glm::length(other.position - ship.position) < 16.0f) ++blocked;
                }
                for (const PlacedProp& prop : layout->props) {
                    const glm::vec3 p{prop.instance.positionScale};
                    if ((prop.kind == PropKind::Rowboat || prop.kind == PropKind::Sailboat) && sim.world->height(glm::vec2(p.x, p.z)) < 0.2f) ++boats;
                }
            }
    }
    std::printf("  %d villages: %d without a pier, %d too shallow (worst %.1f m), %d without two bollards, %d boats afloat\n", villages, blocked, shallow, d(shallowest), bare, boats);
    check(villages > 10 && blocked == 0 && shallow == 0 && bare == 0, "a galleon can moor at every village");
    check(boats == 0, "and nothing is in her way");
    std::printf("  %d more places at second and third piers\n", more);
    check(more >= 4, "bigger places have more than one pier");
}

// The islanders' ships: for the better part of an hour they come and go, wait for each other and
// for the crew's ship, and run into nothing.
void traders() {
    for (const BoatType& type : boatTypes()) check(type.trade <= 0.0f || type.cargo.size() >= 8, "every ship that trades has room for goods on deck");
    int delivered = 0, waited = 0, touched = 0, aground = 0, inPiers = 0, shared = 0, leaps = 0, jumpedQueue = 0, stuck = 0;
    // In the last three villages, ships once got in each other's way. In the towns the crew's ship lies across the end of the pier.
    // In the last of all she is so long that nobody gets past her to the sides of that pier.
    const auto big = static_cast<uint16_t>(std::ranges::find(shipTypes(), "great-britain", &BoatType::id) - shipTypes().begin());
    for (const auto& [seed, town, crewShip] : {std::tuple(1337u, false, uint16_t{1}), {4242u, false, uint16_t{1}}, {9u, false, uint16_t{1}}, {16u, false, uint16_t{1}}, {33u, false, uint16_t{1}}, {1337u, true, uint16_t{1}}, {977u, true, uint16_t{1}}, {977u, true, big}}) {
        SessionConfig c = town ? game::makeSessionConfig({}) : SessionConfig{};
        c.world.seed = seed;
        JobSystem jobs{2};
        SimulationWorld sim(c, jobs);
        const Island home = *sim.world->islandInCell(0, 0);
        const auto layout = sim.colliders->layout(home);
        const Berth berth = layout->head.value_or(*layout->berth);
        std::vector<BoatState> crew{makeBoat(crewShip, 1, {}, 0.0f)};
        moorAlongside(crew[0], berth, *sim.colliders);
        const std::vector<glm::vec2> people{glm::vec2(berth.edge.x, berth.edge.z)};
        TradeFleet fleet(jobs);
        fleet.clear(seed);
        std::map<uint16_t, BoatState> before;
        std::map<uint16_t, std::pair<glm::vec3, double>> stays; // where each ship lies, and since when
        std::vector<Solid> solids;
        constexpr float kStep = 0.05f;
        size_t most = 0, places = 0;
        int cameHome = 0, waitedHere = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < static_cast<int>(2400.0f / kStep); ++i) {
            const double time = static_cast<double>(kStep) * i;
            if (i < 400) std::this_thread::sleep_for(std::chrono::milliseconds(5)); // the world is explored in the background
            if (i == static_cast<int>(1200.0f / kStep)) crew[0].position += glm::vec3(0.0f, 0.0f, 9000.0f); // sails away
            sim.sea->setTime(time);
            fleet.step(6, {sim, crew, people, {}}, kStep);
            const auto ships = fleet.ships();
            const auto reports = fleet.reports();
            most = std::max(most, ships.size());
            for (size_t k = 0; k < ships.size(); ++k) {
                const BoatState& b = ships[k];
                const TradeTask task = b.trading.task;
                const auto last = before.find(b.id);
                if (last != before.end()) {
                    const TradeTask was = last->second.trading.task;
                    if (glm::length(b.position - last->second.position) > 0.5f + 12.0f * kStep || std::abs(std::remainder(b.heading() - last->second.heading(), glm::two_pi<float>())) > 0.03f)
                        if (leaps++ < 5) std::printf("    seed %u, %.0f s: ship %d leaps %.2f m, task %d\n", seed, time, b.id, d(glm::length(b.position - last->second.position)), static_cast<int>(task));
                    const bool here = reports[k].port == std::pair(home.cellX, home.cellZ);
                    if (task != was) {
                        if (task == TradeTask::Unloading) ++delivered, cameHome += here;
                        if (task == TradeTask::Waiting) ++waited, waitedHere += here;
                    }
                }
                auto& [where, since] = stays.try_emplace(b.id, b.position, time).first->second;
                if (glm::length(glm::vec2(b.position.x - where.x, b.position.z - where.z)) > 5.0f) where = b.position, since = time;
                else if (time - since > 700.0) {
                    std::printf("    seed %u, %.0f s: ship %d (type %d) has not moved for a long time, task %d\n", seed, time, b.id, b.type, static_cast<int>(task));
                    ++stuck, since = time;
                }
                before.insert_or_assign(b.id, b);
                if (reports[k].berth >= 0)
                    for (size_t o = 0; o < k; ++o) shared += reports[o].berth == reports[k].berth && reports[o].port == reports[k].port;
                if (i % 10) continue;
                // --- Every half a second: clear of the ground, of the piers and of each other
                const BoatModel& model = boatModel(b.type);
                for (const glm::vec3& p : model.keelPoints) {
                    const glm::vec3 w = b.toWorld(p);
                    if (sim.world->height(glm::vec2(w.x, w.z)) < w.y) continue;
                    if (aground++ < 5) std::printf("    seed %u, %.0f s: ship %d (type %d) aground at %.0f %.0f, task %d\n", seed, time, b.id, b.type, d(w.x), d(w.z), static_cast<int>(task));
                    break;
                }
                auto overlaps = [&](const BoatState& other) {
                    if (glm::length(other.position - b.position) > model.halfLength + boatModel(other.type).halfLength) return false;
                    std::vector<Solid> boxes;
                    appendHullBoxes(other, boxes);
                    return std::ranges::any_of(model.sidePoints, [&](const glm::vec3& p) {
                        const glm::vec3 w = b.toWorld(p);
                        return std::ranges::any_of(boxes, [&](const Solid& s) { const glm::vec2 q = glm::abs(s.toLocal({w.x, w.z})); return q.x < s.half.x && q.y < s.half.z; });
                    });
                };
                for (const std::span<const BoatState> list : {ships, std::span<const BoatState>(crew)})
                    for (const BoatState& o : list)
                        if (o.id != b.id && overlaps(o) && touched++ < 5) std::printf("    seed %u, %.0f s: ship %d (task %d) touches %d (task %d)\n", seed, time, b.id, static_cast<int>(task), o.id, static_cast<int>(o.trading.task));
                if (task == TradeTask::Sailing || i % 40) continue;
                solids.clear();
                sim.colliders->prefetch({b.position.x, b.position.z}, true);
                sim.colliders->gather({b.position.x, b.position.z}, model.halfLength, solids);
                for (const Solid& s : solids)
                    if (s.top() > 0.3f && std::ranges::any_of(model.sidePoints, [&](const glm::vec3& p) { const glm::vec2 q = glm::abs(s.toLocal({b.toWorld(p).x, b.toWorld(p).z})); return q.x < s.half.x - 0.05f && q.y < s.half.z - 0.05f; })) {
                        if (inPiers++ < 5) std::printf("    seed %u, %.0f s: ship %d in a pier, task %d\n", seed, time, b.id, static_cast<int>(task));
                        break;
                    }
            }
            if (i == static_cast<int>(1200.0f / kStep)) places = sim.colliders->layout(home)->berths.size(), jumpedQueue += places == 1 && cameHome > 0;
        }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("  seed %u: %s with %zu places, up to %zu ships, %d arrivals here, %d waited here, %.1f s\n", seed, home.town().name, places, most, cameHome, waitedHere, took);
        check(most >= 4, "there are ships about");
        check(cameHome > 0, "and some come to the village where the crew is");
    }
    std::printf("  %d deliveries, %d had to wait\n", delivered, waited);
    check(delivered >= 12 && waited > 0, "they trade, and wait when there is no place");
    check(shared == 0 && jumpedQueue == 0, "never two at one place, nor where the crew's ship lies");
    check(touched == 0, "they run into nobody");
    check(aground == 0 && inPiers == 0, "nor aground or into a pier");
    check(stuck == 0, "none is stuck");
    check(leaps == 0, "and move like ships");
}

// The same ships over the network: two people see them alike, and one of them goes along for a while.
void sharedTraders() {
    SessionConfig c;
    c.traders = static_cast<int>(kMaxTraders);
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    auto run = [&](double seconds) {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        for (auto last = start; last - start < std::chrono::duration<double>(seconds);) { // by the clock: a sleep takes longer on some systems
            nextStep();
            const auto now = Clock::now();
            for (auto& cl : clients) cl.update(std::chrono::duration<float>(now - last).count(), {});
            last = now;
        }
    };
    const auto seenBy = [](const GameClient& cl) { return std::ranges::count_if(cl.boats(), [](const BoatState& b) { return isTrader(b.id); }); };
    run(14.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    std::printf("  %zu ships at the server, %td and %td seen, steps of %.2f ms\n", server.traders().size(), seenBy(clients[0]), seenBy(clients[1]), d(server.stepMilliseconds()));
    check(seenBy(clients[0]) >= 4 && seenBy(clients[0]) == seenBy(clients[1]), "both see the ships of the islanders");
    float apart = 0.0f;
    bool alike = true;
    for (const BoatState& a : clients[0].boats()) {
        const auto b = std::ranges::find(clients[1].boats(), a.id, &BoatState::id);
        if (b == clients[1].boats().end()) alike = false;
        else apart = std::max(apart, glm::length(a.position - b->position)), alike &= a.type == b->type && a.trading.good == b->trading.good && a.trading.cellX == b->trading.cellX;
    }
    std::printf("  at most %.2f m apart\n", d(apart));
    check(alike && apart < 1.5f, "in the same places, with the same goods");

    // --- Aboard one that is at sea
    uint16_t ship = 0;
    for (const auto& [b, report] : server.traders())
        if (b.trading.task == TradeTask::Sailing) ship = b.id;
    if (!ship) return check(false, "one is under way");
    for (const auto& [b, report] : server.traders())
        if (b.id == ship) server.movePlayer(clients[0].id(), b.spec().spawns.front() + glm::vec3(0.0f, 0.6f, 0.0f), ship);
    run(1.5);
    check(clients[0].predicted().boat == ship, "one can stand on her deck");
    const BoatState* there = findBoat(clients[0].boats(), ship);
    const glm::vec3 from = there ? there->position : glm::vec3(0.0f);
    const uint32_t corrected = clients[0].stats().corrections;
    run(6.0);
    there = findBoat(clients[0].boats(), ship);
    const float way = there ? glm::length(there->position - from) : 0.0f;
    std::printf("  carried %.0f m, %u corrections\n", d(way), clients[0].stats().corrections - corrected);
    check(clients[0].predicted().boat == ship && way > 10.0f && clients[0].stats().corrections - corrected < 3, "and sail along");
    PlayerControls helm;
    helm.use = true;
    clients[0].update(0.01f, helm);
    run(0.5);
    check(clients[0].predicted().station < 0, "her crew does not let go of the wheel");
    PlayerControls home;
    home.returnAboard = true;
    clients[0].update(0.01f, home);
    run(1.0);
    check(clients[0].predicted().boat != 0 && !isTrader(clients[0].predicted().boat), "and go back to their own ship");
    SessionConfig none = server.config();
    none.traders = 0;
    server.setConfig(none);
    run(3.0);
    check(server.traders().size() <= 6, "with none wanted, those out of sight are gone");
}

// Every house in the catalogue is furnished sensibly: nothing overlaps or covers a window, and
// all of the floor can be reached from the front door.
// Is everything in its place, and can one get to it? Returns how much is wrong.
int examineHouse(const HouseType& h, const std::string& called, bool print) {
    int faults = 0;
    auto fault = [&](const HouseType&, const std::string& what) {
        ++faults;
        std::printf("  %s: %s\n", called.c_str(), what.c_str());
    };
    {
        const std::vector<Solid> solids = houseSolids(h);
        // --- Furniture
        for (size_t i = 0; i < h.furniture.size(); ++i) {
            const Furnishing& f = h.furniture[i];
            const glm::vec3 size = furnitureSize(f.kind);
            const glm::vec2 forward{std::sin(f.yaw), std::cos(f.yaw)};
            const bool turned = std::abs(forward.x) > 0.7f;
            const glm::vec2 half = size.y > 0.0f ? (turned ? glm::vec2(size.z, size.x) : glm::vec2(size.x, size.z)) : glm::vec2(0.0f), at{f.at.x, f.at.z};
            const glm::vec2 inner = h.half - HouseType::kWall;
            if (std::abs(at.x) + half.x > inner.x + 0.02f || std::abs(at.y) + half.y > inner.y + 0.02f) fault(h, std::format("furniture {} ({} at {:.2f}, {:.2f}) sticks into a wall", i, int(f.kind), d(at.x), d(at.y)));
            for (size_t k = 0; k < i && size.y > 0.0f; ++k) {
                const Furnishing& g = h.furniture[k];
                const glm::vec3 other = furnitureSize(g.kind);
                if (other.y <= 0.0f || std::abs(g.at.y - f.at.y) > 1.0f) continue;
                const bool across = std::abs(std::sin(g.yaw)) > 0.7f;
                const glm::vec2 gap = glm::abs(at - glm::vec2(g.at.x, g.at.z)) - half - (across ? glm::vec2(other.z, other.x) : glm::vec2(other.x, other.z));
                if (std::max(gap.x, gap.y) < -0.06f) fault(h, std::format("furniture {} ({} at {:.2f}, {:.2f}) and {} ({}) overlap", i, int(f.kind), d(at.x), d(at.y), k, int(g.kind)));
            }
            const float hung = f.kind == Furniture::WallShelf ? 0.62f : f.kind == Furniture::Painting ? 0.36f : f.kind == Furniture::WallNet ? 0.75f : 0.0f;
            const float reach = hung > 0.0f ? hung : size.x, top = hung > 0.0f ? 2.0f : size.y;
            for (const HouseOpening& o : h.openings) {
                if (top < o.sill + 0.12f || std::abs(h.level(o.storey) - f.at.y) > 0.5f) continue;
                const bool ends = o.side == Side::Front || o.side == Side::Back;
                const float wall = (ends ? h.half.y : h.half.x) * (o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f);
                const float from = std::abs((ends ? at.y : at.x) - wall) - (ends ? half.y : half.x), along = std::abs((ends ? at.x : at.y) - o.at) - 0.5f * o.width - (turned != ends ? reach : size.z);
                if (from < 0.45f && along < -0.02f) fault(h, std::format("furniture {} ({} at {:.2f}, {:.2f}) is in front of a window or door", i, int(f.kind), d(at.x), d(at.y)));
            }
        }
        // No wall ends in a window or a door, and nothing stands in a doorway
        for (const InnerWall& w : h.walls) {
            for (const HouseOpening& o : h.openings) {
                const bool ends = o.side == Side::Front || o.side == Side::Back;
                if (o.storey != w.storey || ends == w.alongX || o.sill > 2.1f) continue;
                const float wall = (ends ? h.half.y : h.half.x) * (o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f);
                if (std::min(std::abs(w.from - wall), std::abs(w.to - wall)) < 0.4f && std::abs(w.at - o.at) < 0.5f * o.width + InnerWall::kHalf) fault(h, std::format("the wall at {:.2f} ends in the opening at {:.2f}", d(w.at), d(o.at)));
            }
            for (const float door : w.doorways)
                if (door - 0.5f * InnerWall::kDoor < w.from - 0.01f || door + 0.5f * InnerWall::kDoor > w.to + 0.01f) fault(h, "a doorway reaches beyond its wall");
        }
        // --- Room to walk: flood every floor, the lowest from the doorway and the others from the stairs
        constexpr float kCell = 0.1f;
        const int nx = static_cast<int>(std::lround(2.0f * h.half.x / kCell)), nz = static_cast<int>(std::lround(2.0f * h.half.y / kCell));
        const glm::vec4 hole = h.stairwell();
        float share = 1.0f;
        for (int storey = 0; storey < h.storeys; ++storey) {
            std::vector<char> state(static_cast<size_t>(nx * nz), 0); // 1 = free, 2 = reached
            auto cell = [&](int x, int z) -> char& { return state[static_cast<size_t>(z * nx + x)]; };
            const auto at = [&](int x, int z) { return (glm::vec2(x, z) + 0.5f) * kCell - h.half; };
            int open = 0;
            const float floor = h.level(storey);
            for (int z = 0; z < nz; ++z)
                for (int x = 0; x < nx; ++x) {
                    const glm::vec2 p = at(x, z);
                    const bool blocked = (storey > 0 && h.stairs && p.x > hole.x && p.x < hole.z && p.y > hole.y && p.y < hole.w) || std::ranges::any_of(solids, [&](const Solid& s) {
                        if (s.top() <= floor + 0.48f || s.bottom() >= floor + 1.75f) return false;
                        const glm::vec2 q = glm::max(glm::abs(s.toLocal(p)) - glm::vec2(s.half.x, s.half.z), 0.0f);
                        return glm::length(q) < 0.3f;
                    });
                    cell(x, z) = !blocked;
                    open += !blocked;
                }
            glm::vec2 from{h.mainDoor().at, h.half.y - 0.05f};
            if (storey > 0) from = {h.stairs->foot + h.stairs->direction * (h.stairs->run * static_cast<float>(h.stairs->risers) + 0.33f), h.stairs->z};
            std::vector<glm::ivec2> todo{glm::ivec2((from + h.half) / kCell)};
            int reached = 0;
            while (!todo.empty()) {
                const glm::ivec2 c = todo.back();
                todo.pop_back();
                if (c.x < 0 || c.y < 0 || c.x >= nx || c.y >= nz || cell(c.x, c.y) != 1) continue;
                cell(c.x, c.y) = 2;
                ++reached;
                for (const glm::ivec2 n : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) todo.push_back(c + n);
            }
            const float here = static_cast<float>(reached) / static_cast<float>(std::max(open, 1));
            share = std::min(share, here);
            if (print) std::printf("  %-16s %2zu pieces, %3zu boxes, %4.1f m2 to walk on, %3.0f %% of it reached\n", called.c_str(), h.furniture.size(), solids.size(), d(static_cast<float>(open) * kCell * kCell), d(100.0f * here));
            if (here < 0.93f) fault(h, std::format("part of floor {} is cut off: {:.0f} %", storey, d(100.0f * here)));
            // What people use has to be within reach, and the foot of the next stairs too
            const auto near = [&](glm::vec2 p, glm::vec2 half) {
                for (int z = 0; z < nz; ++z)
                    for (int x = 0; x < nx; ++x)
                        if (cell(x, z) == 2 && glm::length(glm::max(glm::abs(at(x, z) - p) - half, 0.0f)) < 0.5f) return true;
                return false;
            };
            for (const Furnishing& f : h.furniture) {
                const bool used = f.kind == Furniture::Bed || f.kind == Furniture::Bunk || f.kind == Furniture::Futon || f.kind == Furniture::FourPoster || f.kind == Furniture::Toilet || f.kind == Furniture::WashStand || f.kind == Furniture::Bathtub || f.kind == Furniture::Stove || f.kind == Furniture::Hearth;
                const glm::vec3 size = furnitureSize(f.kind);
                const bool across = std::abs(std::sin(f.yaw)) > 0.7f;
                if (used && std::abs(f.at.y - floor) < 0.5f && !near({f.at.x, f.at.z}, across ? glm::vec2(size.z, size.x) : glm::vec2(size.x, size.z))) fault(h, std::format("nobody gets to furniture {} on floor {}", static_cast<int>(f.kind), storey));
            }
            if (storey + 1 < h.storeys && !near({h.stairs->foot - h.stairs->direction * 0.35f, h.stairs->z}, glm::vec2(0.1f))) fault(h, std::format("nobody gets to the stairs on floor {}", storey));
        }
        if (share < 0.93f) fault(h, "part of the floor is cut off");
        if (houseLights(h).size() < 2) fault(h, "it is dark inside");
    }
    return faults;
}

bool sleptIn(Furniture f) { return f == Furniture::Bed || f == Furniture::Bunk || f == Furniture::Futon || f == Furniture::FourPoster; }

void houses() {
    int faults = 0, homes = 0;
    for (const HouseType& h : houseTypes()) {
        check(houseType(h.outside) == &h && std::string(propDef(h.inside()).name) == "inside of the " + h.id, "its two props are next to each other");
        faults += examineHouse(h, h.id, true);
        if (h.use != HouseUse::Home) continue;
        ++homes;
        const bool bed = std::ranges::any_of(h.furniture, sleptIn, &Furnishing::kind), toilet = std::ranges::contains(h.furniture, Furniture::Toilet, &Furnishing::kind);
        check(bed && toilet && h.walls.size() >= 2, std::format("the {} has a bedroom and a washroom besides the main room", h.id));
    }
    check(faults == 0, "every house is in order");
    check(homes >= 17, "there are homes of all kinds");
}

// Every home with rooms and floors added to it, in many ways: it has to be as good a house as those somebody drew
void housePlans() {
    std::vector<HousePlan> plans;
    for (const AnnexSide side : {AnnexSide::Left, AnnexSide::Right, AnnexSide::Back})
        for (const Annex what : {Annex::Room, Annex::Bedroom, Annex::Washroom}) plans.push_back(HousePlan{}.with(side, what));
    const HousePlan round = HousePlan{}.with(AnnexSide::Left, Annex::Bedroom).with(AnnexSide::Right, Annex::Washroom).with(AnnexSide::Back, Annex::Bedroom);
    plans.insert(plans.end(), {round, HousePlan{}.withFloors(1), HousePlan{}.withFloors(2), round.withFloors(1), round.withFloors(2), HousePlan{}.with(AnnexSide::Back, Annex::Room).withFloors(1)});
    int faults = 0, tried = 0;
    for (const HouseType& h : houseTypes()) {
        if (!extendable(h)) {
            check(!possible(h, round), "only homes can be added to");
            continue;
        }
        const auto beds = [](const HouseType& x) { return std::ranges::count_if(x.furniture, sleptIn, &Furnishing::kind); };
        for (const HousePlan plan : plans) {
            if (!possible(h, plan)) continue;
            const HouseType x = extended(h, plan);
            faults += examineHouse(x, std::format("{} with plan {:#04x}", h.id, plan.code), false);
            check(x.storeys == h.storeys + plan.floors() && x.storeys <= kMostFloors, "it has as many floors as were asked for");
            int rooms = 0;
            for (const AnnexSide side : {AnnexSide::Left, AnnexSide::Right, AnnexSide::Back}) rooms += plan.annex(side) == Annex::Bedroom;
            if (beds(x) < beds(h) + rooms) std::printf("  %s, plan %#04x: %td beds, of %td and %d new ones\n", h.id.c_str(), plan.code, beds(x), beds(h), rooms), ++faults;
            ++tried;
        }
    }
    std::printf("  %d houses tried\n", tried);
    check(faults == 0, "all of them are in order");
    // Kept for good
    const HouseType& cabin = *std::ranges::find(houseTypes(), "settler's cabin", &HouseType::id);
    const HouseType* kept = planned(cabin, round);
    check(kept && kept == planned(cabin, round) && houseType(kept->outside) == kept && planned(cabin, {}) == &cabin, "the same house is the same house");
    check(kept && !buildPropMesh(kept->outside, 0).indices.empty() && !buildPropMesh(kept->inside(), 0).indices.empty(), "and has a shape, inside and out");
    const uint16_t kind = buildableIndex("house:settler's cabin");
    check(&buildableAs(kind, round.code) == &buildableAs(kind, round.code) && buildableAs(kind, round.code).half.x > buildables()[kind].half.x + 2.0f, "it takes up more ground");
}

// Walks into houses that stand in villages: up the steps, through the door, about the room, up any stairs and out again.
void visits() {
    std::map<PropKind, int> seen, entered, left;
    int climbed = 0, stairs = 0, escaped = 0, sunk = 0, crowded = 0;
    const auto walkThrough = [&](Tank& t, const IslandLayout& layout, bool village) {
        std::vector<std::pair<glm::vec2, float>> plots;
        for (const PlacedProp& prop : layout.props) {
            const HouseType* h = houseType(prop.kind);
            if (!h) continue;
            const glm::vec3 origin{prop.instance.positionScale};
            const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
            const Solid frame{origin, {}, yaw};
            for (const auto& [p, r] : plots) crowded += village && glm::length(p - glm::vec2(origin.x, origin.z)) < r + glm::length(h->half);
            plots.emplace_back(glm::vec2(origin.x, origin.z), glm::length(h->half));
            for (const float x : {-1.0f, 0.0f, 1.0f})
                for (const float z : {-1.0f, 0.0f, 1.0f}) {
                    const glm::vec2 p = glm::vec2(origin.x, origin.z) + frame.directionToWorld({x * h->half.x, z * h->half.y});
                    sunk += t.sim.world->height(p) > origin.y + h->floor - 0.05f;
                }
            if (++seen[prop.kind] > 3) continue;
            PlayerState p;
            auto go = [&](glm::vec2 local, float seconds) {
                const glm::vec2 goal = glm::vec2(origin.x, origin.z) + frame.directionToWorld(local);
                for (float s = 0.0f; s < seconds; s += kPlayerStep) {
                    const glm::vec2 to = goal - glm::vec2(p.position.x, p.position.z);
                    if (glm::length(to) < 0.15f) return true;
                    PlayerInput in;
                    in.yaw = std::atan2(to.x, to.y);
                    in.moveY = 1.0f;
                    t.time += static_cast<double>(kPlayerStep);
                    t.sim.prefetch(p.position, true);
                    t.sim.sea->setTime(t.time);
                    stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
                }
                return false;
            };
            const float door = h->mainDoor().at, edge = h->half.y + h->porch, out = edge + 0.32f * (h->floor / 0.24f) + 1.1f;
            const glm::vec2 start = glm::vec2(origin.x, origin.z) + frame.directionToWorld({door, out});
            p.position = {start.x, t.sim.world->height(start) + 0.1f, start.y};
            const bool in = go({door, h->half.y - 0.75f}, 8.0f) && std::abs(p.position.y - origin.y - h->floor) < 0.1f;
            entered[prop.kind] += in;
            if (!in) {
                const glm::vec2 l = frame.toLocal({p.position.x, p.position.z});
                std::printf("  %s: stuck at (%.2f, %.2f, %.2f)\n", h->id.c_str(), d(l.x), d(p.position.y - origin.y), d(l.y));
                continue;
            }
            if (h->stairs) {
                ++stairs;
                const HouseStairs& st = *h->stairs;
                const float end = st.foot + st.direction * (st.run * static_cast<float>(st.risers) + 0.5f);
                go({st.foot - st.direction * 0.45f, st.z + 0.9f}, 8.0f);
                go({st.foot - st.direction * 0.35f, st.z}, 5.0f);
                if (go({end, st.z}, 8.0f) && go({end, 0.3f}, 5.0f) && std::abs(p.position.y - origin.y - h->level(1)) < 0.1f) ++climbed;
                else std::printf("  stairs: got to %.2f m\n", d(p.position.y - origin.y));
                go({end, st.z}, 5.0f), go({st.foot - st.direction * 0.35f, st.z}, 8.0f), go({st.foot - st.direction * 0.45f, st.z + 0.9f}, 4.0f);
            }
            go({door, h->half.y - 0.75f}, 8.0f);
            // Run into the walls in all directions: the only way out is the door
            const PlayerState home = p;
            for (int way = 0; way < 24; ++way) {
                p = home;
                bool outside = false;
                for (int i = 0; i < 150 && !outside; ++i) {
                    PlayerInput run;
                    run.yaw = yaw + 0.2618f * static_cast<float>(way) + (i > 75 ? 0.9f : 0.0f);
                    run.moveY = 1.0f;
                    run.buttons = static_cast<uint8_t>(buttons::Run | (i % 40 == 0 ? buttons::Jump : 0));
                    stepPlayer(p, run, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
                    const glm::vec2 l = frame.toLocal({p.position.x, p.position.z});
                    outside = std::abs(l.x) > h->half.x || std::abs(l.y) > h->half.y;
                    if (outside && (l.y < h->half.y - 0.1f || std::abs(l.x - door) > 0.5f * h->mainDoor().width + 0.3f)) {
                        ++escaped;
                        std::printf("  %s: through the wall at (%.2f, %.2f), %.2f m above the floor\n", h->id.c_str(), d(l.x), d(l.y), d(p.position.y - origin.y - h->floor));
                    }
                }
            }
            p = home;
            if (go({door, out}, 8.0f)) ++left[prop.kind];
            else {
                const glm::vec2 l = frame.toLocal({p.position.x, p.position.z});
                std::printf("  %s: not out again, at (%.2f, %.2f, %.2f), the way out at (%.2f, %.2f), %.2f m above the sea\n", h->id.c_str(), d(l.x), d(p.position.y - origin.y), d(l.y), d(door), d(out), d(p.position.y));
            }
        }
    };
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        SessionConfig c;
        c.world.seed = seed * 977;
        c.world.villageHouses = {10, 12};
        if (seed == 4) c.world.homeRadius = 620.0f; // a large harbour
        Tank t(c);
        for (int cell = 0; cell < 25; ++cell) {
            const auto island = t.sim.world->islandInCell(cell % 5 - 2, cell / 5 - 2);
            if (!island || !island->village) continue;
            const auto layout = t.sim.colliders->layout(*island);
            walkThrough(t, *layout, true);
        }
    }
    { // Settlers' houses stand in no village, only where a crew builds them
        Tank t{SessionConfig{}};
        Adventure purse(1);
        Homesteads lands(purse);
        lands.attach(t.sim);
        const auto found = nearestLanding(*t.sim.world, {0.0f, 0.0f});
        if (!found || !showHomestead(lands, *t.sim.world, found->first, found->second, true)) return check(false, "an island can be settled");
        const auto& [island, at] = *found;
        const glm::vec2 along{at.sea.y, -at.sea.x};
        bool built = false;
        for (float back = 14.0f; back < 60.0f && !built; back += 4.0f)
            for (float side = -30.0f; side <= 30.0f && !built; side += 5.0f)
                built = lands.put(island.cellX, island.cellZ, "house:settler's house", at.office - at.sea * back + along * side, at.yaw) != 0;
        check(built, "there is room for a settler's house");
        walkThrough(t, *t.sim.colliders->layout(island), false);
    }
    { // The main building there, in every size and style
        Tank t{SessionConfig{}};
        Adventure purse(1);
        Homesteads lands(purse);
        lands.attach(t.sim);
        const auto found = nearestLanding(*t.sim.world, {0.0f, 0.0f});
        if (!found || !lands.settle(found->first, found->second.office, found->second.yaw)) return check(false, "an island can be settled");
        for (const Office& o : offices()) {
            const Obstacle why = lands.office(found->first.cellX, found->first.cellZ, o.house);
            check(why == Obstacle::None, std::format("there is room for a {}: {}", o.house, obstacleText(why)));
            t.sim.colliders->forget(); // the walls of the one before
            walkThrough(t, *t.sim.colliders->layout(found->first), false);
        }
        for (const char* what : {"house:schoolhouse", "house:museum"}) { // only in towns of one's own
            uint16_t id = 0;
            for (float back = 12.0f; back < 90.0f && !id; back += 4.0f)
                for (float side = -40.0f; side < 41.0f && !id; side += 5.0f) id = lands.put(found->first.cellX, found->first.cellZ, what, found->second.office - found->second.sea * back + glm::vec2(found->second.sea.y, -found->second.sea.x) * side, found->second.yaw);
            check(id != 0, std::format("there is room for a {}", what));
        }
        t.sim.colliders->forget();
        walkThrough(t, *t.sim.colliders->layout(found->first), false);
    }
    int visited = 0, in = 0, gone = 0;
    for (const auto& [kind, n] : seen) {
        std::printf("  %-16s %3d built, %d of %d entered\n", propDef(kind).name, n, entered[kind], std::min(n, 3));
        visited += std::min(n, 3), in += entered[kind], gone += left[kind];
    }
    check(seen.size() == houseTypes().size(), "every kind of house is built somewhere");
    check(in == visited && gone == visited, "one can walk into every house and out again");
    check(stairs > 0 && climbed == stairs, "and up the stairs");
    check(escaped == 0, "but not through the walls");
    check(sunk == 0 && crowded == 0, "they stand clear of the ground and of each other");
}

void mooring(uint16_t type, float swell, WeatherMode weather) {
    SessionConfig c;
    c.sea.waves.amplitudeScale = swell;
    c.sea.weather.mode = c.sea.weather.previous = weather;
    Tank t(c);
    const Berth berth = *t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0))->berth;
    const glm::vec3 out{berth.out.x, 0.0f, berth.out.y};
    t.sim.prefetch(berth.edge, true);
    t.boat.type = type;
    moorAlongside(t.boat, berth, *t.sim.colliders);
    const BoatType& spec = t.boat.spec();
    const float beam = boatModel(type).halfBeam;
    t.boat.lines = {};
    t.boat.position += out * 5.0f; // lying five metres off, lines on deck
    t.sim.prefetch(t.boat.position, true);
    auto gap = [&] { return glm::dot(t.boat.position - berth.edge, out) - beam; };
    auto askew = [&] { return glm::degrees(std::acos(std::min(std::abs(glm::dot(t.boat.rotation * glm::vec3(1, 0, 0), out)), 1.0f))); };

    // From the rail: one line. From the pier: the other.
    PlayerState p;
    p.boat = 1;
    p.position = spec.cleats[0] - glm::vec3(0.7f, 1.0f, 0.0f);
    p.grounded = true;
    auto action = reachableMooring(p, {&t.boat, 1}, *t.sim.colliders);
    check(action && !action->castOff && action->line == 0, "a line can be thrown from the rail");
    if (!action) return;
    applyMooring(t.boat, *action);
    action = reachableMooring(p, {&t.boat, 1}, *t.sim.colliders);
    check(action && action->castOff, "and cast off again there");
    std::vector<glm::vec3> posts;
    const glm::vec3 bow = t.boat.toWorld(spec.cleats[2]);
    t.sim.colliders->gatherPosts({bow.x, bow.z}, kThrow, posts);
    p = {};
    float nearest = 1e9f;
    for (const glm::vec3& post : posts)
        if (const float l = glm::length(post - bow); l < nearest) nearest = l, p.position = post - glm::vec3(0, 0.36f, 0) - out * 0.6f;
    action = reachableMooring(p, {&t.boat, 1}, *t.sim.colliders);
    check(action && !action->castOff, "a line can be made fast from the pier");
    if (!action) return;
    applyMooring(t.boat, *action);
    check(linesTied(t.boat) == 2, "two lines out");

    t.run(40.0f);
    std::printf("  hauled in: %.2f m off the pier, %.1f deg askew, %.2f m/s\n", d(gap()), d(askew()), d(glm::length(t.boat.velocity)));
    check(gap() > -0.7f && gap() < 1.5f && askew() < (weather == WeatherMode::Storm ? 15.0f : 8.0f), "she is hauled alongside");

    float worstOff = 0, deepest = 0, tilt = 0, along = 0;
    const glm::vec3 start = t.boat.position, side{-out.z, 0, out.x};
    t.run(60.0f, [&] {
        worstOff = std::max(worstOff, gap()), deepest = std::min(deepest, gap()), tilt = std::max(tilt, t.tilt());
        along = std::max(along, std::abs(glm::dot(t.boat.position - start, side)));
    });
    std::printf("  a minute at the pier: %.2f .. %.2f m off, %.2f m along it, tilt up to %.1f deg\n", d(deepest), d(worstOff), d(along), d(tilt));
    check(worstOff < 2.5f && deepest > -1.2f && along < 3.0f, "and stays there");
    check(tilt < 40.0f, "without rolling her rail under");

    // Between ship and pier on foot
    glm::vec3 stand = spec.ladders[0].foot;
    PlayerState w;
    w.boat = 1;
    w.position = {spec.cleats[0].x - 1.6f, spec.ladders[0].top, stand.z};
    w.grounded = true;
    auto walk = [&](glm::vec3 toward, float moveY = 1.0f) {
        t.run(kPlayerStep);
        PlayerInput in;
        in.sequence = 1;
        in.frame = w.boat;
        in.yaw = std::atan2(toward.x, toward.z) - (w.boat ? t.boat.heading() : 0.0f);
        in.moveY = moveY;
        stepPlayer(w, in, {{&t.boat, 1}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
    };
    int steps = 0;
    for (; steps < 600 && !(w.boat == 0 && w.grounded); ++steps) walk(-out);
    std::printf("  ashore after %.1f s at y %.2f\n", steps / 60.0, d(w.position.y));
    check(w.boat == 0 && w.mode == PlayerMode::Walk && w.position.y > kPierDeck - 0.1f, "one can step off onto the pier");
    for (int i = 0; i < 15 && glm::dot(berth.edge - w.position, out) < 1.4f; ++i) walk(-out); // from a high deck one lands further in, and it is a narrow pier
    for (steps = 0; steps < 900 && !(w.boat == 1 && w.mode == PlayerMode::Walk && w.grounded); ++steps) {
        glm::vec3 to = w.boat ? out : t.boat.toWorld({stand.x, 0, stand.z}) - w.position;
        to.y = 0;
        if (glm::length(to) < 0.5f) to = out;
        walk(to);
    }
    std::printf("  aboard after %.1f s at y %.2f\n", steps / 60.0, d(w.position.y));
    check(w.boat == 1 && w.mode == PlayerMode::Walk && w.grounded && std::abs(w.position.y - spec.ladders[0].top) < 0.4f, "and back aboard");

    for (auto& sail : t.boat.sails) sail.lowered = 1.0f;
    const glm::vec3 held = t.boat.position;
    t.run(20.0f);
    const float strained = glm::length(t.boat.position - held);
    for (size_t i = 0; i < spec.cleats.size(); ++i) applyMooring(t.boat, {1, static_cast<uint8_t>(i), true, {}});
    check(linesTied(t.boat) == 0, "all lines cast off");
    t.run(30.0f, [&] { t.sim.prefetch(t.boat.position); });
    const float gone = glm::length(t.boat.position - held);
    std::printf("  under full sail: held within %.1f m, then sailed %.0f m\n", d(strained), d(gone));
    check(strained < 6.0f && gone > 40.0f, "the lines hold her under sail, and let her go");
}
void mooringSloop() {
    std::printf(" calm\n");
    mooring(0, 0.5f, WeatherMode::Clear);
    std::printf(" storm\n");
    mooring(0, 1.0f, WeatherMode::Storm);
}
void mooringBig(std::string_view id) {
    std::printf(" calm\n");
    mooring(shipType(id), 0.5f, WeatherMode::Clear);
    std::printf(" storm\n");
    mooring(shipType(id), 1.0f, WeatherMode::Storm);
}
void mooringGalleon() { mooringBig("galleon"); }
void mooringBarge() { mooringBig("barge"); }
void mooringJunk() { mooringBig("junk"); }
void mooringGreatBritain() { mooringBig("great-britain"); }
void mooringRoyalClipper() { mooringBig("royal-clipper"); }

void grounding() {
    SessionConfig c;
    Tank t(c);
    const Island island = *t.sim.world->islandInCell(0, 0);
    const glm::vec2 side{-island.villageDir.y, island.villageDir.x};
    glm::vec2 p = island.center + side * (island.radius + 170.0f);
    t.boat.position = {p.x, 0.0f, p.y};
    t.sim.prefetch(t.boat.position, true);
    t.sim.prefetch({island.center.x, 0, island.center.y}, true);
    t.boat.rotation = glm::angleAxis(std::atan2(-side.x, -side.y), glm::vec3(0, 1, 0));
    t.boat.sails[0].lowered = 1.0f;
    float maxTilt = 0, fastest = 0;
    t.run(90.0f, [&] {
        maxTilt = std::max(maxTilt, t.tilt());
        fastest = std::max(fastest, glm::length(t.boat.velocity));
        t.sim.prefetch(t.boat.position, true);
    });
    const float bed = t.sim.world->height(glm::vec2(t.boat.position.x, t.boat.position.z));
    std::printf("  ran aground on a bed of %.2f m, tilt up to %.0f deg, speed %.2f, fastest %.1f, y %.2f\n", d(bed), d(maxTilt), d(glm::length(t.boat.velocity)), d(fastest), d(t.boat.position.y));
    check(bed > -4.0f && bed < 1.0f, "stops at the beach, not on top of the island");
    check(maxTilt < 45.0f && fastest < 15.0f, "without being thrown about");
}

struct Walker {
    Walker(Tank& tank) : t(tank) { placeOnBoat(p, t.boat, 0); }
    void step(float moveX, float moveY, float yaw, uint8_t pressed = 0) {
        t.run(kPlayerStep);
        PlayerInput in;
        in.sequence = 1;
        in.frame = p.boat;
        in.yaw = yaw;
        in.moveX = moveX;
        in.moveY = moveY;
        in.buttons = pressed;
        const std::array<BoatState, 1> boats{t.boat};
        stepPlayer(p, in, {boats, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
    }
    Tank& t;
    PlayerState p;
};

void walking() {
    Tank t(openSea(1.5f));
    t.boat.sails[0].lowered = 1.0f;
    Walker w(t);
    float moved = 0;
    const glm::vec3 start = w.p.position;
    for (int i = 0; i < 1200; ++i) {
        w.step(0, 0, 0);
        moved = std::max(moved, glm::length(w.p.position - start));
    }
    check(moved < 0.02f && w.p.boat == 1, "stands still on a rolling deck");
    // Wander about: nobody walks through the bulwarks, except at the gates.
    bool left = false;
    for (int i = 0; i < 6000; ++i) {
        const float yaw = 0.7f * static_cast<float>(i / 100);
        w.step(0, 1, yaw, buttons::Run);
        if (w.p.boat == 0) {
            const glm::vec3 local = t.boat.toLocal(w.p.position);
            if (local.z < -2.3f || local.z > -0.6f) left = true;
            placeOnBoat(w.p, t.boat, 0);
        }
    }
    check(!left, "is kept aboard by the bulwarks");
    placeOnBoat(w.p, t.boat, 0);
    for (int i = 0; i < 240; ++i) w.step(0, 1, std::atan2(0.0f - w.p.position.x, -5.4f - w.p.position.z) + (w.p.position.z > -3.4f ? 0.0f : 0.0f));
    std::printf("  went aft to (%.2f, %.2f, %.2f)\n", d(w.p.position.x), d(w.p.position.y), d(w.p.position.z));
    check(w.p.position.y > 1.8f, "climbs the step to the quarterdeck");
    w.p.position = t.boat.spec().stations[0].stand + glm::vec3(0.4f, 0, 0);
    w.step(0, 0, 0, buttons::Use);
    check(w.p.station == 0, "takes the helm");
    w.step(0, 0, 0, buttons::Use);
    check(w.p.station == -1, "leaves the helm");
}

// --- Rowing boats

void rowboat() {
    const uint16_t type = tenderType();
    const BoatType& spec = boatTypes()[type];
    const auto row = [&](Tank& t, float seconds, glm::vec2 axes, int rowers = 1, const std::function<void()>& each = {}) {
        t.run(seconds, [&] {
            for (int i = 0; i < rowers; ++i) operateStation(t.boat, spec.stations[static_cast<size_t>(i)], axes, kBoatStep);
            if (each) each();
        });
    };
    {
        Tank t(openSea(0.0f));
        t.boat = makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, 0.4f);
        t.run(8.0f);
        std::printf("  %.0f kg, afloat y %+.3f, tilt %.1f\n", d(boatModel(type).mass), d(t.boat.position.y), d(t.tilt()));
        check(std::abs(t.boat.position.y) < 0.06f && t.tilt() < 2.0f, "she floats at her waterline");
        row(t, 14.0f, {0.0f, 1.0f});
        const float one = t.speed();
        row(t, 14.0f, {0.0f, 1.0f}, 2);
        const float two = t.speed();
        t.run(14.0f);
        const float glides = t.speed();
        row(t, 10.0f, {0.0f, -1.0f});
        const float back = t.speed(), heading = t.boat.heading();
        row(t, 1.0f, {1.0f, 0.0f});
        const float turned = std::remainder(t.boat.heading() - heading, glm::two_pi<float>());
        std::printf("  one rower %.1f m/s, two %.1f, left alone %.1f, astern %.1f, turns %.2f rad in the first second\n", d(one), d(two), d(glides), d(back), d(turned));
        check(one > 3.2f && one < 5.0f && two > one + 0.5f && two < 7.0f, "one rows her faster than anybody swims, two faster still");
        check(std::abs(glides) < 0.8f && back < -2.0f, "she loses her way, and goes astern");
        check(turned < -0.2f && turned > -1.6f, "and turns to starboard on the spot");
    }
    for (const auto& [name, waves, mode] : {std::tuple("waves", 1.5f, WeatherMode::Clear), std::tuple("storm", 1.0f, WeatherMode::Storm)}) {
        SessionConfig c = openSea(waves);
        c.sea.weather.mode = c.sea.weather.previous = mode;
        Tank t(c);
        t.boat = makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, 0.4f);
        float tilt = 0.0f, fastest = 0.0f, off = 0.0f, time = 0.0f;
        row(t, 40.0f, {0.0f, 1.0f}, 1, [&] {
            if ((time += kBoatStep) < 5.0f) return;
            tilt = std::max(tilt, t.tilt()), fastest = std::max(fastest, glm::length(t.boat.velocity));
            off = std::max(off, std::abs(t.boat.position.y - t.sim.sea->height({t.boat.position.x, t.boat.position.z})));
        });
        std::printf("  %s: tilt up to %.0f deg, fastest %.1f m/s, up to %.2f m from the surface\n", name, d(tilt), d(fastest), d(off));
        check(tilt < 65.0f && fastest < 16.0f && off < 1.6f, std::string("she rides the ") + name);
    }
    { // onto the beach, and off it
        SessionConfig c;
        c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
        Tank probe(c);
        const Island home = *probe.sim.world->islandInCell(0, 0);
        int landed = 0, stayed = 0, left = 0, sides = 0;
        for (int side = 0; side < 16; ++side) {
            const float a = 0.39f * static_cast<float>(side);
            const glm::vec2 out{std::cos(a), std::sin(a)};
            float r = 1.6f * home.radius;
            while (r > 0.0f && probe.sim.world->height(home.center + out * r) < -2.5f) r -= 2.0f;
            const glm::vec2 from = home.center + out * r;
            probe.sim.prefetch({from.x, 0.0f, from.y}, true);
            std::vector<Solid> rocks;
            for (float in = -10.0f; in < 40.0f; in += 5.0f) probe.sim.colliders->gather(from - out * in, 4.0f, rocks);
            if (!rocks.empty()) continue;
            ++sides;
            Tank& t = probe;
            t.boat = makeBoat(type, 1, {from.x, 0.0f, from.y}, std::atan2(-out.x, -out.y));
            row(t, 25.0f, {0.0f, 1.0f});
            const glm::vec3 lies = t.boat.position;
            const float bed = t.sim.world->height({lies.x, lies.z});
            t.run(15.0f);
            const float moved = glm::length(glm::vec2(t.boat.position.x - lies.x, t.boat.position.z - lies.z));
            row(t, 15.0f, {0.0f, -1.0f});
            const float off = glm::length(glm::vec2(t.boat.position.x - lies.x, t.boat.position.z - lies.z));
            std::printf("  side %d: aground over %.2f m, moved %.2f m, then %.1f m off\n", side, d(bed), d(moved), d(off));
            landed += bed > -0.9f && bed < 1.5f, stayed += moved < 1.5f, left += off > 8.0f;
        }
        check(sides >= 2 && landed == sides, "she runs up on the beach");
        check(stayed == sides, "stays there while they are away");
        check(left == sides, "and can be rowed off it");
    }
}

// On every ship: the rope at the stern is within reach, and one gets down into a rowing boat by the ladder and up again.
void rowboatAboard() {
    Tank t(openSea(0.0f));
    for (uint16_t type = 0; type < shipTypes().size(); ++type) {
        const BoatType& spec = shipTypes()[type];
        std::array<BoatState, 2> boats{makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f), makeBoat(tenderType(), 2, {4000.0f, 0.0f, 4000.0f}, 0.3f)};
        BoatState &ship = boats[0], &tender = boats[1];
        const auto step = [&](PlayerState& p, glm::vec2 move, float yaw, uint8_t pressed = 0) {
            PlayerInput in;
            in.sequence = 1, in.frame = p.boat, in.yaw = yaw, in.moveX = move.x, in.moveY = move.y, in.buttons = pressed;
            stepPlayer(p, in, {boats, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
        };
        const auto& ties = tiePoints(type);
        tender.position = ship.toWorld({ties[0].at.x, 0.0f, ties[0].at.z - 9.0f});
        std::optional<glm::vec3> stood;
        for (float x = -3.0f; x <= 3.0f && !stood; x += 0.25f)
            for (float z = 0.2f; z < 2.0f && !stood; z += 0.2f) {
                PlayerState p;
                p.boat = 1, p.position = ties[0].at + glm::vec3(x, 0.4f, z);
                for (int i = 0; i < 60; ++i) step(p, {}, 0.0f);
                if (p.boat != 1 || !p.grounded) continue;
                if (const auto a = reachableTender(p, boats); a && a->kind == TenderAction::Kind::Tie && a->point == 0) stood = p.position;
            }
        check(stood.has_value(), spec.id + ": one can throw a rope from her stern");
        if (stood) {
            applyTender(boats, {TenderAction::Kind::Tie, 2, 1, 0});
            PlayerState p;
            p.boat = 1, p.position = *stood, p.grounded = true;
            const auto a = reachableTender(p, boats);
            check(a && a->kind == TenderAction::Kind::CastOff, spec.id + ": and cast it off");
        }
        for (size_t i = 1; i < ties.size(); ++i) {
            if (ties[i].ladder < 0) continue;
            const LadderSpec& l = spec.ladders[static_cast<size_t>(ties[i].ladder)];
            const float side = l.foot.x > 0.0f ? 1.0f : -1.0f, in = std::atan2(l.inward.x, l.inward.y);
            tender.tow = {};
            tender.position = ship.toWorld({ties[0].at.x, 0.0f, ties[0].at.z - 9.0f});
            applyTender(boats, {TenderAction::Kind::Tie, 2, 1, 0});
            PlayerState p;
            p.boat = 1, p.position = {l.foot.x + 0.9f * l.inward.x, l.top + 0.02f, l.foot.z}, p.grounded = true;
            const auto bring = reachableTender(p, boats);
            check(bring && bring->kind == TenderAction::Kind::Bring && bring->point == i, spec.id + ": from the ladder she is brought there");
            tender.position = ship.toWorld({l.foot.x + side * 0.9f, 0.0f, l.foot.z - 0.6f});
            step(p, {}, in, buttons::Use);
            const bool climbs = p.mode == PlayerMode::Climb;
            for (int k = 0; k < 400 && p.boat == 1; ++k) step(p, {}, in);
            for (int k = 0; k < 60; ++k) step(p, {}, in);
            const bool down = p.boat == 2 && p.mode == PlayerMode::Walk && p.grounded;
            for (int k = 0; k < 500 && p.boat != 1; ++k) step(p, {0.0f, 1.0f}, in);
            for (int k = 0; k < 400 && p.mode == PlayerMode::Climb; ++k) step(p, {}, in);
            for (int k = 0; k < 60; ++k) step(p, {}, in);
            if (!climbs || !down || p.boat != 1) std::printf("  %s ladder %zu: climbs %d down %d, now on %d at (%.2f, %.2f, %.2f)\n", spec.id.c_str(), i, climbs, down, p.boat, d(p.position.x), d(p.position.y), d(p.position.z));
            check(climbs && down, spec.id + ": down the ladder into the rowing boat");
            check(p.boat == 1 && p.mode == PlayerMode::Walk && std::abs(p.position.y - l.top) < 0.6f, spec.id + ": and up again");
        }
        if (type != 0) continue;
        tender.tow = {}, tender.position = {4100.0f, 0.0f, 4000.0f}; // out of the water, and over the side
        PlayerState p;
        p.position = tender.toWorld({2.2f, -1.38f, 0.0f}), p.mode = PlayerMode::Swim;
        const float towards = tender.heading() - glm::half_pi<float>();
        for (int k = 0; k < 600 && !(p.boat == 2 && p.grounded); ++k) step(p, {0.0f, 1.0f}, towards);
        check(p.boat == 2, "a swimmer climbs in");
        step(p, {}, 0.0f);
        const auto rest = p.position;
        for (int k = 0; k < 600; ++k) step(p, {0.0f, 1.0f}, 0.05f * static_cast<float>(k / 20));
        check(p.boat == 2, "and does not fall out by walking about");
        p.position = rest;
        for (int k = 0; k < 120 && p.boat == 2; ++k) step(p, {0.0f, 1.0f}, glm::half_pi<float>(), k % 30 == 0 ? buttons::Jump : uint8_t{0});
        check(p.boat == 0, "but can jump out");
    }
}

// Behind a ship under full sail, with a real server
void rowboatTow() {
    std::mutex mutex; // outlives the threads
    std::vector<std::jthread> threads;
    for (const std::string_view id : {"sloop", "galleon", "great-britain"})
        threads.emplace_back([&, id] {
            SessionConfig c = openSea(1.0f);
            c.ship = shipType(id);
            GameServer server(c);
            if (!server.start(0)) return check(false, "server starts");
            server.modifyBoats([](std::vector<BoatState>& boats) {
                BoatState &ship = boats[0], &tender = boats[1];
                ship.holding = false, ship.cable = 0.0f, ship.position = {6000.0f, 0.0f, 6000.0f};
                for (SailState& s : ship.sails) s.lowered = 1.0f;
                streamAstern(tender, ship, 0);
            });
            JobSystem jobs{1};
            GameClient client(jobs);
            client.connect({0x7f000001, server.port()}, "Tester");
            float longest = 0.0f, fastest = 0.0f, tilt = 0.0f, stern = 1e9f;
            for (int i = 0; i < 3500; ++i) {
                nextStep();
                client.update(0.01f, {});
                if (i % 5 != 0 || i < 300) continue;
                const auto boats = server.boatsAt(server.time());
                const BoatState &ship = boats[0], &tender = boats[1];
                longest = std::max(longest, glm::length(ship.toWorld(tiePoints(ship.type)[0].at) - tender.toWorld(tender.spec().ring)) - tender.tow.length);
                fastest = std::max(fastest, glm::length(tender.velocity));
                tilt = std::max(tilt, glm::degrees(std::acos(std::clamp((tender.rotation * glm::vec3(0, 1, 0)).y, -1.0f, 1.0f))));
                stern = std::min(stern, ship.spec().hull.zMin() - ship.toLocal(tender.position).z);
            }
            const auto boats = server.boatsAt(server.time());
            const float speed = glm::length(boats[0].velocity);
            std::scoped_lock lock(mutex);
            std::printf("  %s: %.1f m/s, rope stretched %.2f m at most, boat up to %.1f m/s, %.0f deg, never nearer than %.1f m astern\n", std::string(id).c_str(), d(speed), d(longest), d(fastest), d(tilt), d(stern));
            check(speed > 4.0f && boats[1].tow.ship == boats[0].id && longest < 2.5f, std::string(id) + ": tows her");
            check(fastest < speed + 9.0f && tilt < 70.0f && stern > 2.0f, std::string(id) + ": quietly astern");
        });
}

// Hauled round from the stern to the ladder of a ship at anchor; left behind; and up onto a pier.
void rowboatErrands() {
    std::mutex mutex; // outlives the threads
    std::vector<std::jthread> threads;
    for (const std::string_view id : {"sloop", "galleon", "barge", "junk", "war-galleon", "great-britain"})
        threads.emplace_back([&, id] {
            SessionConfig c = openSea(0.7f);
            c.ship = shipType(id);
            GameServer server(c);
            if (!server.start(0)) return check(false, "server starts");
            const auto& ties = tiePoints(c.ship);
            for (size_t point = 1; point < 3; ++point) {
                server.modifyBoats([&](std::vector<BoatState>& boats) {
                    streamAstern(boats[1], boats[0], 0);
                    applyTender(boats, {TenderAction::Kind::Bring, boats[1].id, boats[0].id, static_cast<uint8_t>(point)});
                });
                const LadderSpec& l = shipTypes()[c.ship].ladders[static_cast<size_t>(ties[point].ladder)];
                float took = 0.0f;
                bool there = false;
                for (; took < 60.0f && !there; took += 0.1f) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    const auto boats = server.boatsAt(server.time());
                    there = tenderBeside(boats, boats[0].toWorld({l.foot.x, 0.0f, l.foot.z}), 2.0f) != nullptr;
                }
                int near = 0;
                for (int i = 0; i < 80; ++i) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    const auto boats = server.boatsAt(server.time());
                    near += tenderBeside(boats, boats[0].toWorld({l.foot.x, 0.0f, l.foot.z}), 2.0f) != nullptr;
                }
                std::scoped_lock lock(mutex);
                std::printf("  %s, ladder %zu: there in %.0f s, then within reach %d %% of the time\n", std::string(id).c_str(), point, d(took), near * 100 / 80);
                check(there && near > 60, std::string(id) + ": she is brought to the ladder, and lies there");
            }
        });
    threads.clear();

    SessionConfig c;
    c.world.homeVillage = true;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    c.docked = true;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    for (int i = 0; i < 200; ++i) nextStep(), client.update(0.01f, {});
    server.modifyBoats([](std::vector<BoatState>& boats) {
        boats[1].tow = {}, boats[1].stray = 1e3f;
        boats[1].position += glm::vec3(600.0f, 0.0f, 0.0f);
    });
    for (int i = 0; i < 50; ++i) nextStep(), client.update(0.01f, {});
    const auto boats = server.boatsAt(server.time());
    check(client.playing() && boats[1].tow.ship == boats[0].id && glm::length(boats[1].position - boats[0].position) < 60.0f, "a stray comes home");

    // The pier she lies at: from a boat beside its post
    SimulationWorld sim(c, jobs);
    sim.prefetch(boats[0].position, true);
    const BoatState& ship = boats[0];
    const auto line = std::ranges::find(ship.lines, true, &MooringLine::tied);
    if (line == ship.lines.end()) return check(false, "she is moored");
    int up = 0, tried = 0;
    for (int side = 0; side < 8; ++side) {
        const float a = 0.7854f * static_cast<float>(side);
        for (float r = 0.5f; r < 8.0f; r += 0.25f) { // the edge of the pier that way
            const glm::vec3 at = line->post + glm::vec3(std::sin(a), 0.0f, std::cos(a)) * r;
            std::vector<Solid> solids;
            sim.colliders->gather({at.x, at.z}, 1.2f, solids);
            const auto touches = [&](const Solid& s) { return s.top() > 0.3f && glm::length(glm::max(glm::abs(s.toLocal({at.x, at.z})) - glm::vec2(s.half.x, s.half.z), glm::vec2(0.0f))) < 1.0f; };
            if (std::ranges::any_of(solids, touches) || sim.world->height({at.x, at.z}) > -1.0f) continue;
            const std::array<BoatState, 1> small{makeBoat(tenderType(), 9, {at.x, 0.0f, at.z}, a)};
            PlayerState p;
            p.boat = 9, p.position = {0.0f, -0.08f, 0.0f}, p.grounded = true;
            PlayerInput in;
            in.sequence = 1, in.frame = 9, in.yaw = glm::pi<float>(), in.moveY = 1.0f, in.buttons = buttons::Jump;
            stepPlayer(p, in, {small, *sim.sea, *sim.world, *sim.colliders, {}}, kPlayerStep);
            ++tried;
            up += p.boat == 0 && p.grounded && p.position.y > 0.4f;
            break;
        }
    }
    std::printf("  up onto the pier from %d of %d places\n", up, tried);
    check(tried > 0 && 2 * up >= tried, "one can get up onto a pier");
}

// The harbour master's office in every town, and the boats that lie at the piers there
void harbourOffices() {
    int towns = 0, offices = 0, villages = 0, withBoats = 0;
    std::mutex mutex;
    {
        std::vector<std::jthread> threads;
        for (uint32_t seed = 1; seed <= 6; ++seed)
            threads.emplace_back([&, seed] {
                WorldParams params;
                params.seed = seed * 7919;
                params.homeVillage = true;
                const WorldGenerator world(params);
                std::vector<Island> islands;
                world.islandsInBox(glm::vec2(-5000.0f), glm::vec2(5000.0f), islands);
                for (const Island& is : islands) {
                    if (!is.village) continue;
                    const IslandLayout l = layoutIsland(world, is);
                    const auto master = std::ranges::find(l.people, TownRole::HarbourMaster, &Townsperson::role);
                    const bool town = is.town().pier != PierKind::Plain;
                    float office = 1e9f;
                    for (const PlacedProp& p : l.props)
                        if (p.kind == PropKind::HarbourOffice) office = std::min(office, glm::length(glm::vec2(p.instance.positionScale.x, p.instance.positionScale.z) - glm::vec2(l.piers.front().root.x, l.piers.front().root.z)));
                    std::scoped_lock lock(mutex);
                    ++villages, towns += town, offices += master != l.people.end(), withBoats += !l.boats.empty();
                    check(town || master == l.people.end(), "only towns have one");
                    check((master != l.people.end()) == (office < 1e8f), "an office has its master");
                    if (master != l.people.end()) check(office < 40.0f, "it is by the pier");
                    for (const IslandLayout::BoatPlace& b : l.boats) check(world.height(is, {b.position.x, b.position.z}) < -0.9f, "boats lie in the water");
                }
            });
    }
    std::printf("  %d villages, %d with boats at the pier; %d towns, %d with a harbour master\n", villages, withBoats, towns, offices);
    check(towns > 5 && 20 * offices >= 19 * towns, "towns have a harbour master");
    check(20 * withBoats >= 19 * villages, "every village has boats at its pier");
}

// What the harbour master sells, and what becomes of it
void harbourTrade() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.world.homeRadius = 620.0f, c.world.homeHouses = 50; // as in a game that is hosted
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    c.docked = true;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    auto last = std::chrono::steady_clock::now();
    auto run = [&](float seconds, PlayerControls controls = {}) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (last < until) { // a sleep takes longer than it says: told less than has passed, the client would show things ever later
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const auto now = std::chrono::steady_clock::now();
            client.update(std::chrono::duration<float>(now - std::exchange(last, now)).count(), controls), controls.order = 0, controls.use = false;
        }
    };
    run(4.0f);
    if (!client.playing()) return check(false, "aboard");
    const auto count = [&](auto&& which) { return std::ranges::count_if(client.boats(), which); };
    const auto own = [](const BoatState& b) { return b.spec().tender && (b.refit & kCrewsOwn); };
    const auto pier = [](const BoatState& b) { return isPierBoat(b.id); };
    const auto lying = count(pier);
    std::printf("  %d boats at the piers, %d of our own\n", static_cast<int>(lying), static_cast<int>(count(own)));
    check(lying >= 1 && count(own) == 1, "boats at the piers, and one of our own");
    check(std::ranges::all_of(client.boats(), [&](const BoatState& b) { return !pier(b) || (b.refit == 0 && linesTied(b) == 1); }), "those at the piers are plain ones, and tied up");

    const auto island = client.simulation()->world->islandInCell(0, 0);
    const auto town = client.colliders()->layoutIfReady(*island);
    const auto master = town ? std::ranges::find(town->people, TownRole::HarbourMaster, &Townsperson::role) : std::vector<Townsperson>::const_iterator{};
    if (!town || master == town->people.end()) return check(false, "there is a harbour master at home");
    const auto order = [&](Order what, uint8_t which) { PlayerControls o; o.order = orderFor(what, which); run(0.4f, o); };
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(5000); });
    run(0.3f);
    order(Order::BuyBoat, 0);
    check(client.adventure().yard.boats == 0, "nothing is sold to somebody who is elsewhere");
    server.movePlayer(client.id(), master->position + 2.0f * glm::vec3(std::sin(master->yaw), 0.05f, std::cos(master->yaw)), uint16_t{0});
    run(1.0f);
    check(nearTownsperson(client.predicted(), TownRole::HarbourMaster, client.boats(), *client.simulation()), "one can stand at the counter");
    const uint32_t before = client.adventure().gold;
    order(Order::BuyBoat, 0);
    order(Order::BuyRefit, static_cast<uint8_t>(Refit::Oars));
    order(Order::ChooseLook, lookOf(LookPart::SailColour, 2));
    const uint32_t paid = before - client.adventure().gold;
    check(paid == kBoatPrice + refitType(Refit::Oars).price + choices(LookPart::SailColour)[2].price, "paid what it says");
    check(count(own) == 2 && std::ranges::all_of(client.boats(), [&](const BoatState& b) { return !own(b) || fitted(b.refit, Refit::Oars); }), "two boats of our own, both with better oars");
    check(count(pier) == lying && std::ranges::none_of(client.boats(), [&](const BoatState& b) { return pier(b) && b.refit; }), "those at the piers are as they were");
    order(Order::ChooseLook, lookOf(LookPart::SailColour, 0));
    order(Order::ChooseLook, lookOf(LookPart::SailColour, 2));
    check(before - client.adventure().gold == paid && client.adventure().yard.chosen(LookPart::SailColour) == 2, "changing back and forth costs nothing");
    for (int i = 0; i < 4; ++i) order(Order::BuyBoat, 0);
    check(client.adventure().yard.boats == kMostExtraBoats && count(own) == 1 + kMostExtraBoats, "there is an end to how many she can have");
    order(Order::ChooseLook, 0xff), order(Order::BuyRefit, 99);
    check(client.playing() && client.adventure().yard.sound(), "nonsense is refused");

    // One of the pier's, borrowed: she is missed, but another takes her place, and she is kept while in use
    server.modifyBoats([](std::vector<BoatState>& boats) {
        const auto b = std::ranges::find_if(boats, [](const BoatState& o) { return isPierBoat(o.id); });
        streamAstern(*b, boats.front(), 4);
    });
    run(2.5f);
    check(count(pier) == lying + 1, "another is put where one was taken");

    // All of it is there after a restart
    WorldSave save;
    check(decodeWorldSave(encodeWorldSave(server.save()), save) == LoadResult::Loaded, "saved and read");
    check(save.adventure.state.yard.look == client.adventure().yard.look && save.adventure.state.yard.owned == client.adventure().yard.owned && save.adventure.state.yard.refits == 1 && save.adventure.state.yard.boats == kMostExtraBoats, "with everything bought");
    GameServer second(c);
    check(second.resume(save) && second.start(0), "a second server goes on from it");
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const auto boats = second.boatsAt(second.time());
    check(std::ranges::count_if(boats, own) == 1 + kMostExtraBoats && std::ranges::count_if(boats, pier) >= 1, "with all her boats, and the borrowed one");
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(server.save(), 7), old) == LoadResult::Loaded && old.adventure.state.yard.boats == 0 && old.adventure.state.yard.look == Shipyard{}.look, "worlds from before are still read");
}

// Out of the davits and back, by somebody on deck; and it is all still so after a restart.
void rowboatDavits() {
    SessionConfig c = openSea(0.6f);
    c.ship = shipType("great-britain");
    auto server = std::make_unique<GameServer>(c);
    if (!server->start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server->port()}, "Tester");
    PlayerControls controls;
    const auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, controls);
            controls.use = false;
            nextStep();
        }
    };
    run(2.0f);
    const BoatType& spec = shipTypes()[c.ship];
    const auto tender = [&](size_t i) { return server->boatsAt(server->time())[1 + i]; };
    const auto hers = [](std::span<const BoatState> boats) { return static_cast<size_t>(std::ranges::count_if(boats, [](const BoatState& b) { return !isPierBoat(b.id); })); };
    check(client.playing() && hers(client.boats()) == 1 + spec.davits.size() && spec.davits.size() == 4, "a boat in each pair of davits");
    const auto use = [&] { controls.use = true, run(0.1f); };
    const DavitSpec& davit = spec.davits[0];
    server->movePlayer(client.id(), {davit.stowed.x - 1.5f, davit.stowed.y - 0.5f, davit.stowed.z}, uint16_t{1});
    run(0.5f);
    check(client.tender() && client.tender()->kind == TenderAction::Kind::Lower, "within reach from the deck");
    use();
    float jump = 0.0f, took = 0.0f;
    glm::vec3 last = tender(0).position;
    const auto watch = [&](const auto& done) {
        for (took = 0.0f; took < 30.0f && !done(); took += 0.05f) {
            run(0.05f);
            jump = std::max(jump, glm::length(tender(0).position - last));
            last = tender(0).position;
        }
    };
    watch([&] { return tender(0).hang.ship == 0; });
    std::printf("  lowered in %.1f s, at most %.2f m at a time\n", d(took), d(jump));
    run(2.0f);
    const BoatState afloat = tender(0);
    check(afloat.hang.ship == 0 && afloat.tow.ship == 1 && std::abs(afloat.position.y) < 1.5f, "she is lowered into the water, and stays on a rope");
    const BoatState ship = server->boatsAt(server->time())[0];
    check(std::abs(ship.toLocal(afloat.position).x) > spec.hull.at(davit.stowed.z).halfBeam, "outside the ship");

    WorldSave copy;
    check(decodeWorldSave(encodeWorldSave(server->save()), copy) == LoadResult::Loaded, "she can be saved");
    {
        GameServer next(c);
        check(next.resume(copy) && next.start(0), "and loaded");
        const auto boats = next.boatsAt(next.time());
        check(hers(boats) == 5 && boats[1].tow.ship == boats[0].id && boats[1].hang.ship == 0 && boats[2].hang.ship == boats[0].id && glm::length(boats[1].position - tender(0).position) < 5.0f, "each boat where she was");
    }
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(server->save(), 6), old) == LoadResult::Loaded, "worlds from before there were any can be read");

    check(client.tender() && client.tender()->kind == TenderAction::Kind::Hoist, "she can be hoisted again");
    use();
    last = tender(0).position, jump = 0.0f;
    watch([&] { const BoatState b = tender(0); return b.hang.ship == 1 && b.hang.out <= 0.0f; });
    const BoatState b = tender(0), now = server->boatsAt(server->time())[0];
    std::printf("  hoisted in %.1f s, at most %.2f m at a time, %.3f m from her place\n", d(took), d(jump), d(glm::length(now.toLocal(b.position) - davit.stowed)));
    check(took < 29.0f && glm::length(now.toLocal(b.position) - davit.stowed) < 0.05f && jump < 0.6f, "and stands on deck as before");

    server->movePlayer(client.id(), {0.0f, -0.08f, 0.15f}, tender(0).id); // in the boat herself
    run(0.3f);
    use();
    watch([&] { return tender(0).hang.ship == 0; });
    run(0.5f);
    check(client.predicted().boat == tender(0).id, "with somebody in her");
    use();
    check(client.predicted().station == 1, "who takes the oars");
    use();
    server->movePlayer(client.id(), {0.0f, -0.08f, 1.2f}, tender(0).id);
    run(0.3f);
    check(client.tender().has_value(), "or sees to the rope");
    run(1.0f);
    for (const float z : {0.3f, 1.2f}) {
        server->movePlayer(client.id(), {0.0f, -0.08f, z}, tender(0).id);
        run(0.3f);
        const auto o = client.options();
        check(std::ranges::contains(o.list, Gear::Tender, &Option::gear) && std::ranges::contains(o.list, Gear::Rope, &Option::gear), "under the davits she can be hoisted or cast off, from anywhere in her");
    }
    check(tender(0).tow.ship == 1, "she is still on the rope");
    const auto o = client.options();
    client.choose(static_cast<int>(std::ranges::find(o.list, Gear::Rope, &Option::gear) - o.list.begin()) - static_cast<int>(o.chosen));
    use();
    run(0.5f);
    check(!tender(0).tow.ship && !tender(0).hang.ship, "cast off");
    check(!std::ranges::contains(client.options().list, Gear::Rope, &Option::gear), "and there is no rope any more");
}

// Up to the crow's nest and down again, on every ship.
void rigging() {
    for (uint16_t type = 0; type < shipTypes().size(); ++type) {
        const BoatType& ship = shipTypes()[type];
        Tank t(openSea(1.2f));
        t.boat = makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
        Walker w(t);
        bool up = !ship.nests.empty(), kept = up, down = up, dropped = up;
        for (size_t i = 0; i < ship.ladders.size(); ++i) {
            const LadderSpec& l = ship.ladders[i];
            if (!l.rigging) continue;
            const float out = std::atan2(-l.inward.x, -l.inward.y);
            // Walks to the rail from the middle of the deck
            placeOnBoat(w.p, t.boat, 0);
            w.p.position = {l.foot.x + 2.2f * l.inward.x, l.foot.y, l.foot.z};
            for (int k = 0; k < 150 && reachableRigging(w.p, t.boat) < 0; ++k) w.step(0, 1, out);
            w.step(0, 0, out, buttons::Use);
            if (w.p.mode != PlayerMode::Climb) std::printf("  stood at (%.2f, %.2f, %.2f), foot (%.2f, %.2f, %.2f)\n", d(w.p.position.x), d(w.p.position.y), d(w.p.position.z), d(l.foot.x), d(l.foot.y), d(l.foot.z));
            int steps = 0;
            for (; steps < 900 && w.p.mode == PlayerMode::Climb; ++steps) w.step(0, 1, out);
            for (int k = 0; k < 30; ++k) w.step(0, 0, out);
            const glm::vec3 floor = ship.nests[0].floor;
            up &= w.p.boat == 1 && w.p.grounded && glm::length(w.p.position - floor) < ship.nests[0].radius;
            std::printf("  %s: up in %.1f s, at (%.2f, %.2f, %.2f)\n", ship.id.c_str(), steps / 60.0, d(w.p.position.x), d(w.p.position.y), d(w.p.position.z));
            for (int k = 0; k < 1200; ++k) w.step(0, 1, 0.9f * static_cast<float>(k / 60), buttons::Run); // round and round, against the rail
            kept &= w.p.boat == 1 && std::abs(w.p.position.y - floor.y) < 0.1f;
            w.step(0, 0, out, buttons::Use);
            for (int k = 0; k < 200; ++k) w.step(0, 0, out); // holds on where they are
            const float held = w.p.position.y;
            for (steps = 0; steps < 900 && w.p.mode == PlayerMode::Climb; ++steps) w.step(0, -1, out);
            for (int k = 0; k < 90; ++k) w.step(0, 0, out);
            down &= std::abs(held - l.top) < 0.2f && w.p.boat == 1 && w.p.grounded && w.p.position.y < l.foot.y;
            w.step(0, 0, out, buttons::Use);
            for (int k = 0; k < 100; ++k) w.step(0, 1, out);
            w.step(0, 0, out, buttons::Jump);
            for (int k = 0; k < 150; ++k) w.step(0, 0, out);
            dropped &= w.p.boat == 1 && w.p.grounded && w.p.mode == PlayerMode::Walk;
        }
        check(up, ship.id + ": one can climb to the nest");
        check(kept, ship.id + ": and does not fall out of it");
        check(down, ship.id + ": and down again, stopping on the way");
        check(dropped, ship.id + ": letting go lands on deck");
    }
}

// What is seen from where
void lookout() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    JobSystem jobs{2};
    SimulationWorld sim(c, jobs);
    const Island home = *sim.world->islandInCell(0, 0);
    int seen = 0, clear = 0, wrong = 0;
    for (int i = 0; i < 16; ++i) { // from all round, near and far
        const float a = 0.39f * static_cast<float>(i);
        const glm::vec2 way{std::cos(a), std::sin(a)}, from = home.center + way * (home.radius + 700.0f);
        const Sight near = lookOut({from.x, 6.0f, from.y}, {-way.x, 0.0f, -way.y}, false, 0, {}, *sim.world, *sim.sea), glass = lookOut({from.x, 6.0f, from.y}, {-way.x, 0.0f, -way.y}, true, 0, {}, *sim.world, *sim.sea);
        const bool land = near.kind == SightKind::Land && near.island && near.distance <= 701.0f; // it, or one in front of it
        seen += land;
        clear += glass.kind == SightKind::Land && glass.clear;
        const Sight deck = lookOut({from.x, 6.0f, from.y}, {-0.3f * way.x, -0.95f, -0.3f * way.y}, false, 0, {}, *sim.world, *sim.sea);
        wrong += deck.kind != SightKind::Spot;
    }
    std::printf("  land from %d of 16 sides, %d clear through the glass\n", seen, clear);
    check(seen == 16 && clear == 16, "an island is seen, and the glass shows which");
    check(wrong == 0, "looking at the deck shows nothing");
    check(sightRange(20.7f, false, 0.0f) > 1.8f * sightRange(6.0f, false, 0.0f) && sightRange(20.7f, true, 0.0f) <= kFurthest + 1.0f && sightRange(6.0f, false, 1.0f) < 250.0f, "further from the nest, hardly at all in fog");
    const std::array<BoatState, 2> boats{makeBoat(1, 1, {6000.0f, 0.0f, 6000.0f}, 0.0f), makeBoat(0, 2, {6000.0f, 0.0f, 6250.0f}, 0.0f)};
    const Sight ship = lookOut({6000.0f, 6.0f, 6000.0f}, {0.0f, 0.0f, 1.0f}, false, 1, boats, *sim.world, *sim.sea);
    check(ship.kind == SightKind::Ship && ship.boat == 2, "the other ship is seen, not one's own");
    SessionConfig wild = c;
    wild.world.islandChance = 0.0f;
    wild.sea.weather.mode = wild.sea.weather.previous = WeatherMode::Dynamic;
    SimulationWorld open(wild, jobs);
    open.sea->setTime(5000.0);
    int storms = 0, fogs = 0;
    for (int i = 0; i < 40; ++i) {
        const glm::vec2 at{9000.0f + 1700.0f * static_cast<float>(i), 5000.0f};
        for (const WeatherSystem& s : open.sea->weatherField(at).systems) {
            const glm::vec2 way = s.center - at;
            const Sight w = lookOut({at.x, 20.0f, at.y}, glm::normalize(glm::vec3(way.x, 0.0f, way.y)), false, 0, {}, *open.world, *open.sea);
            storms += w.kind == SightKind::Storm;
            fogs += w.kind == SightKind::Fog;
        }
    }
    std::printf("  %d storms and %d banks of fog\n", storms, fogs);
    check(storms > 0 && fogs > 0, "storms and fog are seen coming");
}

// Sails that are set right pull harder; the others still do.
void trim() {
    for (uint16_t type = 0; type < shipTypes().size(); ++type) {
        std::array<float, 2> speed{};
        for (const bool set : {false, true}) {
            Tank t(openSea(0.4f));
            const glm::vec2 wind = t.sim.sea->windDirection();
            t.boat = makeBoat(type, 1, t.boat.position, std::atan2(wind.x, wind.y) + glm::radians(75.0f)); // wind from the side
            const StationSpec* ropes = nullptr;
            for (size_t i = 0; i < t.boat.spec().sails.size(); ++i) {
                t.boat.sails[i].lowered = 1.0f;
                for (const StationSpec& s : t.boat.spec().stations)
                    if (s.kind == StationKind::Sail && s.index == i) ropes = &s;
                const float best = bestSailAngle(t.boat, i, wind);
                for (int k = 0; set && k < 600 && std::abs(t.boat.sails[i].angle - best) > 0.02f; ++k) operateStation(t.boat, *ropes, {best > t.boat.sails[i].angle ? -1.0f : 1.0f, 0.0f}, 1.0f / 60.0f);
                check(set == (sailTrim(t.boat, i, wind).set > 0.85f), set ? "the ropes bring it to where the wind wants it" : "not set right as she is");
            }
            t.run(40.0f);
            speed[set] = t.speed();
        }
        std::printf("  %s, wind on the beam: %.1f m/s, well trimmed %.1f\n", shipTypes()[type].name.c_str(), d(speed[0]), d(speed[1]));
        check(speed[0] > 3.0f, "sails well enough as she is");
        check(speed[1] > 1.2f * speed[0], "trimming pays");
    }
    BoatState b = makeBoat(0, 1, {}, 0.0f);
    check(sailTrim(b, 0, {0.0f, -1.0f}).reach < 0.05f || std::abs(bestSailAngle(b, 0, {0.0f, -1.0f})) > 1.0f, "nothing to be had dead into the wind");
    check(sailTrim(b, 0, {0.0f, -1.0f}).set == 0.0f && sailTrim(b, 0, {0.0f, 1.0f}).set == 1.0f, "straight for wind from astern");
}

// Every ship's bell can be reached and rung; the whole crew hears of it once.
void bell() {
    for (uint16_t type = 0; type < shipTypes().size(); ++type) {
        const BoatType& spec = shipTypes()[type];
        if (!spec.bell) continue;
        SessionConfig c;
        c.world.homeVillage = true;
        c.ship = type;
        GameServer server(c);
        server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
        if (!server.start(0)) return check(false, "server starts");
        JobSystem jobs{3};
        std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
        for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
        PlayerControls controls;
        auto run = [&](double seconds) {
            for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
                nextStep();
                clients[0].update(0.01f, controls);
                clients[1].update(0.01f, {});
                controls.use = false;
                controls.look = {};
            }
        };
        run(2.5);
        if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
        const uint16_t ship = clients[0].predicted().boat;
        PlayerState at = clients[0].predicted();
        at.position = {spec.bell->x, spec.bell->y - 1.5f, spec.bell->z - 0.6f}, at.yaw = 0.0f;
        const auto mine = [&](GameClient& cl) -> const BoatState& { return *findBoat(cl.boats(), ship); };
        check(reachableBell(at, mine(clients[0])), "in reach from behind");
        at.yaw = 3.14159f;
        check(!reachableBell(at, mine(clients[0])), "but not with one's back to it");
        server.movePlayer(clients[0].id(), {spec.bell->x, spec.bell->y - 1.5f, spec.bell->z - 0.6f});
        run(0.4);
        controls.look = {std::remainder(-clients[0].predicted().yaw, glm::two_pi<float>()), 0.0f};
        run(0.2);
        for (int i = 0; i < 3; ++i) controls.use = true, run(0.4);
        std::printf("  %s: %d strokes heard\n", spec.name.c_str(), mine(clients[1]).bell);
        check(mine(clients[1]).bell == 3 && clients[0].predicted().station < 0, "three strokes reach the other");
        const auto& events = clients[1].adventure().events;
        check(std::ranges::count(events, EventKind::BellRung, &AdventureEvent::kind) == 1 && events.back().player == clients[0].id() && events.back().value == ship, "who hears once who rang it");
    }
}

// One calls, everybody knows
// For tests about what things do, not about where they come from
void giveEverything(GameServer& server, uint8_t player) {
    server.givePack(player, [](Pack& p) { p.anything = true; });
}

void sharedLookout() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls controls;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            clients[0].update(0.01f, controls);
            clients[1].update(0.01f, {});
            controls.order = 0;
            controls.look = {};
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    const PlayerPose pose = worldPose(clients[0].predicted(), clients[0].boats());
    const glm::vec2 way = home.center - glm::vec2(pose.position.x, pose.position.z);
    controls.look = {std::remainder(std::atan2(way.x, way.y) - pose.yaw, glm::two_pi<float>()), 0.0f};
    run(0.2);
    controls.order = orderFor(Order::CallOut, 0);
    run(0.6);
    const auto &a = clients[0].adventure(), &b = clients[1].adventure();
    check(a.sightings.size() == 1 && b.sightings.size() == 1 && b.sightings[0].kind == SightKind::Land && b.sightings[0].player == clients[0].id() && glm::length(b.sightings[0].position - home.center) < 1.0f, "land is called, and both have it marked");
    check(!b.events.empty() && b.events.back().kind == EventKind::Called && b.events.back().value == b.sightings[0].id, "and hear of it");
    controls.order = orderFor(Order::CallOut, 0);
    run(0.6);
    check(b.sightings.size() == 1 && std::ranges::count(b.events, EventKind::Called, &AdventureEvent::kind) == 1, "saying it again at once changes nothing");
    giveEverything(server, clients[0].id());
    controls.tool = Tool::Spyglass;
    controls.act = true;
    run(0.5);
    const auto mate = std::ranges::find(clients[1].others(), clients[0].id(), &PlayerSnapshot::id);
    check(mate != clients[1].others().end() && mate->state.tool == Tool::Spyglass && mate->state.acting, "the other sees the glass raised");
}

void boarding() {
    Tank t(openSea(0.7f));
    Walker w(t);
    // Off through the port gate (+X) and into the sea.
    w.p.position = {1.2f, 1.25f, -1.45f};
    for (int i = 0; i < 90; ++i) w.step(0, 1, w.p.boat ? glm::radians(90.0f) : t.boat.heading() + glm::radians(90.0f));
    const float depth = t.sim.sea->height({w.p.position.x, w.p.position.z}) - w.p.position.y;
    std::printf("  overboard: frame %d, mode %d, feet %.2f m under\n", w.p.boat, static_cast<int>(w.p.mode), d(depth));
    check(w.p.boat == 0 && w.p.mode == PlayerMode::Swim, "walks off the gate and swims");
    check(depth > 0.9f && depth < 1.7f, "with the head above water");
    // Back up the ladder.
    int steps = 0;
    for (; steps < 1200 && !(w.p.boat == 1 && w.p.mode == PlayerMode::Walk); ++steps) {
        const glm::vec3 to = t.boat.toWorld({2.8f, -1.6f, -1.45f}) - w.p.position;
        const bool near = glm::length(glm::vec2(to.x, to.z)) < 0.6f;
        const glm::vec3 inward = t.boat.rotation * glm::vec3(-1, 0, 0);
        w.step(0, 1, w.p.boat ? glm::radians(-90.0f) : near ? std::atan2(inward.x, inward.z) : std::atan2(to.x, to.z));
    }
    std::printf("  back aboard after %.1f s at (%.2f, %.2f, %.2f)\n", steps / 60.0, d(w.p.position.x), d(w.p.position.y), d(w.p.position.z));
    check(w.p.boat == 1, "swims back and climbs the ladder");
    for (int i = 0; i < 60; ++i) w.step(0, 0, 0);
    check(w.p.boat == 1 && std::abs(w.p.position.y - 1.25f) < 0.05f, "stands on the deck again");

    // The dock of the home village: boat alongside, walk across and ashore.
    SessionConfig c;
    c.sea.waves.amplitudeScale = 0.5f;
    Tank v(c);
    const Island island = *v.sim.world->islandInCell(0, 0);
    const auto layout = v.sim.colliders->layout(island);
    glm::vec3 dockEnd{0.0f};
    float far = -1e9f;
    for (const PlacedProp& prop : layout->props)
        if (prop.kind == PropKind::Dock) {
            const glm::vec3 p{prop.instance.positionScale};
            const float along = glm::dot(glm::vec2(p.x, p.z) - island.square, island.villageDir);
            const glm::vec2 aside = glm::vec2(p.x, p.z) - island.square - island.villageDir * along;
            if (glm::length(aside) < 1.0f && along > far) far = along, dockEnd = p;
        }
    v.sim.prefetch(dockEnd, true);
    PlayerState p;
    const glm::vec3 inland = glm::vec3(-island.villageDir.x, 0, -island.villageDir.y);
    p.position = dockEnd + glm::vec3(0, 1.0f, 0) + inland * 4.0f; // on the pier behind the head
    p.velocity = {};
    float lowest = 1e9f;
    for (int i = 0; i < 60 * 40; ++i) {
        PlayerInput in;
        in.yaw = std::atan2(inland.x, inland.z);
        in.moveY = i > 60 ? 1.0f : 0.0f;
        v.time += static_cast<double>(kPlayerStep);
        v.sim.sea->setTime(v.time);
        v.sim.prefetch(p.position, true);
        stepPlayer(p, in, {{}, *v.sim.sea, *v.sim.world, *v.sim.colliders, {}}, kPlayerStep);
        if (i == 60) std::printf("  on the dock at y %.2f (deck %.2f)\n", d(p.position.y), d(dockEnd.y));
        lowest = std::min(lowest, p.position.y);
    }
    const float ground = v.sim.world->height(glm::vec2(p.position.x, p.position.z));
    std::printf("  walked %.0f m, lowest %.2f, now y %.2f on ground %.2f\n", d(glm::length(p.position - dockEnd)), d(lowest), d(p.position.y), d(ground));
    check(lowest > 0.5f, "the dock carries people");
    check(glm::length(p.position - dockEnd) > 20.0f && ground > 0.3f && std::abs(p.position.y - ground) < 0.6f, "and leads ashore");
}

// Weather that comes and goes, the same for everybody.
void weather() {
    SessionConfig c;
    const glm::vec2 wind{0.94f, 0.34f};
    int storm = 0, fog = 0, rain = 0, clear = 0, n = 0, strikes = 0;
    float step = 0.0f, disagreement = 0.0f;
    for (int time = 300; time < 7500; time += 600)
        for (int x = -10; x <= 10; ++x)
            for (int z = -10; z <= 10; ++z) {
                const glm::vec2 p{static_cast<float>(x) * 700.0f, static_cast<float>(z) * 700.0f};
                const double when = time;
                const WeatherField field = weatherAround(c.world.seed, c.sea.weather, wind, weatherCell(p, when, wind), when);
                const WeatherAmounts w = field.at(p);
                storm += w.x > 0.5f;
                fog += w.y > 0.5f;
                rain += w.z > 0.3f;
                clear += std::max({w.x, w.y, w.z}) < 0.05f;
                ++n;
                step = std::max(step, glm::length(field.at(p + glm::vec2(1, 0)) - w)); // per metre
                // Somebody further off sees the same weather here.
                const glm::vec2 other = p + glm::vec2(1900.0f, -1500.0f);
                disagreement = std::max(disagreement, glm::length(weatherAround(c.world.seed, c.sea.weather, wind, weatherCell(other, when, wind), when).at(p) - w));
                strikes += lightningAt(c.world.seed, field, p, when).age >= 0.0f;
                if (time == 300 && std::abs(x) < 5 && std::abs(z) < 5 && (w.x > 0.7f || w.y > 0.7f)) std::printf("  at 300 s: storm %.2f fog %.2f at (%.0f, %.0f)\n", d(w.x), d(w.y), d(p.x), d(p.y));
            }
    const double all = n;
    std::printf("  storm %.0f %%, fog %.0f %%, rain %.0f %%, fair %.0f %% of the sea; changes by %.4f per metre, observers differ by %.4f, %d strikes\n", 100 * storm / all, 100 * fog / all, 100 * rain / all, 100 * clear / all, d(step),
                d(disagreement), strikes);
    check(storm > n / 50 && storm < n / 5 && fog > n / 50 && fog < n / 5 && clear > n / 3, "there is some of everything, and mostly fair weather");
    check(step < 0.02f, "without edges");
    check(disagreement < 0.01f, "observers agree");

    for (const float height : {9.0f, 12.0f, 16.0f}) {
        SessionConfig s = openSea(1.0f);
        s.sea.waves.stormHeight = height;
        s.sea.weather.mode = s.sea.weather.previous = WeatherMode::Storm;
        Tank t(s);
        double sum = 0;
        float low = 0, high = 0;
        int count = 0;
        for (int i = 0; i < 400; ++i) {
            t.sim.sea->setTime(i * 1.7);
            for (int k = 0; k < 40; ++k) {
                const float h = t.sim.sea->height({4000.0f + static_cast<float>(k) * 53.0f, 4000.0f + static_cast<float>(k * k % 40) * 31.0f});
                sum += d(h) * d(h);
                low = std::min(low, h);
                high = std::max(high, h);
                ++count;
            }
        }
        std::printf("  storm waves %.0f m: significant height %.1f m, crests to %+.1f, troughs to %+.1f m\n", d(height), 4.0 * std::sqrt(sum / count), d(high), d(low));
        if (height == 12.0f) check(4.0 * std::sqrt(sum / count) > 9.0 && high - low > 16.0f, "storm seas are enormous");
    }

    SessionConfig change;
    change.sea.weather.change(WeatherMode::Storm, 100.0);
    const auto stormAt = [&](double when) { return weatherAround(1, change.sea.weather, wind, {0, 0}, when).everywhere.x; };
    check(stormAt(100.0) < 0.01f && stormAt(112.5) > 0.4f && stormAt(112.5) < 0.6f && stormAt(126.0) > 0.99f, "weather changes gradually");
}

// Swim from the ship to the beach through the surf, and walk up it.
struct Stop {
    const char* name;
    glm::vec3 at;
};
// Every room of a ship can be walked to, and left again, with all her furniture in it.
void visit(std::string_view id, const std::vector<Stop>& tour, const std::vector<glm::vec3>& starts) {
    Tank t(openSea(1.0f));
    t.boat = makeBoat(shipType(id), 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
    for (auto& sail : t.boat.sails) sail.lowered = 1.0f;
    t.boat.fitted = solidsWith(t.boat.spec(), deliveredWith(t.boat.spec()));
    Walker w(t);
    int reached = 0;
    for (const Stop& stop : tour) {
        float left = 0.0f;
        for (int i = 0; i < 60 * 9; ++i) {
            const glm::vec3 to = stop.at - w.p.position;
            left = glm::length(glm::vec2(to.x, to.z));
            if ((left < 0.2f && std::abs(to.y) < 0.35f) || w.p.boat == 0) break;
            w.step(0, 1, std::atan2(to.x, to.z));
        }
        const bool there = w.p.boat == 1 && left < 0.2f && std::abs(stop.at.y - w.p.position.y) < 0.35f;
        reached += there;
        if (!there) {
            std::printf("  %s: got to (%.2f, %.2f, %.2f), boat %d\n", stop.name, d(w.p.position.x), d(w.p.position.y), d(w.p.position.z), w.p.boat);
            w.p.boat = 1;
            w.p.position = stop.at;
            w.p.velocity = {};
        }
    }
    std::printf("  %d of %zu places reached\n", reached, tour.size());
    check(reached == static_cast<int>(tour.size()), "every room can be visited");
    // Nobody is squeezed through the walls by running about in any of them.
    const LadderSpec& ladder = t.boat.spec().ladders[0];
    bool kept = true;
    for (const glm::vec3 start : starts) {
        w.p = {};
        placeOnBoat(w.p, t.boat, 0);
        w.p.position = start;
        for (int i = 0; i < 1500 && kept; ++i) {
            w.step(0, 1, 0.7f * static_cast<float>(i / 70), static_cast<uint8_t>(buttons::Run | (i % 90 == 0 ? buttons::Jump : 0)));
            const glm::vec3 p = w.p.position;
            // Leaving through the boarding gates is fine, and so is jumping over the rail.
            if (w.p.boat == 0) { const glm::vec3 local = t.boat.toLocal(p); kept = std::abs(local.z - ladder.foot.z) < 2.75f && local.y > ladder.top - 2.5f; kept |= local.y > ladder.top + 0.5f; if (!kept) std::printf("  from (%.1f, %.1f, %.1f) out at (%.2f, %.2f, %.2f)\n", d(start.x), d(start.y), d(start.z), d(local.x), d(local.y), d(local.z)); break; }
            if (const float rim = t.boat.spec().hull.at(p.z).rim; p.y < rim - 0.1f && std::abs(p.x) > t.boat.spec().hull.halfWidth(p.z, std::min(p.y + 0.5f, rim)) + 0.3f) { kept = false; std::printf("  from (%.1f, %.1f, %.1f) through the side at (%.2f, %.2f, %.2f)\n", d(start.x), d(start.y), d(start.z), d(p.x), d(p.y), d(p.z)); }
        }
    }
    check(kept, "and her walls keep people in");
    // Overboard and back up the ladder
    w.p = {};
    placeOnBoat(w.p, t.boat, 0);
    for (auto& sail : t.boat.sails) sail.lowered = 0.0f;
    t.run(40.0f);
    w.p.position = {ladder.foot.x - 1.2f, ladder.top, ladder.foot.z};
    for (int i = 0; i < 90; ++i) w.step(0, 1, w.p.boat ? glm::radians(90.0f) : t.boat.heading() + glm::radians(90.0f));
    check(w.p.boat == 0, "one can jump off at the gate");
    int steps = 0;
    for (; steps < 1800 && !(w.p.boat == 1 && w.p.mode == PlayerMode::Walk); ++steps) {
        const glm::vec3 to = t.boat.toWorld(ladder.foot) - w.p.position, inward = t.boat.rotation * glm::vec3(-1, 0, 0);
        const bool near = glm::length(glm::vec2(to.x, to.z)) < 0.6f;
        w.step(0, 1, w.p.boat ? glm::radians(-90.0f) : near ? std::atan2(inward.x, inward.z) : std::atan2(to.x, to.z));
    }
    for (int i = 0; i < 60; ++i) w.step(0, 0, 0);
    std::printf("  back aboard after %.1f s at (%.2f, %.2f, %.2f)\n", steps / 60.0, d(w.p.position.x), d(w.p.position.y), d(w.p.position.z));
    check(w.p.boat == 1 && std::abs(w.p.position.y - ladder.top) < 0.1f, "and climb back aboard");
}
void rooms() {
    visit("galleon", {
        {"waist", {1.2f, 2.5f, 5.2f}}, {"hatch", {0.0f, 2.5f, 1.35f}}, {"crew quarters", {0.0f, 0.1f, 5.2f}}, {"among the bunks", {1.5f, 0.1f, 4.8f}}, {"by the galley door", {1.6f, 0.1f, 1.2f}},
        {"galley", {1.6f, 0.1f, -1.5f}}, {"at the stove", {1.9f, 0.1f, -5.2f}}, {"across the galley", {-0.6f, 0.1f, -5.4f}}, {"by the pantry door", {-1.4f, 0.1f, -5.4f}}, {"pantry", {-1.4f, 0.1f, -7.2f}}, {"round the stairs", {-0.6f, 0.1f, -9.9f}},
        {"hold stairs", {1.05f, 0.1f, -9.75f}}, {"hold", {1.05f, -1.95f, -5.9f}}, {"treasure", {0.7f, -1.95f, 3.4f}}, {"back aft", {1.05f, -1.95f, -5.9f}}, {"up to the pantry", {1.05f, 0.1f, -9.8f}},
        {"round again", {-0.6f, 0.1f, -9.9f}}, {"pantry again", {-1.4f, 0.1f, -7.2f}}, {"galley again", {-1.4f, 0.1f, -5.4f}}, {"middle", {1.6f, 0.1f, -4.0f}}, {"through the door", {1.6f, 0.1f, 1.2f}}, {"quarters again", {1.6f, 0.1f, 5.2f}}, {"foot of the stairs", {0.0f, 0.1f, 5.0f}},
        {"on deck", {0.0f, 2.5f, 1.2f}}, {"past the main mast", {1.0f, 2.5f, -0.6f}}, {"cabin door", {0.0f, 2.5f, -4.2f}}, {"captain's cabin", {0.0f, 2.5f, -6.4f}}, {"by the desk", {0.95f, 2.5f, -10.2f}}, {"cabin door again", {0.0f, 2.5f, -5.6f}}, {"out", {0.0f, 2.5f, -2.2f}},
        {"quarterdeck stairs", {3.1f, 2.5f, -1.8f}}, {"quarterdeck", {3.1f, 4.9f, -5.7f}}, {"helm", {0.9f, 4.9f, -7.95f}}, {"head of the stairs", {3.1f, 4.9f, -5.7f}}, {"down", {3.1f, 2.5f, -2.0f}},
        {"forward", {2.4f, 2.5f, 0.9f}}, {"past the hatch", {1.4f, 2.5f, 5.2f}}, {"head door", {1.15f, 2.5f, 8.4f}}, {"head", {1.15f, 2.5f, 11.6f}}, {"out of the head", {1.15f, 2.5f, 8.2f}}, {"washroom door", {-1.15f, 2.5f, 8.2f}}, {"washroom", {-1.0f, 2.5f, 11.4f}}, {"out again", {-1.15f, 2.5f, 8.2f}},
        {"foredeck stairs", {-2.55f, 2.5f, 6.0f}}, {"foredeck", {-2.4f, 4.9f, 9.5f}}, {"bow", {0.0f, 4.9f, 12.8f}},
    }, {{1.5f, 0.1f, 4.8f}, {1.6f, 0.1f, -1.5f}, {-1.4f, 0.1f, -7.2f}, {0.7f, -1.95f, 3.4f}, {0.0f, 2.5f, -6.4f}, {1.15f, 2.5f, 11.6f}, {-1.0f, 2.5f, 11.4f}, {0.0f, 4.9f, 12.8f}, {0.9f, 4.9f, -7.95f}});
}
void roomsOfBarge() {
    visit("barge", {
        {"on deck", {1.5f, 1.2f, -1.9f}}, {"foot of the steps", {3.0f, 1.2f, -1.2f}}, {"aft deck", {3.0f, 2.45f, -4.2f}}, {"past the skylight", {3.0f, 2.45f, -7.0f}}, {"beside the wheelhouse", {2.7f, 2.45f, -11.35f}}, {"wheelhouse", {0.2f, 2.45f, -11.2f}}, {"helm", {0.0f, 2.45f, -8.9f}},
        {"head of the stairs", {1.17f, 2.45f, -11.2f}}, {"living room", {1.17f, 0.0f, -8.0f}}, {"by the sofa", {2.3f, 0.0f, -7.5f}}, {"at the desk", {2.2f, 0.0f, -8.9f}}, {"out of the study", {2.2f, 0.0f, -7.8f}}, {"passage", {0.15f, 0.0f, -8.2f}},
        {"bathroom door", {0.15f, 0.0f, -9.75f}}, {"bathroom", {-1.4f, 0.0f, -9.75f}}, {"passage again", {0.15f, 0.0f, -9.75f}}, {"stateroom", {0.15f, 0.0f, -11.7f}}, {"by the stern windows", {-1.0f, 0.0f, -13.4f}}, {"out of the stateroom", {0.15f, 0.0f, -11.5f}},
        {"end of the passage", {0.15f, 0.0f, -8.2f}}, {"galley", {-1.7f, 0.0f, -7.0f}}, {"down to the hold", {0.0f, 0.0f, -5.8f}}, {"through the door", {0.0f, -1.3f, -2.65f}}, {"round the companionway", {1.2f, -1.3f, -2.4f}}, {"hold", {1.2f, -1.3f, 0.8f}}, {"round the mast", {0.9f, -1.3f, 5.2f}},
        {"crew's door", {0.0f, -1.3f, 8.0f}}, {"crew quarters", {0.0f, -1.3f, 9.6f}}, {"by the stove", {-0.4f, -1.3f, 11.2f}}, {"out of the crew quarters", {0.0f, -1.3f, 8.0f}}, {"round the mast again", {0.9f, -1.3f, 5.2f}}, {"foot of the companionway", {0.0f, -1.3f, 1.4f}}, {"back on deck", {0.0f, 1.2f, -2.6f}},
        {"past the hatch", {2.7f, 1.2f, -0.6f}}, {"forward", {2.7f, 1.2f, 4.0f}}, {"round the windlass", {1.2f, 1.2f, 11.3f}}, {"bow", {0.0f, 1.2f, 13.4f}}, {"starboard side", {-1.2f, 1.2f, 11.3f}}, {"back aft", {-2.5f, 1.2f, 5.8f}}, {"starboard steps", {-3.0f, 1.2f, -1.2f}}, {"up again", {-3.0f, 2.45f, -4.2f}},
        {"round the wheelhouse", {-3.0f, 2.45f, -11.6f}}, {"table in the stern", {1.3f, 2.45f, -13.3f}},
    }, {{0.0f, 2.45f, -9.5f}, {1.17f, 0.0f, -7.6f}, {0.15f, 0.0f, -11.7f}, {-1.4f, 0.0f, -9.75f}, {2.2f, 0.0f, -8.9f}, {1.2f, -1.3f, 2.0f}, {0.0f, -1.3f, 9.6f}, {0.0f, 1.2f, 13.4f}, {1.3f, 2.45f, -13.3f}});
}
void roomsOfJunk() {
    visit("junk", {
        {"on deck", {1.5f, 1.35f, -0.9f}}, {"round the hatch", {1.25f, 1.35f, -3.7f}}, {"moon door", {0.0f, 1.35f, -4.2f}}, {"captain's cabin", {0.0f, 1.35f, -5.8f}}, {"round the tea table", {-1.3f, 1.35f, -6.4f}}, {"by the bookshelf", {-1.4f, 1.35f, -9.2f}}, {"between desk and bed", {-0.1f, 1.35f, -10.4f}},
        {"back", {-1.4f, 1.35f, -9.2f}}, {"past the table", {-1.3f, 1.35f, -6.4f}}, {"out", {0.0f, 1.35f, -5.8f}}, {"head of the companionway", {0.0f, 1.35f, -4.1f}}, {"below", {0.0f, -1.35f, -0.5f}}, {"among the bunks", {1.0f, -1.35f, -1.0f}}, {"by the stove", {1.0f, -1.35f, -4.4f}}, {"washroom door", {0.0f, -1.35f, -4.7f}},
        {"washroom", {-0.1f, -1.35f, -6.6f}}, {"out of the washroom", {0.0f, -1.35f, -4.7f}}, {"galley", {-1.1f, -1.35f, -4.4f}}, {"along the galley", {-1.1f, -1.35f, -0.6f}}, {"door of the hold", {-1.0f, -1.35f, 1.2f}}, {"hold", {-0.8f, -1.35f, 2.7f}}, {"among the cargo", {0.0f, -1.35f, 5.4f}}, {"out of the hold", {-1.0f, -1.35f, 2.6f}},
        {"foot of the companionway", {-1.0f, -1.35f, 0.0f}}, {"at its middle", {0.0f, -1.35f, -0.4f}}, {"on deck again", {0.0f, 1.35f, -4.1f}}, {"past the hatch", {1.25f, 1.35f, -3.7f}}, {"port side", {2.1f, 1.35f, -0.8f}}, {"past the main mast", {2.0f, 1.35f, 3.2f}}, {"past the hold", {1.7f, 1.35f, 5.2f}}, {"foredeck steps", {0.6f, 1.35f, 6.6f}},
        {"foredeck", {0.75f, 2.1f, 8.6f}}, {"round the windlass", {1.0f, 2.1f, 10.2f}}, {"bow", {0.0f, 2.1f, 11.6f}}, {"foredeck again", {0.75f, 2.1f, 8.6f}}, {"down", {0.6f, 1.35f, 6.5f}}, {"aft", {1.7f, 1.35f, 5.2f}}, {"past the mast", {2.0f, 1.35f, 0.6f}}, {"poop steps", {2.7f, 1.35f, -1.9f}},
        {"poop", {2.7f, 3.75f, -5.7f}}, {"helm", {0.0f, 3.75f, -8.5f}}, {"mizzen", {0.9f, 3.75f, -11.2f}}, {"starboard side", {-2.6f, 3.75f, -9.0f}}, {"starboard steps", {-2.7f, 3.75f, -5.7f}}, {"down on deck", {-2.7f, 1.35f, -1.9f}},
    }, {{0.0f, 1.35f, -5.8f}, {-0.1f, 1.35f, -10.2f}, {1.0f, -1.35f, -1.0f}, {-0.1f, -1.35f, -6.6f}, {-0.8f, -1.35f, 2.7f}, {0.0f, 2.1f, 11.6f}, {0.0f, 3.75f, -8.5f}, {0.9f, 3.75f, -11.2f}});
}

void roomsOfGreatBritain() {
    using namespace great_britain_layout;
    std::vector<Stop> tour;
    const auto go = [&](const char* name, float x, float y, float z) { tour.push_back({name, {x, y, z}}); };
    const auto cabin = [&](const char* name, float side, float wall, float y, float z, float passage) { // in at the door and out again
        go(name, side * passage, y, z), go(name, side * (wall - 0.55f), y, z), go(name, side * (wall + 0.65f), y, z), go(name, side * (wall - 0.55f), y, z), go(name, side * passage, y, z);
    };
    go("on deck", 2.5f, kMain, -17.8f), go("companionway", 0.0f, kMain, -18.4f), go("promenade saloon", 0.0f, kProm, -22.3f), go("beside the stairs", 1.55f, kProm, -23.2f);
    for (const float side : {1.0f, -1.0f}) {
        go("along the saloon", side * 1.55f, kProm, -22.6f), go("along the saloon", side * 1.55f, kProm, -19.85f);
        for (const float aft : {-18.8f, -23.6f, -28.4f, -33.2f, -38.0f}) cabin("a stateroom", side, kCabins, kProm, aft + kStateroomDoor, aft > -20.0f || aft < -25.0f ? 1.75f : 1.55f), aft == -23.6f ? go("past the chess players", side * 1.55f, kProm, -23.4f) : void();
        go("after end of the saloon", side * 1.6f, kProm, -36.9f);
        if (side > 0.0f) go("captain's door", 0.0f, kProm, -37.3f), go("captain's cabin", 0.0f, kProm, -39.4f), go("by the four-poster", 1.8f, kProm, -42.5f), go("out again", 0.0f, kProm, -39.4f), go("saloon", 0.0f, kProm, -37.0f);
    }
    go("forward again", -1.75f, kProm, -29.5f), go("forward again", -1.55f, kProm, -23.6f), go("head of the lower stairs", 0.0f, kProm, -23.6f), go("dining saloon", 0.0f, kSaloon, -27.9f);
    go("the pantry's door", 0.0f, kSaloon, -31.4f), go("pantry", 0.0f, kSaloon, -33.5f), go("saloon", 0.0f, kSaloon, -31.4f), go("between the columns", 1.2f, kSaloon, -27.0f), go("forward", 1.2f, kSaloon, -18.0f), go("past the piano", 1.2f, kSaloon, -15.6f);
    go("door of the baths", 1.9f, kSaloon, -14.3f), go("door of the baths", 1.9f, kSaloon, -13.2f), go("over the engine", 3.2f, kSaloon, -13.3f);
    for (const float z : kMidDoors) cabin("a bathroom", 1.0f, kSides, kSaloon, z, 3.35f);
    go("round the uptake", 3.3f, kSaloon, 4.8f), go("round the uptake", 0.0f, kSaloon, 5.2f), go("stores", 0.0f, kSaloon, 7.0f), go("beside the stairs", 1.4f, kSaloon, 9.5f), go("head of the hold's stairs", 2.6f, kSaloon, 13.4f), go("main hold", 2.6f, kHold, 9.5f);
    go("in the hold", 1.2f, kHold, 9.0f), go("the hold's middle", 0.9f, kHold, 12.0f), go("fore door", 0.0f, kHold, 21.2f), go("fore hold", 0.0f, kHold, 26.0f), go("back", 0.0f, kHold, 21.2f), go("past the mast", 0.9f, kHold, 12.0f), go("after door", 0.0f, kHold, 6.8f), go("boiler room", 0.0f, kHold, 5.3f), go("round the boilers", 2.75f, kHold, 5.2f), go("stokehold", 2.75f, kHold, -0.6f), go("furnaces", 0.0f, kHold, -1.6f);
    go("beside the engine", 1.8f, kHold, -4.0f), go("beside the engine", 1.8f, kHold, -10.4f), go("wine and spirits", 1.7f, kHold, -14.6f), go("wine and spirits", 1.7f, kHold, -21.2f), go("after hold", 1.7f, kHold, -23.0f), go("treasure", 1.0f, kHold, -31.8f), go("back", 1.7f, kHold, -23.0f), go("back", 1.7f, kHold, -13.0f), go("over the shaft", -0.9f, kHold, -11.0f), go("engine room", -1.75f, kHold, -9.4f), go("engine room's stairs", -1.9f, kSaloon, -13.0f);
    go("starboard side", -3.2f, kSaloon, -13.2f);
    for (const float z : kMidDoors) cabin("a bathroom", -1.0f, kSides, kSaloon, z, 3.35f);
    go("round the uptake", -3.3f, kSaloon, 4.8f), go("stores", 0.0f, kSaloon, 5.2f), go("stores", 0.0f, kSaloon, 7.5f), go("past the mast", -0.9f, kSaloon, 11.0f), go("steerage", 0.0f, kSaloon, 14.8f), go("steerage", 0.0f, kSaloon, 19.2f), go("round the stove", 1.4f, kSaloon, 20.5f), go("beside the stairs", 1.5f, kSaloon, 24.9f), go("forward", 0.4f, kSaloon, 25.3f), go("boatswain's door", 0.0f, kSaloon, 29.3f), go("boatswain's store", 0.0f, kSaloon, 31.0f), go("out", 0.0f, kSaloon, 29.3f), go("foot of the stairs", 0.0f, kSaloon, 25.0f), go("second class", 0.0f, kProm, 21.3f);
    for (const float side : {1.0f, -1.0f}) {
        go("past the lower stairs", side * 1.35f, kProm, 21.1f);
        for (size_t i = 3; i-- > 0;) cabin("a second class cabin", side, kCabins, kProm, kSecondCabins[i] + kSecondDoor, 1.35f), i == 1 ? go("past the bench", side * 1.15f, kProm, 20.6f) : void(), i == 1 ? go("past the bench", side * 1.15f, kProm, 18.6f) : void();
        go("the galley's door", 0.0f, kProm, 14.8f);
        if (side > 0.0f) go("galley", 0.0f, kProm, 13.0f), go("round the mast", 1.2f, kProm, 11.2f), go("galley", 1.2f, kProm, 7.6f), go("galley", 4.8f, kProm, 7.7f), go("at the ranges", 4.8f, kProm, 9.2f), go("galley", 4.8f, kProm, 7.7f), go("galley", 1.2f, kProm, 7.6f), go("after door", 0.0f, kProm, 6.8f), go("round the engine", 0.0f, kProm, 5.0f);
        if (side > 0.0f) for (const float way : {1.0f, -1.0f}) {
            go("round the engine", way * 3.3f, kProm, 4.8f);
            for (const float z : {kMidDoors[2], kMidDoors[1], kMidDoors[0]}) cabin("library, surgeon, officers", way, kSides, kProm, z, 3.35f);
            go("abaft the engine", way * 3.2f, kProm, -13.2f), go("door of the saloon", way * 1.9f, kProm, -13.2f), go("saloon", way * 1.9f, kProm, -14.7f), go("back", way * 1.9f, kProm, -13.2f), go("back", way * 3.2f, kProm, -13.2f), go("forward", way * 3.3f, kProm, 4.8f), go("forward", 0.0f, kProm, 5.0f);
        }
        if (side > 0.0f) go("galley", 0.0f, kProm, 7.0f), go("galley", 1.2f, kProm, 11.2f), go("door", 0.0f, kProm, 13.0f), go("second class", 0.0f, kProm, 15.0f), go("past the stairs", -1.35f, kProm, 17.0f), go("forward", -1.2f, kProm, 20.6f);
    }
    go("past the stairs", 1.35f, kProm, 17.0f), go("forward", 1.2f, kProm, 20.6f), go("past the lower stairs", 1.4f, kProm, 25.6f), go("crew's door", 0.0f, kProm, 27.4f), go("crew's quarters", 0.0f, kProm, 29.0f), go("among the bunks", 0.8f, kProm, 31.6f), go("round the crew's stairs", 1.0f, kProm, 35.5f), go("foot of the stairs", 0.0f, kProm, 38.0f), go("on deck", 0.0f, kMain, 34.4f);
    go("past the foremast", 1.4f, kMain, 32.0f), go("beside the skylight", 2.2f, kMain, 27.0f), go("forward", 1.6f, kMain, 35.0f), go("round the capstan", 1.4f, kMain, 40.0f), go("bow", 0.0f, kMain, 44.2f), go("capstan", -1.4f, kMain, 40.0f), go("past the stairs", -1.6f, kMain, 35.0f), go("starboard side", -3.0f, kMain, 24.0f), go("waist", -3.0f, kMain, 8.0f), go("past the funnel", -3.0f, kMain, 0.0f), go("past the engine's skylight", -3.0f, kMain, -12.0f), go("aft", -3.0f, kMain, -34.0f), go("helm", -1.0f, kMain, -43.2f), go("stern", -0.9f, kMain, -45.9f);
    visit("great-britain", tour, {{0.0f, kProm, -39.6f}, {0.0f, kProm, -30.0f}, {4.0f, kProm, -29.45f}, {4.6f, kProm, -10.0f}, {0.0f, kProm, 8.0f}, {0.0f, kProm, 20.8f}, {0.0f, kProm, 38.6f}, {0.0f, kSaloon, -30.0f}, {3.3f, kSaloon, -5.0f}, {0.0f, kSaloon, 16.0f}, {0.0f, kSaloon, 33.0f}, {0.9f, kHold, -28.0f}, {1.8f, kHold, -3.0f}, {0.0f, kHold, 16.0f}, {0.0f, kHold, 27.0f}, {0.0f, kMain, 44.0f}, {1.5f, kMain, -44.5f}});
}

void roomsOfRoyalClipper() {
    using namespace royal_clipper_layout;
    std::vector<Stop> tour;
    const auto go = [&](const char* name, float x, float y, float z) { tour.push_back({name, {x, y, z}}); };
    const auto cabin = [&](const char* name, float side, float wall, float y, float z, float passage) { // in at the door and out again
        go(name, side * passage, y, z), go(name, side * (wall - 0.55f), y, z), go(name, side * (wall + 0.75f), y, z), go(name, side * (wall - 0.55f), y, z), go(name, side * passage, y, z);
    };
    go("beside the main pool", 3.2f, kSunDeck, -5.9f), go("aft", 3.2f, kSunDeck, -16.6f), go("past the mast", 1.6f, kSunDeck, -22.6f), go("head of the stairs", 0.0f, kSunDeck, -24.2f), go("piano bar", 0.0f, kSalon, -28.6f);
    go("past the piano", 1.5f, kSalon, -30.0f), go("past the piano", 1.5f, kSalon, -33.6f), go("past the mast", 1.2f, kSalon, -36.5f), go("the suite's door", 0.0f, kSalon, -37.3f), go("owner's suite", 0.0f, kSalon, -39.2f), go("by the tub", -1.6f, kSalon, -41.0f), go("by the bed", 1.8f, kSalon, -41.0f), go("out", 0.0f, kSalon, -39.2f), go("piano bar", 0.0f, kSalon, -37.3f), go("past the mast", -1.2f, kSalon, -36.5f), go("forward", -1.5f, kSalon, -30.0f), go("round the stairs", -1.5f, kSalon, -24.0f), go("past the mast", -1.5f, kSalon, -18.5f);
    for (const float side : {-1.0f, 1.0f}) go("gallery", side * 3.6f, kSalon, -16.8f), go("gallery", side * 3.6f, kSalon, -5.5f), side < 0.0f ? (go("head of the grand staircase", 0.0f, kSalon, -5.45f), go("gallery", 3.6f, kSalon, -5.5f), go("gallery", 3.6f, kSalon, -16.8f)) : void();
    go("hall", 1.2f, kSalon, -5.4f), go("hall", 1.2f, kSalon, kLibraryDoor);
    for (const float side : {1.0f, -1.0f}) cabin("library, card room", side, kLibraryWall, kSalon, kLibraryDoor, 1.3f), side > 0.0f ? (go("hall", 1.3f, kSalon, 0.8f), go("hall", -1.3f, kSalon, 0.8f), go("hall", -1.3f, kSalon, kLibraryDoor)) : void();
    go("hall", 0.0f, kSalon, 1.6f);
    for (const float side : {1.0f, -1.0f}) {
        go("deluxe cabins", 0.0f, kSalon, 4.6f);
        for (size_t i = 0; i < 4; ++i) cabin("a deluxe cabin", side, kDeluxeWall, kSalon, kDeluxeCabins[i] + kDeluxeDoor, 1.55f);
        if (side > 0.0f) go("foot of the stairs", 0.0f, kSalon, 24.8f), go("back", -1.55f, kSalon, 22.6f), go("back", -1.55f, kSalon, 5.0f);
    }
    go("lounge's door", 0.0f, kSalon, 26.0f), go("observation lounge", 0.0f, kSalon, 29.0f), go("past the mast", 1.0f, kSalon, 33.0f), go("the chart", 0.0f, kSalon, 37.3f), go("back", -1.0f, kSalon, 33.0f), go("back", 0.0f, kSalon, 28.0f), go("passage", 0.0f, kSalon, 25.0f);
    go("aft", 1.55f, kSalon, 22.6f), go("aft", 1.55f, kSalon, 10.2f), go("down between the cabins", 0.0f, kSalon, 9.6f), go("cabin deck", 0.0f, kCabin, 5.6f), go("beside the stairs", 1.45f, kCabin, 5.6f);
    for (const float side : {1.0f, -1.0f}) {
        for (size_t i = 5; i-- > 0;) cabin("a cabin", side, kCabinWall, kCabin, kForeCabins[i] + kCabinDoor, 1.45f);
        if (side > 0.0f) go("passage", 1.45f, kCabin, 19.0f), go("bosun's door", 0.0f, kCabin, 23.2f), go("bosun's store", 0.0f, kCabin, 26.0f), go("past the mast", 1.0f, kCabin, 33.0f), go("among the sails", 0.0f, kCabin, 38.0f), go("out", -1.0f, kCabin, 33.0f), go("out", 0.0f, kCabin, 26.0f), go("passage", 0.0f, kCabin, 23.0f), go("passage", -1.45f, kCabin, 19.0f);
    }
    go("atrium", -1.4f, kCabin, -4.4f), go("foot of the grand staircase", -1.5f, kCabin, -9.2f), go("gallery", -3.4f, kCabin, -9.4f), go("gallery", -3.4f, kCabin, -16.5f), go("aft", -1.45f, kCabin, -16.9f);
    for (const float side : {-1.0f, 1.0f}) for (const float aft : {kAftCabins[1], kAftCabins[0]}) go("passage", side * 1.45f, kCabin, aft == kAftCabins[1] ? -18.0f : -24.0f), cabin("a cabin", side, kCabinWall, kCabin, aft + kCabinDoor, 1.45f), aft == kAftCabins[0] && side < 0.0f ? (go("passage", 1.45f, kCabin, -24.3f), go("passage", 1.45f, kCabin, -18.0f)) : void();
    go("crew's door", 0.0f, kCabin, -27.2f), go("crew's quarters", 0.0f, kCabin, -29.0f), go("past the mast", 0.9f, kCabin, -36.5f), go("by the stove", 0.0f, kCabin, -38.4f), go("back", -0.9f, kCabin, -36.5f), go("back", 0.0f, kCabin, -29.0f), go("passage", 0.0f, kCabin, -27.0f), go("past the mast", 1.2f, kCabin, -19.5f), go("down to dinner", 0.0f, kCabin, -16.5f), go("dining room", 0.0f, kLower, -12.6f);
    go("beside the stairs", 1.5f, kLower, -13.0f), go("the galley's door", 1.6f, kLower, -16.3f), go("galley", 1.7f, kLower, -18.0f), go("at the ranges", 1.7f, kLower, -23.0f), go("the stores' door", 0.0f, kLower, -25.3f), go("stores", 0.0f, kLower, -27.6f), go("treasure", 0.0f, kLower, -31.6f), go("back", 0.0f, kLower, -25.3f), go("round the block", -1.3f, kLower, -23.0f), go("out", -1.7f, kLower, -18.9f), go("out", -1.7f, kLower, -16.3f), go("beside the stairs", -1.5f, kLower, -13.0f);
    go("between the tables", 0.0f, kLower, -8.0f), go("past the mast", 1.6f, kLower, -2.9f), go("Captain Nemo's door", 1.7f, kLower, -1.7f), go("Captain Nemo's lounge", 1.7f, kLower, 0.0f), go("chess", 1.2f, kLower, 6.0f), go("beside the stairs", 1.5f, kLower, 11.0f), go("foot of the stairs", 1.2f, kLower, 14.4f), go("past the mast", 0.9f, kLower, 15.5f), go("the hold's door", 0.0f, kLower, 16.4f), go("hold", 0.0f, kLower, 18.2f), go("hold", 0.0f, kLower, 31.0f), go("back", 0.0f, kLower, 18.0f), go("back", 0.0f, kLower, 16.4f), go("past the mast", 0.9f, kLower, 15.5f), go("foot of the stairs", 0.0f, kLower, 14.5f), go("cabin deck", 0.0f, kCabin, 10.4f);
    go("passage", 1.45f, kCabin, 9.6f), go("foot of the stairs", 1.45f, kCabin, 5.6f), go("foot of the stairs", 0.0f, kCabin, 5.6f), go("salon deck", 0.0f, kSalon, 9.7f), go("past the mast", 1.5f, kSalon, 15.5f), go("past the stairs", 1.55f, kSalon, 18.5f), go("foot of the stairs", 1.55f, kSalon, 18.5f), go("foot of the stairs", 0.0f, kSalon, 18.5f), go("sun deck", 0.0f, kSunDeck, 22.7f);
    go("past the pool", 2.6f, kSunDeck, 24.0f), go("past the pool", 2.6f, kSunDeck, 30.0f), go("past the mast", 1.2f, kSunDeck, 34.0f), go("past the hatch", 1.8f, kSunDeck, 36.6f), go("round the capstan", 1.5f, kSunDeck, 40.0f), go("bow", 0.0f, kSunDeck, 43.6f), go("starboard side", -1.5f, kSunDeck, 40.0f), go("starboard side", -1.8f, kSunDeck, 36.6f), go("starboard side", -2.6f, kSunDeck, 30.0f), go("starboard side", -2.8f, kSunDeck, 8.0f), go("past the bar", -2.8f, kSunDeck, 3.0f), go("past the main pool", -3.0f, kSunDeck, -8.0f), go("aft", -3.0f, kSunDeck, -17.0f), go("aft", -2.8f, kSunDeck, -33.0f), go("past the mast", -1.6f, kSunDeck, -37.6f), go("helm", -1.0f, kSunDeck, -43.2f), go("stern", -0.9f, kSunDeck, -45.9f);
    visit("royal-clipper", tour, {{0.0f, kSalon, -39.6f}, {1.5f, kSalon, -30.0f}, {3.6f, kSalon, -11.0f}, {4.6f, kSalon, kLibraryDoor}, {3.6f, kSalon, 7.0f}, {0.0f, kSalon, 29.0f}, {0.0f, kCabin, -30.0f}, {0.0f, kCabin, -4.0f}, {0.0f, kCabin, 27.0f}, {0.0f, kLower, -28.0f}, {1.7f, kLower, -20.0f}, {0.0f, kLower, -9.0f}, {1.2f, kLower, 3.0f}, {0.0f, kLower, 26.0f}, {0.0f, kSunDeck, 43.6f}, {1.5f, kSunDeck, -44.5f}});
}

void ashore() {
    SessionConfig c;
    Tank t(c);
    const Island island = *t.sim.world->islandInCell(0, 0);
    int landed = 0;
    float slowest = 0;
    for (int k = 0; k < 6; ++k) {
        const float a = static_cast<float>(k) * 1.047f;
        const glm::vec2 out{std::cos(a), std::sin(a)};
        float r = island.radius * 1.5f; // outermost deep water
        while (r > 20.0f && t.sim.world->height(island.center + out * r) < -2.5f) r -= 1.0f;
        const glm::vec2 from = island.center + out * (r + 25.0f);
        PlayerState p;
        p.position = {from.x, -1.4f, from.y};
        float seconds = 0;
        for (; seconds < 60.0f; seconds += kPlayerStep) {
            PlayerInput in;
            in.yaw = std::atan2(-out.x, -out.y);
            in.moveY = 1.0f;
            in.buttons = buttons::Run;
            t.time += static_cast<double>(kPlayerStep);
            t.sim.prefetch(p.position, true);
            t.sim.sea->setTime(t.time);
            stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
            if (p.mode == PlayerMode::Walk && p.grounded && p.position.y > 1.0f) break;
        }
        if (seconds < 60.0f) ++landed;
        else std::printf("  direction %d: got to (%.0f, %.1f, %.0f), ground %.1f\n", k, d(p.position.x), d(p.position.y), d(p.position.z), d(t.sim.world->height(glm::vec2(p.position.x, p.position.z))));
        slowest = std::max(slowest, seconds);
    }
    std::printf("  %d of 6 straight lines reach dry land, in up to %.0f s\n", landed, d(slowest));
    check(landed >= 4, "swimmers get ashore on most of the coast");
}

// The server goes away and comes back: clients find their way aboard again.
void restart() {
    JobSystem jobs{2};
    auto server = std::make_unique<GameServer>(SessionConfig{});
    if (!server->start(0)) return check(false, "server starts");
    const uint16_t port = server->port();
    GameClient client(jobs);
    client.connect({0x7f000001, port}, "Tester");
    auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, {});
            nextStep();
        }
    };
    run(9.0f);
    check(client.status() == GameClient::Status::Playing, "plays");
    server.reset();
    run(0.5f);
    check(client.status() == GameClient::Status::Lost, "notices that the server is gone");
    SessionConfig other;
    other.world.seed = 7;
    server = std::make_unique<GameServer>(other);
    if (!server->start(port)) return check(false, "server starts again");
    run(5.0f);
    check(client.status() == GameClient::Status::Playing && client.predicted().boat == 1, "is aboard again");
    check(client.config().world.seed == 7 && client.viewTime() < server->time(), "in the new world, at its time");
}

// The same world begun afresh, by a server that has saved nothing: its numbers start again from
// the bottom, and the clients must not hold on to what they had from the last one.
void freshRestart() {
    JobSystem jobs{2};
    const SessionConfig c;
    auto server = std::make_unique<GameServer>(c);
    if (!server->start(0)) return check(false, "server starts");
    const uint16_t port = server->port();
    WorldSave old = server->save();
    old.adventure.chart.revision = 500; // much has been drawn
    server = std::make_unique<GameServer>(c);
    server->resume(old);
    if (!server->start(port)) return check(false, "server goes on");
    GameClient client(jobs);
    client.connect({0x7f000001, port}, "Tester");
    auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, {});
            nextStep();
        }
    };
    run(3.0f); // not long: the clock goes back by less than anybody would notice
    check(client.playing() && client.chart().revision > 500, "plays, with the old chart");
    server = std::make_unique<GameServer>(c);
    if (!server->start(port)) return check(false, "server starts again");
    run(1.5f);
    std::printf("  chart revision %u, %.2f s behind the server\n", client.chart().revision, server->time() - client.viewTime());
    check(client.status() == GameClient::Status::Playing && client.viewTime() < server->time() && client.viewTime() > server->time() - 0.5, "aboard again at once, at the new server's time");
    check(client.chart().revision > 0 && client.chart().revision < 500, "with the new chart");
    check(client.tackle().revision > 0 && !client.ships().empty(), "and the new gear");
}

// What somebody is standing on stays solid, and the shore stays where it is, however far the others have gone.
void wideWorld() {
    JobSystem jobs{4};
    SessionConfig c;
    c.world.homeVillage = true;
    SimulationWorld sim(c, jobs);
    const Island home = *sim.world->islandInCell(0, 0);
    const auto count = [&](glm::vec2 p) {
        std::vector<Solid> solids;
        sim.colliders->gather(p, 6.0f, solids);
        return solids.size();
    };
    const glm::vec2 stand = home.bay;
    sim.colliders->prefetch(stand, true);
    const size_t before = count(stand);
    size_t fewest = before;
    for (int i = 0; i < 600; ++i) { // others, sailing on and on
        sim.colliders->prefetch(stand);
        sim.colliders->prefetch({5000.0f + 64.0f * static_cast<float>(i), 9000.0f});
        fewest = std::min(fewest, count(stand));
    }
    std::printf("  %zu solids at the pier, at worst %zu\n", before, fewest);
    check(before > 0 && fewest == before, "the pier stays while others travel");

    std::vector<glm::vec2> crews; // sixteen crews, each in waters of their own
    for (int i = 0; i < 16; ++i) crews.push_back(home.center + glm::vec2(static_cast<float>(i % 4) - 1.5f, static_cast<float>(i / 4) - 1.5f) * kShoreRegionCell);
    double time = 0.0;
    int missing = 0;
    for (const bool settled : {false, true})
        for (int step = 0; step < (settled ? 60 : 1); ++step) {
            sim.sea->setTime(time += 1.0 / 60.0);
            for (const glm::vec2 p : crews) sim.sea->prefetch(p, !settled);
            if (settled)
                for (const glm::vec2 p : crews) missing += std::abs(sim.sea->sample(p).bed - sim.world->height(p)) > 3.0f;
        }
    std::printf("  shore unknown to somebody: %d times\n", missing);
    check(missing == 0 && jobs.pending() == 0, "everybody keeps their shore, and none is worked out twice");
}

// The game starts with the ship made fast at the nearest pier, wherever that is.
void docked() {
    for (const bool village : {true, false}) {
        SessionConfig c;
        c.world.homeVillage = village;
        c.ship = 1;
        c.fleet = c.docked = true;
        GameServer server(c);
        if (!server.start(0)) return check(false, "server starts");
        JobSystem jobs{2};
        GameClient client(jobs);
        client.connect({0x7f000001, server.port()}, "Tester");
        const glm::vec3 start = server.boatsAt(server.time())[0].position;
        auto run = [&](float seconds) {
            for (float t = 0; t < seconds; t += 0.01f) {
                client.update(0.01f, {});
                nextStep();
            }
        };
        run(4.0f);
        if (!client.playing() || client.boats().size() < 2) return check(false, "everybody is there");
        const BoatState& ship = client.boats()[0];
        const auto island = client.world()->nearestIsland({ship.position.x, ship.position.z}, 150.0f);
        std::printf("  %s: %.1f m from where she was tied, other ship %.0f m away\n", village ? "home village" : "nearest village", d(glm::length(ship.position - start)), d(glm::length(ship.position - client.boats()[1].position)));
        check(linesTied(ship) == 2 && !ship.holding && client.predicted().boat == ship.id, "aboard, at the pier, anchor up");
        check(island && island->village && (island->cellX == 0 && island->cellZ == 0) == village, "of the nearest village");
        check(glm::length(ship.position - start) < 5.0f && ship.water == 0.0f, "and she lies there quietly");
        check(std::ranges::all_of(client.boats().begin() + 1, client.boats().end(), [&](const BoatState& o) { return o.spec().tender || glm::length(ship.position - o.position) > 25.0f; }), "clear of the other ships");
    }
}

// Two ships on one server; the host swaps the flagship.
void fleet() {
    SessionConfig c;
    c.ship = 1;
    c.fleet = true;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, {});
            nextStep();
        }
    };
    run(8.0f);
    if (!client.playing() || client.boats().size() < 2) return check(false, "both ships are there");
    check(client.boats()[0].type == 1 && client.boats()[1].type == 0 && client.predicted().boat == client.boats()[0].id, "both ships are there, everybody starts on the galleon");
    for (const std::string_view id : {"barge", "junk", "war-galleon", "great-britain"}) check(std::ranges::count(client.boats(), shipType(id), &BoatState::type) == 1, "so is every other kind of ship");
    for (size_t i = 0; i < client.boats().size(); ++i)
        for (size_t k = 0; k < i; ++k)
            if (!client.boats()[i].spec().tender) check(glm::length(client.boats()[i].position - client.boats()[k].position) > 35.0f, "each with room to swing");
    const size_t ships = client.boats().size();
    const float apart = glm::length(client.boats()[0].position - client.boats()[1].position);
    std::printf("  %.0f m apart, server step %.2f ms\n", d(apart), d(server.stepMilliseconds()));
    check(apart > 22.0f && apart < 150.0f, "near each other, not on top of each other");
    // Ram the anchored sloop.
    server.modifyBoats([](std::vector<BoatState>& boats) {
        const glm::vec3 side = boats[1].rotation * glm::vec3(1, 0, 0);
        boats[0].position = boats[1].position + side * 26.0f;
        boats[0].rotation = glm::angleAxis(std::atan2(-side.x, -side.z), glm::vec3(0, 1, 0));
        boats[0].velocity = side * -6.0f;
        boats[0].holding = false;
        boats[0].cable = 0.0f;
    });
    float closest = 1e9f, fastest = 0.0f;
    for (int i = 0; i < 80; ++i) {
        run(0.1f);
        const auto boats = server.boatsAt(server.time());
        closest = std::min(closest, glm::length(boats[0].position - boats[1].position));
        for (const BoatState& b : boats) fastest = std::max(fastest, glm::length(b.velocity));
    }
    std::printf("  rammed: centres at least %.1f m apart, fastest %.1f m/s\n", d(closest), d(fastest));
    check(closest > 8.0f && fastest < 15.0f, "they collide instead of passing through each other");
    // Another style of the same ship: she sails on where she is.
    SessionConfig restyled = server.config();
    restyled.ship = 2;
    server.setConfig(restyled);
    const glm::vec3 before = server.boatsAt(server.time())[0].position;
    run(1.0f);
    check(client.boats().size() == ships && client.boats()[0].type == 2 && client.predicted().boat == client.boats()[0].id && glm::length(server.boatsAt(server.time())[0].position - before) < 12.0f, "a new coat of paint leaves ship and crew where they are");
    SessionConfig other = server.config();
    other.ship = 0;
    other.fleet = false;
    server.setConfig(other);
    run(2.0f);
    check(client.playing() && std::ranges::count(client.boats(), false, [](const BoatState& b) { return b.spec().tender; }) == 1 && client.boats()[0].type == 0 && client.predicted().boat == client.boats()[0].id, "the host can change ships; people are moved along");
}

// The same with a real client and server: walk to the cleat, press the key.
void tieUp() {
    SessionConfig c;
    c.ship = 0;
    c.sea.waves.amplitudeScale = 0.5f;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    server.moorAtPier();
    JobSystem jobs{2};
    GameClient client(jobs), mate(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    mate.connect({0x7f000001, server.port()}, "Mate");
    auto run = [&](float seconds, PlayerControls controls = {}) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, controls);
            mate.update(0.01f, {});
            controls.use = false;
            controls.look = {}; // a turn is made once, not again with every step
            nextStep();
        }
    };
    run(5.0f);
    if (!client.playing() || !mate.playing()) return check(false, "both aboard");
    check(linesTied(client.boats()[0]) == 2 && linesTied(mate.boats()[0]) == 2, "both see her moored with two lines");
    const glm::vec3 cleat = boatTypes()[0].cleats[0];
    for (int i = 0; i < 600 && !client.mooring(); ++i) {
        const glm::vec3 to = cleat - client.predicted().position;
        PlayerControls walk;
        walk.look.x = std::remainder(std::atan2(to.x, to.z) - client.lookYaw(), glm::two_pi<float>());
        walk.move.y = 1.0f;
        run(0.02f, walk);
    }
    const auto action = client.mooring();
    if (const PlayerState& p = client.predicted(); !action) std::printf("  stuck at (%.2f, %.2f, %.2f), mode %d, aboard %d; the cleat is at (%.2f, %.2f, %.2f)\n", d(p.position.x), d(p.position.y), d(p.position.z), static_cast<int>(p.mode), p.boat, d(cleat.x), d(cleat.y), d(cleat.z));
    check(action && action->castOff, "at the cleat, the line can be cast off");
    PlayerControls use;
    use.use = true;
    run(0.6f, use);
    check(linesTied(client.boats()[0]) == 1 && linesTied(mate.boats()[0]) == 1 && client.predicted().station < 0, "one key press casts it off, for everybody");
    run(0.6f, use);
    check(linesTied(client.boats()[0]) == 2 && linesTied(mate.boats()[0]) == 2, "and the next throws it back to the pier");
    std::printf("  %u corrections, server step %.2f ms\n", client.stats().corrections, d(server.stepMilliseconds()));
}

void config() {
    SessionConfig a;
    a.world.seed = 99;
    a.world.homeType = 1;
    a.ship = 1;
    a.fleet = true;
    a.world.types[1].flora[0].density = 0.123f;
    a.sea.waves.windSpeed = 11.0f;
    a.setHours(12.5, 21.25);
    const auto bytes = encodeConfig(a);
    SessionConfig b;
    check(decodeConfig(bytes, b), "decodes");
    check(encodeConfig(b) == bytes, "round trip is exact");
    check(sameWorld(a, b) && !sameWorld(a, SessionConfig{}), "worlds compare");
    std::printf("  %zu bytes\n", bytes.size());
    bool survived = true;
    for (size_t n = 0; n < bytes.size(); n += 7) survived &= !decodeConfig(std::span(bytes).first(n), b);
    check(survived, "truncated data is refused");
    const WorldGenerator wa(a.world), wb(b.world);
    bool same = true;
    for (int i = 0; i < 2000; ++i) {
        const glm::vec2 p{static_cast<float>(i % 50) * 14.0f - 350.0f, static_cast<float>(i / 50) * 17.0f - 340.0f};
        same &= wa.height(p) == wb.height(p);
    }
    check(same, "both sides generate the same terrain");
}

// A world from before there were volcanic, snowy and cherry blossom islands stays what it was.
void olderWorld() {
    SessionConfig then;
    then.world.seed = 4711;
    then.world.types.resize(2);
    WorldSave save;
    save.seed = then.world.seed;
    save.world = encodeWorld(then.world);
    save.time = 1234.0;
    SessionConfig now;
    now.world.seed = 4711;
    now.world.types[1].weight = then.world.types[1].weight;
    GameServer server(now);
    check(server.resume(save), "it can be gone on with");
    const auto resumed = server.config().world;
    const WorldGenerator before(then.world), after(resumed);
    std::vector<Island> a, b;
    before.islandsInBox(glm::vec2(-9000.0f), glm::vec2(9000.0f), a), after.islandsInBox(glm::vec2(-9000.0f), glm::vec2(9000.0f), b);
    int changed = 0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
        changed += a[i].type != b[i].type || a[i].center != b[i].center || a[i].seed != b[i].seed;
        for (int k = 0; k < 12; ++k) changed += before.height(a[i], a[i].center + 11.0f * static_cast<float>(k)) != after.height(b[i], a[i].center + 11.0f * static_cast<float>(k));
    }
    check(a.size() == b.size() && a.size() > 40 && changed == 0, "with every island as it was");
    // And on it goes, to those who join and into the next save
    SessionConfig told;
    check(decodeConfig(encodeConfig(server.config()), told) && encodeWorld(told.world) == encodeWorld(resumed), "clients are told the same");
    GameServer again(now);
    save.world = encodeWorld(resumed);
    check(again.resume(save) && encodeWorld(again.config().world) == save.world, "saved once more, too");
    // A new world has them all
    const WorldGenerator fresh(now.world);
    b.clear();
    fresh.islandsInBox(glm::vec2(-9000.0f), glm::vec2(9000.0f), b);
    std::array<int, 5> kinds{};
    for (const Island& i : b) ++kinds[i.type];
    std::printf("  islands of a new world: %d tropical, %d temperate, %d volcanic, %d snowy, %d cherry\n", kinds[0], kinds[1], kinds[2], kinds[3], kinds[4]);
    check(std::ranges::min(kinds) >= 4, "a new world has all kinds");
}

// A server and several clients in one process, over real sockets.
void playTogether(int count, const NetConditions& net, float allowedCorrection, float allowedLead) {
    SessionConfig c;
    GameServer server(c);
    server.setConditions(net);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::vector<std::unique_ptr<GameClient>> clients;
    for (int i = 0; i < count; ++i) {
        clients.push_back(std::make_unique<GameClient>(jobs));
        clients.back()->connect({0x7f000001, server.port()}, "Tester " + std::to_string(i), net);
    }
    std::vector<PlayerControls> controls(clients.size());
    // Compare what every client shows with the server's own past.
    struct Track {
        float boatError = 0, correction = 0, jump = 0, sea = 0;
        std::map<uint8_t, glm::vec3> last;
        glm::vec3 lastSelf{0.0f};
        double lastView = 0;
        uint32_t backwards = 0;
    };
    std::vector<Track> tracks(clients.size());
    auto run = [&](double seconds, const std::function<void(double)>& script = {}) {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        auto previous = start;
        while (std::chrono::duration<double>(Clock::now() - start).count() < seconds) {
            std::this_thread::sleep_for(std::chrono::milliseconds(7));
            const auto t = Clock::now();
            const float dt = std::chrono::duration<float>(t - previous).count();
            previous = t;
            if (script) script(std::chrono::duration<double>(t - start).count());
            for (size_t i = 0; i < clients.size(); ++i) {
                GameClient& cl = *clients[i];
                cl.update(dt, controls[i]);
                controls[i].use = controls[i].returnAboard = false;
                if (!cl.playing() || cl.boats().empty()) continue;
                Track& track = tracks[i];
                if (cl.viewTime() < track.lastView) ++track.backwards;
                track.lastView = cl.viewTime();
                const auto truth = server.boatsAt(cl.viewTime());
                if (!truth.empty() && cl.viewTime() < server.time())
                    track.boatError = std::max(track.boatError, glm::length(truth[0].toWorld({0, 1.25f, 5}) - cl.boats()[0].toWorld({0, 1.25f, 5})));
                for (const PlayerSnapshot& o : cl.others()) {
                    if (const auto l = track.last.find(o.id); l != track.last.end() && o.state.boat)
                        track.jump = std::max(track.jump, glm::length(o.state.position - l->second) - 6.0f * dt);
                    track.last[o.id] = o.state.position;
                }
            }
        }
    };
    run(6.0);
    bool all = true, aboard = true, see = true;
    for (const auto& cl : clients) {
        all &= cl->playing();
        aboard &= cl->playing() && cl->predicted().boat == 1;
        see &= cl->others().size() == clients.size() - 1;
    }
    check(all, "everybody gets in");
    check(aboard, "everybody starts aboard the boat");
    check(see, "everybody sees everybody");
    if (!all) return;
    for (auto& t : tracks) t = {};
    std::vector<uint32_t> before;
    for (const auto& cl : clients) before.push_back(cl->stats().corrections);

    // Client 0 walks to the capstan, 1 to the helm, 2 to the sail; the rest run about.
    const auto& stations = boatTypes()[0].stations;
    const size_t post[3] = {2, 0, 1};
    auto walkTo = [&](size_t i, glm::vec3 target) {
        const glm::vec3 to = target - clients[i]->predicted().position;
        const float dist = glm::length(glm::vec2(to.x, to.z));
        controls[i].look.x = std::remainder(std::atan2(to.x, to.z) - clients[i]->lookYaw(), 6.2831853f) * 0.3f;
        controls[i].move = {0.0f, dist > 0.35f ? 1.0f : 0.0f};
        return dist < 1.2f;
    };
    std::vector<double> lastUse(clients.size(), 0.0);
    std::vector<size_t> leg(clients.size(), 0);
    const std::array<glm::vec3, 3> route[3] = {{{{0.8f, 0, -0.5f}, {0.9f, 0, 2.6f}, {0, 0, 3.4f}}}, {{{0.9f, 0, -2.4f}, {0.9f, 0, -4.2f}, {0, 0, -5.4f}}}, {{{0.8f, 0, 0.2f}, {0.5f, 0, 0.3f}, {0, 0, 0.35f}}}};
    run(14.0, [&](double t) {
        for (size_t i = 0; i < clients.size(); ++i) {
            if (i < 3) {
                if (clients[i]->predicted().station >= 0) {
                    controls[i].move = {0, 0};
                    controls[i].look = {0, 0};
                    if (i == 0) controls[i].move.y = 1.0f;
                    if (i == 2) controls[i].move.y = -1.0f;
                    continue;
                }
                if (walkTo(i, route[i][leg[i]])) {
                    if (leg[i] < 2) ++leg[i];
                    else if (t - lastUse[i] > 0.6) controls[i].use = true, lastUse[i] = t;
                }
            } else {
                walkTo(i, stations[1].stand + glm::vec3(std::sin(t * 1.3 + static_cast<double>(i)) * 1.5, 0, 0.6));
            }
        }
    });
    bool posted = true;
    for (size_t i = 0; i < 3 && i < clients.size(); ++i) {
        const int s = clients[i]->predicted().station;
        const bool right = s >= 0 && stations[static_cast<size_t>(s)].kind == stations[post[i]].kind;
        if (!right) std::printf("  client %zu: station %d at (%.2f, %.2f, %.2f) leg %zu\n", i, s, d(clients[i]->predicted().position.x), d(clients[i]->predicted().position.y), d(clients[i]->predicted().position.z), leg[i]);
        posted &= right;
    }
    check(posted, "three people take capstan, helm and sail");
    const BoatState startBoat = clients[0]->boats()[0];
    run(10.0, [&](double) {
        if (controls.size() > 1) controls[1].move.x = 1.0f;
    });
    const BoatState nowBoat = clients[0]->boats()[0];
    std::printf("  boat: cable %.1f m, sail %.2f, wheel %.2f, speed %.1f m/s, moved %.0f m\n", d(nowBoat.cable), d(nowBoat.sails[0].lowered), d(nowBoat.wheel), d(glm::length(nowBoat.velocity)), d(glm::length(nowBoat.position - startBoat.position)));
    check(nowBoat.cable < 1.0f && nowBoat.sails[0].lowered > 0.9f && nowBoat.wheel > 0.9f, "together they get her under way");
    check(glm::length(nowBoat.position - startBoat.position) > 10.0f, "she sails");

    // Client 0 lets the anchor go again.
    run(5.0, [&](double) { controls[0].move.y = -1.0f; });
    check(clients[0]->boats()[0].cable > 3.0f && server.boatsAt(server.time())[0].cable > 3.0f, "the anchor goes down");

    float boatError = 0, jump = 0, correction = 0, lead = 0;
    uint32_t backwards = 0;
    for (size_t i = 0; i < clients.size(); ++i) {
        const auto& s = clients[i]->stats();
        std::printf("  client %zu: boat within %.4f m of the server's, others jump %.3f m, corrections %u (last %.3f m), delay %.0f ms, round trip %.0f ms\n", i, d(tracks[i].boatError), d(tracks[i].jump),
                    s.corrections - before[i], d(s.correction), d(s.delay * 1000), d(s.roundTrip * 1000));
        boatError = std::max(boatError, tracks[i].boatError);
        jump = std::max(jump, tracks[i].jump);
        correction = std::max(correction, s.correction);
        lead = std::max(lead, s.delay);
        backwards += tracks[i].backwards;
    }
    std::printf("  server step %.2f ms\n", d(server.stepMilliseconds()));
    check(boatError < allowedLead, "all clients show the same boat as the server");
    check(jump < 0.12f, "other people move smoothly");
    check(correction < allowedCorrection, "predictions agree with the server");
    check(backwards == 0, "time never runs backwards");

    // Somebody leaves; somebody new comes aboard while under way.
    clients.pop_back();
    controls.pop_back();
    tracks.pop_back();
    clients.push_back(std::make_unique<GameClient>(jobs));
    clients.back()->connect({0x7f000001, server.port()}, "Latecomer", net);
    controls.push_back({});
    tracks.push_back({});
    // The host changes the weather and the time of day for everybody.
    SessionConfig stormy = server.config();
    stormy.sea.waves.windSpeed = 12.0f;
    stormy.setHours(server.time(), 22.0);
    server.setConfig(stormy);
    run(4.0);
    check(clients.back()->playing() && clients.back()->predicted().boat == 1, "a latecomer spawns on the moving boat");
    check(clients[0]->others().size() == clients.size() - 1, "whoever left is gone");
    bool weather = true;
    for (const auto& cl : clients) weather &= cl->config().sea.waves.windSpeed == 12.0f && std::abs(cl->config().hoursAt(cl->viewTime()) - 22.0) < 0.5;
    check(weather, "the new weather and time of day reach everybody");
}

void session() { playTogether(4, {}, 0.02f, 0.02f); }
void badNetwork() { playTogether(4, {.latency = 0.05f, .jitter = 0.03f, .loss = 0.08f}, 0.35f, 0.15f); }

// Speaks the protocol by hand, to say things GameClient never would.
struct Stranger {
    explicit Stranger(uint16_t port) : server{0x7f000001, port} { socket.bind(0); }
    ByteWriter message(MessageType type) const {
        ByteWriter w;
        MessageHeader h{.type = type, .session = session};
        serialize(w, h);
        return w;
    }
    size_t hello(uint64_t proof) {
        ByteWriter w = message(MessageType::Hello);
        w.value(uint32_t{0});
        w.value(proof);
        w.text("", kMaxNameLength);
        Appearance look = Appearance::ordinary();
        serialize(w, look);
        socket.send(server, w.data());
        return w.size();
    }
    // Bytes received in this time; remembers the token of a challenge.
    size_t listen(float seconds) {
        size_t bytes = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::lround(seconds * 1000.0f)); // a float cannot hold the uptime
        do {
            while (const auto packet = socket.receive()) {
                bytes += packet->second.size();
                ByteReader r(packet->second);
                MessageHeader h;
                serialize(r, h);
                if (h.type == MessageType::Challenge) r.value(token);
            }
            if (seconds > 0.0f) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } while (std::chrono::steady_clock::now() < end);
        return bytes;
    }
    NetAddress server;
    UdpSocket socket;
    uint64_t session = 1234567, token = 0;
};

// Nobody can have the server send its data to an address that did not ask for it.
void handshake() {
    GameServer server(SessionConfig{});
    if (!server.start(0)) return check(false, "server starts");
    Stranger s(server.port()), other(server.port());
    for (const uint64_t guess : {uint64_t{0}, uint64_t{42}}) {
        const size_t asked = s.hello(guess), got = s.listen(0.5f);
        std::printf("  %zu bytes sent, %zu received\n", asked, got);
        check(got > 0 && got <= asked && server.playerCount() == 0, "without the right token: a small answer and no place aboard");
    }
    other.hello(s.token);
    other.listen(0.3f);
    check(server.playerCount() == 0 && other.token != s.token, "a token is good for one address only");
    s.hello(s.token);
    check(s.listen(0.5f) > 1000 && server.playerCount() == 1, "with it, the world arrives");
}

// Garbage, floods and absurd inputs do not disturb the others.
void hostileInput() {
    GameServer server(SessionConfig{});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    const auto run = [&](float seconds, const std::function<void()>& each) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::lround(seconds * 1000.0f)); // a float cannot hold the uptime
        while (std::chrono::steady_clock::now() < end) {
            client.update(0.01f, {});
            each();
            nextStep();
        }
    };
    run(8.0f, [] {});
    if (!client.playing()) return check(false, "the honest client plays");
    Stranger s(server.port());
    s.hello(0);
    s.listen(0.3f);
    s.hello(s.token);
    s.listen(0.3f);
    check(server.playerCount() == 2, "the hostile one is aboard");
    const uint32_t before = client.stats().snapshots;
    const double start = server.time();
    uint32_t sequence = 0, random = 1;
    run(5.0f, [&] {
        ByteWriter w = s.message(MessageType::Input);
        w.value(static_cast<uint8_t>(4));
        for (int i = 0; i < 4; ++i) {
            const float huge = i % 2 ? 3e38f : -3e38f;
            PlayerInput in{.sequence = ++sequence, .viewTime = i % 2 ? 1e300 : -1e300, .frame = static_cast<uint16_t>(sequence * 77), .yaw = huge, .pitch = huge, .moveX = huge, .moveY = huge, .buttons = 0xff};
            serialize(w, in);
        }
        s.socket.send(s.server, w.data());
        for (int i = 0; i < 100; ++i) { // valid headers, random contents
            ByteWriter g = s.message(static_cast<MessageType>(i % 2 ? 2 : 9));
            for (int k = 0; k < i; ++k) g.value(static_cast<uint8_t>((random = random * 1664525u + 1013904223u) >> 24));
            s.socket.send(s.server, g.data());
        }
        s.listen(0.0f);
    });
    const uint32_t snapshots = client.stats().snapshots - before;
    std::printf("  %u snapshots in 5 s, server time %.1f s\n", snapshots, server.time() - start);
    check(client.status() == GameClient::Status::Playing && snapshots > 100, "the honest client still gets its snapshots");
    check(server.time() - start > 4.0, "the server keeps time");
    const auto boats = server.boatsAt(server.time());
    check(!boats.empty() && std::isfinite(boats[0].position.x) && std::isfinite(boats[0].rotation.w), "the boat is still a boat");
}

// Who finds the server full gets in once somebody leaves.
void fullServer() {
    GameServer server(SessionConfig{});
    if (!server.start(0)) return check(false, "server starts");
    std::vector<std::unique_ptr<Stranger>> crew;
    for (size_t i = 0; i < kMaxPlayers; ++i) {
        crew.push_back(std::make_unique<Stranger>(server.port()));
        crew.back()->hello(0);
        crew.back()->listen(0.05f);
        crew.back()->hello(crew.back()->token);
    }
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    const auto run = [&](float seconds) { // hellos keep the crew from timing out
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::lround(seconds * 1000.0f)); // a float cannot hold the uptime
        while (std::chrono::steady_clock::now() < end) {
            client.update(0.01f, {});
            for (const auto& s : crew) {
                s->hello(s->token);
                s->listen(0.0f);
            }
            nextStep();
        }
    };
    run(1.0f);
    check(server.playerCount() == kMaxPlayers && client.status() == GameClient::Status::Full, "it is told that there is no room");
    crew.back()->socket.send(crew.back()->server, crew.back()->message(MessageType::Bye).data());
    crew.pop_back();
    run(6.0f);
    check(client.status() == GameClient::Status::Playing && client.playing(), "and goes aboard when there is");
}

// Whatever there is to tell, no packet is too big for the way, and with a full crew the state of the world fits into one.
void packetSizes() {
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) {
        while (a.state().items.size() < kMaxItems && a.spawn(itemType("bottle"), {0.0f, 30.0f, 0.0f})) {}
    });
    std::vector<std::unique_ptr<Stranger>> crew;
    for (size_t i = 0; i + 1 < kMaxPlayers; ++i) {
        crew.push_back(std::make_unique<Stranger>(server.port()));
        crew.back()->hello(0);
        crew.back()->listen(0.05f);
        crew.back()->hello(crew.back()->token);
    }
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Longest name ok");
    size_t typical = 0, biggest = 0, snapshots = 0, inOne = 0, parts = 0;
    for (int i = 0; i < 400; ++i) {
        client.update(0.01f, {});
        for (const auto& s : crew) {
            if (i % 50 == 0) s->hello(s->token);
            if (s != crew.front()) {
                s->listen(0.0f);
                continue;
            }
            while (const auto packet = s->socket.receive()) {
                ByteReader r(packet->second);
                MessageHeader h;
                serialize(r, h);
                biggest = std::max(biggest, packet->second.size());
                parts += h.type == MessageType::Part;
                if (i > 200 && h.type == MessageType::Snapshot) typical = std::max(typical, packet->second.size());
                if (i > 200 && h.type == MessageType::Snapshot) ++snapshots, inOne += packet->second.size() <= kMaxPacketSize;
            }
        }
        nextStep();
    }
    std::printf("  largest snapshot sent whole %zu; biggest %zu bytes, %zu of %zu snapshots in one piece, %zu parts\n", typical, biggest, inOne, snapshots, parts);
    check(biggest <= kMaxPacketSize && parts > 0, "big messages come in parts that fit");
    check(snapshots > 40 && 10 * inOne >= 9 * snapshots, "with a full crew the snapshots seldom need that");
    check(client.playing() && client.others().size() == kMaxPlayers - 1 && client.adventure().items.size() >= kMaxItems - 1, "and arrive whole");
    check(std::ranges::all_of(client.others(), [](const PlayerSnapshot& p) { return p.name.starts_with("Sailor"); }), "everybody has a name");
}

// What the menu remembers.
void preferences() {
    const auto directory = std::filesystem::temp_directory_path() / ("ocean_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto path = directory / "deeper" / "menu.conf";
    game::Preferences p = game::Preferences::load(path);
    check(p.name.empty() && p.servers.empty(), "no file: defaults");
    p.name = "Anne Bonny";
    for (int i = 0; i < 9; ++i) p.remember("10.0.0." + std::to_string(i));
    p.remember("10.0.0.5");
    p.settings = {{"volume", 0.35f}, {"vsync", 0.0f}};
    p.look = Appearance::random(3);
    check(p.servers.size() == game::Preferences::kMaxServers && p.servers[0] == "10.0.0.5" && p.servers[1] == "10.0.0.8", "the latest first, each once, not too many");
    check(p.save(path), "saves, making the folder");
    const game::Preferences q = game::Preferences::load(path);
    check(q.name == p.name && q.servers == p.servers && q.settings == p.settings && q.look == p.look, "comes back the same");
    std::ofstream(path) << "rubbish\n=\nname = A name that is much too long\nserver =   a.example:1  \nserver = a.example:1\nserver=\nlook = 12zz\nset-volume = loud\nset-vsync = nan\nset-mouse-speed = 2\n";
    const game::Preferences r = game::Preferences::load(path);
    check(r.name.size() <= kMaxNameLength && r.servers == std::vector<std::string>{"a.example:1"} && r.settings == std::map<std::string, float>{{"mouse-speed", 2.0f}} && !r.look, "survives a damaged file");
    check(game::trimmed(" \t x y \n") == "x y" && game::trimmed("  ").empty(), "trims");
    std::filesystem::remove_all(directory);
}

struct TestFolder {
    std::filesystem::path path = std::filesystem::temp_directory_path() / ("ocean_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~TestFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};
std::vector<uint8_t> contents(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
void overwrite(const std::filesystem::path& path, std::span<const uint8_t> data) {
    std::ofstream(path, std::ios::binary | std::ios::trunc).write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}
size_t filesIn(const std::filesystem::path& folder) { return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(folder), {})); }

// The file a server keeps its world in: comes back the same, or is refused as a whole.
void worldFile() {
    WorldSave a;
    a.seed = 99;
    a.world = encodeWorld({});
    a.time = 12345.678;
    a.hours = 100.25;
    BoatState boat = makeBoat(1, 2, {1200.5f, 0.3f, -800.25f}, 1.2f);
    boat.velocity = {1.0f, 0.1f, 2.0f};
    boat.sails[1] = {0.7f, -0.3f};
    boat.cable = 12.0f, boat.holding = true, boat.anchor = {1201.0f, -9.0f, -801.0f};
    boat.lines[0] = {true, {1190.0f, 2.0f, -800.0f}, 6.5f};
    boat.leaks[2] = 3, boat.water = 0.4f;
    a.boats = {boat};
    AdventureSave& s = a.adventure;
    s.state.gold = 4321;
    s.state.store = {{itemType("table-lantern"), 2}};
    s.fitted = {{"galleon", {{7, itemType("coffee-pot"), 0, {1.0f, 2.0f, 3.0f}, 0.5f}, {8, itemType("captain-chest"), 400, {0.5f, 2.0f, 1.0f}, 0.0f}}}};
    s.state.items = {{.id = 9, .type = itemType("rum-keg"), .boat = 2, .worth = 5, .position = {0.1f, 0.2f, 0.3f}}};
    s.state.hunts = {{3, -4, 5, {10.0f, 20.0f}, 2}};
    s.state.holes = {{{1.0f, 2.0f, 3.0f}, 2}};
    s.state.deliveries = {{4, itemType("mail-sack"), 1, -1, 90, 13000.0, 80}};
    s.state.gluts = {{1, 2, itemType("rum-keg"), -3}};
    s.state.taken = {11, 22};
    s.state.standings = {{1, -1, 65, 3, true}, {2, 0, 7}};
    s.chart = {.revision = 6, .islands = {{1, 2, Known::Seen}}, .course = {{{500.0f, 600.0f}, true}}};
    s.visited = {77};
    s.nextItem = 10, s.nextHunt = 4, s.nextEvent = 40, s.nextDelivery = 5, s.revision = 8, s.luck = 123;

    const std::vector<uint8_t> bytes = encodeWorldSave(a);
    std::printf("  %zu bytes\n", bytes.size());
    WorldSave b;
    check(decodeWorldSave(bytes, b) == LoadResult::Loaded, "comes back");
    check(encodeWorldSave(b) == bytes && b.time == a.time && b.adventure.state.gold == 4321 && b.boats.size() == 1 && b.boats[0].position == boat.position && b.boats[0].leaks == boat.leaks &&
              b.adventure.fitted[0].fittings[1].worth == 400 && b.adventure.state.items[0].type == itemType("rum-keg"),
          "exactly the same");

    const auto standings = [](const WorldSave& w) { return w.adventure.state.standings; };
    check(standings(b).size() == 2 && standings(b)[0].points == 65 && standings(b)[0].festival == 3 && standings(b)[0].thanked && standings(b)[1].festival == kNoFestival, "with what the villages think of the crew");

    a.adventure.tackle = firstTackle();
    for (const uint32_t version : {1u, 2u, 3u}) { // before there was fishing, and before there was reputation
        WorldSave c;
        check(decodeWorldSave(encodeWorldSave(a, version), c) == LoadResult::Loaded && c.adventure.state.gold == 4321 && standings(c).empty() && c.adventure.tackle.has_value() == (version >= 2), "a world of version " + std::to_string(version) + " is read, and nobody knows the crew yet");
    }

    WorldSave untouched;
    untouched.seed = 5;
    bool refused = true;
    for (size_t n = 0; n < bytes.size(); ++n) refused &= decodeWorldSave(std::span(bytes).first(n), untouched) == LoadResult::Damaged;
    check(refused, "cut short anywhere, it is refused");
    for (size_t i = 0; i < bytes.size(); ++i) {
        std::vector<uint8_t> broken = bytes;
        broken[i] ^= 0x10;
        refused &= decodeWorldSave(broken, untouched) != LoadResult::Loaded;
    }
    check(refused && untouched.seed == 5 && untouched.boats.empty(), "with any byte wrong, too, and nothing of it is used");
    std::vector<uint8_t> longer = bytes, newer = bytes;
    longer.push_back(0);
    newer[8] = kWorldSaveVersion + 1;
    check(decodeWorldSave(longer, b) == LoadResult::Damaged && decodeWorldSave(newer, b) == LoadResult::OtherVersion, "so are extra bytes and a newer version");

    const TestFolder folder;
    const auto path = folder.path / "deeper" / "world.sav";
    check(readWorldSave(path, b) == LoadResult::Missing, "no file is no error");
    check(writeWorldSave(path, bytes) && contents(path) == bytes && readWorldSave(path, b) == LoadResult::Loaded, "is written, making the folder");
    WorldSave later = a;
    later.time += 60.0;
    overwrite(folder.path / "deeper" / "world.sav.new", std::vector<uint8_t>(100000, 1)); // left by a crash
    check(writeWorldSave(path, encodeWorldSave(later)) && readWorldSave(path, b) == LoadResult::Loaded && b.time == later.time && filesIn(path.parent_path()) == 1, "and replaced, leaving nothing behind");
    later.boats[0].position.x = std::numeric_limits<float>::quiet_NaN();
    check(!writeWorldSave(path, encodeWorldSave(later)) && readWorldSave(path, b) == LoadResult::Loaded, "a world that could not be read back does not replace a good one");
    std::filesystem::create_directory(folder.path / "deeper" / "world.sav.new");
    check(!writeWorldSave(path, bytes) && readWorldSave(path, b) == LoadResult::Loaded, "nor does one that cannot be written");
    const auto first = keepCopy(path, "damaged"), second = keepCopy(path, "damaged");
    check(first && second && *first != *second && contents(*first) == contents(path) && contents(*second) == contents(path), "copies don't replace each other");
    check(readWorldSave(folder.path, b) == LoadResult::Unreadable, "what cannot be read is not called missing");
}

// What belongs to fishing outlives a restart, too, and ships from before there was any get it.
void savedTackle() {
    std::vector<BoatState> boats{makeBoat(1, 1, {4000.0f, 0.0f, 4000.0f}, 0.0f)};
    Adventure a(3);
    a.fitOut(boats);
    a.giveTackle(), a.fillBook();
    AdventureSave s = a.save();
    const uint8_t cod = fishItem(FishKind::Cod), chest = itemType("fish-chest");
    for (Fitting& f : s.fitted[0].fittings)
        if (f.type == chest) f.worth = 5;
    s.nextChest = 6;
    s.tackle->larder = {{5, cod, packFish(3.0f)}, {4, cod, packFish(2.0f)}}; // there is no chest 4
    WorldSave w, back;
    w.adventure = s;
    const auto bytes = encodeWorldSave(w);
    check(decodeWorldSave(bytes, back) == LoadResult::Loaded && back.adventure.tackle && encodeWorldSave(back) == bytes, "tackle comes back from the file");
    for (const bool same : {true, false}) {
        Adventure b(4);
        b.restore(back.adventure, same);
        const TackleBox& t = b.tackle();
        check(t.rods == a.tackle().rods && t.bobbers == a.tackle().bobbers && t.book[3].count == a.tackle().book[3].count && t.book[3].best == a.tackle().book[3].best, "the rods, the bobbers and the book");
        check(t.larder.size() == 1 && stowedIn(t, 5) == 1 && t.revision > a.tackle().revision && b.save().nextChest == 6, "and the fish, if their chest is there");
    }
    // From a server that knew no fishing
    std::erase_if(w.adventure.fitted[0].fittings, [&](const Fitting& f) { return f.type == chest || f.type == itemType("rod-rack"); });
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(w, 1), old) == LoadResult::Loaded && !old.adventure.tackle, "an older file is still read");
    Adventure c(5);
    c.restore(old.adventure, true);
    check(c.tackle().rods == firstTackle().rods && std::ranges::contains(c.state().store, itemType("rod-rack"), &Stored::type) && std::ranges::contains(c.state().store, chest, &Stored::type), "and finds a rack and a chest in the store");
}

// One server stops, the next goes on: with the same things in the same places.
void savedWorld() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.ship = 1;
    c.fleet = c.docked = true;
    c.damage = false;
    auto server = std::make_unique<GameServer>(c);
    server->setPauseWhenEmpty(true);
    if (!server->start(0)) return check(false, "server starts");
    const uint16_t port = server->port();
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, port}, "Tester");
    auto run = [&](float seconds) {
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, {});
            nextStep();
        }
    };
    run(3.0f);
    if (!client.playing()) return check(false, "somebody plays");
    const uint8_t lantern = itemType("table-lantern"), chest = itemType("captain-chest"), me = client.id();
    glm::vec3 pier{0.0f};
    server->modifyBoats([&](std::vector<BoatState>& boats) {
        pier = boats[0].position;
        boats[0].lines = {}; // out at sea
        boats[0].position += glm::vec3(900.0f, 0.0f, 700.0f);
        boats[0].wheel = 0.4f;
    });
    server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld& sim) {
        a.earn(777);
        a.stow(lantern, 5);
        a.giveMap(1, me, {boats[1].position.x, boats[1].position.z}, sim);
        a.spawn(chest, {0.0f, 3.0f, 0.0f}, boats[0].id, 350)->holder = me; // in somebody's arms
        a.spawn(itemType("rum-keg"), {pier.x, 3.0f, pier.z});
    });
    // The furniture: one piece less than she was delivered with
    server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld&) {
        AdventureSave s = a.save();
        for (FamilyFittings& f : s.fitted)
            if (f.family == boats[0].spec().family) f.fittings.pop_back();
        std::ranges::find(s.state.items, chest, &ItemState::type)->holder = 0;
        a.restore(s, true);
    });
    run(1.5f);

    const WorldSave before = server->save();
    server.reset();
    const AdventureState& old = before.adventure.state;
    check(old.gold == 777 && before.adventure.visited.size() + old.hunts.size() > 0 && before.time > 2.0, "something has happened");
    check(std::ranges::all_of(old.items, [](const ItemState& i) { return i.holder == 0; }), "nobody holds anything in a save");

    // Through the file and back, in other weather
    WorldSave loaded;
    if (decodeWorldSave(encodeWorldSave(before), loaded) != LoadResult::Loaded) return check(false, "the save can be read");
    SessionConfig foggy = c;
    foggy.sea.weather.mode = foggy.sea.weather.previous = WeatherMode::Fog;
    server = std::make_unique<GameServer>(foggy);
    server->setPauseWhenEmpty(true);
    check(server->resume(loaded), "it is the same world");
    if (!server->start(port)) return check(false, "server starts again");
    const WorldSave after = server->save();
    const AdventureState& now = after.adventure.state;
    const auto same = [](const auto& x, const auto& y, const auto& equal) { return std::ranges::equal(x, y, equal); };
    check(now.gold == 777 && same(now.store, old.store, [](const Stored& x, const Stored& y) { return x.type == y.type && x.count == y.count; }), "the gold and the store are there");
    check(same(after.adventure.fitted, before.adventure.fitted, [&](const FamilyFittings& x, const FamilyFittings& y) {
              return x.family == y.family && same(x.fittings, y.fittings, [](const Fitting& f, const Fitting& g) { return f.id == g.id && f.type == g.type && f.position == g.position && f.yaw == g.yaw; });
          }), "the furniture stands where it stood");
    check(same(now.items, old.items, [](const ItemState& x, const ItemState& y) { return x.id == y.id && x.type == y.type && x.boat == y.boat && x.worth == y.worth && x.position == y.position; }) && now.items.size() >= 2, "so does what lay about");
    check(same(now.hunts, old.hunts, [](const Hunt& x, const Hunt& y) { return x.id == y.id && x.spot == y.spot; }) && after.adventure.visited == before.adventure.visited && after.adventure.chart.islands.size() == before.adventure.chart.islands.size(), "the maps, the bottles and the chart");
    check(same(after.boats, before.boats, [](const BoatState& x, const BoatState& y) { return x.id == y.id && x.type == y.type && x.position == y.position && x.rotation == y.rotation && x.wheel == y.wheel; }) && glm::length(after.boats[0].position - pier) > 500.0f, "the ships are where they were, not at the pier");
    check(after.time == before.time && std::abs(after.hours - before.hours) < 1e-6, "and it is the same time");

    // Whoever kept waiting is let in again, and told what is new.
    run(4.0f);
    check(client.playing() && client.config().sea.weather.mode == WeatherMode::Fog, "a client that waited learns of the new weather");
    check(client.adventure().gold == 777 && client.viewTime() > before.time, "and sees the crew's gold, later than before");
    check(!client.boats().empty() && glm::length(client.boats()[0].position - before.boats[0].position) < 60.0f, "and the ship out at sea");
    server.reset();

    // Another flagship: she is still where she lay, and things are still on the ship they were on.
    SessionConfig sloop = c;
    sloop.ship = 0;
    {
        GameServer other(sloop);
        other.resume(before);
        if (!other.start(0)) return check(false, "server starts with another flagship");
        const WorldSave s = other.save();
        const auto item = std::ranges::find(s.adventure.state.items, chest, &ItemState::type);
        const auto galleon = std::ranges::find(s.boats, uint16_t{1}, &BoatState::type);
        check(s.boats[0].type == 0 && galleon != s.boats.end() && glm::length(galleon->position - before.boats[0].position) < 10.0f && item != s.adventure.state.items.end() && item->boat == galleon->id, "another flagship changes nothing else");
    }
    { // Saved when the piers were elsewhere: tied to bollards that are gone, and hurt
        WorldSave old = before;
        BoatState& ship = old.boats[0];
        ship.lines[0] = {true, ship.position + glm::vec3(8.0f, 2.0f, 0.0f), 6.0f};
        ship.water = 0.3f;
        SessionConfig risky = c;
        risky.damage = true;
        GameServer moved(risky);
        moved.resume(old);
        if (!moved.start(0)) return check(false, "server starts with an old save");
        const BoatState now = moved.save().boats[0];
        std::printf("  moved %.0f m, %zu lines, water %.2f\n", d(glm::length(now.position - ship.position)), linesTied(now), d(now.water));
        check(linesTied(now) == 2 && glm::length(now.position - ship.position) > 100.0f && now.water > 0.2f, "a ship whose pier has gone lies at another, as she was");
    }
    // Another hour is only for a new world, or for a clock that stands still.
    SessionConfig late = c;
    late.hoursAtBase = 22.0;
    GameServer running(late);
    running.resume(before);
    late.clockPaused = true;
    GameServer frozen(late);
    frozen.resume(before);
    check(std::abs(running.config().hoursAt(before.time) - before.hours) < 1e-6 && frozen.config().hoursAt(before.time) == 22.0, "the clock goes on, unless it is frozen");
    // Another world
    SessionConfig elsewhere = c;
    elsewhere.world.seed = 4242;
    GameServer other(elsewhere);
    check(!other.resume(before), "another seed is another world");
    if (!other.start(0)) return check(false, "server starts in another world");
    const WorldSave s = other.save();
    check(s.adventure.state.gold == 777 && s.adventure.fitted.size() == before.adventure.fitted.size() && s.time < 1.0 && s.adventure.state.hunts.empty() && s.adventure.state.items.empty(), "where only the gold and the furniture come along");
}

// Worlds hosted from the menu: a list of files, and a ship that is where she was left.
void savedWorldsList() {
    { // the folder of the game under its earlier name is kept, but only by those who have it
        const auto home = std::filesystem::temp_directory_path() / ("fairwinds_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        const auto fresh = game::userFolder(home, "worlds");
        std::filesystem::path before = fresh;
        before.replace_filename(fresh.filename() == "Fairwinds" ? "Ocean" : "ocean");
        check(fresh.filename() == "fairwinds" || fresh.filename() == "Fairwinds", "new players get a folder with the game's name");
        std::filesystem::create_directories(before / "worlds");
        check(game::userFolder(home, "worlds") == before && game::userFolder(home, "menu.conf") == fresh, "worlds from before the new name are found");
        std::filesystem::create_directories(fresh / "worlds");
        check(game::userFolder(home, "worlds") == fresh, "but the new folder comes first");
        std::filesystem::remove_all(home);
    }
    const TestFolder folder;
    check(game::savedWorlds(folder.path / "nowhere").empty() && game::savedWorlds({}).empty(), "no folder, no worlds");
    const auto path = game::pathForWorld(folder.path, "Alli's Isle!");
    check(path.filename() == "alli-s-isle.sav" && game::pathForWorld(folder.path, "../..").filename() == "world.sav" && game::pathForWorld(folder.path, "con").filename() == "world-con.sav" && game::pathForWorld(folder.path, "\xc3\xa9").filename() == "world.sav", "any name makes a harmless file name");

    SessionConfig c;
    c.world.seed = 77123;
    c.world.homeRadius = 300.0f, c.world.homeHouses = 12;
    c.docked = c.chooseShip = true;
    const uint16_t sloop = 0;
    glm::vec3 left{0.0f};
    {
        GameServer server(c);
        auto keeper = std::make_unique<game::Keeper>(path, 0.1f, "Alli's Isle!");
        if (!keeper->load(server, c.world.seed) || !server.start(0) || !keeper->begin(server)) return check(false, "a new world is hosted");
        auto worlds = game::savedWorlds(folder.path);
        check(worlds.size() == 1 && worlds[0].name == "Alli's Isle!" && worlds[0].ship.empty(), "it is there at once, with no ship yet");
        const game::KeeperThread thread(std::move(keeper), server);
        JobSystem jobs{2};
        GameClient client(jobs);
        client.connect({0x7f000001, server.port()}, "Tester");
        const auto run = [&](auto&& until) {
            for (int i = 0; i < 1500 && !until(); ++i) client.update(0.01f, {}), nextStep();
        };
        run([&] { return client.playing() && client.choosing() == client.id(); });
        client.chooseShip(sloop, true);
        run([&] { return client.playing() && !client.choosing() && client.boats().front().type == sloop; });
        check(client.boats().front().type == sloop, "a ship is chosen");
        server.modifyBoats([&](std::vector<BoatState>& boats) {
            boats[0].lines = {};
            boats[0].position += glm::vec3(700.0f, 0.0f, 500.0f);
        });
        server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld&) { a.earn(321), a.spawn(itemType("rum-keg"), {0.0f, 1.5f, 0.0f}, boats[0].id); });
        run([&, n = 0]() mutable { return ++n > 100; });
        left = server.save().boats[0].position;
        worlds = game::savedWorlds(folder.path);
        check(worlds.size() == 1 && worlds[0].gold == 321 && worlds[0].ship == boatTypes()[sloop].name, "and saved while they play");
    } // left the game: the thread saves once more, then the server stops

    WorldSave save;
    SessionConfig again; // the menu knows nothing of the world but what is in the file
    again.chooseShip = again.docked = true;
    check(readWorldSave(path, save) == LoadResult::Loaded && save.name == "Alli's Isle!" && decodeWorld(save.world, again.world) && sameWorld(again, c), "the file says which world it is");
    {
        GameServer server(again);
        game::Keeper keeper(path, 30.0f);
        if (!keeper.load(server, again.world.seed) || !server.start(0) || !keeper.begin(server)) return check(false, "it is hosted again");
        const WorldSave now = server.save();
        check(now.boats[0].type == sloop && now.shipChosen && glm::length(now.boats[0].position - left) < 60.0f && now.adventure.state.gold == 321, "the ship they chose lies where they left her");
        check(std::ranges::any_of(now.adventure.state.items, [&](const ItemState& i) { return i.type == itemType("rum-keg") && i.boat == now.boats[0].id; }), "with her cargo");
        check(readWorldSave(path, save) == LoadResult::Loaded && save.name == "Alli's Isle!", "and it keeps its name");
    }
    std::vector<uint8_t> cut = save.world;
    cut.pop_back();
    check(!decodeWorld(cut, again.world) && sameWorld(again, c), "half a world is none");
    std::ofstream(folder.path / "broken.sav") << "nothing";
    std::ofstream(folder.path / "broken.sav.damaged") << "nothing";
    const auto worlds = game::savedWorlds(folder.path);
    check(worlds.size() == 2 && std::ranges::count(worlds, LoadResult::Damaged, &game::SavedWorld::state) == 1, "a damaged one is listed as that, and copies are not listed");
    check(game::pathForWorld(folder.path, "Alli's Isle!").filename() == "alli-s-isle-2.sav" && game::freeWorldName(worlds) == "New world", "a second one of that name gets its own file");
    check(game::ageText(5) == "just now" && game::ageText(100) == "1 minute ago" && game::ageText(7300) == "2 hours ago" && game::timeText(3900) == "1 h 5 min", "ages are told in words");
}

// New worlds have a seed of their own: whatever it is, they start alongside a pier.
void anyWorld(uint32_t first) {
    for (uint32_t i = 0; i < 4; ++i) {
        SessionConfig c;
        c.world.seed = first + i * 104'729u;
        c.world.homeType = static_cast<int>(i % c.world.types.size());
        c.world.homeRadius = 620.0f, c.world.homeHouses = 50;
        c.docked = c.fleet = true;
        c.ship = 1;
        GameServer server(c);
        if (!server.start(0)) return check(false, "server starts");
        check(linesTied(server.save().boats[0]) > 0, "in world " + std::to_string(c.world.seed) + " the ship lies at a pier");
    }
}

// The whole program, stopped and started as systemd does it.
void dedicated() {
    const TestFolder folder;
    std::filesystem::create_directories(folder.path);
    const auto path = folder.path / "world.sav";
    game::SessionOptions options;
    options.seed = 31;
    options.saveFile = path.string();
    options.saveInterval = 0.25f;
    {
        UdpSocket probe; // a port that is free
        if (!probe.bind(0)) return check(false, "there is a free port");
        options.port = probe.port();
    }
    JobSystem jobs{2};
    const auto wait = [](float seconds) { std::this_thread::sleep_for(std::chrono::duration<float>(seconds)); };
    // Runs it until `during` is over, then stops it with a signal.
    const auto serve = [&](const std::function<void()>& during) {
        int code = -1;
        std::thread server([&] { code = game::runDedicatedServer(options); });
        WorldSave s;
        for (int i = 0; i < 600 && (readWorldSave(path, s) != LoadResult::Loaded || s.seed != *options.seed); ++i) wait(0.05f); // it runs, and has saved
        wait(0.3f);
        during();
        std::raise(SIGTERM);
        server.join();
        return code;
    };
    const auto play = [&](float seconds) {
        GameClient client(jobs);
        client.connect({0x7f000001, options.port}, "Tester");
        for (float t = 0; t < seconds; t += 0.01f) {
            client.update(0.01f, {});
            nextStep();
        }
        return client.playing() ? client.adventure().gold : 0u;
    };

    WorldSave s;
    double during = 0.0;
    check(serve([&] {
        play(3.0f);
        if (readWorldSave(path, s) == LoadResult::Loaded) during = s.time;
    }) == EXIT_SUCCESS, "runs, and stops when told to");
    check(during > 0.5, "it saves now and then, not only at the end: a crash costs little");
    check(readWorldSave(path, s) == LoadResult::Loaded && s.time >= during && filesIn(folder.path) == 1, "and once more when it stops");

    s.adventure.state.gold = 555;
    const double stopped = s.time;
    writeWorldSave(path, encodeWorldSave(s));
    uint32_t seen = 0;
    serve([&] { seen = play(3.0f); });
    check(seen == 555 && readWorldSave(path, s) == LoadResult::Loaded && s.adventure.state.gold == 555 && s.time > stopped + 0.5, "the next one goes on from there");

    // A server that cannot start leaves everything as it is.
    const std::vector<uint8_t> good = contents(path);
    std::vector<uint8_t> broken = good;
    broken.resize(broken.size() / 2);
    overwrite(path, broken);
    {
        UdpSocket taken;
        check(taken.bind(options.port) && game::runDedicatedServer(options) == EXIT_FAILURE && filesIn(folder.path) == 1 && contents(path) == broken, "one that cannot start touches nothing");
    }
    check(serve([] {}) == EXIT_SUCCESS && contents(folder.path / "world.sav.damaged") == broken, "a damaged file is kept under another name");
    check(readWorldSave(path, s) == LoadResult::Loaded && s.adventure.state.gold == 0 && s.time == 0.0, "and the world begins again");

    overwrite(path, good);
    options.seed = 32;
    check(serve([] {}) == EXIT_SUCCESS && contents(folder.path / "world.sav.seed-31") == good, "so is the save of another world");
    check(readWorldSave(path, s) == LoadResult::Loaded && s.seed == 32 && s.adventure.state.gold == 555, "whose gold comes along");

    std::filesystem::remove(path);
    std::filesystem::create_directory(path);
    check(game::runDedicatedServer(options) == EXIT_FAILURE, "with a save it cannot read, it does not start");
}

// What the web page asks the server to do, with two players there.
void hostTools() {
    SessionConfig config;
    config.clockPaused = true;
    GameServer server(config);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient ada(jobs), bo(jobs);
    ada.connect({0x7f000001, server.port()}, "Ada"), bo.connect({0x7f000001, server.port()}, "Bo");
    const auto play = [&](float seconds) {
        for (float t = 0.0f; t < seconds; t += 0.01f) ada.update(0.01f, {}), bo.update(0.01f, {}), nextStep();
    };
    for (int i = 0; i < 20 && server.crewmates().size() < 2; ++i) play(0.5f);
    if (server.crewmates().size() != 2) return check(false, "both are aboard");
    const auto tell = [&](const std::string& command) { // it may have to load something while they play on
        game::HostAnswer answer;
        std::atomic<bool> done{false};
        std::thread other([&] { answer = game::carryOut(server, command), done = true; });
        while (!done) play(0.02f);
        other.join();
        std::printf("  %s: %s\n", command.c_str(), answer.message.c_str());
        return answer.ok;
    };
    const int a = ada.id(), b = bo.id();
    const auto state = [&](int id) {
        for (const GameServer::Crewmate& m : server.crewmates())
            if (m.id == id) return m.state;
        return PlayerState{};
    };

    // On a busy machine the ground over there takes its time
    const auto settled = [&](const std::function<bool()>& done) {
        float waited = 0.0f;
        for (; waited < 15.0f && !done(); waited += 0.1f) play(0.1f);
        std::printf("  settled after %.1f s\n", d(waited));
        return done();
    };

    check(tell("gold 500") && server.adventure().gold == 500, "gold");
    check(tell("time 21.5") && std::abs(std::fmod(server.config().hoursAt(server.time()), 24.0) - 21.5) < 0.01, "the time of day");
    check(tell("weather storm") && tell("sea wind=12 surf=0.5") && tell("traders 2") && tell("damage off"), "weather, sea and the rest");
    play(1.0f);
    check(ada.config().sea.weather.mode == WeatherMode::Storm && ada.config().sea.waves.windSpeed == 12.0f && ada.config().sea.surfScale == 0.5f && !ada.config().damage && server.config().traders == 2, "reach everybody");
    check(!tell("hole 1 2") && tell("damage on") && (play(0.3f), tell("hole 1 2")) && settled([&] { return openLeaks(server.boatsAt(server.time()).front()) == 1; }), "a hole, if ships can have one");
    check(tell("refloat 1") && settled([&] { return openLeaks(server.boatsAt(server.time()).front()) == 0; }), "and as good as new");
    check(tell("hire") && server.crew().hands.size() == 1 && tell("furniture") && tell(std::format("chest {} castaway-chest", a)), "a hand, furniture and a chest");

    for (const int id : {a, b}) server.givePack(static_cast<uint8_t>(id), [](Pack& p) { p.add(itemType("fiddle")); });
    const Pack packed = state(a).pack;

    // To a village, to a beach, to each other and back
    const auto world = server.world();
    std::vector<Island> islands;
    world->islandsInBox(glm::vec2(-4000.0f), glm::vec2(4000.0f), islands);
    size_t tried = 0;
    for (const bool village : {true, false}) {
        size_t of = 0;
        for (const Island& island : islands) {
            if (island.village != village || of == 3) continue;
            ++of, ++tried;
            check(tell(std::format("teleport {} island {} {}", a, island.cellX, island.cellZ)), "to an island");
            const glm::vec3 landed = state(a).position;
            play(1.0f);
            settled([&] { return state(a).grounded && ada.predicted().boat == 0 && glm::length(ada.predicted().position - state(a).position) < 0.5f; });
            const PlayerState there = state(a), seen = ada.predicted();
            check(there.boat == 0 && there.grounded && there.mode == PlayerMode::Walk && glm::length(there.position - landed) < 1.0f && there.position.y > 0.5f, "they stand there, on dry land");
            check(seen.boat == 0 && glm::length(seen.position - there.position) < 0.5f, "and see it so themselves");
        }
    }
    check(tried >= 4, "several islands");
    check(tell(std::format("teleport {} player {}", b, a)), "to another player");
    play(1.0f);
    check(state(b).boat == 0 && glm::length(state(b).position - state(a).position) < 1.5f, "side by side");
    check(tell(std::format("teleport {} ship", a)), "to their ship");
    play(1.0f);
    check(settled([&] { return state(a).boat == 1 && ada.predicted().boat == 1 && state(a).grounded; }), "on her deck");
    check(tell(std::format("teleport {} player {}", b, a)), "to somebody aboard");
    play(1.0f);
    check(state(b).boat == 1, "aboard as well");
    check(packed.find(itemType("fiddle")) && state(a).pack == packed && state(b).pack == packed && ada.predicted().pack == packed, "with all that is in their packs");

    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.restore({.lands = {{.cellX = 1, .cellZ = 1}}}); });
    check(!tell("stock 7 7 raw 50") && tell("stock 1 1 raw 50") && tell("stock all goods 20") && server.homesteads().front().stocked(itemType("timber")) == 70, "goods for the yard");

    const auto before = server.config();
    const auto gold = server.adventure().gold;
    for (const char* bad : {"", "gold", "gold -5", "gold 1e9", "gold 5 5", "time 25", "time nan", "day 0", "weather hail", "sea wind=99", "sea wind=nan", "sea wind", "sea wind=5 x=1", "teleport 1", "teleport 99 ship", "teleport 1 ship 999", "teleport 1 player 1", "teleport 1 island 29999 29999", "teleport 1 island 99999999 0", "stock all gold 5", "stock all timber 0", "chest 1 timber", "hole 999 1", "ship raft", "quit"})
        check(!tell(bad), "refuses nonsense");
    check(server.adventure().gold == gold && server.config().sea.waves.windSpeed == before.sea.waves.windSpeed && server.config().dayLengthMinutes == before.dayLengthMinutes, "which changes nothing");
    check(tell("ship sloop") && (play(1.5f), server.boatsAt(server.time()).front().spec().id == "sloop"), "another ship");
    check(server.crewmates().size() == 2 && ada.playing() && bo.playing(), "and nobody was lost on the way");

    const TestFolder folder;
    std::filesystem::create_directories(folder.path);
    const auto path = (folder.path / "command").string();
    const auto leave = [&](const char* text) { std::ofstream(path, std::ios::trunc) << text; };
    leave("7 gold 100");
    game::HostCommands commands(path);
    check(!commands.look(server) && server.adventure().gold == gold, "what was asked of the server before is not done again");
    leave("8 gold 100\n");
    check(commands.look(server) && !commands.look(server) && server.adventure().gold == gold + 100 && commands.answerJson().starts_with("{\"id\":8,\"ok\":true"), "something new is done once");
}

// A dedicated server stands still while nobody is there.
void pauseWhenEmpty() {
    GameServer server(SessionConfig{});
    server.setPauseWhenEmpty(true);
    if (!server.start(0)) return check(false, "server starts");
    const auto wait = [](float seconds) { std::this_thread::sleep_for(std::chrono::duration<float>(seconds)); };
    wait(0.5f);
    check(server.time() == 0.0, "time stands still before the first player");
    JobSystem jobs{2};
    {
        GameClient client(jobs);
        client.connect({0x7f000001, server.port()}, "Tester");
        for (int i = 0; i < 800; ++i) {
            client.update(0.01f, {});
            nextStep();
        }
        check(client.playing() && client.predicted().boat == 1 && server.time() > 4.0, "it runs while somebody plays");
    }
    wait(0.3f);
    server.takeStats();
    const auto asked = std::chrono::steady_clock::now();
    const uint64_t before = server.takeStats().steps;
    wait(1.0f);
    const GameServer::Stats idle = server.takeStats();
    const double rate = static_cast<double>(idle.steps - before) / std::chrono::duration<double>(std::chrono::steady_clock::now() - asked).count();
    std::printf("  %.1f steps a second when empty\n", rate);
    check(idle.paused && idle.players.empty() && rate > 1.0 && rate < 10.0, "it hardly wakes when empty, and reports its rate");
    const std::string json = game::statusJson({.players = {"A \"quoted\\ name"}}, 60.0, 1.0, {}, 7);
    check(json.find(R"("players":["A \"quoted\\ name"])") != std::string::npos && json.find(R"("seed":7)") != std::string::npos, "and names cannot break the JSON");
    const double left = server.time();
    wait(0.5f);
    check(server.playerCount() == 0 && server.time() == left, "and stops when they leave");
    // Packets that are no use to anybody must not make it spin
    UdpSocket flood;
    flood.bind(0);
    const std::vector<uint8_t> junk(32, 0xff);
    const uint64_t calm = server.takeStats().steps;
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (std::chrono::steady_clock::now() < until) {
        flood.send({0x7f000001, server.port()}, junk);
        wait(0.001f);
    }
    check(server.takeStats().steps - calm < 75, "a flood of packets does not make it spin");
    GameClient again(jobs);
    again.connect({0x7f000001, server.port()}, "Tester");
    const auto knocked = std::chrono::steady_clock::now();
    while (!server.playerCount() && std::chrono::steady_clock::now() - knocked < std::chrono::seconds(5)) {
        again.update(0.01f, {});
        wait(0.01f);
    }
    const double answered = std::chrono::duration<double>(std::chrono::steady_clock::now() - knocked).count();
    std::printf("  let in after %.2f s\n", answered);
    check(answered < 1.0, "it wakes at once for a player");
    for (int i = 0; i < 600; ++i) {
        again.update(0.01f, {});
        nextStep();
    }
    check(again.playing() && server.time() > left, "and goes on when they are back");
}

// Every synthesised sound is sane, as loud as the catalogue says, and different each time.
void soundBank() {
    const auto began = std::chrono::steady_clock::now();
    SoundBank bank;
    bank.wait();
    std::printf("  %zu sounds, %.0f MB, made in %.2f s\n", kSoundCount, static_cast<double>(bank.bytes()) / 1e6, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
    int silent = 0, seams = 0, same = 0, abrupt = 0;
    for (size_t i = 0; i < kSoundCount; ++i) {
        const SoundDef& def = soundDef(static_cast<Sound>(i));
        const SoundData* first = nullptr;
        for (int v = 0; v < def.variants; ++v) {
            const SoundData* data = bank.get(def.id, v);
            float peak = 0.0f, steepest = 0.0f;
            const int16_t* x = data->left.data() + SoundData::kGuard;
            for (size_t n = 0; n < data->length; ++n) {
                peak = std::max(peak, std::abs(static_cast<float>(x[n]) * data->scale));
                if (n > 0) steepest = std::max(steepest, std::abs(static_cast<float>(x[n] - x[n - 1])));
            }
            const float dB = 20.0f * std::log10(std::max(peak, 1e-9f));
            if (!std::isfinite(data->scale) || !(dB > def.loudness - 4.0f) || dB > def.loudness + 34.0f) ++silent, std::printf("  %s: peak %.1f dB\n", def.name, d(dB));
            if (data->loop && std::abs(static_cast<float>(x[0] - x[data->length - 1])) > steepest) ++seams, std::printf("  %s: a click where it starts over\n", def.name);
            if (!data->loop && std::abs(static_cast<float>(x[data->length - 1]) * data->scale) > 0.02f * peak) ++abrupt, std::printf("  %s: cut off\n", def.name);
            if (first && first->left == data->left) ++same;
            if (!first) first = data;
        }
    }
    check(silent == 0, "all of them can be heard");
    check(seams == 0 && abrupt == 0, "without clicks at the ends");
    check(same == 0, "and no two takes are the same");

    // --- The mixer
    Mixer mixer(bank);
    std::vector<float> out(2 * 4800);
    auto listen = [&](int tenths) { // rms left and right
        glm::dvec2 sum{0.0};
        float peak = 0.0f;
        for (int k = 0; k < tenths; ++k) {
            mixer.render(out.data(), 4800);
            for (size_t n = 0; n < out.size(); n += 2) {
                sum += glm::dvec2(out[n], out[n + 1]) * glm::dvec2(out[n], out[n + 1]);
                peak = std::max({peak, std::abs(out[n]), std::abs(out[n + 1])});
            }
        }
        return glm::vec3(glm::sqrt(sum / (4800.0 * tenths)), peak);
    };
    MixerSettings settings;
    mixer.configure(settings, {});
    listen(3);
    const VoiceId fire = mixer.play(Sound::Fire, 0, {.position = {5.0f, 0.0f, 0.0f}});
    const glm::vec3 right = (listen(8), listen(10));
    mixer.set(fire, {.position = {-5.0f, 0.0f, 0.0f}});
    const glm::vec3 left = (listen(4), listen(10));
    mixer.set(fire, {.position = {0.0f, 0.0f, 5.0f}});
    const glm::vec3 ahead = (listen(4), listen(10));
    std::printf("  a fire to the right: %.4f %.4f, to the left: %.4f %.4f, ahead: %.4f %.4f\n", d(right.x), d(right.y), d(left.x), d(left.y), d(ahead.x), d(ahead.y));
    check(right.y > 1.5f * right.x && left.x > 1.5f * left.y && std::abs(ahead.x / ahead.y - 1.0f) < 0.05f, "one can hear where things are");
    mixer.stop(fire);
    check((listen(20), listen(5)).z < 1e-3f, "what has stopped is silent");
    for (int k = 0; k < 140; ++k) mixer.play(k % 2 ? Sound::ThunderNear : Sound::HullCrash, k % 4, {.gain = 1.5f, .position = {static_cast<float>(k % 7) - 3.0f, 0.0f, 2.0f}, .reverb = 0.5f});
    const glm::vec3 chaos = listen(40);
    std::printf("  140 bangs at once: peak %.3f, %d voices, %.1f %% of a core\n", d(chaos.z), mixer.voices(), d(mixer.load() * 100.0f));
    check(chaos.z <= 1.0f && chaos.z > 0.5f, "however much happens, it never clips");
    settings.muted = true;
    mixer.configure(settings, {});
    check((listen(10), listen(5)).z < 1e-3f, "and it can be muted");
}

// Things that happen in the game are heard, and only then.
void soundscape() {
    SoundBank bank;
    bank.wait();
    Mixer mixer(bank);
    Soundscape scape(mixer);
    std::vector<float> out;
    double slowest = 0.0, total = 0.0;
    int updates = 0;
    auto hear = [&](Tank& t, const PlayerState& p, float dt, std::optional<glm::vec3> ear = {}) { // returns the energy of this moment
        const std::vector<BoatState> boats{t.boat};
        const glm::vec3 at = ear.value_or(worldPose(p, boats).position + glm::vec3(0.0f, kEyeHeight, 0.0f));
        const std::vector<SoundPerson> people{{1, p, true}};
        const WeatherField& field = t.sim.sea->weatherField({at.x, at.z});
        const auto began = std::chrono::steady_clock::now();
        scape.update({.ear = {at, {0.0f, 0.0f, 1.0f}}, .time = t.time, .dt = dt, .world = *t.sim.world, .sea = *t.sim.sea, .colliders = *t.sim.colliders, .boats = boats, .hulls = {}, .people = people, .weather = field.at({at.x, at.z}),
                      .windSpeed = t.sim.sea->windSpeed({at.x, at.z}), .windDirection = t.sim.sea->windDirection(), .lightning = lightningAt(t.config.world.seed, field, {at.x, at.z}, t.time)});
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        slowest = std::max(slowest, took), total += took, ++updates;
        out.resize(2 * static_cast<size_t>(dt * 48000.0f));
        mixer.render(out.data(), static_cast<int>(out.size() / 2));
        double sum = 0.0;
        for (const float x : out) sum += static_cast<double>(x) * static_cast<double>(x);
        return sum / static_cast<double>(out.size());
    };
    const auto plays = [&](Sound id) { return static_cast<int>(scape.stage().plays(id)); };
    const auto dB = [](double power) { return 10.0 * std::log10(std::max(power, 1e-12)); };
    constexpr float kFrame = 1.0f / 60.0f;

    // --- At sea: sailing, handling the anchor, walking on deck, going overboard
    double calm = 0.0, storm = 0.0;
    {
        Tank t(openSea(1.0f));
        t.boat = makeBoat(1, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
        for (auto& sail : t.boat.sails) sail.lowered = 1.0f;
        PlayerState p;
        placeOnBoat(p, t.boat, 0);
        auto run = [&](float seconds, const std::function<void()>& each = {}) {
            double power = 0.0;
            int n = 0;
            for (float s = 0.0f; s < seconds; s += kFrame, ++n) {
                if (each) each();
                t.run(kFrame * 1.01f);
                power += hear(t, p, kFrame);
            }
            return power / n;
        };
        const glm::vec3 bow = t.boat.position;
        scape.stage().play(Sound::Paper, bow); // from outside an update, where the game reports what has happened
        check(plays(Sound::Paper) == 0, "a sound asked for between updates waits");
        calm = run(20.0f);
        scape.stage().play(Sound::Coins, t.boat.position);
        run(0.1f);
        check(plays(Sound::Paper) == 1 && plays(Sound::Coins) == 1, "and is heard with the next one");
        const int steps = plays(Sound::StepWood);
        check(plays(Sound::HullCreak) > 0 && plays(Sound::HullCrash) == 0 && plays(Sound::CapstanClank) == 0 && steps == 0, "a ship under sail creaks, and nothing else is imagined");
        t.boat.dropping = true;
        run(12.0f);
        const int splashes = plays(Sound::SplashBig);
        run(4.0f, [&] { operateStation(t.boat, {.kind = StationKind::Anchor}, {0.0f, 1.0f}, kFrame); });
        std::printf("  anchor: %d splash, %d on the bottom, %d clanks of the capstan\n", splashes, plays(Sound::AnchorThud), plays(Sound::CapstanClank));
        check(splashes == 1 && plays(Sound::AnchorThud) == 1 && plays(Sound::CapstanClank) > 5, "the anchor splashes, lands and is heaved in");
        t.boat.lines[0] = {true, t.boat.toWorld(t.boat.spec().cleats[0]) + glm::vec3(1.0f, 0.0f, 0.0f), 8.0f};
        run(0.1f);
        t.boat.lines[0].tied = false;
        run(0.1f);
        check(plays(Sound::RopeTie) == 2, "a mooring line is heard when it is made fast and cast off");
        run(1.0f);
        Walker w(t);
        w.p.position = {1.2f, 2.5f, 5.2f};
        for (int i = 0; i < 180; ++i) {
            w.step(0, 1, i / 45 % 2 ? 3.14f : 0.0f);
            hear(t, w.p, kFrame);
        }
        const int walked = plays(Sound::StepWood);
        std::printf("  %d steps in 3 s on deck\n", walked);
        check(walked >= 4 && walked <= 12, "footsteps on the planks");
        w.p.position = {3.6f, 2.5f, -1.25f};
        for (int i = 0; i < 100; ++i) {
            w.step(0, 1, w.p.boat ? glm::radians(90.0f) : t.boat.heading() + glm::radians(90.0f));
            hear(t, w.p, kFrame);
        }
        check(w.p.boat == 0 && plays(Sound::SplashBig) + plays(Sound::SplashSmall) > splashes, "a splash when somebody goes overboard");
    }
    // --- A storm
    {
        SessionConfig c = openSea(1.0f);
        c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Storm;
        Tank t(c);
        t.boat = makeBoat(1, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
        PlayerState p;
        placeOnBoat(p, t.boat, 0);
        scape.reset();
        const int creaks = plays(Sound::HullCreak);
        double inside = 0.0;
        for (int i = 0; i < 60 * 40; ++i) {
            t.run(kFrame * 1.01f);
            const bool below = i > 60 * 22;
            if (below) p.position = {1.5f, 0.1f, 4.8f}; // the crew's quarters
            const double power = hear(t, p, kFrame);
            if (i > 180 && !below) storm += power / (60 * 19);
            if (i > 60 * 24) inside += power / (60 * 16);
        }
        std::printf("  calm %.1f dB, storm %.1f dB, below deck in the storm %.1f dB; %d claps of thunder, %d creaks\n", dB(calm), dB(storm), dB(inside), plays(Sound::ThunderNear) + plays(Sound::ThunderFar), plays(Sound::HullCreak) - creaks);
        check(dB(storm) > dB(calm) + 7.0 && dB(storm) < dB(calm) + 24.0, "a storm is much louder than a calm day, but not deafening");
        check(dB(inside) < dB(storm) - 4.0, "it is quieter below deck");
        check(plays(Sound::ThunderNear) + plays(Sound::ThunderFar) > 0, "and there is thunder");
    }
    // --- On the island: breakers, sand, a pier in the way
    {
        SessionConfig c;
        Tank t(c);
        const Island island = *t.sim.world->islandInCell(0, 0);
        const glm::vec2 out2 = -t.sim.sea->windDirection();
        float r = island.radius * 0.3f;
        while (t.sim.world->height(island.center + out2 * r) > 0.4f) r += 0.5f;
        const glm::vec2 shore = island.center + out2 * r;
        PlayerState p;
        p.position = {shore.x, t.sim.world->height(shore) + 0.1f, shore.y};
        t.sim.prefetch(p.position, true);
        t.boat.position = {9000.0f, 0.0f, 9000.0f};
        scape.reset();
        const int breakers = plays(Sound::WaveBreak);
        for (int i = 0; i < 60 * 25; ++i) {
            t.time += static_cast<double>(kFrame);
            t.sim.sea->setTime(t.time);
            hear(t, p, kFrame);
        }
        const int heard = plays(Sound::WaveBreak) - breakers;
        std::printf("  %d waves break within earshot in 25 s\n", heard);
        check(heard >= 3 && heard <= 60, "waves break on the beach");
        const int sand = plays(Sound::StepSand) + plays(Sound::StepGrass) + plays(Sound::StepWater) + plays(Sound::StepStone);
        for (int i = 0; i < 180; ++i) {
            PlayerInput in;
            in.yaw = std::atan2(-out2.x, -out2.y);
            in.moveY = 1.0f;
            t.time += static_cast<double>(kFrame);
            t.sim.sea->setTime(t.time);
            t.sim.prefetch(p.position, true);
            stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
            hear(t, p, kFrame);
        }
        check(plays(Sound::StepSand) + plays(Sound::StepGrass) + plays(Sound::StepWater) + plays(Sound::StepStone) > sand + 3, "steps on the ground are not steps on wood");

        const auto layout = t.sim.colliders->layout(island);
        const Berth berth = *layout->berth;
        t.boat = makeBoat(1, 1, {berth.edge.x + 45.0f * berth.out.x, 0.0f, berth.edge.z + 45.0f * berth.out.y}, std::atan2(-berth.out.x, -berth.out.y));
        t.boat.velocity = glm::vec3(-berth.out.x, 0.0f, -berth.out.y) * 7.0f;
        t.sim.prefetch(t.boat.position, true), t.sim.prefetch(berth.edge, true);
        placeOnBoat(p, t.boat, 0);
        const int crashes = plays(Sound::HullCrash);
        for (int i = 0; i < 60 * 14; ++i) {
            t.run(kFrame * 1.01f);
            hear(t, p, kFrame);
        }
        std::printf("  running into the pier: %d crashes\n", plays(Sound::HullCrash) - crashes);
        check(plays(Sound::HullCrash) > crashes && plays(Sound::HullCrash) < crashes + 9, "running into the pier can be heard");
    }
    std::printf("  %.2f ms per frame to decide what is heard, at most %.1f\n", total / updates, slowest);
    check(total / updates < 0.6, "and it costs next to nothing");
}

// Loose things: at rest in calm weather, sliding in a storm, never through the deck, afloat overboard.
void looseItems() {
    for (const bool storm : {false, true}) {
        SessionConfig c = openSea(1.0f);
        if (storm) c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Storm;
        Tank t(c);
        t.boat = makeBoat(1, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
        for (auto& sail : t.boat.sails) sail.lowered = storm ? 0.3f : 1.0f;
        Adventure a(1);
        std::vector<glm::vec3> start;
        for (const glm::vec3& p : t.boat.spec().spawns) {
            a.spawn(static_cast<uint8_t>(start.size() % 3), p + glm::vec3(0.0f, 0.3f, 0.0f), 1, 50);
            start.push_back(p);
        }
        a.spawn(1, {1.5f, 0.1f, 4.8f}, 1, 50); // in the crew's quarters
        start.push_back({1.5f, 0.1f, 4.8f});
        t.run(1.0f);
        std::vector<Adventure::Person> nobody;
        float slid = 0.0f, fastest = 0.0f, tilt = 0.0f;
        int step = 0;
        t.run(40.0f, [&] {
            if (++step % 2) return;
            const std::vector<BoatState> boats{t.boat};
            a.step(nobody, boats, t.sim, 1.0f / 60.0f);
            tilt = std::max(tilt, t.tilt());
            if (step == 240)
                for (size_t i = 0; i < start.size(); ++i) start[i] = a.state().items[i].position;
            if (step > 240)
                for (const ItemState& item : a.state().items) fastest = std::max(fastest, glm::length(item.velocity));
        });
        int aboard = 0, sunk = 0;
        for (size_t i = 0; i < start.size(); ++i) {
            const ItemState& item = a.state().items[i];
            aboard += item.boat == 1;
            if (!item.boat && item.position.y < t.sim.sea->height({item.position.x, item.position.z}) - 1.5f) ++sunk;
            if (item.boat) slid = std::max(slid, glm::length(item.position - start[i]));
            if (item.boat && (item.position.y < boatModel(1).lowest || !std::isfinite(item.position.x))) ++sunk;
        }
        std::printf("  %s: tilt %.0f deg, slid up to %.2f m at up to %.1f m/s, %d of %zu still aboard\n", storm ? "storm" : "calm", d(tilt), d(slid), d(fastest), aboard, start.size());
        check(sunk == 0, "nothing falls through the ship");
        if (storm) check(slid > 0.3f && aboard >= static_cast<int>(start.size()) - 3, "in a storm things slide about the deck");
        else check(slid < 0.05f && aboard == static_cast<int>(start.size()), "in fair weather things stay where they are put");
    }
    // Overboard
    Tank t(openSea(1.0f));
    t.boat = makeBoat(1, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
    Adventure a(1);
    a.spawn(1, t.boat.toWorld({12.0f, 3.0f, 0.0f}), 0, 50);
    PlayerState near;
    near.position = {3990.0f, 0.0f, 4000.0f};
    const std::vector<Adventure::Person> people{{1, &near}};
    float worst = 0.0f;
    int step = 0;
    t.run(20.0f, [&] {
        if (++step % 2) return;
        const std::vector<BoatState> boats{t.boat};
        a.step(people, boats, t.sim, 1.0f / 60.0f);
        const ItemState& item = a.state().items[0];
        if (step > 600 && !item.boat) worst = std::max(worst, std::abs(t.sim.sea->height({item.position.x, item.position.z}) - item.position.y - item.spec().draught));
    });
    std::printf("  overboard: floats within %.2f m of its draught\n", d(worst));
    check(worst < 0.35f && a.state().items[0].boat == 0, "what goes overboard floats");
}

// The whole hunt: bottle, map, digging, chest, trader.
void treasure() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    t.boat.position = {9000.0f, 0.0f, 9000.0f};
    const std::vector<BoatState> boats{t.boat};
    Adventure a(7);
    PlayerState p;
    const glm::vec2 at = home.center + home.villageDir * home.radius;
    p.position = {at.x, t.sim.world->height(at), at.y};
    p.grounded = true;
    t.sim.prefetch(p.position, true);
    t.sim.colliders->layout(home);
    std::vector<Adventure::Person> people{{1, &p}};
    double slowest = 0.0;
    auto turn = [&](PlayerInput in) {
        const auto began = std::chrono::steady_clock::now();
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
        slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
    };
    auto stand = [&](glm::vec3 where) { // half a metre beside it, looking at it
        p.position = where + glm::vec3(0.6f, 0.0f, 0.0f);
        p.position.y = t.sim.world->height({p.position.x, p.position.z});
        const glm::vec3 look = where - p.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        p.yaw = std::atan2(look.x, look.z);
        p.pitch = std::atan2(look.y, glm::length(glm::vec2(look.x, look.z)));
        t.sim.prefetch(p.position, true);
    };
    auto use = [&](Interaction::Kind kind) {
        const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
        if (!what || what->kind != kind) return false;
        PlayerInput in;
        in.buttons = buttons::Grab;
        in.target = what->target;
        turn(in);
        turn({});
        return true;
    };
    const auto wait = [&](const std::function<bool()>& done) { // the land is loaded in the background
        for (int i = 0; i < 1000 && !done(); ++i) turn({}), std::this_thread::sleep_for(std::chrono::milliseconds(5));
        return done();
    };
    check(wait([&] { return !a.state().items.empty(); }) && a.state().items.size() == 1 && a.state().items[0].spec().use == ItemUse::Read, "a bottle has washed up");
    if (a.state().items.empty()) return;
    if (a.state().items.empty()) return;
    std::printf("  bottle %.0f m from the visitor, at height %.1f\n", d(glm::length(a.state().items[0].position - p.position)), d(a.state().items[0].position.y));
    stand(a.state().items[0].position);
    check(use(Interaction::Kind::Read) && wait([&] { return !a.state().hunts.empty(); }) && a.state().hunts.size() == 1 && a.state().items.empty(), "there is a map in it");
    if (a.state().hunts.empty()) return;
    const Hunt hunt = a.state().hunts[0];
    check(hunt.cellX == home.cellX && hunt.cellZ == home.cellZ, "of this island");

    auto dig = [&](glm::vec2 where) {
        stand({where.x, t.sim.world->height(where), where.y});
        p.position -= glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw)) * 0.4f;
        p.tool = Tool::Shovel;
        p.acting = true;
        PlayerInput in;
        in.buttons = buttons::Act;
        in.tool = static_cast<uint8_t>(Tool::Shovel);
        for (int i = 0; i < 60 * 5; ++i) turn(in);
        p.acting = false;
        turn({});
    };
    dig(hunt.spot + glm::vec2(9.0f, 0.0f));
    check(a.state().items.empty() && a.state().hunts.size() == 1 && a.state().events.back().kind == EventKind::NothingHere, "nothing where there is no X");
    dig(hunt.spot);
    check(a.state().items.size() == 1 && a.state().hunts.empty(), "a chest under the X");
    if (a.state().items.empty()) return;
    for (int i = 0; i < 120; ++i) turn({});
    const uint16_t worth = a.state().items[0].worth;
    stand(a.state().items[0].position);
    check(use(Interaction::Kind::PickUp) && p.carrying == 1 && a.state().items[0].holder == 1, "it can be carried");
    const auto layout = t.sim.colliders->layout(home);
    check(!layout->people.empty(), "there is a trader in the village");
    std::vector<Solid> blocked;
    t.sim.prefetch(layout->people[0].position, true);
    t.sim.colliders->gather({layout->people[0].position.x, layout->people[0].position.z}, 0.4f, blocked);
    std::erase_if(blocked, [&](const Solid& s) { const glm::vec2 q = glm::abs(s.toLocal({layout->people[0].position.x, layout->people[0].position.z})); return q.x > s.half.x + 0.25f || q.y > s.half.z + 0.25f || s.top() < layout->people[0].position.y + 0.3f; });
    check(blocked.empty(), "who does not stand inside something");
    stand(layout->people[0].position + glm::vec3(0.8f, 0.0f, 0.0f));
    p.yaw = std::atan2(layout->people[0].position.x - p.position.x, layout->people[0].position.z - p.position.z);
    p.pitch = -0.1f;
    check(use(Interaction::Kind::Sell) && a.state().gold == worth && a.state().items.empty() && !p.carrying, "and sold");
    std::printf("  %u gold\n", a.state().gold);
    for (int i = 0; i < 6; ++i) {
        const size_t before = a.state().hunts.size();
        use(Interaction::Kind::AskForMap);
        wait([&] { return a.state().hunts.size() > before || (before >= kMaxHunts && a.state().events.back().kind == EventKind::TooManyMaps); });
    }
    std::printf("  %zu maps from the trader, for islands", a.state().hunts.size());
    bool elsewhere = true, sound = true;
    for (const Hunt& h : a.state().hunts) {
        const Island i = *t.sim.world->islandInCell(h.cellX, h.cellZ);
        std::printf(" %.0f m", d(glm::length(i.center - home.center)));
        elsewhere &= h.cellX != home.cellX || h.cellZ != home.cellZ;
        sound &= t.sim.world->height(h.spot) > 1.2f && glm::length(h.spot - i.center) < 1.2f * i.radius;
    }
    std::printf(" away; slowest step %.1f ms\n", slowest);
    check(a.state().hunts.size() == kMaxHunts && elsewhere && sound && a.state().events.back().kind == EventKind::TooManyMaps, "the trader knows of treasure on other islands, but not without end");
}

// The same over the network: one picks up and throws, the other sees it.
void sharedItems() {
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.03f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls controls;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            clients[0].update(0.01f, controls);
            clients[1].update(0.01f, {});
            controls.use = false;
        }
    };
    run(4.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const PlayerState me = clients[0].predicted();
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.spawn(1, me.position + glm::vec3(std::sin(me.yaw), 0.05f, std::cos(me.yaw)) * 1.0f, me.boat, 99); });
    controls.look.y = -0.01f;
    run(0.8);
    controls.look.y = 0.0f;
    run(0.4);
    const auto what = clients[0].interaction();
    check(what && what->kind == Interaction::Kind::PickUp, "it lies there to be picked up");
    const uint32_t before = clients[0].stats().corrections;
    controls.use = true;
    run(0.8);
    check(clients[0].predicted().carrying == 2, "one of them picks it up");
    auto chest = [&](const GameClient& cl) { // there is also a bottle on the beach
        const auto it = std::ranges::find(cl.adventure().items, uint8_t{1}, &ItemState::type);
        return it != cl.adventure().items.end() ? *it : ItemState{};
    };
    check(chest(clients[1]).holder == clients[0].id() && clients[1].others()[0].state.carrying == 2, "the other sees who has it");
    controls.move.y = 1.0f;
    run(1.5);
    controls.move.y = 0.0f;
    std::printf("  %u corrections while walking with it, last %.3f m\n", clients[0].stats().corrections - before, d(clients[0].stats().correction));
    controls.act = true;
    run(0.1);
    controls.act = false;
    run(3.0); // until it has slid to a stop
    check(!clients[0].predicted().carrying && chest(clients[1]).id != 0 && chest(clients[1]).holder == 0, "and throws it");
    const ItemState mine = chest(clients[0]), theirs = chest(clients[1]);
    check(mine.id == theirs.id && mine.boat == theirs.boat && glm::length(mine.position - theirs.position) < 0.15f, "both see it lying in the same place");
    check(clients[0].stats().corrections - before < 12, "without jerking about");
}

uint8_t pieceType(const char* id) {
    const uint8_t t = itemType(id);
    check(itemTypes()[t].furniture(), id);
    return t;
}
void lookAt(PlayerState& p, const BoatState& boat, glm::vec3 target) { // boat space
    const glm::vec3 d = boat.rotation * (target - p.position - glm::vec3(0.0f, kEyeHeight, 0.0f));
    p.yaw = std::atan2(d.x, d.z) - boat.heading();
    p.pitch = std::atan2(d.y, glm::length(glm::vec2(d.x, d.z)));
}

// Furniture: put anywhere there is room, stays there, can be taken up again.
void furnishing() {
    Tank t(openSea(1.0f));
    const auto ships = boatTypes();
    const auto galleon = static_cast<uint16_t>(std::ranges::find(ships, "galleon", &BoatType::id) - ships.begin());
    std::vector<BoatState> boats{makeBoat(galleon, 1, {4000.0f, 0.0f, 4000.0f}, 0.7f)};
    Adventure a(3);
    a.fitOut(boats);
    const BoatType& ship = boats[0].spec();
    const size_t delivered = a.ships()[0].fittings.size();
    check(delivered == ship.furnishings.size() && delivered > 60 && delivered <= kMaxFittings, "she comes furnished");
    check(boats[0].solids().size() > ship.solids.size(), "and one bumps into it");
    const float deck = ship.spawns[0].y;

    // An empty ship to try things out on
    PlayerState p;
    p.boat = 1;
    p.grounded = true;
    std::vector<Adventure::Person> people{{1, &p}};
    auto step = [&](PlayerInput in) {
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
        a.fitOut(boats);
    };
    auto press = [&](uint8_t turn = 0) {
        PlayerInput in;
        in.turn = turn;
        in.buttons = buttons::Grab;
        const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
        if (!what) return Interaction::Kind::Read; // never offered aboard
        in.target = what->target;
        step(in);
        step({});
        return what->kind;
    };
    auto give = [&](Order order, uint8_t type) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(order, type);
        step(in);
        step({});
    };
    auto count = [&] { return a.ships()[0].fittings.size(); };
    auto stored = [&](uint8_t type) {
        const auto it = std::ranges::find(a.state().store, type, &Stored::type);
        return it == a.state().store.end() ? 0 : static_cast<int>(it->count);
    };

    // The captain's cabin: move the desk
    p.position = {1.0f, deck, -9.6f};
    p.position.y = floorUnder(ship.solids, p.position + glm::vec3(0.0f, 0.5f, 0.0f));
    const auto desk = std::ranges::find(a.ships()[0].fittings, pieceType("desk"), &Fitting::type);
    check(desk != a.ships()[0].fittings.end(), "there is a desk");
    const glm::vec3 was = desk->position;
    lookAt(p, boats[0], was + glm::vec3(0.0f, 0.5f, 0.0f));
    check(press() != Interaction::Kind::PickUp, "bare hands leave the furniture alone");
    p.tool = Tool::Hammer;
    const uint32_t revision = a.ships()[0].revision;
    check(press() == Interaction::Kind::PickUp && p.carrying == pieceType("desk") + 1 && count() == delivered - 1, "the hammer takes it up");
    check(a.ships()[0].revision > revision, "and that is news");
    lookAt(p, boats[0], {0.6f, p.position.y, -7.6f}); // where the cat and the rug are: onto the rug, clear of the cat
    press(6);
    const bool placed = p.carrying == 0;
    check(placed && count() == delivered, "and puts it down elsewhere");
    if (placed) {
        const Fitting& f = a.ships()[0].fittings.back();
        std::printf("  desk moved %.2f m, now at %.2f %.2f %.2f\n", d(glm::length(f.position - was)), d(f.position.x), d(f.position.y), d(f.position.z));
        check(glm::length(f.position - was) > 1.5f && std::abs(f.position.y - p.position.y) < 0.03f, "on the floor");
        const Solid room = roomOf(f.spec(), f.position, f.yaw);
        bool toes = false;
        for (float y : {0.2f, 1.0f}) toes = toes || pushOut(Solid{p.position + glm::vec3(0.0f, y, 0.0f), {0.2f, 0.1f, 0.2f}}, room).has_value();
        check(!toes, "not on anybody's toes");
    }

    // A storm changes nothing
    const std::vector<Fitting> before = a.ships()[0].fittings;
    for (int i = 0; i < 600; ++i) {
        boats[0].rotation = glm::angleAxis(0.6f * std::sin(static_cast<float>(i) * 0.05f), glm::normalize(glm::vec3(0.4f, 0.0f, 1.0f)));
        step({});
    }
    boats[0].rotation = glm::angleAxis(0.7f, glm::vec3(0.0f, 1.0f, 0.0f));
    bool same = before.size() == count();
    for (size_t i = 0; same && i < before.size(); ++i) same = before[i].position == a.ships()[0].fittings[i].position && before[i].yaw == a.ships()[0].fittings[i].yaw;
    check(same, "it all stays put in a storm");

    // The store, and a lantern on the desk that comes down when the desk goes
    const uint8_t lantern = pieceType("table-lantern");
    check(stored(lantern) == 2, "there are two lanterns in the store to begin with");
    p.position = {1.0f, p.position.y, -9.6f};
    give(Order::TakeOut, lantern);
    check(p.carrying == lantern + 1 && stored(lantern) == 1, "taken out of the store");
    give(Order::PutAway, lantern);
    check(!p.carrying && stored(lantern) == 2, "and put away");
    give(Order::TakeOut, lantern);
    const Fitting table = *std::ranges::find(a.ships()[0].fittings, pieceType("desk"), &Fitting::type);
    lookAt(p, boats[0], table.position + glm::vec3(0.0f, table.spec().solid().y, 0.0f));
    press();
    const auto light = std::ranges::find(a.ships()[0].fittings, lantern, &Fitting::type);
    check(light != a.ships()[0].fittings.end(), "the lantern is put down");
    if (light != a.ships()[0].fittings.end()) {
        std::printf("  lantern %.2f m above the floor, desk %.2f\n", d(light->position.y - table.position.y), d(table.spec().solid().y));
        check(light->position.y > table.position.y + 0.5f, "on the desk");
        p.tool = Tool::Hammer;
        lookAt(p, boats[0], table.position + glm::vec3(0.0f, 0.4f, 0.0f));
        const auto kind = press();
        check(kind == Interaction::Kind::PickUp && p.carrying == pieceType("desk") + 1, "the desk is taken from under it");
        const auto now = std::ranges::find(a.ships()[0].fittings, lantern, &Fitting::type);
        check(now != a.ships()[0].fittings.end() && now->position.y < table.position.y + 0.06f, "and it stands on the floor");
        give(Order::PutAway, pieceType("desk"));
    }

    // Every piece has to fit somewhere in the emptied cabin or on the open deck, whichever way it is turned
    const std::vector<Fitting> none;
    int nowhere = 0, tried = 0, bad = 0;
    for (const ItemType& type : itemTypes()) {
        if (!type.furniture()) continue;
        int spots = 0;
        for (const glm::vec3 stand : {glm::vec3(0.0f, p.position.y, -9.5f), glm::vec3(0.0f, p.position.y, -1.0f)})
            for (int yaw = 0; yaw < 12; ++yaw)
                for (const float pitch : {-0.9f, -0.5f, 0.0f, 0.5f}) {
                    PlayerState q;
                    q.position = stand;
                    q.yaw = 0.5235988f * static_cast<float>(yaw);
                    q.pitch = pitch;
                    const std::array<glm::vec3, 1> toes{q.position};
                    const Placement where = placementFor(type, yaw % 5, gazeAboard(q, boats[0]), ship, none, toes);
                    ++tried;
                    if (!where.fits) continue;
                    ++spots;
                    if (type.mount() == Mount::Floor) bad += std::abs(floorUnder(ship.solids, where.position + glm::vec3(0.0f, 0.02f, 0.0f)) - where.position.y) > 0.03f;
                    bad += glm::length(where.position - q.position) > kFitReach + 1.5f;
                }
        if (spots == 0) ++nowhere, std::printf("  nowhere: %s\n", type.id.c_str());
    }
    std::printf("  %d placements tried\n", tried);
    check(nowhere == 0, "there is a place for every piece");
    check(bad == 0, "and it stands on something");

    // Pictures do not hang over each other, though they do side by side
    {
        const uint8_t chart = pieceType("wall-chart");
        PlayerState q;
        q.position = {-2.2f, p.position.y, -6.9f};
        q.pitch = 0.1f;
        const std::array<glm::vec3, 1> toes{q.position};
        const Placement there = placementFor(itemTypes()[chart], 0, gazeAboard(q, boats[0]), ship, none, toes);
        check(there.fits, "a chart on the bulkhead");
        for (const float off : {0.0f, 0.03f, 0.07f, -0.05f}) {
            const std::array<Fitting, 1> hung{rounded({1, pieceType("sunset-painting"), 0, there.position + glm::vec3(0.3f, -0.2f, off), there.yaw})};
            check(!placementFor(itemTypes()[chart], 0, gazeAboard(q, boats[0]), ship, hung, toes).fits, "not over a painting");
        }
        const std::array<Fitting, 1> beside{rounded({1, pieceType("sunset-painting"), 0, there.position + glm::vec3(1.4f, 0.0f, 0.0f), there.yaw})};
        check(placementFor(itemTypes()[chart], 0, gazeAboard(q, boats[0]), ship, beside, toes).fits, "but beside one");
    }

    // One does not fit into another
    const auto sofa = itemTypes()[pieceType("sofa")];
    PlayerState q;
    q.position = {0.0f, p.position.y, -1.6f};
    q.pitch = -0.6f;
    const std::array<glm::vec3, 1> toes{q.position};
    Placement first;
    for (int i = 0; i < 12 && !first.fits; ++i) { // clear of the hatch and the masts
        q.yaw = 0.5235988f * static_cast<float>(i);
        first = placementFor(sofa, 0, gazeAboard(q, boats[0]), ship, none, toes);
    }
    check(first.fits, "a sofa on deck");
    const std::array<Fitting, 1> one{rounded({1, pieceType("sofa"), 0, first.position, first.yaw})};
    q.pitch = -0.75f;
    const Placement second = placementFor(sofa, 0, gazeAboard(q, boats[0]), ship, one, toes);
    if (second.fits) {
        const Solid room = roomOf(sofa, second.position, second.yaw);
        const auto push = pushOut(room, roomOf(sofa, one[0].position, one[0].yaw));
        check(!push || glm::length(*push) < 0.02f, "a second one goes beside or on top, not into it");
    }

    // All of it, over the network, exactly
    FittedBoat full{1, 9, {}};
    for (size_t i = 0; i < kMaxFittings; ++i) full.fittings.push_back(rounded({static_cast<uint16_t>(i + 1), static_cast<uint8_t>(4 + i % 40), 7, {0.0317f * static_cast<float>(i), -1.234567f, 9.87f}, 0.0711f * static_cast<float>(i)}));
    ByteWriter w;
    serialize(w, full);
    FittedBoat back;
    ByteReader r(w.data());
    serialize(r, back);
    bool exact = r.ok() && back.fittings.size() == full.fittings.size();
    for (size_t i = 0; exact && i < full.fittings.size(); ++i) exact = back.fittings[i].position == full.fittings[i].position && back.fittings[i].yaw == full.fittings[i].yaw && back.fittings[i].type == full.fittings[i].type;
    std::printf("  a full ship takes %zu bytes\n", w.data().size());
    check(exact, "arrives exactly as sent");
    check(w.data().size() < kMaxParts * 1000, "in as few packets as a message may be cut up into");
    // The longest ship's own furniture, from end to end
    const auto& longest = *std::ranges::max_element(ships, {}, [](const BoatType& type) { return type.hull.zMax() - type.hull.zMin(); });
    FittedBoat long1{1, 9, {}}, long2;
    for (const Furnishing& f : longest.furnishings) long1.fittings.push_back(rounded({1, 0, 0, f.at, f.yaw}));
    bool near = long1.fittings.size() <= kMaxFittings;
    for (size_t i = 0; near && i < long1.fittings.size(); ++i) near = glm::length(long1.fittings[i].position - longest.furnishings[i].at) < 0.002f;
    check(near, "however long she is, everything stays in its place");
    ByteWriter w2;
    serialize(w2, long1);
    ByteReader r2(w2.data());
    serialize(r2, long2);
    exact = r2.ok() && long2.fittings.size() == long1.fittings.size();
    for (size_t i = 0; exact && i < long1.fittings.size(); ++i) exact = long2.fittings[i].position == long1.fittings[i].position;
    std::printf("  %s: %zu pieces, %zu bytes\n", longest.name.c_str(), long1.fittings.size(), w2.data().size());
    check(exact, "and arrives there");

    // Changing ships and coming back
    const size_t mine = count();
    const uint16_t keep = boats[0].type;
    boats[0].type = 0;
    a.fitOut(boats);
    check(a.ships()[0].fittings.size() == boats[0].spec().furnishings.size(), "another ship has her own things");
    boats[0].type = keep;
    a.fitOut(boats);
    check(count() == mine, "and ours wait for us");
}

// The furniture seller in the village square
void furnitureShop() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    const auto town = t.sim.colliders->layout(home);
    const auto seller = std::ranges::find(town->people, TownRole::FurnitureSeller, &Townsperson::role);
    check(seller != town->people.end(), "there is a furniture seller");
    if (seller == town->people.end()) return;
    for (const Townsperson& other : town->people)
        if (&other != &*seller) check(glm::length(other.position - seller->position) > 2.0f, "with room around them");
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    PlayerState p;
    p.position = seller->position + glm::vec3(1.2f, 0.0f, 0.0f);
    p.grounded = true;
    const glm::vec3 look = seller->position - p.position;
    p.yaw = std::atan2(look.x, look.z);
    a.fitOut(boats);
    const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
    check(what && what->kind == Interaction::Kind::Browse, "who has something to sell");
    std::vector<Adventure::Person> people{{1, &p}};
    auto give = [&](Order order, uint8_t type) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(order, type);
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
    };
    const uint8_t sofa = pieceType("sofa");
    const uint16_t price = furniturePrice(sofa);
    auto owned = [&] {
        const auto it = std::ranges::find(a.state().store, sofa, &Stored::type);
        return it == a.state().store.end() ? 0 : static_cast<int>(it->count);
    };
    const uint32_t start = a.state().gold;
    give(Order::Buy, sofa);
    check(start >= price || (owned() == 0 && a.state().gold == start && a.state().events.back().kind == EventKind::CannotAfford), "nothing on credit");
    a.earn(1000u);
    const uint32_t rich = a.state().gold;
    give(Order::Buy, sofa);
    check(owned() == 1 && a.state().gold == rich - price, "a sofa is bought");
    give(Order::SellBack, sofa);
    check(owned() == 0 && a.state().gold == rich - price + furnitureReturn(sofa), "and sold back for less");
    give(Order::SellBack, sofa);
    check(a.state().gold == rich - price + furnitureReturn(sofa), "only once");
    p.position.x += 40.0f;
    give(Order::Buy, sofa);
    check(owned() == 0, "not from across the island");
    a.stow(sofa);
    a.newWorld();
    check(owned() == 1, "what one owns survives a new world");
}

// Two people in the same cabin, over a poor line
void sharedFurniture() {
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls controls;
    controls.tool = Tool::Hammer;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            clients[0].update(0.01f, controls);
            clients[1].update(0.01f, {});
            controls.use = false;
            controls.look = {};
            controls.order = 0;
        }
    };
    run(3.5);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    auto agree = [&] {
        if (clients[0].ships().empty() || clients[1].ships().empty()) return false;
        const auto &a = clients[0].ships()[0], &b = clients[1].ships()[0];
        if (a.revision != b.revision || a.fittings.size() != b.fittings.size()) return false;
        for (size_t i = 0; i < a.fittings.size(); ++i)
            if (a.fittings[i].id != b.fittings[i].id || a.fittings[i].position != b.fittings[i].position || a.fittings[i].yaw != b.fittings[i].yaw) return false;
        return true;
    };
    check(agree(), "both see the ship as she was delivered");
    const size_t before = clients[0].ships().empty() ? 0 : clients[0].ships()[0].fittings.size();
    const uint8_t crate = pieceType("ice-box");
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.stow(crate); });
    run(0.3);
    controls.order = orderFor(Order::TakeOut, crate);
    run(0.6);
    check(clients[0].predicted().carrying == crate + 1, "one takes an ice box from the store");
    bool fits = false;
    for (int i = 0; i < 24 && !fits; ++i) { // look round for a free spot
        const float want = -0.55f;
        controls.look = {0.27f, want - clients[0].predicted().pitch};
        run(0.15);
        const auto where = clients[0].placement();
        fits = where && where->fits;
    }
    check(fits, "finds a place for it");
    const auto shown = clients[0].placement();
    controls.use = true;
    run(0.8);
    check(!clients[0].predicted().carrying && agree() && clients[1].ships()[0].fittings.size() == before + 1, "puts it there, and both see it");
    if (clients[0].ships()[0].fittings.size() == before + 1 && shown) {
        const Fitting& f = clients[0].ships()[0].fittings.back();
        std::printf("  %.3f m from where it was shown\n", d(glm::length(f.position - shown->position)));
        check(glm::length(f.position - shown->position) < 0.12f, "where it was shown");
    }
    const uint32_t corrections = clients[0].stats().corrections;
    controls.move.y = 1.0f; // into it, and along it
    run(1.5);
    controls.move = {1.0f, 0.6f};
    run(1.2);
    controls.move = {};
    run(0.3);
    std::printf("  %u corrections bumping into it, last %.3f m\n", clients[0].stats().corrections - corrections, d(clients[0].stats().correction));
    check(clients[0].stats().corrections - corrections < 6, "it is as solid for the server as for them");
}

// Every kind of place is found somewhere, the houses that were planned get built, and nothing stands in the way.
void settlements() {
    std::map<std::string, std::array<int, 4>> found; // places, houses planned, houses built, fewest built
    std::map<StreetPlan, int> plans;
    int islands = 0, giants = 0, touching = 0, blocked = 0, sunk = 0, overlaps = 0, homeless = 0, neighbours = 0;
    size_t least = 99, most = 0;
    for (uint32_t seed = 1; seed <= 3; ++seed) {
        WorldParams params;
        params.seed = seed * 977;
        const WorldGenerator world(params);
        for (int x = -9; x <= 9; ++x)
            for (int z = -9; z <= 9; ++z) {
                const auto island = world.islandInCell(x, z);
                if (!island) continue;
                ++islands;
                if (island->giant()) {
                    ++giants;
                    homeless += !island->village;
                    for (int dx = -1; dx <= 1; ++dx)
                        for (int dz = -1; dz <= 1; ++dz)
                            if (const auto o = world.islandInCell(x + dx, z + dz); o && (dx || dz)) {
                                ++neighbours;
                                touching += o->giant() || glm::length(o->center - island->center) < 1.25f * (o->radius + island->radius);
                            }
                }
                if (!island->village || (!island->giant() && (x + z) % 2)) continue;
                const IslandLayout layout = layoutIsland(world, *island);
                std::vector<std::pair<glm::vec2, const HouseType*>> houses;
                for (const PlacedProp& p : layout.props) {
                    const HouseType* h = houseType(p.kind);
                    if (!h) continue;
                    const glm::vec3 at{p.instance.positionScale};
                    const Solid frame{at, {h->half.x, 1.0f, h->half.y}, 2.0f * std::atan2(p.instance.rotation.y, p.instance.rotation.w)};
                    for (const float sx : {-1.0f, 1.0f})
                        for (const float sz : {-1.0f, 1.0f}) {
                            const glm::vec2 corner = glm::vec2(at.x, at.z) + frame.directionToWorld({sx * h->half.x, sz * h->half.y});
                            blocked += island->streetDistance(corner) < 0.0f;
                            sunk += world.height(*island, corner) > at.y + h->floor - 0.03f;
                        }
                    for (const auto& [q, o] : houses) overlaps += glm::length(q - glm::vec2(at.x, at.z)) < glm::length(o->half) + glm::length(h->half);
                    houses.emplace_back(glm::vec2(at.x, at.z), h);
                }
                auto& f = found.try_emplace(island->town().name, std::array{0, 0, 0, 999}).first->second;
                ++f[0], f[1] += island->houses, f[2] += static_cast<int>(houses.size()), f[3] = std::min(f[3], static_cast<int>(houses.size()));
                ++plans[island->plan];
                least = std::min(least, houses.size()), most = std::max(most, houses.size());
                check(layout.berth.has_value(), "every place has a berth");
                if (houses.size() * 10 < static_cast<size_t>(island->houses) * 8) std::printf("  %s with plan %d and radius %.0f: %zu of %d houses\n", island->town().name, static_cast<int>(island->plan), d(island->radius), houses.size(), island->houses);
            }
    }
    for (const auto& [name, f] : found) std::printf("  %3d x %-13s %4.1f houses of %4.1f planned, at least %d\n", f[0], name.c_str(), 1.0 * f[2] / f[0], 1.0 * f[1] / f[0], f[3]);
    std::printf("  %d islands, %d of them huge (%.1f %%); %zu to %zu houses\n", islands, giants, 100.0 * giants / islands, least, most);
    check(found.size() == settlementTypes().size() && plans.size() == static_cast<size_t>(StreetPlan::Count), "there are all sorts of places");
    check(least >= 3 && least <= 5 && most >= 45, "from a few houses to a big town");
    check(giants >= 5 && giants * 20 < islands && homeless == 0, "huge islands are rare, and have a town");
    check(neighbours > 10 && touching == 0, "and keep their distance");
    for (const auto& [name, f] : found) check(f[2] * 100 >= f[1] * 88, "most of the houses find a place (" + name + ")");
    check(blocked == 0, "no house stands in a street (" + std::to_string(blocked) + ")");
    check(sunk == 0 && overlaps == 0, "nor in the ground or in another");
}

// Everybody's day in every village around: do they get where they are going without walking through things?
void villagers() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    std::vector<Island> villages = villagesAround(*t.sim.world, home.square);
    if (villages.size() > 4) villages.resize(4);
    const auto big = t.sim.world->nearestGiant(home.center);
    if (!big) return check(false, "there is a huge island somewhere");
    std::printf("  the nearest huge island is %.1f km away\n", d(glm::length(big->center - home.center) / 1000.0f));
    villages.push_back(*big);
    int least = 99, seated = 0, asleep = 0, jumps = 0, inWalls = 0, strays = 0, looked = 0;
    std::map<Doing, int> doings;
    for (const Island& v : villages) {
        const auto start = std::chrono::steady_clock::now();
        const auto life = t.sim.colliders->life(v, true);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("  %-10s %2zu people in %d homes, %3zu places, loop of %3.0f m, %zu yards with hens, %.2f s\n", t.sim.world->type(v).id.c_str(), life->people.size(), life->homes, life->spots.size(), d(life->loop.empty() ? 0.0f : life->loopAlong.back()), life->hens.size(), took);
        least = std::min(least, static_cast<int>(life->people.size()));
        const DayClock clock = c.clock();
        std::vector<Solid> solids;
        const auto town = t.sim.colliders->layout(v);
        for (size_t i = 0; i < life->people.size(); ++i) {
            if (&v == &villages.front()) {
                std::printf("    %s, %s:", life->people[i].name.c_str(), life->people[i].job().name);
                for (const auto& stop : life->people[i].day) std::printf(" %.1f %s (%.0f m)", d(stop.from), doingInfo(life->spots[stop.spot].doing).saying, d(stop.along.back()));
                std::printf("\n");
            }
            VillagerPose before = life->pose(i, 0.0, clock);
            for (double time = 0.1; time < 24.0 * 60.0; time += 0.1) { // a whole day
                const VillagerPose p = life->pose(i, time, clock);
                const float step = glm::length(p.position - before.position);
                if (step > 0.45f && jumps++ < 8) std::printf("    %s leaps %.2f m at %.1f h, %s after %s\n", life->people[i].name.c_str(), d(step), std::fmod(clock.hoursAt(time), 24.0), doingInfo(p.doing).saying, doingInfo(before.doing).saying);
                before = p;
                if (std::fmod(time, 1.0) > 0.1) continue;
                ++looked;
                ++doings[p.doing];
                seated += p.seated();
                asleep += p.lying;
                if (!p.walking || p.position.y < 0.3f) { strays += p.position.y < -0.2f; continue; }
                solids.clear();
                t.sim.colliders->gather({p.position.x, p.position.z}, 0.5f, solids);
                for (const Solid& s : solids) {
                    const glm::vec2 q = glm::abs(s.toLocal({p.position.x, p.position.z}));
                    if (s.top() < p.position.y + 0.50f || s.bottom() > p.position.y + 1.3f || q.x > s.half.x - 0.02f || q.y > s.half.z - 0.02f) continue;
                    if (inWalls++ < 5) std::printf("    %s walks through something at %.1f h, %s\n", life->people[i].name.c_str(), std::fmod(clock.hoursAt(time), 24.0), doingInfo(p.doing).saying);
                    break;
                }
            }
        }
    }
    for (const auto& [doing, n] : doings) std::printf("  %4.1f %% %s\n", 100.0 * n / std::max(looked, 1), doingInfo(doing).saying);
    check(least >= 4, "every village is lived in");
    check(doings.size() >= 11, "there is all sorts to do");
    check(jumps == 0, "nobody leaps about");
    check(inWalls * 200 < looked && strays == 0, "nobody walks through walls or on the sea bed (" + std::to_string(inWalls) + " of " + std::to_string(looked) + ")");
    check(seated > 0 && asleep * 6 > looked, "they sit down, and they sleep at night");

    // --- Held up, and catching up
    const Island& v = villages.front();
    const auto life = t.sim.colliders->life(v, true);
    const std::vector<Chat> chats{{static_cast<int16_t>(v.cellX), static_cast<int16_t>(v.cellZ), 1, 1, 100.0, 107.0}};
    check(villagerTime(chats, v, 1, 103.0) == 100.0 && villagerTime(chats, v, 0, 103.0) == 103.0 && villagerTime(chats, v, 1, 110.0) < 110.0 && villagerTime(chats, v, 1, 120.0) == 120.0, "a chat holds them up and no longer than that");
    int empty = 0, wishes = 0;
    size_t longest = 0;
    for (size_t i = 0; i < life->people.size(); ++i)
        for (uint8_t line = 1; line < 12; ++line) {
            const std::string text = gossip(t.sim, v, *life, i, line, 120.0 * line, {}, {}).text;
            empty += text.empty();
            longest = std::max(longest, text.size());
            if (i < 3 && line < 6) std::printf("    %s: %s\n", life->people[i].name.c_str(), text.c_str());
        }
    check(empty == 0 && longest < 170, "they always have something to say");
    for (const Island& o : villages)
        for (int k = 0; k < 6; ++k)
            for (const Wish& w : wishesAt(*t.sim.world, o, *t.sim.colliders->life(o, true), 1200.0 * k, {})) {
                ++wishes;
                const Quote q = quote(*t.sim.world, o, w.type, 1200.0 * k, {});
                check(q.buy == 0 && w.pays > q.sell, "they ask for what is not to be had, and pay for it");
            }
    check(wishes > 20, "somebody always wants something");
}

// The crew's chart: what goes on it, who may write on it, and when a mark comes off.
void seaChart() {
    SessionConfig c = openSea(0.5f);
    c.world.homeVillage = true;
    Tank t(c);
    const WorldGenerator& world = *t.sim.world;
    const Island home = *world.islandInCell(0, 0);
    // Somewhere off its coast, with a ship that has a chart table
    const auto galleon = static_cast<uint16_t>(std::ranges::find(boatTypes(), "galleon", &BoatType::id) - boatTypes().begin());
    std::vector<BoatState> boats{makeBoat(galleon, 1, {home.center.x + home.radius + 300.0f, 0.0f, home.center.y}, 0.7f)};
    Adventure a(3);
    a.fitOut(boats);
    const auto table = std::ranges::find(a.ships()[0].fittings, pieceType("chart-table"), &Fitting::type);
    if (table == a.ships()[0].fittings.end()) return check(false, "the galleon has a chart table");
    PlayerState p;
    p.boat = 1;
    p.grounded = true;
    p.position = table->position + glm::vec3(0.0f, 0.0f, 1.0f);
    std::vector<Adventure::Person> people{{1, &p}};
    auto step = [&](PlayerInput in, float dt = kPlayerStep) {
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, dt);
    };
    auto give = [&](Order what, uint8_t which, glm::vec2 mark) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(what, which);
        in.mark = mark;
        step(in);
    };
    check(a.chart().islands.empty(), "the chart starts out blank");
    step({}, 1.1f);
    const ChartedIsland* known = a.chart().find(home);
    check(known && known->known == Known::Seen, "an island in sight goes on it");
    check(a.chart().islands.size() < 6, "and not the whole sea (" + std::to_string(a.chart().islands.size()) + ")");
    const uint32_t before = a.chart().revision;
    step({}, 1.1f);
    check(a.chart().revision == before, "nothing new is no news");

    // Looking at it
    lookAt(p, boats[0], table->position + glm::vec3(0.0f, 0.86f, 0.0f));
    auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
    check(what && what->kind == Interaction::Kind::Chart, "bare hands: look at the chart");
    p.tool = Tool::Hammer;
    what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
    check(what && what->kind == Interaction::Kind::PickUp, "a hammer: move the table");
    p.tool = Tool::Hands;

    // A course
    const glm::vec2 here{boats[0].position.x, boats[0].position.z};
    std::optional<glm::vec2> open; // a way with nothing but water
    for (int i = 0; i < 16 && !open; ++i) {
        const float way = 0.3927f * static_cast<float>(i);
        const glm::vec2 out{std::cos(way), std::sin(way)};
        if (!world.nearestIsland(here + 600.0f * out, 150.0f) && !world.nearestIsland(here + 1200.0f * out, 150.0f)) open = out;
    }
    if (!open) return check(false, "there is open water");
    give(Order::AddMark, 0, here + 600.0f * *open);
    give(Order::AddMark, 0, here + 1200.0f * *open);
    give(Order::AddMark, 0, home.center);
    check(a.chart().course.size() == 3 && a.chart().revision == before + 3, "three marks make a course");
    give(Order::AddMark, 0, {std::nanf(""), 0.0f});
    give(Order::AddMark, 0, {1e9f, 0.0f});
    give(Order::RemoveMark, 9, {});
    check(a.chart().course.size() == 3, "nonsense is not drawn");
    const glm::vec3 stood = p.position;
    p.position.z += 9.0f;
    give(Order::ClearCourse, 0, {});
    check(a.chart().course.size() == 3, "nor by somebody at the other end of the ship");
    p.position = stood;
    const glm::vec2 first = a.chart().course[0].at;
    boats[0].position.x = first.x - 60.0f, boats[0].position.z = first.y;
    step({}, 1.1f);
    check(a.chart().course.size() == 2 && a.state().events.back().kind == EventKind::MarkReached && a.state().events.back().value == 2, "a mark that is reached comes off");
    give(Order::RemoveMark, 0, {});
    check(a.chart().course.size() == 1 && a.chart().course[0].at == home.center, "one can be rubbed out");
    boats[0].position.x = home.center.x + home.radius + 90.0f, boats[0].position.z = home.center.y;
    step({}, 1.1f);
    check(a.chart().course.empty(), "an island is reached at its shore");
    boats[0].position.x = home.center.x + home.radius + 20.0f;
    step({}, 1.1f);
    check(a.chart().find(home)->known == Known::Visited, "and then they have been there");

    // Hearsay never undoes what one has seen; a full chart forgets hearsay first
    SeaChart full = a.chart();
    check(!full.learn(home, Known::Heard) && full.find(home)->known == Known::Visited, "seeing is believing");
    for (int i = 0; i < static_cast<int>(kMaxCharted) + 50; ++i) {
        Island far;
        far.cellX = 100 + i, far.cellZ = 5;
        full.learn(far, Known::Heard);
    }
    check(full.islands.size() == kMaxCharted && full.find(home), "it holds so many, and what they know themselves stays");
    ByteWriter w;
    serialize(w, full);
    ByteReader r(w.data());
    SeaChart copy;
    serialize(r, copy);
    check(r.ok() && copy.islands.size() == full.islands.size() && copy.revision == full.revision, "it travels");

    // What people tell of
    int told = 0, lines = 0;
    std::vector<Island> villages = villagesAround(world, home.square);
    for (size_t v = 0; v < std::min<size_t>(villages.size(), 3); ++v) {
        const auto life = t.sim.colliders->life(villages[v], true);
        for (size_t i = 0; i < life->people.size(); ++i)
            for (uint8_t line = 1; line < 9; ++line, ++lines) {
                const Talk talk = gossip(t.sim, villages[v], *life, i, line, 700.0, {}, {});
                if (!talk.about) continue;
                ++told;
                if (talk.about->id() == villages[v].id() || talk.text.find(islandName(world, *talk.about)) == std::string::npos) return check(false, "they name the island: " + talk.text);
            }
    }
    std::printf("  %d of %d things people say are about another island\n", told, lines);
    check(told * 12 > lines, "people tell of other islands");
}

// Two at the same table, over a bad line.
void sharedChart() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls controls;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            clients[0].update(0.01f, controls);
            clients[1].update(0.01f, {});
            controls.order = 0;
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    check(clients[0].chart().find(home) && clients[1].chart().find(home), "both see the island on the chart");
    controls.order = orderFor(Order::AddMark, 0);
    controls.mark = {50.0f, 70.0f};
    run(0.6);
    check(clients[1].chart().course.empty(), "nobody draws from the deck");
    // Into the cabin: from the waist through the door, then to the table
    for (const glm::vec3 to : {glm::vec3(1.0f, 0, -0.6f), glm::vec3(0.0f, 0, -4.2f), glm::vec3(-0.2f, 0, -6.4f)})
        for (int i = 0; i < 40; ++i) {
            const PlayerState& self = clients[0].predicted();
            const glm::vec2 way{to.x - self.position.x, to.z - self.position.z};
            if (glm::length(way) < 0.3f) break;
            controls.look = {std::remainder(std::atan2(way.x, way.y) - self.yaw, glm::two_pi<float>()), 0.0f};
            controls.move = {0.0f, 1.0f};
            run(0.01);
            controls.look = {};
            run(0.09);
        }
    controls.move = {};
    check(atChart(clients[0].predicted(), clients[0].ships()), "one goes to the chart table");
    const glm::vec2 far = home.center + glm::vec2(0.0f, 3000.0f);
    controls.order = orderFor(Order::AddMark, 0);
    controls.mark = far;
    run(0.8);
    check(clients[1].chart().course.size() == 1 && clients[1].chart().course[0].at == far, "what one draws the other sees");
    controls.order = orderFor(Order::ClearCourse, 0);
    run(0.8);
    check(clients[1].chart().course.empty(), "and what is rubbed out is gone");
}

void sharedTalk() {
    SessionConfig c;
    c.world.homeVillage = true;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            for (auto& cl : clients) cl.update(0.01f, {});
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    std::shared_ptr<const VillageLife> lives[2] = {clients[0].colliders()->life(home, true), clients[1].colliders()->life(home, true)};
    bool same = lives[0]->people.size() == lives[1]->people.size();
    for (size_t i = 0; same && i < lives[0]->people.size(); ++i) same = lives[0]->people[i].name == lives[1]->people[i].name && lives[0]->pose(i, 500.0, c.clock()).position == lives[1]->pose(i, 500.0, c.clock()).position;
    check(same, "both see the same people in the same places");
    uint32_t before = 0;
    Wish wish;
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        const auto life = sim.colliders->life(home, true);
        PlayerState there; // stands before somebody who is out and about
        PlayerInput in;
        in.buttons = buttons::Grab;
        size_t who = 0;
        while (who + 1 < life->people.size() && life->pose(who, sim.sea->time(), sim.clock).indoors) ++who;
        const VillagerPose p = life->pose(who, sim.sea->time(), sim.clock);
        there.position = p.position + 1.2f * glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw));
        there.yaw = p.yaw + glm::pi<float>();
        const auto what = findInteraction(77, there, a.state().items, {}, {}, sim, {}, a.state().chats, a.state().taken);
        check(what && what->kind == Interaction::Kind::Talk, "whoever is looked at can be talked to");
        in.target = static_cast<uint16_t>(kVillager | who);
        a.act(77, there, in, {}, sim);
        check(a.state().chats.size() == 1 && a.state().chats[0].line == 1, "they answer");

        // What somebody would like to have
        const std::vector<Wish> wishes = wishesAt(*sim.world, home, *life, sim.sea->time(), {});
        if (wishes.empty()) return check(false, "somebody wants something");
        wish = wishes.front();
        const VillagerPose q = life->pose(wish.villager, villagerTime(a.state().chats, home, wish.villager, sim.sea->time()), sim.clock);
        there.position = q.position + glm::vec3(0.0f, 0.0f, 0.9f);
        there.yaw = glm::pi<float>();
        there.carrying = static_cast<uint8_t>(wish.type + 1);
        before = a.state().gold;
        a.spawn(wish.type, there.position)->holder = 77;
        in.target = static_cast<uint16_t>(kVillager | wish.villager);
        a.act(77, there, in, {}, sim);
        check(a.state().gold == before + wish.pays && there.carrying == 0, "and pays for it");
        there.carrying = static_cast<uint8_t>(wish.type + 1);
        a.spawn(wish.type, there.position)->holder = 77;
        a.act(77, there, in, {}, sim);
        check(a.state().gold == before + wish.pays, "but only once");
    });
    run(1.0);
    const AdventureState &a = clients[0].adventure(), &b = clients[1].adventure();
    check(a.chats.size() == 1 && b.chats.size() == 1 && a.chats[0].line == 1 && a.chats[0].held == b.chats[0].held, "both hear it");
    if (a.chats.empty() || b.chats.empty()) return;
    const std::string one = gossip(*clients[0].simulation(), home, *lives[0], a.chats[0].villager, 1, a.chats[0].until - kSpeakSeconds, a.gluts, a.taken).text;
    check(!one.empty() && one == gossip(*clients[1].simulation(), home, *lives[1], b.chats[0].villager, 1, b.chats[0].until - kSpeakSeconds, b.gluts, b.taken).text, "and hear the same");
    run(13.0);
    check(clients[1].adventure().chats.empty(), "then they go on with their day");
}

} // namespace

// Holes: what makes them, what they do, and how the crew gets rid of the water again
void damage() {
    Rng rng(5);
    for (const auto& [speed, size] : {std::pair(1.8f, 0), std::pair(3.0f, 1), std::pair(5.0f, 2), std::pair(8.0f, 3)}) {
        BoatState b = makeBoat(1, 1, {}, 0.0f);
        b.blow = {{-3.0f, 0.0f, -8.0f}, speed};
        const DamageEvent e = stepDamage(b, 0.0f, true, rng, 1.0f / 60.0f);
        check(b.leaks[4] == size && (e == DamageEvent::Holed) == (size > 0), "a blow makes a hole to match, near where it fell");
    }
    // Onto the beach under sail, and creeping up to it
    for (const float sail : {1.0f, 0.12f}) {
        SessionConfig c;
        Tank t(c);
        const Island island = *t.sim.world->islandInCell(0, 0);
        const glm::vec2 side{-island.villageDir.y, island.villageDir.x}, p = island.center + side * (island.radius + 60.0f);
        t.boat.position = {p.x, 0.0f, p.y};
        t.sim.prefetch(t.boat.position, true);
        t.sim.prefetch({island.center.x, 0, island.center.y}, true);
        t.boat.rotation = glm::angleAxis(std::atan2(-side.x, -side.y), glm::vec3(0, 1, 0));
        t.boat.sails[0].lowered = sail;
        float hardest = 0.0f, fastest = 0.0f;
        t.run(sail < 0.5f ? 100.0f : 60.0f, [&] {
            fastest = std::max(fastest, t.speed());
            hardest = std::max(hardest, t.boat.blow.speed);
            stepDamage(t.boat, 0.0f, true, rng, kBoatStep);
        });
        std::printf("  aground at up to %.1f m/s: hardest blow %.1f m/s, %d holes, water %.2f\n", d(fastest), d(hardest), openLeaks(t.boat), d(t.boat.water));
        check((openLeaks(t.boat) > 0) == (sail > 0.5f), sail > 0.5f ? "running aground under full sail holes her" : "touching the beach gently does not");
    }
    { // Iron takes a knock that goes through planks
        std::array<BoatState, 2> ships{makeBoat(shipType("galleon"), 1, {}, 0.0f), makeBoat(shipType("barge"), 2, {}, 0.0f)};
        for (BoatState& b : ships) b.blow = {{3.0f, 0.0f, 2.0f}, 4.0f}, stepDamage(b, 0.0f, true, rng, 1.0f / 60.0f);
        check(openLeaks(ships[0]) == 1 && openLeaks(ships[1]) == 0, "an iron hull shrugs off what holes a wooden one");
        ships[1].blow = {{3.0f, 0.0f, 2.0f}, 9.0f};
        stepDamage(ships[1], 0.0f, true, rng, 1.0f / 60.0f);
        check(openLeaks(ships[1]) == 1, "but not everything");
    }
    for (const uint16_t type : {uint16_t{0}, uint16_t{1}, shipType("barge"), shipType("junk"), shipType("great-britain")}) {
        Tank t(openSea(1.5f));
        t.boat = makeBoat(type, 1, {4000.0f, 0.0f, 4000.0f}, 0.3f);
        const BoatType& spec = t.boat.spec();
        std::printf("  %s\n", spec.name.c_str());
        check(!spec.leakSites.empty() && spec.leakSites.size() <= kMaxLeaks, "she can be holed");
        t.run(8.0f);
        auto draught = [&](float seconds) { double y = 0.0; int n = 0; t.run(seconds, [&] { y += d(t.boat.position.y) - d(t.sim.sea->height({t.boat.position.x, t.boat.position.z})); ++n; }); return y / n; };
        const double dry = draught(12.0f);
        // Full to the brim she lies low but upright
        t.boat.water = 0.99f;
        t.run(12.0f);
        float tilt = 0.0f;
        const double full = draught(15.0f);
        t.run(10.0f, [&] { tilt = std::max(tilt, t.tilt()); });
        std::printf("    lies %.2f m deeper when full, tilts up to %.0f deg\n", dry - full, d(tilt));
        check(dry - full > 0.25 && dry - full < 1.1 && tilt < 20.0f, "she lies deeper, but swims");
        // Every hole can be got at with a hammer
        Walker w(t);
        t.boat.water = 0.0f;
        size_t reached = 0;
        for (size_t i = 0; i < spec.leakSites.size(); ++i) {
            const LeakSite& site = spec.leakSites[i];
            t.boat.leaks = {};
            t.boat.leaks[i] = 2;
            bool found = false;
            for (int turn = 0; turn < 24 && !found; ++turn) { // stand about, look at it
                const float a = 0.2618f * static_cast<float>(turn);
                Body body{{site.position.x + 1.15f * std::sin(a), spec.flood.floor, site.position.z + 1.15f * std::cos(a)}, {}};
                const glm::vec3 wanted = body.position;
                resolveSolids(t.boat.solids(), {0.3f, 1.7f, 0.3f}, body);
                if (glm::length(body.position - wanted) > 0.05f || overTheSide(spec, body.position, 0.0f)) continue;
                w.p.position = body.position;
                w.p.boat = 1;
                w.p.mode = PlayerMode::Walk;
                w.p.station = -1;
                const glm::vec3 to = site.position - (body.position + glm::vec3(0.0f, 1.62f, 0.0f));
                w.p.yaw = std::atan2(to.x, to.z);
                w.p.pitch = std::atan2(to.y, glm::length(glm::vec2(to.x, to.z)));
                found = leakInReach(w.p, t.boat) == static_cast<int>(i);
            }
            if (!found) { std::printf("    cannot get at hole %zu\n", i); continue; }
            ++reached;
            HullWork work;
            PlayerInput in;
            in.buttons = buttons::Act;
            w.p.tool = Tool::Hammer;
            w.p.acting = true;
            int steps = 0;
            while (t.boat.leaks[i] != kPatched && steps < 60 * 20) workOnHull(work, w.p, in, &t.boat, kPlayerStep), ++steps;
            const float took = static_cast<float>(steps) * kPlayerStep;
            if (std::abs(took - 2.0f * kNailsPerSize * kNailSeconds) > 0.2f) { std::printf("    patched in %.1f s\n", d(took)); check(false, "patching takes a few blows"); }
            if (i > 0) continue;
            uint16_t planks = 1; // for a hole that takes two
            t.boat.leaks[i] = 2, work = {}, steps = 0;
            while (t.boat.leaks[i] != kPatched && steps < 60 * 30) workOnHull(work, w.p, in, &t.boat, kPlayerStep, &planks), ++steps;
            check(planks == 0 && std::abs(static_cast<float>(steps) * kPlayerStep - (1.0f + kScrapsTake) * kNailsPerSize * kNailSeconds) < 0.25f, "it takes a plank, and much longer without");
        }
        check(reached == spec.leakSites.size(), "every hole can be patched");
        // Bailing: scoop below, throw it where it stays out
        t.boat.leaks = {};
        t.boat.water = 0.5f;
        w.p.tool = Tool::Bucket;
        w.p.acting = false;
        w.p.pitch = -0.4f;
        const glm::vec3 below = type == 0 ? glm::vec3(0.0f, spec.flood.floor, 2.4f) : glm::vec3(0.7f, spec.flood.floor, 3.4f);
        const glm::vec3 above = type == 0 ? glm::vec3(1.1f, spec.flood.floor, 2.4f) : spec.id == "great-britain" ? glm::vec3(0.0f, spec.ladders[0].top, 5.2f) : glm::vec3(0.0f, 2.5f, 5.2f);
        HullWork work;
        int trips = 0;
        auto click = [&](glm::vec3 where, float yaw) {
            w.p.position = where;
            w.p.yaw = yaw;
            PlayerInput in;
            workOnHull(work, w.p, in, &t.boat, kPlayerStep);
            in.buttons = buttons::Act;
            workOnHull(work, w.p, in, &t.boat, kPlayerStep);
        };
        const float before = t.boat.water;
        click(below, 0.0f);
        check(w.p.bucketFull && t.boat.water < before, "a bucket fills");
        click(below, 0.0f);
        check(!w.p.bucketFull && std::abs(t.boat.water - before) < 1e-4f, "emptied inside, the water stays in the ship");
        for (; t.boat.water > 0.0f && trips < 100; ++trips) click(below, 0.0f), click(above, 1.5708f);
        std::printf("    half full: dry after %d buckets\n", trips);
        check(t.boat.water <= 0.0f && trips < 20, "bailing empties her");
        for (int i = 0; i < static_cast<int>(spec.stations.size()); ++i)
            if (spec.stations[static_cast<size_t>(i)].kind == StationKind::Pump) {
                t.boat.water = 0.5f;
                float seconds = 0.0f;
                while (t.boat.water > 0.0f && seconds < 200.0f) operateStation(t.boat, spec.stations[static_cast<size_t>(i)], {0.0f, 1.0f}, kPlayerStep), seconds += kPlayerStep;
                std::printf("    pumped dry in %.0f s\n", d(seconds));
                check(seconds < 60.0f, "and so does the pump");
            }
        // Left alone with one hole she fills, and then she goes
        t.boat.leaks[0] = 1;
        float filling = 0.0f, going = 0.0f, deepest = 0.0f;
        DamageEvent last = DamageEvent::None;
        while (last != DamageEvent::Foundering && filling < 600.0f) last = stepDamage(t.boat, 0.0f, true, rng, 0.05f), filling += 0.05f;
        placeOnBoat(w.p, t.boat, 0);
        bool swam = false;
        float tipped = 0.0f, fastest = 0.0f;
        while (last != DamageEvent::Lost && going < 60.0f) {
            w.step(0, 0, 0);
            last = stepDamage(t.boat, 0.0f, true, rng, kPlayerStep);
            going += kPlayerStep;
            tipped = std::max(tipped, t.tilt());
            fastest = std::max(fastest, glm::length(t.boat.velocity));
            deepest = std::min(deepest, t.boat.position.y);
            if (w.p.boat == 0) swam = swam || w.p.mode == PlayerMode::Swim;
        }
        std::printf("    fills in %.0f s, gone %.0f s later: %.0f m down, tilted %.0f deg, up to %.1f m/s\n", d(filling), d(going), d(-deepest), d(tipped), d(fastest));
        check(filling > 120.0f && filling < 400.0f, "there is time to do something about it");
        check(deepest < -7.0f && fastest < 12.0f && tipped < 80.0f, "she goes under");
        check(swam && w.p.position.y > t.sim.sea->height({w.p.position.x, w.p.position.z}) - 1.8f, "and leaves her crew swimming");
    }
}

// Two clients see the same water, and lose the same ship.
void sharedDamage() {
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    auto last = std::chrono::steady_clock::now();
    const auto passed = [&] { // since it was last asked: a sleep takes longer than it says, on Windows above all
        const auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<float>(now - std::exchange(last, now)).count();
    };
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const float dt = passed();
            for (auto& cl : clients) cl.update(dt, {});
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const size_t furniture = clients[0].ships().empty() ? 0 : clients[0].ships()[0].fittings.size();
    server.modifyBoats([](std::vector<BoatState>& boats) { springLeak(boats.front(), {3.0f, -1.0f, 0.0f}, 3); boats.front().water = 0.3f; });
    run(1.5);
    const BoatState &a = clients[0].boats().front(), &b = clients[1].boats().front();
    std::printf("  water %.3f and %.3f\n", d(a.water), d(b.water));
    check(openLeaks(a) == 1 && a.leaks == b.leaks && a.water > 0.3f && std::abs(a.water - b.water) < 0.01f, "both see the hole and the water");
    server.modifyBoats([](std::vector<BoatState>& boats) { boats.front().water = 1.3f; });
    run(10.0);
    check(clients[0].predicted().boat == 0 && clients[1].predicted().boat == 0, "the sea takes them both");
    run(5.0);
    const BoatState& fresh = clients[0].boats().front();
    std::printf("  now %.2f of water, y %.2f, %u corrections, %d leaks, %zu pieces of furniture of %zu\n", d(fresh.water), d(fresh.position.y), clients[0].stats().corrections, openLeaks(fresh), clients[0].ships().empty() ? 0 : clients[0].ships()[0].fittings.size(), furniture);
    check(fresh.water == 0.0f && openLeaks(fresh) == 0 && fresh.position.y > -2.0f && !clients[0].ships().empty() && clients[0].ships()[0].fittings.size() == furniture, "a new ship takes her place, furnished as she was");
    PlayerControls home;
    home.returnAboard = true;
    clients[0].update(passed(), home);
    run(1.0);
    check(clients[0].predicted().boat == clients[0].boats().front().id, "and they can go aboard");
}

// Merchants: what they ask, what they pay, and what they want taken elsewhere
void trade() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const WorldGenerator& world = *t.sim.world;
    const Island home = *world.islandInCell(0, 0);
    // --- Every village in reach
    const std::vector<Island> villages = villagesAround(world, home.square);
    check(villages.size() >= 4, "there are places to trade with");
    int wares = 0, fewest = 99, offers = 0, blocked = 0, gains = 0;
    float best = 0.0f, reward = 0.0f, drop = 0.0f, walk = 0.0f;
    for (const Island& v : villages) {
        int here = 0;
        float margin = 0.0f;
        for (size_t i = 0; i < itemTypes().size(); ++i) {
            const Quote q = quote(world, v, static_cast<uint8_t>(i), 0.0, {});
            if (q.buy == 0 || itemTypes()[i].wagon) continue;
            ++here;
            check(q.sell < q.buy, "nothing is earned by carrying it round the square");
            for (const Island& other : villages) margin = std::max(margin, static_cast<float>(quote(world, other, static_cast<uint8_t>(i), 0.0, {}).sell) - static_cast<float>(q.buy));
        }
        wares += here;
        fewest = std::min(fewest, here);
        gains += margin > 8.0f;
        best = std::max(best, margin);
        for (const Offer& o : offersAt(world, v, 0.0, {})) {
            ++offers;
            reward += static_cast<float>(o.reward);
            const auto to = world.islandInCell(o.cellX, o.cellZ);
            check(to && to->village && to->id() != v.id(), "parcels go to other villages");
        }
        const auto town = t.sim.colliders->layout(v);
        const auto m = std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
        if (m == town->people.end() || !town->berth) { check(false, "every village has a merchant"); continue; }
        t.sim.prefetch(m->position, true);
        std::vector<Solid> around;
        t.sim.colliders->gather({m->position.x, m->position.z}, 0.4f, around);
        std::erase_if(around, [&](const Solid& s) { return s.top() < m->position.y + 0.2f || s.center.y - s.half.y > m->position.y + 1.8f; });
        Body body{m->position, {}};
        resolveSolids(around, {0.3f, 1.7f, 0.3f}, body);
        const bool stuck = glm::length(body.position - m->position) > 0.02f || m->position.y < 0.3f;
        if (stuck) std::printf("  merchant at (%.1f, %.2f, %.1f) stands in something\n", d(m->position.x), d(m->position.y), d(m->position.z));
        blocked += stuck;
        drop = std::max(drop, std::abs(world.height({m->position.x, m->position.z}) - m->position.y));
        walk = std::max(walk, glm::length(m->position - town->berth->edge));
    }
    std::printf("  %zu villages: %.1f goods each (at least %d), best margin %.0f, %d offers of %.0f gold, at most %.0f m from the berth\n", villages.size(), d(static_cast<float>(wares) / static_cast<float>(villages.size())), fewest, d(best), offers, d(reward / static_cast<float>(std::max(offers, 1))), d(walk));
    check(fewest >= 1 && gains * 10 >= static_cast<int>(villages.size()) * 8, "nearly every village has something worth taking elsewhere");
    check(offers >= static_cast<int>(villages.size()) * 3, "and jobs to offer");
    check(blocked == 0 && drop < 0.05f, "merchants stand free, on the ground");

    // --- One crew
    const auto town = t.sim.colliders->layout(home);
    const Townsperson merchant = *std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
    t.sim.prefetch(merchant.position, true);
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    PlayerState p;
    std::vector<Adventure::Person> people{{1, &p}};
    auto visit = [&](const Townsperson& who) {
        p.position = who.position + 1.6f * glm::vec3(std::sin(who.yaw), 0.0f, std::cos(who.yaw));
        p.grounded = true;
        p.yaw = who.yaw + glm::pi<float>();
        p.pitch = -0.15f;
    };
    auto turn = [&](PlayerInput in) {
        a.fitOut(boats);
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
    };
    auto say = [&](Order what, uint8_t which) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(what, which);
        turn(in);
    };
    auto use = [&](Interaction::Kind kind) {
        const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim, a.state().deliveries);
        if (!what || what->kind != kind) return false;
        PlayerInput in;
        in.buttons = buttons::Grab;
        in.target = what->target;
        turn(in);
        return true;
    };
    auto wait = [&](float seconds) { for (int i = 0; i < static_cast<int>(seconds / kPlayerStep); ++i) turn({}); };
    visit(merchant);
    const auto what = findInteraction(1, p, {}, {}, boats, t.sim);
    check(what && what->kind == Interaction::Kind::Browse && townspersonFor(what->target, p.position, t.sim)->role == TownRole::Merchant, "one can talk to the merchant");
    uint8_t ware = 0;
    for (size_t i = 0; i < itemTypes().size(); ++i)
        if (itemTypes()[i].goods() && quote(world, home, static_cast<uint8_t>(i), 0.0, {}).buy) ware = static_cast<uint8_t>(i);
    const Quote q = quote(world, home, ware, 0.0, {});
    say(Order::BuyGoods, ware);
    check(!p.carrying && a.state().events.back().kind == EventKind::CannotAfford, "nothing on credit");
    a.earn(1000);
    say(Order::BuyGoods, ware);
    check(p.carrying == ware + 1 && a.state().gold == 1000u - q.buy, "what is bought is in the buyer's arms");
    say(Order::BuyGoods, ware);
    check(std::ranges::count(a.state().items, ware, &ItemState::type) == 2 && a.state().gold <= 1000u - 2u * q.buy, "the second stands beside, and costs no less");
    const uint32_t before = a.state().gold;
    const uint16_t pays = quote(world, home, ware, 0.0, a.state().gluts).sell;
    check(use(Interaction::Kind::Sell) && !p.carrying && a.state().gold == before + pays, "and can be sold again, for less");
    check(quote(world, home, ware, 0.0, a.state().gluts).sell < pays, "every one sold lowers the price");
    const size_t pressed = a.state().gluts.size();
    wait(50.0f);
    check(pressed == 1 && a.state().gluts.empty(), "until the market has recovered");

    // --- A parcel
    auto offered = offersAt(world, home, 0.0, {});
    for (const Offer& o : offered) std::printf("  %s: %d gold, %.0f s\n", itemTypes()[o.type].name.c_str(), o.reward, d(o.seconds));
    if (offered.empty()) return check(false, "home has jobs");
    const Offer job = offered[0];
    say(Order::TakeJob, jobNumber(marketPeriod(0.0) + 1, job.index));
    check(a.state().deliveries.empty(), "yesterday's offers are gone");
    say(Order::TakeJob, jobNumber(marketPeriod(0.0), job.index));
    check(a.state().deliveries.size() == 1 && p.carrying == job.type + 1, "a parcel is taken on");
    check(offersAt(world, home, 0.0, a.state().taken).size() == offered.size() - 1, "nobody else gets the job");
    check(!use(Interaction::Kind::Deliver), "it can't be delivered where it came from");
    const Island to = *world.islandInCell(job.cellX, job.cellZ);
    const auto there = t.sim.colliders->layout(to);
    const Townsperson receiver = *std::ranges::find(there->people, TownRole::Merchant, &Townsperson::role);
    t.sim.prefetch(receiver.position, true);
    visit(receiver);
    turn({});
    const uint32_t poor = a.state().gold;
    check(use(Interaction::Kind::Deliver) && !p.carrying && a.state().deliveries.empty() && a.state().gold == poor + job.reward, "it is paid for where it was meant to go");

    // --- Put aboard, lost with the ship, given up
    visit(merchant);
    turn({});
    say(Order::TakeJob, jobNumber(0, offered[1].index));
    const Fitting stowed{4000, offered[1].type, a.state().deliveries.empty() ? uint16_t{0} : a.state().deliveries[0].id, {0.0f, 2.5f, 3.0f}, 0.0f};
    check(a.state().deliveries.size() == 1 && stowed.worth != 0, "another job");
    boats[0].position = merchant.position + glm::vec3(home.villageDir.x, 0.0f, home.villageDir.y) * 60.0f;
    p.boat = 1;
    p.position = {1.2f, 2.5f, 5.2f};
    p.pitch = -0.9f;
    bool put = false;
    for (int i = 0; i < 24 && !put; ++i) p.yaw = 0.2618f * static_cast<float>(i), put = placementFor(itemTypes()[offered[1].type], 0, gazeAboard(p, boats[0]), boats[0].spec(), a.ships()[0].fittings, std::vector<glm::vec3>{p.position}).fits && use(Interaction::Kind::Place);
    const auto aboard = [&] { return std::ranges::count_if(a.ships()[0].fittings, [](const Fitting& f) { return f.spec().parcel; }); };
    check(put && aboard() == 1, "a parcel can be stowed aboard");
    wait(2.5f);
    check(a.state().deliveries.size() == 1, "and is not forgotten there");
    const size_t furniture = a.ships()[0].fittings.size() - 1;
    a.shipLost(boats[0], t.sim);
    a.fitOut(boats);
    check(aboard() == 0 && a.ships()[0].fittings.size() == furniture && std::ranges::count_if(a.state().items, [](const ItemState& i) { return i.spec().parcel && !i.boat; }) == 1, "when she sinks it floats, and the furniture is saved");
    say(Order::GiveUpJob, 0);
    wait(1.2f);
    check(a.state().deliveries.empty() && std::ranges::none_of(a.state().items, [](const ItemState& i) { return i.spec().parcel; }), "given up, the parcel is gone");

    // --- Glass, and the clock
    p = {};
    visit(merchant);
    Adventure glass(9);
    const uint8_t crate = itemType("glass-crate");
    std::optional<double> when;
    Offer fragile;
    for (int period = 0; period < 200 && !when; ++period)
        for (const Offer& o : offersAt(world, home, period * kMarketSeconds + 1.0, {}))
            if (o.type == crate && !when) when = period * kMarketSeconds + 1.0, fragile = o;
    check(when.has_value(), "glassware is sent now and then");
    if (!when) return;
    t.sim.sea->setTime(*when);
    std::swap(a, glass);
    say(Order::TakeJob, jobNumber(marketPeriod(*when), fragile.index));
    PlayerInput in;
    in.buttons = buttons::Grab;
    p.yaw = merchant.yaw; // away from them
    use(Interaction::Kind::PutDown);
    wait(1.5f);
    check(a.state().deliveries.size() == 1 && a.state().deliveries[0].condition == 100, "set down gently, it stays whole");
    for (int i = 0; i < 24 && !p.carrying; ++i) p.yaw = 0.2618f * static_cast<float>(i), p.pitch = -0.8f, use(Interaction::Kind::PickUp);
    check(p.carrying == crate + 1, "picked up again");
    p.yaw = merchant.yaw;
    p.pitch = 0.9f;
    in.buttons = buttons::Act;
    turn(in);
    wait(2.5f);
    const Delivery after = a.state().deliveries.empty() ? Delivery{} : a.state().deliveries[0];
    std::printf("  thrown: %d %% whole, worth %d of %d, late %d\n", after.condition, payment(after, *when), after.reward, payment(after, after.due + 1.0));
    check(after.condition < 100 && after.condition >= 10 && payment(after, *when) < after.reward, "thrown, it breaks");
    check(payment(after, after.due + 1.0) < payment(after, *when), "and late it is worth less still");
}

// Over the network: one takes a job, both see it.
void sharedTrade() {
    SessionConfig c;
    c.world.homeVillage = true;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls controls;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            clients[0].update(0.01f, controls);
            clients[1].update(0.01f, {});
            controls.use = false;
            controls.order = 0;
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) {
        a.earn(500);
        const glm::vec3 me = clients[0].predicted().position;
        a.spawn(itemType("rum-keg"), me + glm::vec3(0.8f, 0.3f, 0.0f), clients[0].predicted().boat);
    });
    run(1.0);
    const AdventureState &a = clients[0].adventure(), &b = clients[1].adventure();
    check(a.gold == 500 && b.gold == 500 && std::ranges::count(b.items, itemType("rum-keg"), &ItemState::type) == 1, "goods and gold reach both");
    controls.order = orderFor(Order::TakeJob, jobNumber(marketPeriod(a.time), 0));
    run(0.6);
    check(a.deliveries.empty(), "jobs are not taken from out at sea");
    for (const Offer& o : offersAt(*clients[0].world(), home, a.time, a.taken)) {
        server.modifyAdventure([&](Adventure& adventure, const std::vector<BoatState>&, SimulationWorld& sim) {
            const auto town = sim.colliders->layout(home);
            const auto m = std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
            PlayerState there;
            there.position = m->position + glm::vec3(std::sin(m->yaw), 0.0f, std::cos(m->yaw));
            PlayerInput in;
            in.buttons = buttons::Order;
            in.target = orderFor(Order::TakeJob, jobNumber(marketPeriod(sim.sea->time()), o.index));
            there.carrying = 1; // set it down beside them
            adventure.act(77, there, in, {}, sim);
        });
        break;
    }
    run(0.8);
    check(a.deliveries.size() == 1 && b.deliveries.size() == 1 && a.deliveries[0].id == b.deliveries[0].id && a.deliveries[0].due == b.deliveries[0].due && a.taken == b.taken, "both know the same job");
}

// What the villages think of the crew: how it is earned, and what it is worth
void reputation() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const WorldGenerator& world = *t.sim.world;
    const Island home = *world.islandInCell(0, 0);
    const std::vector<Island> villages = villagesAround(world, home.square);
    for (const Island& v : villages) {
        const auto thinks = [&](Regard r) { return std::vector<Standing>{{static_cast<int16_t>(v.cellX), static_cast<int16_t>(v.cellZ), regardInfo(r).points}}; };
        const auto stranger = thinks(Regard::Stranger), family = thinks(Regard::Family);
        for (size_t i = 0; i < itemTypes().size(); ++i) {
            const auto type = static_cast<uint8_t>(i);
            Quote last = quote(world, v, type, 0.0, {});
            check(last.buy == quote(world, v, type, 0.0, {}, stranger).buy && last.sell == quote(world, v, type, 0.0, {}, stranger).sell, "strangers pay what everybody pays");
            for (int r = 1; r < static_cast<int>(Regard::Count); ++r) {
                const Quote q = quote(world, v, type, 0.0, {}, thinks(static_cast<Regard>(r)));
                check(q.buy <= last.buy && q.sell >= last.sell && (q.buy == 0 || q.sell < q.buy), "better friends, better prices, and still nothing earned by carrying it round the square");
                last = q;
            }
            // However many they buy first: what goes back never brings more than it cost
            if (last.buy == 0) continue;
            std::vector<Glut> glut{{static_cast<int16_t>(v.cellX), static_cast<int16_t>(v.cellZ), type, 0}};
            int spent = 0, back = 0;
            for (; glut[0].count < 20; ++glut[0].count) spent += quote(world, v, type, 0.0, glut, family).buy;
            for (; glut[0].count > 0; --glut[0].count) back += quote(world, v, type, 0.0, glut, family).sell;
            check(back < spent, "nor by the shipload");
        }
        const auto friends = thinks(Regard::Friend);
        for (int period = 0; period < 5; ++period) {
            const double time = period * kMarketSeconds + 1.0;
            const auto anybody = offersAt(world, v, time, {}), special = offersAt(world, v, time, {}, friends);
            check(std::ranges::none_of(anybody, [](const Offer& o) { return itemTypes()[o.type].special; }), "special things are not for strangers");
            const bool more = villages.size() > 1 && special.size() == anybody.size() + 1 && itemTypes()[special.back().type].special;
            check(more && std::ranges::equal(anybody, std::span(special).first(anybody.size()), {}, &Offer::key, &Offer::key), "friends have one job more, and the others stay as they are");
            if (more) check(offersAt(world, v, time, std::array{special.back().key}, friends).size() == anybody.size(), "which is gone once it is taken");
        }
    }

    // --- One crew: goods, wishes and parcels
    const auto town = t.sim.colliders->layout(home);
    const Townsperson merchant = *std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
    t.sim.prefetch(merchant.position, true);
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    PlayerState p;
    p.position = merchant.position + 1.6f * glm::vec3(std::sin(merchant.yaw), 0.0f, std::cos(merchant.yaw));
    p.grounded = true;
    p.yaw = merchant.yaw + glm::pi<float>();
    p.pitch = -0.15f;
    a.fitOut(boats);
    auto bring = [&](uint8_t type, uint16_t worth = 0) { // hand it to the merchant
        a.spawn(type, p.position, 0, worth)->holder = 1;
        p.carrying = static_cast<uint8_t>(type + 1);
        const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim, a.state().deliveries);
        if (!what) return check(false, "the merchant takes it");
        PlayerInput in;
        in.buttons = buttons::Grab;
        in.target = what->target;
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
        check(!p.carrying, "it is handed over");
    };
    const auto points = [&] { const Standing* s = standingWith(a.state().standings, home); return s ? static_cast<int>(s->points) : 0; };
    std::optional<uint8_t> own, foreign;
    for (size_t i = 0; i < itemTypes().size(); ++i)
        if (itemTypes()[i].goods()) (madeHere(world, home, static_cast<uint8_t>(i)) ? own : foreign) = static_cast<uint8_t>(i);
    if (!own || !foreign) return check(false, "there is something to trade");
    bring(*own);
    check(points() == 0, "taking their own goods back to them impresses nobody");
    bring(*foreign);
    check(points() == kPointsSale, "bringing them something from elsewhere does, a little");
    const auto parcel = [&](const char* id, double due, uint8_t condition) {
        AdventureSave s = a.save();
        s.state.deliveries = {{77, itemType(id), static_cast<int16_t>(home.cellX), static_cast<int16_t>(home.cellZ), 100, due, condition}};
        a.restore(s, true);
        a.fitOut(boats);
        const int before = points();
        bring(itemType(id), 77);
        return points() - before;
    };
    const double soon = t.sim.sea->time() + 100.0, past = t.sim.sea->time() - 100.0;
    check(parcel("mail-sack", soon, 100) == kPointsDelivery && regardOf(a.state().standings, home) == Regard::Known, "a delivery makes them known");
    check(std::ranges::any_of(a.state().events, [](const AdventureEvent& e) { return e.kind == EventKind::RegardRose; }), "and they are told");
    check(parcel("mail-sack", past, 100) == kPointsLate && parcel("glass-crate", soon, 50) == kPointsDelivery / 2 && parcel("strongbox", soon, 100) == kPointsSpecial, "late and broken things count for less, special ones for more");
    const uint32_t gold = a.state().gold;
    const uint16_t pays = quote(world, home, *foreign, t.sim.sea->time(), a.state().gluts, a.state().standings).sell;
    bring(*foreign);
    check(regardOf(a.state().standings, home) == Regard::Friend && a.state().gold == gold + pays, "a friend is paid what a friend is told");
    ItemState tuna;
    tuna.type = fishItem(FishKind::Tuna), tuna.worth = packFish(20.0f);
    check(fishOffer(tuna, home, {}, a.state().standings) > fishOffer(tuna, home, {}), "and more for fish, too");
    // Only so many are remembered, and the best friends longest
    for (int i = 0; i < static_cast<int>(kMaxStandings) + 5; ++i) {
        Island far;
        far.cellX = 500 + i;
        a.please(far, 1 + i % 3, 1, t.sim);
    }
    check(a.state().standings.size() == kMaxStandings && points() > 40, "friends are not forgotten for strangers");
    a.newWorld();
    check(a.state().standings.empty(), "in another world nobody knows them");
}

// The village dances: everybody gets there and home again on their own feet, and the crew is thanked once.
void festival() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    std::vector<Island> villages = villagesAround(*t.sim.world, home.square);
    if (villages.size() > 5) villages.resize(5);
    if (const auto big = t.sim.world->nearestGiant(home.square); big && big->village) villages.push_back(*big);
    const DayClock clock = c.clock();
    const auto timeOf = [&](double hours) { return clock.base + (hours - clock.hoursAtBase) * clock.secondsPerHour(); };
    constexpr int32_t kDay = 1;
    int leaps = 0, other = 0, close = 0;
    for (const Island& v : villages) {
        const auto start = std::chrono::steady_clock::now();
        const auto life = t.sim.colliders->life(v, true);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        size_t dancing = 0;
        std::vector<glm::vec3> feet;
        for (size_t i = 0; i < life->people.size(); ++i) {
            const VillagerPose late = life->pose(i, timeOf(24.0 * kDay + 21.5), clock, kDay);
            if (late.doing == Doing::Dance && !late.walking) ++dancing, feet.push_back(late.position);
            VillagerPose before = life->pose(i, timeOf(24.0 * kDay + 12.0), clock, kDay);
            for (double h = 24.0 * kDay + 12.0; h < 24.0 * kDay + 44.0; h += 0.1 / clock.secondsPerHour()) { // from noon until well into the evening after
                const VillagerPose p = life->pose(i, timeOf(h), clock, kDay);
                if (glm::length(p.position - before.position) > 0.45f && leaps++ < 8) std::printf("    %s leaps %.2f m at %.2f h, %s after %s\n", life->people[i].name.c_str(), d(glm::length(p.position - before.position)), std::fmod(h, 24.0), doingInfo(p.doing).saying, doingInfo(before.doing).saying);
                before = p;
                if ((h < 24.0 * kDay + 17.0 || h > 24.0 * kDay + 41.0) && p.position != life->pose(i, timeOf(h), clock).position) ++other;
            }
        }
        for (size_t i = 0; i < feet.size(); ++i)
            for (size_t k = 0; k < i; ++k) close += glm::length(feet[i] - feet[k]) < 0.9f;
        std::printf("  %-10s %2zu of %2zu dance, settled in %.2f s\n", t.sim.world->type(v).id.c_str(), dancing, life->people.size(), took);
        check(dancing * 2 >= std::min<size_t>(life->people.size(), 60), "most of the village comes");
    }
    check(leaps == 0, "nobody leaps about");
    check(other == 0, "any other day is as it always was");
    check(close == 0, "they have room to dance");

    // --- The crew earns one
    Adventure a(7);
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    a.fitOut(boats);
    PlayerState p;
    p.grounded = true;
    std::vector<Adventure::Person> people{{1, &p}};
    const auto at = [&](double hours, glm::vec2 where) {
        t.sim.sea->setTime(timeOf(hours));
        p.position = {where.x, t.sim.world->height(where), where.y};
        a.step(people, boats, t.sim, 1.1f);
    };
    const glm::vec2 square = home.square + glm::vec2(4.0f, 0.0f), away = home.square + 40.0f * home.villageDir;
    at(12.0, square);
    a.please(home, 59, 1, t.sim);
    check(a.state().standings.size() == 1 && a.state().standings[0].festival == kNoFestival, "not for everybody");
    a.please(home, 1, 1, t.sim);
    check(a.state().standings[0].festival == 0 && a.state().events.back().kind == EventKind::FestivalCalled, "for dear friends there is a festival the same evening");
    at(16.0, square);
    check(!t.sim.celebrating(home, t.sim.sea->time()) && a.state().gold == 0, "but not before work is done");
    at(19.0, away);
    check(t.sim.celebrating(home, t.sim.sea->time()) && a.state().gold == 0, "it begins without the crew");
    const auto life = t.sim.colliders->life(home, true);
    size_t dancer = 0;
    while (dancer + 1 < life->people.size() && t.sim.pose(home, *life, dancer, timeOf(21.0)).doing != Doing::Dance) ++dancer;
    check(!gossip(t.sim, home, *life, dancer, 1, timeOf(21.0), {}, {}, a.state().standings).text.empty(), "people talk while they dance");
    at(20.0, square);
    const uint32_t present = a.state().gold;
    check(present == festivalPresent(Regard::Dear) && a.state().events.back().kind == EventKind::FestivalPresent, "whoever comes is given a present");
    at(21.0, square);
    check(a.state().gold == present, "once");
    a.please(home, kFestivalEvery, 1, t.sim);
    check(a.state().standings[0].festival == 0, "no second one while the first is on");
    at(23.5, square);
    check(!t.sim.celebrating(home, t.sim.sea->time()), "then it is over");
    a.please(home, kFestivalEvery, 1, t.sim);
    check(a.state().standings[0].festival == 2 && !a.state().standings[0].thanked, "the next one gives everybody a night's sleep first");
    const AdventureSave saved = a.save();
    Adventure b(1);
    b.restore(saved, true);
    b.fitOut(boats);
    t.sim.festivals.clear();
    b.step(people, boats, t.sim, 1.1f);
    check(b.state().standings.size() == 1 && t.sim.festivalAt(home) && t.sim.festivalAt(home)->day == 2, "and it is still going to happen after a restart");
}

// Over the network: both see the same people dance.
void sharedFestival() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.hoursAtBase = 20.5;
    c.clockPaused = true;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    auto last = std::chrono::steady_clock::now();
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count(); // sleeping takes longer on some systems
            for (auto& cl : clients) cl.update(dt, {});
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) { a.please(home, 75, 1, sim); });
    run(1.0);
    std::array<int, 2> dancing{};
    for (size_t k = 0; k < 2; ++k) {
        const SimulationWorld& sim = *clients[k].simulation();
        check(regardOf(clients[k].adventure().standings, home) == Regard::Dear && sim.celebrating(home, clients[k].viewTime()), "both know of the festival");
        const auto life = clients[k].colliders()->life(home, true);
        for (size_t i = 0; i < life->people.size(); ++i) dancing[k] += sim.pose(home, *life, i, clients[k].viewTime()).doing == Doing::Dance;
    }
    check(dancing[0] > 3 && dancing[0] == dancing[1], "and see the same people dance (" + std::to_string(dancing[0]) + ")");
}

// People move without a jerk, and stand on their feet.
void characters() {
    const auto finite = [](const Actor& a) {
        return std::ranges::all_of(a.bones().bones, [](const Bone& b) { return std::isfinite(glm::dot(b.position, b.position) + glm::dot(b.rotation, b.rotation)); });
    };
    // A planted foot stays where it is, at any speed and in any direction
    for (const auto& [speed, sideways] : {std::pair(0.8f, 0.0f), std::pair(1.4f, 0.0f), std::pair(3.2f, 0.0f), std::pair(5.6f, 0.0f), std::pair(2.0f, 1.0f), std::pair(2.0f, 3.1f)}) {
        Actor actor;
        Act act;
        act.velocity = speed * glm::vec3(std::sin(sideways), 0.0f, std::cos(sideways));
        std::array<glm::vec3, 2> last{};
        float slid = 0.0f, stretch = 0.0f, lowest = 1.0f;
        int planted = 0, frames = 0;
        for (int i = 0; i < 600; ++i) {
            act.position += act.velocity / 60.0f;
            actor.update(act, 1.0f / 60.0f);
            for (const BodySide side : kBothSides) {
                // of the sole, whichever end of it is lower
                const glm::vec3 ankle = bindOf(sided(Joint::FootL, side)), ball = bindOf(sided(Joint::ToesL, side));
                const glm::vec3 a = actor.world(actor.bones().on(sided(Joint::FootL, side), {ankle.x, 0.0f, ankle.z})), b = actor.world(actor.bones().on(sided(Joint::ToesL, side), {ball.x, 0.0f, ball.z}));
                lowest = std::min(lowest, std::min(a.y, b.y));
                const glm::vec3 now = b;
                glm::vec3& before = last[static_cast<size_t>(side)];
                if (i > 120 && b.y < 0.006f && before.y < 0.006f) slid += glm::length(glm::vec2(now.x - before.x, now.z - before.z)), ++planted;
                before = now;
            }
            if (i > 120) ++frames, stretch = std::max(stretch, actor.bones().stretch);
            if (!finite(actor)) return check(false, "every bone is somewhere");
        }
        const float share = static_cast<float>(planted) / static_cast<float>(2 * frames), slide = planted ? slid / static_cast<float>(planted) * 60.0f : 0.0f;
        std::printf("  at %.1f m/s, %.0f degrees: a foot is down %.0f %% of the time and slides at %.2f m/s, falls %.3f m short of its place, %.3f m into the ground\n", d(speed), d(glm::degrees(sideways)), 100.0 * d(share), d(slide), d(stretch), d(-lowest));
        check(share > 0.08f && slide < 0.12f * speed, "feet do not slide");
        check(lowest > -0.03f, "nor sink in");
    }
    // Everything one after the other: no joint may jump
    float worst = 0.0f;
    std::string at;
    Actor actor;
    Act act;
    std::array<glm::vec3, kJointCount> last{};
    bool first = true, whole = true;
    auto play = [&](float seconds, const std::string& what) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0f); ++i) {
            actor.update(act, 1.0f / 60.0f);
            whole &= finite(actor);
            for (size_t j = 0; j < kJointCount; ++j) {
                const glm::vec3 p = actor.bones().bones[j].position;
                if (const float step = glm::length(p - last[j]); !first && step > worst) worst = step, at = what + ", " + skeleton()[j].name + " after " + std::to_string(i) + " frames";
                last[j] = p;
            }
            first = false;
        }
    };
    for (const Stance stance : {Stance::Foot, Stance::Air, Stance::Swim, Stance::Climb, Stance::Sit, Stance::Dangle, Stance::Lie, Stance::Foot}) {
        act.stance = stance;
        for (const float speed : {0.0f, 1.5f, 5.0f, 0.0f}) act.velocity = {0.0f, 0.0f, speed}, play(1.2f, "stance " + std::to_string(static_cast<int>(stance)) + " at " + std::to_string(speed));
    }
    for (int m = 0; m < static_cast<int>(Motion::Count); ++m) {
        act.hands = static_cast<Motion>(m);
        if (m >= static_cast<int>(Motion::Stand) && m <= static_cast<int>(Motion::Lie)) continue; // of the whole body: by their stance
        play(1.5f, clip(act.hands).name);
        check(m == 0 || (clip(act.hands).length > 0.0f && !clip(act.hands).keys.empty()), "every motion has its key poses");
    }
    std::printf("  the fastest a joint moved: %.1f m/s, %s\n", d(worst * 60.0f), at.c_str());
    check(whole && worst * 60.0f < 22.0f, "motions run into each other");
}

// What people look like: every choice shows, and nothing broken comes in from outside.
void looks() {
    bool same = true, text = true, valid = true;
    for (uint32_t i = 0; i < 400; ++i) {
        const Appearance a = Appearance::random(i);
        const auto bytes = packed(a);
        same &= unpacked(bytes) == a;
        text &= fromText(toText(a)) == a;
        std::array<uint8_t, kLookBytes> noise{};
        for (size_t k = 0; k < noise.size(); ++k) noise[k] = static_cast<uint8_t>(hashCombine(i, static_cast<uint32_t>(k)));
        const Appearance b = unpacked(noise);
        for (size_t f = 0; f < kFeatureCount; ++f) valid &= b.chosen[f] < featureInfo(static_cast<Feature>(f)).count();
    }
    check(same && text, "a look comes back the same from the wire and from a file");
    check(valid, "whatever arrives is something one can choose");
    check(!fromText("") && !fromText("xyz") && !fromText(std::string(2 * kLookBytes, 'g')) && unpacked({}).chosen[0] == 0, "rubbish is no look");
    size_t choices = 0;
    for (size_t f = 0; f < kFeatureCount; ++f)
        for (size_t c = 0; c < featureInfo(static_cast<Feature>(f)).count(); ++c, ++choices) {
            Appearance a = Appearance::ordinary();
            a[Feature::Hat] = a[Feature::Neck] = a[Feature::Beard] = 1; // so that their colours show
            Appearance b = a;
            b.chosen[f] = static_cast<uint8_t>(c);
            if (a == b) continue;
            const Dressed x(a), y(b);
            check(x.parts != y.parts || x.paints != y.paints || x.height != y.height || std::memcmp(&x.build, &y.build, sizeof(Build)) != 0, std::string("one can see ") + featureInfo(static_cast<Feature>(f)).name + " " + std::to_string(c));
        }
    size_t triangles = 0;
    bool sound = true;
    for (size_t p = 0; p < characterParts().size(); ++p) {
        const CharacterMesh mesh = buildPart(p, kCharacterLods - 1);
        triangles += mesh.indices.size() / 3;
        sound &= !mesh.indices.empty() && std::ranges::all_of(mesh.indices, [&](uint32_t i) { return i < mesh.vertices.size(); });
    }
    std::printf("  %zu choices, %zu parts, %zu triangles from afar\n", choices, characterParts().size(), triangles);
    check(sound, "every part has a mesh");
    for (int o = 0; o < static_cast<int>(Outfit::Count); ++o)
        for (uint32_t s = 0; s < 40; ++s) {
            const Appearance a = dress(static_cast<Outfit>(o), s);
            for (size_t f = 0; f < kFeatureCount; ++f) valid &= a.chosen[f] < featureInfo(static_cast<Feature>(f)).count();
        }
    check(valid, "villagers wear what there is");
}

// Everybody arrives with their own look, and a barber changes it. Nobody else does.
void barber() {
    SessionConfig c;
    c.world.homeVillage = true;
    {
        JobSystem jobs{3};
        SimulationWorld sim(c, jobs);
        int towns = 0, with = 0;
        for (const Island& v : villagesAround(*sim.world, sim.world->islandInCell(0, 0)->square)) {
            const auto town = sim.colliders->layout(v);
            ++towns, with += std::ranges::any_of(town->people, [](const Townsperson& t) { return t.role == TownRole::Barber; });
        }
        std::printf("  %d of %d villages have a barber\n", with, towns);
        check(towns > 3 && with * 10 >= towns * 9, "nearly every village has a barber");
    }
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.1f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    const Appearance mine = Appearance::random(11), other = Appearance::random(12), wish = Appearance::random(13);
    clients[0].setLook(mine), clients[1].setLook(other);
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {.latency = 0.02f, .jitter = 0.0f, .loss = 0.1f});
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            for (auto& cl : clients) cl.update(0.01f, {});
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing() || clients[1].others().empty()) return check(false, "both get in");
    check(clients[1].others()[0].look == mine && clients[0].others()[0].look == other && clients[0].look() == mine, "they see each other as they chose to look");
    clients[0].setLook(wish);
    run(2.6);
    check(clients[0].look() == mine && clients[1].others()[0].look == mine, "on deck nobody cuts their hair");
    const auto town = clients[0].colliders()->layout(*clients[0].world()->islandInCell(0, 0));
    const auto barber = std::ranges::find(town->people, TownRole::Barber, &Townsperson::role);
    if (barber == town->people.end()) return check(false, "there is a barber at home");
    const glm::vec3 there = barber->position - 1.2f * glm::vec3(std::sin(barber->yaw), 0.0f, std::cos(barber->yaw)) + glm::vec3(0.0f, 0.1f, 0.0f);
    server.movePlayer(clients[0].id(), clients[0].boats().front().toLocal(there));
    run(1.5);
    check(clients[0].look() == mine, "what was asked for elsewhere is forgotten");
    check(nearTownsperson(clients[0].predicted(), TownRole::Barber, clients[0].boats(), *clients[0].simulation()), "one can walk up to the barber");
    clients[0].setLook(wish);
    run(1.0);
    check(clients[0].look() == wish && clients[1].others()[0].look == wish, "at the barber's they come out changed, for everybody");
}

// Sitting, sleeping, bathing: every piece of furniture that is good for something can be got at,
// aboard and in the villages, for one at a time, and one gets up again on one's own feet.
bool freeSpot(glm::vec3 at, std::span<const Solid> solids, float land = -100.0f) { // could somebody stand there?
    Body b{at + glm::vec3(0.0f, 0.02f, 0.0f), {}};
    const float floor = std::max(resolveSolids(solids, {}, b), land);
    return glm::length(glm::vec2(b.position.x - at.x, b.position.z - at.z)) < 0.03f && std::abs(floor - at.y) < 0.12f;
}
std::optional<PlayerState> reachUse(size_t use, uint16_t boat, glm::vec3 origin, float yaw, glm::vec3 size, float floor, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Solid> solids) {
    const FurnitureUse& u = uses()[use];
    const auto turned = [&](glm::vec3 v) { return glm::vec3(std::cos(yaw) * v.x + std::sin(yaw) * v.z, v.y, -std::sin(yaw) * v.x + std::cos(yaw) * v.z); };
    const glm::vec3 focus = origin + turned(useFocus(u, size)), place = origin + turned(u.at);
    for (const float r : {1.0f, 0.7f, 1.3f, 1.6f, 1.9f})
        for (int k = 0; k < 24; ++k) {
            const float a = glm::radians(15.0f * static_cast<float>(k));
            const glm::vec3 at{focus.x + r * std::sin(a), floor, focus.z + r * std::cos(a)};
            if (!freeSpot(at, solids, boat ? -100.0f : sim.world->height({at.x, at.z}))) continue;
            PlayerState p;
            p.boat = boat, p.position = at, p.grounded = true;
            if (boat) lookAt(p, boats[0], focus);
            else {
                const glm::vec3 d = focus - at - glm::vec3(0.0f, kEyeHeight, 0.0f);
                p.yaw = std::atan2(d.x, d.z), p.pitch = std::atan2(d.y, glm::length(glm::vec2(d.x, d.z)));
            }
            const auto found = findUse(p, ships, boats, sim, {});
            if (found && found->use == use && (u.round || glm::length(found->position - place) < 0.05f)) return p;
        }
    return std::nullopt;
}
void usingFurniture() {
    std::vector<int> places(uses().size(), 0), reached(uses().size(), 0);
    for (const FurnitureUse& u : uses()) check(u.verb[0] != 0 && glm::length(glm::vec2(u.at.x, u.at.z)) < 1.6f, "every use makes sense");
    { // Everything the galleon is delivered with
        Tank t(openSea(1.0f));
        const auto ships = boatTypes();
        std::vector<BoatState> boats{makeBoat(static_cast<uint16_t>(std::ranges::find(ships, "galleon", &BoatType::id) - ships.begin()), 1, {4000.0f, 0.0f, 4000.0f}, 0.7f)};
        Adventure a(3);
        a.fitOut(boats);
        const auto fittings = a.ships()[0].fittings;
        PlayerState p, q;
        std::vector<Adventure::Person> people{{1, &p}, {2, &q}};
        const PlayerEnvironment env{boats, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}};
        auto step = [&](uint8_t id, PlayerState& who, uint16_t pressed, uint16_t target, float walk = 0.0f) {
            PlayerInput in;
            in.yaw = who.yaw, in.pitch = who.pitch, in.buttons = pressed, in.target = target, in.moveY = walk, in.frame = who.boat;
            stepPlayer(who, in, env, kPlayerStep);
            a.act(id, who, in, boats, t.sim);
        };
        int stuck = 0, wrong = 0, shared = 0, robbed = 0;
        for (const Fitting& f : fittings) {
            const auto kind = kPieces[static_cast<size_t>(f.spec().piece)].kind;
            const int variant = kPieces[static_cast<size_t>(f.spec().piece)].variant;
            for (size_t i = 0; i < uses().size(); ++i) {
                const FurnitureUse& u = uses()[i];
                if (u.kind != kind || (u.variant >= 0 && u.variant != variant)) continue;
                ++places[i];
                const auto from = reachUse(i, 1, f.position, f.yaw, furnitureExtent(kind, 0), f.position.y, a.ships(), boats, t.sim, boats[0].solids());
                if (!from) {
                    std::printf("  out of reach aboard: %s (%s) at %.1f %.1f %.1f\n", f.spec().id.c_str(), u.verb, d(f.position.x), d(f.position.y), d(f.position.z));
                    continue;
                }
                ++reached[i];
                p = q = *from;
                step(1, p, 0, 0), step(2, q, 0, 0);
                const glm::vec3 stood = p.position;
                const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
                if (!what || what->kind != Interaction::Kind::Use) { std::printf("  %s: offered %d instead of %s\n", f.spec().id.c_str(), what ? static_cast<int>(what->kind) : -1, u.verb), ++wrong; continue; }
                step(1, p, buttons::Grab, what->target);
                if (p.use != i + 1) { std::printf("  %s: got %d instead of %zu\n", f.spec().id.c_str(), p.use, i + 1), ++wrong; continue; }
                step(2, q, buttons::Grab, what->target);
                if (q.use && glm::length(q.position - p.position) < 0.4f) ++shared;
                PlayerState thief = *from;
                thief.tool = Tool::Hammer;
                if (const auto tempting = findInteraction(3, thief, a.state().items, a.ships(), boats, t.sim); tempting && tempting->target == f.id) {
                    PlayerInput in;
                    in.yaw = thief.yaw, in.pitch = thief.pitch, in.tool = static_cast<uint8_t>(Tool::Hammer), in.buttons = buttons::Grab, in.target = f.id;
                    a.act(3, thief, in, boats, t.sim);
                    robbed += thief.carrying != 0;
                }
                for (int k = 0; k < 30; ++k) step(1, p, 0, 0);
                wrong += p.use != i + 1;
                for (int k = 0; k < 2; ++k) step(1, p, 0, 0, restful(u) ? 1.0f : 0.0f); // the keys do not push them off a chair
                wrong += p.use != i + 1;
                if (restful(u)) step(1, p, buttons::Jump, 0);
                else step(1, p, 0, 0, 1.0f);
                stuck += p.use != 0 || glm::length(p.position - stood) > 0.15f || !freeSpot({p.position.x, stood.y, p.position.z}, boats[0].solids());
                if (q.use) step(2, q, buttons::Use, 0);
                a.leave(1), a.leave(2), a.leave(3);
            }
        }
        std::printf("  %d wrong, %d two in one place, %d taken from under them, %d stuck\n", wrong, shared, robbed, stuck);
        check(wrong == 0, "what is offered is what they do, until they get up");
        check(shared == 0, "one place, one person");
        check(robbed == 0, "nobody takes the bed away from under them");
        check(stuck == 0, "they get up where they stood");
        // A ship going down turns everybody out
        const auto bath = std::ranges::find_if(fittings, [](const Fitting& f) { return f.spec().id == "bathtub"; });
        const auto tub = static_cast<size_t>(std::ranges::find(uses(), std::optional(Furniture::Bathtub), &FurnitureUse::kind) - uses().begin());
        if (const auto from = reachUse(tub, 1, bath->position, bath->yaw, furnitureExtent(Furniture::Bathtub, 0), bath->position.y, a.ships(), boats, t.sim, boats[0].solids())) {
            p = *from;
            step(1, p, buttons::Grab, static_cast<uint16_t>(kUsable | tub));
            check(p.use == tub + 1, "into the bath");
            boats[0].water = 1.2f, boats[0].position.y -= 12.0f;
            step(1, p, 0, 0);
            check(p.use == 0 && p.mode == PlayerMode::Swim, "a sinking ship floats them out of it");
        } else check(false, "the bath can be got into");
        PlayerState mad;
        mad.use = 255;
        step(1, mad, 0, 0);
        check(mad.use == 0, "nonsense is not used");
    }
    { // In the villages
        SessionConfig c;
        c.world.homeVillage = true;
        JobSystem jobs{4};
        SimulationWorld sim(c, jobs);
        std::vector<Solid> solids;
        int all = 0, good = 0, villages = 0;
        for (const Island& v : villagesAround(*sim.world, sim.world->islandInCell(0, 0)->square)) {
            if (++villages > 5) break;
            const auto town = sim.colliders->layout(v);
            for (const PlacedProp& prop : town->props) {
                const glm::vec3 at{prop.instance.positionScale};
                if (prop.kind != PropKind::TownBench && !houseType(prop.kind)) continue;
                sim.prefetch(at, true);
                const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
                const auto attempt = [&](size_t i, glm::vec3 origin, float facing, glm::vec3 size) {
                    solids.clear();
                    sim.colliders->gather({origin.x, origin.z}, 4.0f, solids);
                    ++places[i], ++all;
                    if (!reachUse(i, 0, origin, facing, size, origin.y, {}, {}, sim, solids)) return;
                    ++reached[i], ++good;
                };
                const HouseType* house = houseType(prop.kind);
                for (size_t i = 0; i < uses().size(); ++i) {
                    const FurnitureUse& u = uses()[i];
                    if (!u.kind && u.prop == prop.kind) attempt(i, at, yaw, {0.80f, 0.90f, 0.25f});
                    if (!u.kind || !house) continue;
                    for (const Furnishing& f : house->furniture)
                        if (f.kind == *u.kind && (u.variant < 0 || u.variant == f.variant)) attempt(i, at + glm::vec3(std::cos(yaw) * f.at.x + std::sin(yaw) * f.at.z, f.at.y, -std::sin(yaw) * f.at.x + std::cos(yaw) * f.at.z), yaw + f.yaw, furnitureExtent(f.kind, f.variant));
                }
            }
        }
        std::printf("  %d of %d places in %d villages can be used right now\n", good, all, villages - 1);
        check(all > 100 && good * 100 > all * 80, "most furniture in the villages is good for something");
    }
    for (size_t i = 0; i < uses().size(); ++i) {
        std::printf("  %-40s %3d of %3d\n", uses()[i].verb, reached[i], places[i]);
        check(places[i] == 0 || reached[i] > 0, uses()[i].verb);
    }
}

// Over the network: everybody sees who sits where, and two do not get the same chair.
void sharedUse() {
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    std::array<PlayerControls, 2> controls;
    auto last = std::chrono::steady_clock::now();
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count(); // sleeping takes longer on some systems
            for (size_t k = 0; k < 2; ++k) clients[k].update(dt, controls[k]), controls[k].use = false, controls[k].look = {};
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const glm::vec3 deck = clients[0].boats().front().spec().spawns[0];
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld&) { a.fit(boats.front().id, pieceType("armchair"), deck, 0.0f); });
    for (size_t k = 0; k < 2; ++k) server.movePlayer(clients[k].id(), deck + glm::vec3(k ? 0.45f : -0.45f, 0.0f, 0.95f));
    run(0.8);
    const auto u = std::ranges::find(uses(), std::optional(Furniture::ArmChair), &FurnitureUse::kind);
    const auto index = static_cast<uint8_t>(u - uses().begin() + 1);
    auto aim = [&](size_t k) {
        PlayerState p = clients[k].predicted();
        lookAt(p, clients[k].boats().front(), deck + useFocus(*u, furnitureExtent(Furniture::ArmChair, 0)));
        controls[k].look = {std::remainder(p.yaw - clients[k].lookYaw(), glm::two_pi<float>()), p.pitch - clients[k].lookPitch()};
    };
    aim(0), aim(1);
    run(0.2);
    check(clients[0].interaction() && clients[0].interaction()->kind == Interaction::Kind::Use && clients[1].interaction() && clients[1].interaction()->kind == Interaction::Kind::Use, "both are offered the chair");
    aim(0);
    controls[0].move = {0.0f, 0.3f}; // still on their way
    controls[0].use = true;
    run(0.6);
    const PlayerState sitting = clients[0].predicted();
    check(sitting.use == index && glm::length(sitting.position - deck - u->at) < 0.05f, "one sits down, and stays with the key still held");
    controls[0].move = {};
    check(!clients[1].others().empty() && clients[1].others()[0].state.use == index && glm::length(clients[1].others()[0].state.position - deck - u->at) < 0.06f, "the other sees them in it");
    aim(1);
    run(0.1);
    check(!clients[1].interaction() || clients[1].interaction()->kind != Interaction::Kind::Use, "it is taken");
    controls[0].use = true;
    run(0.6);
    check(clients[0].predicted().use == 0 && clients[0].predicted().position.z > deck.z + 0.7f, "up again");
    aim(1);
    controls[1].use = true;
    run(0.6);
    check(clients[1].predicted().use == index && clients[0].others()[0].state.use == index, "now it is the other's turn");
}

// Cannons: whether they fit where they stand, how they are served, where the shot goes and what it does
void gunnery() {
    const uint16_t armed = shipType("war-galleon");
    for (const BoatType& type : boatTypes()) check(type.guns.size() <= kMaxGuns, type.id + ": her guns fit into a snapshot");
    const BoatType& type = boatTypes()[armed];
    check(type.guns.size() == 10 && std::ranges::count(type.stations, StationKind::Cannon, &StationSpec::kind) == 10, "ten guns, each with a place to serve it");

    Tank tank(openSea(0.0f));
    tank.boat.type = armed;
    tank.run(3.0f);
    Walker walker(tank);
    int served = 0, clear = 0, inPort = 0;
    for (size_t i = 0; i < type.stations.size(); ++i) {
        const StationSpec& s = type.stations[i];
        if (s.kind != StationKind::Cannon) continue;
        // Somebody can stand there, reach it, and get to it from amidships
        Body body{s.stand, glm::vec3(0.0f)};
        resolveSolids(type.solids, {}, body);
        clear += glm::length(glm::vec2(body.position.x - s.stand.x, body.position.z - s.stand.z)) < 0.01f;
        walker.p = {};
        walker.p.boat = tank.boat.id;
        walker.p.position = s.stand;
        walker.step(0.0f, 0.0f, s.facing);
        walker.step(0.0f, 0.0f, s.facing, buttons::Use);
        served += walker.p.station == static_cast<int>(i);
        // The barrel looks out through the port, however it is trained
        const GunSpec& gun = type.guns[s.index];
        bool through = true;
        for (const float t : {-gun.maxTraverse, gun.maxTraverse})
            for (const float e : {gun.lowest, gun.highest}) {
                const float out = type.hull.halfWidth(gun.trunnion.z, gun.trunnion.y) - std::abs(gun.trunnion.x);
                through &= std::abs(out * std::tan(t)) + 0.09f < 0.29f && std::abs(out * std::tan(e)) + 0.09f < 0.29f && out < kBarrelLength;
            }
        inPort += through;
    }
    std::printf("  %d free to stand at, %d taken, %d through the port\n", clear, served, inPort);
    check(clear == 10 && served == 10 && inPort == 10, "every gun can be served and points out of its port");

    // Port, middle of the waist
    size_t place = 0;
    while (type.stations[place].kind != StationKind::Cannon) ++place;
    const StationSpec& station = type.stations[place];
    GunState& gun = tank.boat.guns[station.index];
    GunWork work;
    PlayerState p;
    p.boat = tank.boat.id, p.station = static_cast<int8_t>(place);
    PlayerInput hold, rest;
    hold.buttons = buttons::Act;
    auto serve = [&](const PlayerInput& in) { return workGun(work, p, in, &tank.boat, kPlayerStep); };
    check(gun.load == 1.0f && serve(hold).has_value() && gun.load == 0.0f, "she comes with her guns loaded: a click fires");
    float seconds = 0.0f;
    bool early = false;
    for (; gun.load < 1.0f && seconds < 30.0f; seconds += kPlayerStep) early |= serve(hold).has_value();
    for (int i = 0; i < 60; ++i) early |= serve(hold).has_value();
    std::printf("  loaded in %.1f s\n", d(seconds));
    check(!early && std::abs(seconds - kLoadSeconds) < 0.2f, "loading takes a while, and does not fire it by itself");
    serve(rest);
    gun.load = 0.5f;
    serve(rest);
    check(gun.load == 0.5f, "half loaded stays half loaded");
    gun.load = 1.0f;
    for (int i = 0; i < 600; ++i) operateStation(tank.boat, station, {1.0f, 1.0f}, kPlayerStep);
    const GunSpec& spec = type.guns[station.index];
    check(std::abs(gun.traverse - spec.maxTraverse) < 1e-4f && std::abs(gun.elevation - spec.highest) < 1e-4f && gunAim(tank.boat, station.index).direction.z > 0.1f, "to port, right is forwards; it stops at the edge of the port");
    const float far = gunRange(tank.boat, station.index);
    for (int i = 0; i < 600; ++i) operateStation(tank.boat, station, {-1.0f, -1.0f}, kPlayerStep);
    const float near = gunRange(tank.boat, station.index);
    std::printf("  carries %.0f to %.0f m\n", d(near), d(far));
    check(near < 50.0f && far > 150.0f, "raising the muzzle carries further");

    // Into the water, as far as promised; and into a ship
    auto shoot = [&](std::vector<BoatState>& boats) {
        Shots shots;
        auto shot = *serve(hold);
        serve(rest);
        shot.fired = tank.time;
        const float promised = gunRange(tank.boat, station.index);
        shots.fire(shot);
        std::vector<Strike> ended;
        double t = tank.time;
        for (int i = 0; i < 900 && ended.empty(); ++i) t += kServerStep, tank.sim.sea->setTime(t), ended = shots.step(t, boats, tank.sim);
        gun.load = 1.0f;
        return std::pair(ended.empty() ? Strike{} : ended.front(), promised);
    };
    gun.traverse = 0.0f, gun.elevation = 0.10f;
    std::vector<BoatState> alone{tank.boat};
    const auto [splash, promised] = shoot(alone);
    const float flew = glm::length(glm::vec2(splash.shot.at(splash.shot.flight).x - splash.shot.from.x, splash.shot.at(splash.shot.flight).z - splash.shot.from.z));
    std::printf("  flew %.1f m, the gauge said %.1f m\n", d(flew), d(promised));
    check(splash.shot.end == ShotEnd::Water && std::abs(flew - promised) < 4.0f, "it falls into the sea where the gauge says, and leaves its own ship alone");
    gun.elevation = -0.02f;
    const GunAim aim = gunAim(tank.boat, station.index);
    std::vector<BoatState> two{tank.boat, makeBoat(0, 2, tank.boat.position + glm::vec3(aim.direction.x, 0.0f, aim.direction.z) * 35.0f + glm::vec3(0.0f, 0.0f, -2.5f), 0.0f)};
    two[1].position.y = 0.0f;
    const auto [hit, unused] = shoot(two);
    (void)unused;
    check(hit.shot.end == ShotEnd::Ship && hit.shot.struck == 2 && hit.boat == &two[1] && hit.velocity.x > 30.0f && hit.local.x < 0.0f, "a ship in the way is hit, on the side it came from");
    check(hit.boat && holeFrom(hit) > 0, "and holed");
    BoatState iron = makeBoat(shipType("barge"), 3, two[1].position, 0.0f);
    Strike low = hit, high = hit;
    low.boat = high.boat = &two[1], low.local.y = 0.0f, high.local.y = 1.6f;
    const int oakLow = holeFrom(low), oakHigh = holeFrom(high);
    low.boat = high.boat = &iron;
    check(oakLow == 2 && oakHigh == 1 && holeFrom(low) == 1 && holeFrom(high) == 0, "worse near the waterline, and iron takes more than oak");
    gun.elevation = 0.12f;
    const auto [over, unused2] = shoot(two);
    (void)unused2;
    check(over.shot.end == ShotEnd::Water, "aimed too high, it flies over her");
    Shots many;
    for (size_t i = 0; i < kMaxShots + 20; ++i) many.fire({.fired = tank.time});
    check(many.list().size() == kMaxShots, "there is an end to how many are kept");
}

// A real server: somebody mans a gun, fires at the ship alongside, and both see and hear about it
void sharedGuns() {
    SessionConfig c = openSea(0.2f);
    c.ship = shipType("war-galleon");
    c.fleet = true;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls gunner;
    std::set<uint16_t> seen;
    bool struck = false, flash = false;
    ShotView view;
    auto last = std::chrono::steady_clock::now();
    const auto passed = [&] { // since it was last asked: a sleep takes longer than it says, on Windows above all
        const auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<float>(now - std::exchange(last, now)).count();
    };
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const float dt = passed();
            clients[0].update(dt, gunner), clients[1].update(dt, {});
            gunner.use = false, gunner.look = {};
            for (const Shot& s : clients[1].shots()) seen.insert(s.id);
            view.update(clients[1].shots(), clients[1].boats(), clients[1].viewTime(), {1.0f, 0.0f}, clients[1].sea());
            flash |= !view.instances(PropKind::GunFlash).empty();
            for (const AdventureEvent& e : clients[1].adventure().events) struck |= e.kind == EventKind::Struck && e.player == clients[0].id();
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const BoatType& type = boatTypes()[c.ship];
    size_t place = 0;
    while (type.stations[place].kind != StationKind::Cannon) ++place;
    const uint32_t gun = type.stations[place].index;
    uint16_t target = 0;
    server.modifyBoats([&](std::vector<BoatState>& boats) { // the next one lies close by on the port side
        BoatState& other = *std::ranges::find_if(boats, [&](const BoatState& b) { return b.type == shipType("galleon"); });
        other.rotation = boats[0].rotation;
        other.position = boats[0].position + boats[0].rotation * glm::vec3(30.0f, 0.0f, 0.0f);
        other.holding = false, other.cable = 0.0f, other.velocity = other.spin = glm::vec3(0.0f);
        target = other.id;
    });
    server.movePlayer(clients[0].id(), type.stations[place].stand);
    run(0.6);
    gunner.use = true;
    run(0.6);
    check(clients[0].predicted().station == static_cast<int>(place), "at the gun");
    gunner.act = true;
    run(3.0);
    const auto after = [&](size_t k) { return *findBoat(clients[k].boats(), target); };
    std::printf("  %zu shots seen, %d holes, gun loaded to %.2f\n", seen.size(), openLeaks(after(1)), d(clients[1].boats()[0].guns[gun].load));
    check(seen.size() == 1 && flash, "the other sees it fire, once");
    check(openLeaks(after(0)) == 1 && after(0).leaks == after(1).leaks && struck, "the ship alongside is holed, and all hear of it");
    const float half = clients[1].boats()[0].guns[gun].load;
    check(half > 0.2f && half < 0.6f, "both see it being loaded again");
    run(6.0);
    check(clients[1].boats()[0].guns[gun].load == 1.0f && seen.size() == 1, "ready, and it waits for the word");
    gunner.act = false;
    run(0.2);
    gunner.act = true;
    run(1.0);
    check(seen.size() == 2, "a click, and it fires again");
}

// --- Hand weapons

struct Armed { // somebody on dry land with everything there is
    explicit Armed(const char* weapon, bool full = true) : arsenal(full ? Arsenal::everything() : Arsenal::first()) {
        in.weapon = weaponType(weapon);
        p.tool = Tool::Weapon;
        p.grounded = true;
    }
    static uint8_t weaponType(std::string_view id) { return static_cast<uint8_t>(std::ranges::find(weapons(), id, &WeaponType::id) - weapons().begin()); }
    // How often it goes off
    int run(float seconds, uint16_t pressed) {
        int off = 0;
        in.buttons = pressed;
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kPlayerStep)); ++i) {
            const uint8_t before = p.salvo;
            stepWeapon(p, in, &arsenal, kPlayerStep);
            if (p.salvo == before) continue;
            ++off;
            if (weapons()[p.weapon].ammo != Ammo::None) --arsenal.ammo[static_cast<size_t>(weapons()[p.weapon].ammo)];
            last = discharge(1, p, arsenal, {}, 0.0);
        }
        return off;
    }
    PlayerState p;
    PlayerInput in;
    Arsenal arsenal;
    std::vector<Shot> last;
};

void handWeapons() {
    // The tables
    std::set<std::string> ids;
    check(weapons().size() <= kMaxWeapons && std::ranges::count(weapons(), WeaponKind::Blade, &WeaponType::kind) >= 3 && std::ranges::count(weapons(), WeaponKind::Firearm, &WeaponType::kind) >= 3 && std::ranges::count(weapons(), WeaponKind::Bow, &WeaponType::kind) >= 2, "swords, guns and bows");
    for (uint8_t i = 0; i < weapons().size(); ++i) {
        const WeaponType& w = weapons()[i];
        const auto fit = upgradesFor(i);
        check(ids.insert(w.id).second && !w.name.empty() && !w.words.empty() && w.price > 0, w.id + ": has a name and a price of its own");
        check((w.kind == WeaponKind::Blade) == (w.ammo == Ammo::None) && w.pellets > 0, w.id + ": has something to fire");
        check(fit.size() >= 2 && fit.size() <= kMaxUpgrades, w.id + ": can be improved");
        const WeaponStats plain = w.stats, best = Arsenal::everything().stats(i);
        check(best.push >= plain.push && best.speed >= plain.speed && best.spread <= plain.spread && best.ready <= plain.ready && (best.push > plain.push || best.speed > plain.speed || best.spread < plain.spread || best.ready < plain.ready), w.id + ": upgrades are for the better");
        for (size_t u = 0; u < fit.size(); ++u) check(upgradePrice(i, u) > 0 && upgradePrice(i, u) < 2 * w.price, w.id + ": at a fair price");
        const HoldStyle& hold = holdStyle(w.hold);
        for (const Motion m : {hold.rest, hold.aim, hold.fire, hold.load, hold.swings[0], hold.swings[1], hold.swings[2]})
            if (m != Motion::None) check(clip(m).length > 0.0f, w.id + ": there are motions for it");
    }
    std::set<std::string> better;
    for (const UpgradeType& u : upgrades()) check(better.insert(u.id).second, u.id + ": an id of its own");

    // The chest
    const Arsenal first = Arsenal::first(), all = Arsenal::everything();
    const uint8_t cutlass = Armed::weaponType("cutlass"), pistol = Armed::weaponType("pistol");
    check(first.owns(cutlass) && !first.owns(pistol) && first.next(cutlass, 1) == cutlass && Arsenal{}.next(0, 1) == kNoWeapon, "a new crew has a cutlass");
    uint8_t round = 0;
    for (size_t i = 0; i < weapons().size(); ++i) round = all.next(round, 1);
    check(round == 0 && all.next(0, -1) == weapons().size() - 1, "one after the other, and round again");
    {
        Armed a("musket", false);
        a.run(0.1f, 0);
        check(a.p.weapon == cutlass && a.p.tool == Tool::Weapon, "nobody takes out what the crew does not have");
        a.arsenal = {};
        a.run(0.1f, 0);
        check(a.p.tool == Tool::Hands, "nor anything from an empty chest");
    }
    { // A gun goes off once, and has to be loaded
        Armed a("pistol");
        const float load = a.arsenal.stats(pistol).ready;
        check(a.run(0.1f, buttons::Act) == 0, "it has to be raised first");
        a.run(0.5f + load + 0.3f, 0);
        check(a.p.loaded >> pistol & 1 && a.run(0.5f, buttons::Act) == 1, "a pull, and it goes off");
        check(a.run(0.6f * load, buttons::Act) == 0 && a.p.handling == Handling::Loading, "then it is loaded again");
        check(a.run(3.0f, buttons::Act) == 0 && a.p.handling == Handling::Ready, "and waits for another pull");
        a.run(0.1f, 0);
        check(a.run(0.1f, buttons::Act) == 1, "which it gets");
        a.arsenal.ammo[static_cast<size_t>(Ammo::Ball)] = 0;
        check(a.run(5.0f, 0) == 0 && a.p.handling == Handling::Ready && a.run(0.5f, buttons::Act) == 0, "without a ball nothing happens");
        a.in.weapon = Armed::weaponType("musket");
        a.run(0.1f, buttons::Act);
        check(a.p.handling == Handling::Raising && a.p.weapon == a.in.weapon, "another weapon is taken out");
        a.p.station = 0;
        a.run(0.5f, buttons::Act | buttons::Aim);
        check(!a.p.aiming && a.p.handling == Handling::Raising, "not with the hands on the helm");
    }
    { // What flies out of it
        Armed a("blunderbuss");
        a.p.position = {10.0f, 2.0f, 5.0f}, a.p.yaw = 0.7f, a.p.pitch = 0.1f;
        a.run(5.0f, 0);
        check(a.run(0.3f, buttons::Act) == 1 && a.last.size() == weapons()[a.p.weapon].pellets && a.last.size() > 4, "a charge of shot");
        const auto again = discharge(1, a.p, a.arsenal, {}, 0.0);
        const glm::vec3 look{std::sin(0.7f) * std::cos(0.1f), std::sin(0.1f), std::cos(0.7f) * std::cos(0.1f)};
        bool same = true, ahead = true;
        for (size_t i = 0; i < again.size(); ++i) {
            same &= again[i].velocity == a.last[i].velocity && again[i].from == a.last[i].from && again[i].same(a.last[i]);
            ahead &= glm::dot(glm::normalize(again[i].velocity), look) > std::cos(2.0f * a.arsenal.stats(a.p.weapon).spread + 0.05f);
        }
        check(same && ahead, "the same for whoever works it out, and where they look");
        const auto wide = [&](bool aiming) {
            float most = 0.0f;
            for (int k = 1; k < 200; ++k) {
                a.p.salvo = static_cast<uint8_t>(k), a.p.aiming = aiming;
                for (const Shot& s : discharge(1, a.p, a.arsenal, {}, 0.0)) most = std::max(most, std::acos(std::min(glm::dot(glm::normalize(s.velocity), glm::normalize(glm::vec3(0.0f, kEyeHeight, 0.0f) + look * kFocus - s.from)), 1.0f)));
            }
            return most;
        };
        Armed m("musket");
        std::swap(a.p, m.p), a.p.weapon = m.in.weapon, a.p.position = {}, a.p.yaw = 0.7f, a.p.pitch = 0.1f;
        const float hip = wide(false), sights = wide(true);
        std::printf("  a musket: %.1f mrad from the hip, %.1f along the sights\n", 1000.0 * d(hip), 1000.0 * d(sights));
        check(sights < 0.7f * hip, "aiming pays");
    }
    { // A bow: as hard as it is drawn
        Armed a("longbow");
        a.run(1.0f, 0);
        const float draw = a.arsenal.stats(a.p.weapon).ready;
        check(a.run(0.1f * draw, buttons::Act) == 0 && a.run(0.1f, 0) == 0, "hardly drawn it does not go off");
        a.run(0.5f * draw, buttons::Act);
        check(walkingWith(a.p) < 1.0f && a.run(0.1f, 0) == 1, "half drawn it does");
        const float half = glm::length(a.last.at(0).velocity);
        a.run(1.0f, 0);
        check(a.run(3.0f * draw, buttons::Act) == 0 && a.p.ready == 1.0f && a.run(0.1f, 0) == 1, "drawn it waits");
        const float full = glm::length(a.last.at(0).velocity);
        std::printf("  a longbow: %.0f m/s half drawn, %.0f m/s fully\n", d(half), d(full));
        check(full > 1.2f * half && a.last[0].push > 0.0f, "and flies faster");
    }
    { // A blade: one stroke for each press, three different ones, and not while it is held up
        Armed a("cutlass");
        a.run(0.5f, 0);
        const float swing = a.arsenal.stats(cutlass).ready;
        check(a.run(1.02f * swing, buttons::Act) == 1 && a.last.size() == 1 && a.last[0].kind == ShotKind::Cut, "a stroke");
        check(glm::length(a.last[0].velocityAt(0.0f)) * kCutSeconds < 2.5f, "no further than the point of it");
        a.run(1.0f, 0);
        check(a.run(1.0f, buttons::Act | buttons::Aim) == 0 && a.p.aiming, "on guard");
        a.p.yaw = 0.0f;
        check(parries(a.p, {}, {0.0f, 0.0f, -5.0f}) && !parries(a.p, {}, {0.0f, 0.0f, 5.0f}), "against what comes from the front");
        a.p.aiming = false;
        check(!parries(a.p, {}, {0.0f, 0.0f, -5.0f}), "and only then");
    }
}

// What the hands hold is where the hands are, seen by others and through one's own eyes
void weaponsInHand() {
    PeopleView people;
    std::vector<BoatState> boats;
    SessionConfig c;
    Tank t(c);
    const Dressed look;
    for (uint8_t i = 0; i < weapons().size(); ++i) {
        const WeaponType& w = weapons()[i];
        for (const Handling h : {Handling::Raising, Handling::Ready, Handling::Loading, Handling::Drawing, Handling::Swinging, Handling::Recoil})
            for (const bool aiming : {false, true}) {
                PlayerState p;
                p.tool = Tool::Weapon, p.weapon = i, p.handling = h, p.aiming = aiming, p.grounded = true, p.salvo = 3;
                const PeopleView::Person* who = nullptr;
                people = {};
                float jump = 0.0f;
                std::array<glm::vec3, 2> last{};
                for (int k = 0; k <= 60; ++k) {
                    p.ready = static_cast<float>(k) / 60.0f;
                    people.begin();
                    who = &people.sailor(1, p, look.look, {.time = k / 60.0}, boats, t.sim, false, 1.0f / 60.0f);
                    for (const BodySide s : kBothSides) {
                        const glm::vec3 at = who->actor.grip(s).position;
                        if (k > 20) jump = std::max(jump, glm::length(at - last[static_cast<size_t>(s)]));
                        last[static_cast<size_t>(s)] = at;
                    }
                }
                const float apart = glm::length(last[0] - last[1]);
                check(jump < 0.30f && std::isfinite(apart), w.id + ": the hands move smoothly");
                if (w.hold == WeaponHold::Long && h == Handling::Ready) check(apart > 0.25f && apart < 0.50f, std::format("{}: both hands on it ({:.2f} m apart)", w.id, apart));
                if (w.hold == WeaponHold::Greatsword && h == Handling::Ready) check(apart > 0.10f && apart < 0.30f, std::format("{}: both hands on it ({:.2f} m apart)", w.id, apart));
            }
    }
    // One's own: the fists get to where they are wanted, turned as they are wanted, however far that is
    OwnArms arms;
    const glm::vec3 eye{100.0f, 5.0f, -30.0f};
    const glm::quat view = glm::angleAxis(1.1f, glm::vec3(0, 1, 0)) * glm::angleAxis(0.4f, glm::vec3(1, 0, 0));
    for (const float ahead : {0.3f, 0.5f, 0.85f}) {
        OwnArms::Hand left{.at = {0.05f, -0.15f, ahead}, .thumb = {0, 0, 1}, .knuckles = {-1, 0, 0}, .natural = 0.2f}, right{.at = {-0.15f, -0.2f, ahead - 0.2f}};
        arms.pose(eye, view, look.build, left, right);
        for (const BodySide s : kBothSides) {
            const OwnArms::Hand& wanted = s == BodySide::Left ? left : right;
            const Bone& grip = arms.bones().grips[static_cast<size_t>(s)];
            const glm::vec3 at = arms.position() + arms.rotation() * grip.position, up = arms.rotation() * grip.rotation * glm::vec3(0, 1, 0);
            check(arms.seen() && glm::length(at - (eye + view * wanted.at)) < 0.02f, std::format("one's own fist is where the weapon is ({:.3f} m off)", glm::length(at - (eye + view * wanted.at))));
            check(glm::dot(up, view * wanted.thumb) > 0.999f, "and turned along it");
        }
    }
    arms.rest();
    check(!arms.seen(), "and gone when nothing is held");
}

// The weaponsmith: what they sell, and that it is still there after a restart
void weaponShop() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    const auto town = t.sim.colliders->layout(home);
    const auto smith = std::ranges::find(town->people, TownRole::Weaponsmith, &Townsperson::role);
    if (smith == town->people.end()) return check(false, "there is a weaponsmith");
    for (const Townsperson& other : town->people)
        if (&other != &*smith) check(glm::length(other.position - smith->position) > 2.0f, "with room around them");
    check(std::ranges::find(town->props, PropKind::WeaponStall, &PlacedProp::kind) != town->props.end() && town->targets.size() == 2, "a stall, and targets to try things out on");
    int villages = 0, smiths = 0, ranges = 0;
    std::vector<Island> islands;
    t.sim.world->islandsInBox(home.center - 9000.0f, home.center + 9000.0f, islands);
    for (const Island& i : islands) {
        if (!i.village || villages == 12) continue;
        const IslandLayout l = layoutIsland(*t.sim.world, i);
        ++villages, smiths += std::ranges::contains(l.people, TownRole::Weaponsmith, &Townsperson::role), ranges += !l.targets.empty();
    }
    std::printf("  %d villages: %d with a weaponsmith, %d with a range\n", villages, smiths, ranges);
    check(villages > 3 && smiths == villages && 2 * ranges > villages, "in every village");

    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    PlayerState p;
    p.position = smith->position + glm::vec3(1.2f, 0.0f, 0.0f);
    p.grounded = true;
    a.fitOut(boats);
    std::vector<Adventure::Person> people{{1, &p}};
    auto give = [&](Order order, uint8_t which) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(order, which);
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
        return a.state().events.empty() ? EventKind::Count : a.state().events.back().kind;
    };
    const uint8_t cutlass = Armed::weaponType("cutlass"), musket = Armed::weaponType("musket");
    const auto ball = static_cast<uint8_t>(Ammo::Ball);
    const auto own = [&]() -> const Arsenal& { return a.state().arsenal; };
    const WeaponType& type = weapons()[musket];
    const uint32_t start = a.state().gold;
    if (start < type.price) check(give(Order::BuyWeapon, musket) == EventKind::CannotAfford && !own().owns(musket) && a.state().gold == start, "nothing on credit");
    a.earn(5000u);
    uint32_t gold = a.state().gold;
    give(Order::BuyUpgrade, upgradeOf(musket, 0));
    check(a.state().gold == gold, "no upgrade for what one does not have");
    check(give(Order::BuyWeapon, musket) == EventKind::BoughtWeapon && own().owns(musket) && a.state().gold == gold - type.price && own().left(Ammo::Ball) == ammoType(Ammo::Ball).bundle, "a musket, and a few balls with it");
    gold = a.state().gold;
    check(give(Order::BuyWeapon, musket) == EventKind::BoughtWeapon && a.state().gold == gold - type.price && std::ranges::count(p.pack.slots, static_cast<uint8_t>(gearItem(Tool::Weapon, musket) + 1)) == 2, "another one, for somebody else of the crew");
    gold = a.state().gold;
    check(give(Order::BuyUpgrade, upgradeOf(musket, 1)) == EventKind::BoughtUpgrade && own().weapons[musket].upgrades == 2 && a.state().gold == gold - upgradePrice(musket, 1), "it is improved");
    gold = a.state().gold;
    give(Order::BuyUpgrade, upgradeOf(musket, 1)), give(Order::BuyUpgrade, upgradeOf(musket, 15)), give(Order::BuyWeapon, 200), give(Order::BuyUpgrade, 0xf0), give(Order::BuyAmmo, 0), give(Order::BuyAmmo, 99);
    check(a.state().gold == gold && own().weapons[musket].upgrades == 2, "once, and nothing for nonsense");
    int bought = 0;
    while (give(Order::BuyAmmo, ball) == EventKind::BoughtAmmo && bought < 100) ++bought;
    check(own().left(Ammo::Ball) == kMostAmmo && a.state().events.back().kind == EventKind::AmmoFull && a.state().gold == gold - static_cast<uint32_t>(bought) * ammoType(Ammo::Ball).price, "balls, until the chest is full");
    a.spend(Ammo::Ball), a.spend(Ammo::Arrow);
    check(own().left(Ammo::Ball) == kMostAmmo - 1 && own().left(Ammo::Arrow) == 0, "a shot takes one, and there are never less than none");
    p.position += glm::vec3(30.0f, 0.0f, 0.0f);
    gold = a.state().gold;
    give(Order::BuyWeapon, Armed::weaponType("rapier"));
    check(a.state().gold == gold && !own().owns(Armed::weaponType("rapier")), "only at the counter");

    // Restarts
    WorldSave w, back;
    w.adventure = a.save();
    const auto bytes = encodeWorldSave(w);
    check(decodeWorldSave(bytes, back) == LoadResult::Loaded && encodeWorldSave(back) == bytes, "it comes back from the file");
    for (const bool same : {true, false}) {
        Adventure b(6);
        b.restore(back.adventure, same);
        check(b.state().arsenal == own(), "the same weapons, also in another world");
    }
    for (const uint32_t version : {1u, 2u, 3u, 4u}) {
        WorldSave old;
        check(decodeWorldSave(encodeWorldSave(w, version), old) == LoadResult::Loaded, "older files are still read");
        Adventure b(6);
        b.restore(old.adventure, true);
        check(b.state().arsenal == Arsenal::first() && b.state().arsenal.owns(cutlass), "and find a cutlass");
    }
}

// Over a bad network: two people on a deck, and one of them practising in the village
void sharedWeapons() {
    SessionConfig c = openSea(0.2f);
    c.ship = shipType("galleon");
    GameServer server(c);
    server.setConditions({.latency = 0.12f, .jitter = 0.01f, .loss = 0.05f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    std::array<PlayerControls, 2> hands;
    std::set<std::pair<uint8_t, uint8_t>> seen; // by the other: salvo, pellet
    std::set<PropKind> effects;
    size_t most = 0, before = 0; // known when the last one began
    float flung = 0.0f, ahead = 1e9f;
    ShotView view;
    auto last = std::chrono::steady_clock::now();
    auto run = [&](double seconds) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - last).count();
            last = now;
            for (size_t i = 0; i < 2; ++i) clients[i].update(dt, hands[i]), hands[i].look = {};
            for (const Shot& s : clients[1].shots())
                if (s.salvo && s.shooter == clients[0].id()) seen.insert({s.salvo, s.pellet});
            std::map<std::pair<uint8_t, uint8_t>, size_t> twice;
            for (const Shot& s : clients[0].shots())
                if (s.salvo && s.shooter == clients[0].id()) most = std::max(most, ++twice[{s.salvo, s.pellet}]);
            if (!twice.empty()) ahead = std::min(ahead, static_cast<float>(clients[0].viewTime() - clients[0].shots().back().fired));
            view.update(clients[1].shots(), clients[1].boats(), clients[1].viewTime(), {1.0f, 0.0f}, clients[1].sea());
            for (const PropKind k : {PropKind::GunFlash, PropKind::GunSmoke})
                if (!view.instances(k).empty()) effects.insert(k);
            const glm::vec3 v = clients[1].predicted().velocity;
            flung = std::max(flung, glm::length(glm::vec2(v.x, v.z)));
        }
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    for (const GameClient& one : clients) giveEverything(server, one.id());
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.arm(Arsenal::everything()); });
    const float deck = clients[0].predicted().position.y, x = 1.9f;
    auto face = [&](size_t who, float yaw, float pitch = 0.0f) { hands[who].look = {std::remainder(yaw - clients[who].lookYaw(), glm::two_pi<float>()), pitch - clients[who].predicted().pitch}; };
    auto place = [&](float apart) {
        server.movePlayer(clients[0].id(), {x, deck, -0.5f * apart}), server.movePlayer(clients[1].id(), {x, deck, 0.5f * apart});
        run(0.5);
        face(0, 0.0f), face(1, glm::pi<float>());
        run(0.6);
        flung = 0.0f, before = seen.size();
    };
    auto fires = [&](const char* weapon, double hold, double after) {
        hands[0].tool = Tool::Weapon, hands[0].weapon = Armed::weaponType(weapon);
        run(4.2);
        hands[0].act = true;
        run(hold);
        hands[0].act = false;
        run(after);
    };
    place(4.0f);
    const uint32_t corrections = clients[0].stats().corrections;
    fires("pistol", 0.2, 0.8);
    std::printf("  a pistol: %zu shots seen, flung at %.1f m/s, %d balls left, %u corrections\n", seen.size(), d(flung), clients[1].adventure().arsenal.left(Ammo::Ball), clients[0].stats().corrections - corrections);
    check(seen.size() == 1 && effects.contains(PropKind::GunSmoke) && effects.contains(PropKind::GunFlash), "the other sees it go off, however late they hear of it");
    check(most == 1, "whoever fires sees one shot, not theirs and the server's");
    check(flung > 2.0f, "and is sent flying");
    check(clients[1].adventure().arsenal.left(Ammo::Ball) == kMostAmmo - 1 && clients[0].stats().corrections - corrections <= 1, "one ball less for the crew, and it went as predicted");
    place(4.0f);
    fires("shortbow", 1.6, 0.8);
    std::printf("  an arrow: flung at %.1f m/s\n", d(flung));
    check(seen.size() == before + 1 && flung > 1.5f, "an arrow does it, too");
    place(4.0f);
    effects.clear();
    fires("blunderbuss", 0.2, 0.8);
    std::printf("  a blunderbuss: %zu shots, flung at %.1f m/s\n", seen.size() - before, d(flung));
    check(seen.size() == before + weapons()[Armed::weaponType("blunderbuss")].pellets && flung > 4.0f, "a whole charge");
    check(effects.contains(PropKind::GunFlash), "and a flash");
    place(1.5f);
    fires("cutlass", 0.2, 0.8);
    const float cut = flung;
    hands[1].tool = Tool::Weapon, hands[1].weapon = 0, hands[1].aim = true;
    place(1.5f);
    fires("cutlass", 0.2, 0.8);
    std::printf("  a cutlass: flung at %.1f m/s, on guard at %.1f m/s\n", d(cut), d(flung));
    check(cut > 1.5f && flung < 0.5f * cut, "a stroke, and one that is parried");
}

// The targets by the square
void targetPractice() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.docked = true;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester", {});
    PlayerControls hands;
    std::vector<uint16_t> points;
    size_t heard = 0;
    auto run = [&](double seconds) {
        auto last = std::chrono::steady_clock::now();
        const auto until = last + std::chrono::duration<double>(seconds);
        while (last < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            const auto now = std::chrono::steady_clock::now();
            client.update(std::chrono::duration<float>(now - last).count(), hands), hands.look = {};
            last = now;
            size_t hits = 0;
            for (const AdventureEvent& e : client.adventure().events) hits += e.kind == EventKind::TargetHit;
            if (hits > heard) points.push_back(std::ranges::find(client.adventure().events.rbegin(), client.adventure().events.rend(), EventKind::TargetHit, &AdventureEvent::kind)->value);
            heard = hits;
        }
    };
    run(3.0);
    if (!client.playing()) return check(false, "somebody plays");
    giveEverything(server, client.id());
    IslandLayout::Target target{};
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        a.arm(Arsenal::everything());
        target = sim.colliders->layout(*sim.world->islandInCell(0, 0))->targets.at(0);
    });
    const glm::vec3 stand = target.centre + 8.0f * glm::vec3(std::sin(target.yaw), 0.0f, std::cos(target.yaw));
    server.movePlayer(client.id(), stand, uint16_t{0});
    hands.tool = Tool::Weapon, hands.weapon = Armed::weaponType("musket"), hands.aim = true;
    run(1.0);
    for (int k = 0; k < 3; ++k) { // the eye finds the middle
        const glm::vec3 to = target.centre - (client.predicted().position + glm::vec3(0.0f, kEyeHeight, 0.0f));
        hands.look = {std::remainder(std::atan2(to.x, to.z) - client.lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - client.predicted().pitch};
        run(0.3);
    }
    run(3.5);
    hands.act = true;
    run(0.8);
    hands.act = false;
    std::printf("  a musket from 8 m: %zu hits, %d points\n", points.size(), points.empty() ? 0 : points[0]);
    check(points.size() == 1 && points[0] >= 6 && points[0] <= 10, "a ball in the target counts");
}

// --- Fishing

struct Angling { // somebody at the rail with a rod, on a ship that is wherever `way` takes her
    Angling(RodKind rod, float depthSea = 0.4f, uint32_t seed = 5) : t(openSea(depthSea)), fishing(seed) {
        boats = {makeBoat(0, 1, {4000.0f, 0.0f, 4000.0f}, 0.0f)};
        p.boat = 1, p.grounded = true, p.tool = Tool::Rod, p.rod = static_cast<uint8_t>(static_cast<int>(rod) + 1);
        p.position = {0.4f, 1.6f, boats[0].spec().hull.zMin() + 0.9f}, p.yaw = glm::pi<float>(); // at the stern, looking aft
    }
    void step(glm::vec3 way = {}) {
        t.time += static_cast<double>(kPlayerStep);
        t.sim.sea->setTime(t.time);
        boats[0].velocity = way, boats[0].position += way * kPlayerStep;
        const std::array<Fishing::Angler, 1> anglers{{{1, &p}}};
        fishing.step(anglers, boats, t.sim, kPlayerStep);
        for (const auto& n : fishing.news) told.push_back(n.what);
        for (const auto& l : fishing.landed) caught.push_back(l);
    }
    void run(float seconds, glm::vec3 way = {}) {
        for (int i = 0; i < static_cast<int>(seconds / kPlayerStep); ++i) step(way);
    }
    const FishingLine* line() const { return fishing.lines().empty() ? nullptr : &fishing.lines()[0]; }
    // Strikes, winds while the line can take it, and looks against the pull if they know how to. Seconds it took, or -1
    float fight(FishKind kind, float kg, bool wise, float limit = 150.0f, glm::vec3 way = {}) {
        told.clear(), caught.clear(), p.acting = false;
        fishing.cast(1, p, 0.7f, boats);
        fishing.tempt(kind, kg);
        float hooked = 0.0f;
        for (float time = 0.0f; time < limit + 60.0f; time += kPlayerStep) {
            step(way);
            if (!line()) break;
            const FishingLine& l = *line();
            p.acting = l.phase == LinePhase::Bite;
            if (l.phase != LinePhase::Fight) continue;
            hooked += kPlayerStep;
            p.acting = !wise || (p.acting ? l.tension < 0.80f : l.tension < 0.6f);
            const glm::vec2 out = glm::normalize(glm::vec2(l.fish.x - boats[0].position.x, l.fish.z - boats[0].position.z));
            const float across = glm::dot(glm::vec2(l.velocity.x, l.velocity.z), glm::vec2(out.y, -out.x));
            if (wise) p.yaw = std::atan2(out.x, out.y) - (across > 0.3f ? 0.5f : across < -0.3f ? -0.5f : 0.0f);
        }
        p.acting = false, p.yaw = glm::pi<float>();
        fishing.bringIn(1);
        return caught.empty() ? -1.0f : hooked;
    }
    Tank t;
    Fishing fishing;
    std::vector<BoatState> boats;
    PlayerState p;
    std::vector<LineNews> told;
    std::vector<Fishing::Landed> caught;
};

void fishing() {
    { // A bobber on the waves, and behind a ship under way
        Angling a(RodKind::Ash, 0.6f);
        a.boats[0].spin = {0.05f, 0.0f, 0.05f}; // she rolls a little, and the cast must not mind
        a.fishing.cast(1, a.p, 1.0f, a.boats);
        a.step();
        check(a.p.lineOut && a.line() && a.line()->phase == LinePhase::Flight, "the bobber flies");
        const glm::vec3 from = a.line()->bobber;
        a.run(4.0f);
        const FishingLine* l = a.line();
        if (!l) return check(false, "it lands in the water");
        const float off = l->bobber.y - a.t.sim.sea->height({l->bobber.x, l->bobber.z}), out = glm::length(l->bobber - from);
        std::printf("  cast %.1f m out, %.2f m off the surface\n", d(out), d(off));
        check(std::abs(off) < 0.25f && out > 14.0f && out < 26.0f, "it floats, as far out as the rod can cast");
        for (int i = 0; i < 12 * 60 && a.line(); ++i) a.step({0.0f, 0.0f, 6.0f});
        l = a.line();
        if (!l) return check(false, "it can be towed");
        const glm::vec3 behind = a.boats[0].toLocal(l->bobber);
        std::printf("  towed at 6 m/s: %.1f m astern, %.1f m to the side, %.1f m of line\n", d(a.boats[0].spec().hull.zMin() - behind.z), d(behind.x), d(l->length));
        check(behind.z < a.boats[0].spec().hull.zMin() - 6.0f && std::abs(behind.x) < 3.0f, "it drags along behind her");
        check(glm::length(l->bobber - rodTip(a.p, a.boats)) < l->length + 0.3f, "the line doesn't stretch");
    }
    { // Over the bow of a ship under way the line gets under her
        Angling a(RodKind::Ash);
        a.p.position = {0.0f, 1.6f, a.boats[0].spec().hull.zMax() - 1.2f}, a.p.yaw = 0.0f;
        a.fishing.cast(1, a.p, 0.8f, a.boats);
        a.run(14.0f, {0.0f, 0.0f, 6.0f});
        check(!a.line() && !a.told.empty() && a.told.back() == LineNews::Fouled && !a.p.lineOut, "in motion one has to fish from the stern");
        a.told.clear();
        a.p.yaw = glm::pi<float>(), a.p.pitch = -0.2f;
        a.fishing.cast(1, a.p, 0.0f, a.boats);
        a.run(3.0f);
        check(!a.told.empty() && a.told.back() == LineNews::OnDeck, "a cast that stays aboard comes back");
    }
    // Who lands what: small fish are easy, big ones need a rod to match, and some sense
    const std::array fish{FishKind::Sardine, FishKind::Clownfish, FishKind::Mackerel, FishKind::Cod, FishKind::Salmon, FishKind::Barracuda, FishKind::Dolphinfish, FishKind::Grouper, FishKind::Tuna, FishKind::Swordfish, FishKind::GoldenSailfish};
    const std::array rods{RodKind::Stick, RodKind::Bamboo, RodKind::Ash, RodKind::Sea, RodKind::Clockwork, RodKind::Whalebone, RodKind::Admiral};
    constexpr int kTries = 6;
    struct Score {
        int wise = 0, rash = 0;
        float seconds = 0.0f;
    };
    std::vector<std::array<Score, rods.size()>> table(fish.size());
    std::vector<std::jthread> threads;
    for (size_t r = 0; r < rods.size(); ++r)
        threads.emplace_back([&, r] {
            Angling a(rods[r], 0.4f, 11u + static_cast<uint32_t>(r));
            for (size_t f = 0; f < fish.size(); ++f)
                for (int i = 0; i < kTries; ++i) {
                    if (const float s = a.fight(fish[f], middlingWeight(fish[f]), true); s >= 0.0f) ++table[f][r].wise, table[f][r].seconds += s;
                    if (a.fight(fish[f], middlingWeight(fish[f]), false) >= 0.0f) ++table[f][r].rash;
                }
        });
    threads.clear();
    std::printf("  landed of %d by the wise / the rash, seconds:\n  %-16s", kTries, "");
    for (const RodKind r : rods) std::printf("%-13s", rodType(r).id);
    for (size_t f = 0; f < fish.size(); ++f) {
        const float kg = middlingWeight(fish[f]);
        std::printf("\n  %-16s", (std::string(fishType(fish[f]).id) + " " + std::to_string(std::lround(fishStrength(fish[f], kg))) + "N").c_str());
        for (const Score& s : table[f]) std::printf("%d/%d %4.0fs    ", s.wise, s.rash, d(s.wise ? s.seconds / static_cast<float>(s.wise) : 0.0f));
    }
    std::printf("\n");
    const auto at = [&](FishKind f, RodKind r) { return table[static_cast<size_t>(std::ranges::find(fish, f) - fish.begin())][static_cast<size_t>(std::ranges::find(rods, r) - rods.begin())]; };
    check(at(FishKind::Sardine, RodKind::Stick).wise == kTries && at(FishKind::Sardine, RodKind::Stick).rash >= kTries - 1, "anybody can land a sardine with a stick");
    check(at(FishKind::Tuna, RodKind::Stick).wise <= 1 && at(FishKind::Swordfish, RodKind::Bamboo).wise <= 1, "but not a tuna");
    check(at(FishKind::Cod, RodKind::Ash).wise >= kTries - 1, "an ash rod lands a cod");
    check(at(FishKind::Tuna, RodKind::Whalebone).wise >= kTries - 1 && at(FishKind::Swordfish, RodKind::Admiral).wise >= kTries - 1, "the great ones need a great rod");
    check(at(FishKind::Tuna, RodKind::Whalebone).seconds / kTries > 1.7f * at(FishKind::Sardine, RodKind::Whalebone).seconds / kTries, "and take longer");
    { // from a ship under way
        Angling a(RodKind::Whalebone);
        const float s = a.fight(FishKind::Tuna, 30.0f, true, 150.0f, {0.0f, 0.0f, 4.0f});
        std::printf("  a tuna while under way: %.0f s\n", d(s));
        check(s > 0.0f, "trolling works");
    }
    { // Left to itself, in the open sea: how long until a bite, and what bites?
        float waited = 0.0f;
        int bites = 0;
        std::map<std::string, int> kinds;
        Angling a(RodKind::Ash);
        for (int i = 0; i < 40; ++i) {
            a.p.acting = false;
            a.fishing.cast(1, a.p, 0.2f + 0.02f * static_cast<float>(i), a.boats);
            a.step();
            float time = 0.0f;
            while (time < 90.0f && a.line() && a.line()->phase != LinePhase::Bite) a.step(), time += kPlayerStep;
            waited += time;
            if (a.line() && a.line()->phase == LinePhase::Bite) ++bites, ++kinds[fishType(a.line()->kind).id];
            a.fishing.bringIn(1), a.p.lineOut = false;
            a.t.time += 47.0;
        }
        std::printf("  a bite every %.0f s:", d(waited / static_cast<float>(std::max(bites, 1))));
        for (const auto& [name, n] : kinds) std::printf(" %d %s", n, name.c_str());
        std::printf("\n");
        check(bites >= 36 && waited / static_cast<float>(bites) < 25.0f && kinds.size() >= 5, "nobody waits for long, and never knows what for");
    }
}

// The rack, the fire, the chest and the merchant
void fishKeeping() {
    Tank t(openSea(0.2f));
    const auto ships = shipTypes();
    for (const BoatType& ship : ships)
        for (const Furniture f : {Furniture::RodRack, Furniture::FishChest}) check(ship.bare || std::ranges::count(ship.furnishings, f, &Furnishing::kind) == 1, "every ship has a rack of rods and a fish chest");
    const auto galleon = static_cast<uint16_t>(std::ranges::find(ships, "galleon", &BoatType::id) - ships.begin());
    std::vector<BoatState> boats{makeBoat(galleon, 1, {4000.0f, 0.0f, 4000.0f}, 0.4f)};
    Adventure a(3);
    a.fitOut(boats);
    PlayerState p, mate;
    p.boat = mate.boat = 1, p.grounded = mate.grounded = true, mate.position = boats[0].spec().spawns[0];
    std::vector<Adventure::Person> people{{1, &p}, {2, &mate}};
    std::vector<AdventureEvent> events;
    uint16_t seen = 0;
    auto step = [&](PlayerInput in) {
        in.frame = 1;
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
        a.fitOut(boats);
        for (const AdventureEvent& e : a.state().events)
            if (static_cast<int16_t>(e.sequence - seen) > 0) events.push_back(e), seen = e.sequence;
    };
    auto order = [&](Order what, uint8_t which = 0) {
        PlayerInput in;
        in.buttons = buttons::Order, in.target = orderFor(what, which);
        step(in), step({});
    };
    auto told = [&](EventKind kind) { return std::ranges::contains(events, kind, &AdventureEvent::kind); };
    auto fitting = [&](Furniture kind) -> const Fitting& { return *std::ranges::find_if(a.ships()[0].fittings, [&](const Fitting& f) { return f.spec().furniture() && kPieces[static_cast<size_t>(f.spec().piece)].kind == kind; }); };
    auto standBefore = [&](const Fitting& f, float away = 1.1f) {
        p.position = f.position + away * glm::vec3(std::sin(f.yaw), 0.0f, std::cos(f.yaw));
        lookAt(p, boats[0], f.position + glm::vec3(0.0f, 0.45f, 0.0f));
    };
    auto offered = [&] { return findInteraction(1, p, a.state().items, a.ships(), boats, t.sim); };
    auto press = [&] {
        const auto what = offered();
        PlayerInput in;
        in.buttons = buttons::Grab, in.target = what ? what->target : uint16_t{0};
        step(in), step({});
    };
    auto give = [&](FishKind kind, float kg) {
        ItemState* item = a.spawn(fishItem(kind), p.position, 1, packFish(kg));
        item->holder = 1, p.carrying = static_cast<uint8_t>(item->type + 1), p.tool = Tool::Hands;
    };

    order(Order::TakeRod, 0);
    check(!p.rod, "not from anywhere");
    standBefore(fitting(Furniture::RodRack));
    check(offered() && offered()->kind == Interaction::Kind::Rack, "the rack is offered");
    order(Order::TakeRod, static_cast<uint8_t>(RodKind::Ash));
    check(p.rod == static_cast<int>(RodKind::Ash) + 1, "a rod from the rack");
    mate.position = p.position;
    std::array<uint8_t, 2> hands{p.rod, 0};
    check(rodsInRack(a.tackle(), hands)[static_cast<size_t>(RodKind::Ash)] == 0, "which is then gone from it");
    order(Order::TakeRod, static_cast<uint8_t>(RodKind::Admiral));
    check(p.rod == static_cast<int>(RodKind::Ash) + 1 && told(EventKind::RodsAllOut), "nobody gets what isn't there");
    order(Order::ChooseBobber, static_cast<uint8_t>(BobberKind::Red));
    check(p.bobber == static_cast<uint8_t>(BobberKind::Red), "another bobber");
    order(Order::ChooseBobber, static_cast<uint8_t>(BobberKind::Skull));
    check(p.bobber == static_cast<uint8_t>(BobberKind::Red), "only one they have");
    p.tool = Tool::Hands;
    press();
    check(!p.rod, "the rod goes back");

    { // Cast, strike and land, through the buttons
        order(Order::TakeRod, static_cast<uint8_t>(RodKind::Ash));
        p.tool = Tool::Rod, p.yaw = glm::pi<float>(), p.pitch = 0.0f, p.position = {0.0f, p.position.y, boats[0].spec().hull.zMin() + 1.0f};
        p.acting = true, p.charge = 0.8f, step({.buttons = buttons::Act});
        p.acting = false, p.charge = 0.0f, step({});
        check(p.lineOut && a.state().lines.size() == 1, "letting go of the button casts");
        a.fishing().tempt(FishKind::Mackerel, 1.0f);
        for (int i = 0; i < 90 * 60 && !p.carrying && p.lineOut; ++i) {
            const auto& lines = a.state().lines;
            const bool act = !lines.empty() && (lines[0].phase == LinePhase::Bite || (lines[0].phase == LinePhase::Fight && lines[0].tension < 0.7f));
            p.acting = act;
            step(act ? PlayerInput{.buttons = buttons::Act} : PlayerInput{});
        }
        p.acting = false;
        check(told(EventKind::Caught) && p.carrying == fishItem(FishKind::Mackerel) + 1 && !p.lineOut, "and the fish ends up in their arms");
        check(a.tackle().book[static_cast<size_t>(FishKind::Mackerel)].count == 1, "and in the book");
    }
    { // The chest keeps it, also when it is moved
        const uint8_t type = fishItem(FishKind::Mackerel);
        standBefore(fitting(Furniture::FishChest));
        check(offered() && offered()->kind == Interaction::Kind::Stow, "the chest takes fish");
        press();
        const uint16_t chest = fitting(Furniture::FishChest).worth;
        check(!p.carrying && chest && stowedIn(a.tackle(), chest) == 1, "stowed");
        p.tool = Tool::Hammer;
        press();
        check(p.carrying == pieceType("fish-chest") + 1, "the hammer takes up a full chest");
        order(Order::PutAway, static_cast<uint8_t>(p.carrying - 1));
        check(p.carrying && told(EventKind::ChestNotEmpty), "but not into the store");
        press();
        check(!p.carrying && fitting(Furniture::FishChest).worth == chest, "the fish stay with it");
        p.tool = Tool::Hands;
        standBefore(fitting(Furniture::FishChest));
        check(offered() && offered()->kind == Interaction::Kind::OpenChest, "it can be looked into");
        order(Order::TakeStowed, 0);
        check(p.carrying == type + 1 && stowedIn(a.tackle(), chest) == 0, "and out it comes");
    }
    { // The galley
        const auto cookFor = [&](float share) {
            const auto fish = std::ranges::find(a.state().items, uint8_t{1}, &ItemState::holder);
            const float whole = cookingSeconds(fishWeight(fish->worth));
            standBefore(fitting(Furniture::Stove), 1.2f);
            if (!offered() || offered()->kind != Interaction::Kind::Cook) return false;
            press();
            if (!p.use) return false;
            for (int i = 0; i < static_cast<int>(share * whole / kPlayerStep); ++i) step({});
            p.use = 0;
            step({});
            return true;
        };
        const auto done = [&] { return fishDone(std::ranges::find(a.state().items, uint8_t{1}, &ItemState::holder)->worth); };
        check(cookFor(0.5f) && done() == Doneness::Raw && told(EventKind::StillRaw), "half the time is not enough");
        order(Order::Eat);
        check(p.carrying, "nobody eats raw fish");
        check(cookFor(1.2f) && done() == Doneness::Cooked, "done to a turn");
        order(Order::Eat);
        check(!p.carrying && p.fed > 100.0f && mate.fed == 0.0f, "and eaten");
        give(FishKind::Cod, 8.0f);
        check(cookFor(2.0f) && done() == Doneness::Burnt, "forgotten on the fire it burns");
        a.modifyHeld(1, packFish(8.0f, Doneness::Cooked));
        mate.position = p.position + glm::vec3(1.0f, 0.0f, 0.0f);
        order(Order::Eat);
        check(mate.fed > 100.0f && told(EventKind::SharedMeal), "a big one feeds everybody");
    }
    { // Overboard
        const size_t before = a.state().items.size();
        a.spawn(fishItem(FishKind::Tuna), boats[0].position + glm::vec3(20.0f, 0.5f, 0.0f), 0, packFish(30.0f));
        for (int i = 0; i < 180; ++i) step({});
        check(a.state().items.size() == before && told(EventKind::Released), "a fish in the sea swims away");
    }
    ItemState tuna;
    tuna.type = fishItem(FishKind::Tuna), tuna.worth = packFish(40.0f);
    const std::array<Glut, 1> many{Glut{.cellX = 0, .cellZ = 0, .type = tuna.type, .count = -4}};
    check(fishOffer(tuna, Island{}, {}) > 60 && fishOffer(tuna, Island{}, many) < fishOffer(tuna, Island{}, {}), "big fish are worth something, less when everybody brings them");
}

// Two at once, over a poor connection
void sharedFishing() {
    SessionConfig c = openSea(0.5f);
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.04f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    std::array<PlayerControls, 2> controls;
    auto run = [&](double seconds, const std::function<bool()>& until = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            for (size_t k = 0; k < 2; ++k) clients[k].update(0.01f, controls[k]), controls[k].use = false, controls[k].look = {}, controls[k].order = 0;
            if (until && until()) return true;
        }
        return false;
    };
    run(3.0);
    if (!clients[0].playing() || !clients[1].playing()) return check(false, "both get in");
    const FittedBoat& ship = clients[0].ships()[0];
    const Fitting rack = *std::ranges::find(ship.fittings, pieceType("rod-rack"), &Fitting::type);
    server.movePlayer(clients[0].id(), rack.position + glm::vec3(std::sin(rack.yaw), 0.0f, std::cos(rack.yaw)));
    run(0.6);
    const uint8_t before = clients[1].rack()[static_cast<size_t>(RodKind::Ash)];
    controls[0].order = orderFor(Order::TakeRod, static_cast<uint8_t>(RodKind::Ash));
    run(0.6);
    check(clients[0].predicted().rod == static_cast<int>(RodKind::Ash) + 1, "one takes a rod");
    check(before == 1 && clients[1].rack()[static_cast<size_t>(RodKind::Ash)] == 0, "the other sees it gone from the rack");
    controls[0].tool = Tool::Rod;
    const float stern = clients[0].boats().front().spec().hull.zMin();
    server.movePlayer(clients[0].id(), {0.0f, rack.position.y + 0.02f, stern + 1.3f});
    run(0.4);
    controls[0].look = {std::remainder(glm::pi<float>() - clients[0].lookYaw(), glm::two_pi<float>()), -clients[0].lookPitch()};
    run(0.1);
    controls[0].act = true;
    run(0.8);
    const float charge = clients[0].predicted().charge;
    controls[0].act = false;
    check(run(4.0, [&] { return clients[0].line() && clients[0].line()->phase >= LinePhase::Adrift && !clients[1].adventure().lines.empty(); }) && charge > 0.4f, "a cast");
    check(clients[0].line() && glm::length(clients[0].line()->bobber - rodTip(clients[0].predicted(), clients[0].boats())) > 8.0f, "well clear of the ship");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.fishing().tempt(FishKind::Salmon, 3.0f); });
    const uint32_t corrections = clients[0].stats().corrections;
    float apart = 0.0f;
    const bool landed = run(60.0, [&] {
        const auto l = clients[0].line();
        controls[0].act = l && (l->phase == LinePhase::Bite || (l->phase == LinePhase::Fight && l->tension < 0.7f));
        if (l && !clients[1].adventure().lines.empty()) apart = std::max(apart, glm::length(l->bobber - clients[1].adventure().lines[0].bobber));
        return clients[0].predicted().carrying != 0 || !clients[0].predicted().lineOut;
    });
    controls[0].act = false;
    std::printf("  %u corrections, bobbers up to %.2f m apart\n", clients[0].stats().corrections - corrections, d(apart));
    check(landed && clients[0].predicted().carrying == fishItem(FishKind::Salmon) + 1, "a salmon is landed");
    run(0.6);
    check(!clients[1].others().empty() && clients[1].others()[0].state.carrying == fishItem(FishKind::Salmon) + 1, "the other sees it too");
    check(clients[0].stats().corrections - corrections < 12, "without jerking about");
    run(1.0);
    check(clients[1].tackle().book[static_cast<size_t>(FishKind::Salmon)].count == 1, "everybody has it in the book");
}

// Everything there is to gather on an island, loaded bit by bit as in the game.
std::vector<FindSpot> findsOn(SimulationWorld& sim, const Island& island, double* slowest = nullptr) {
    std::map<uint32_t, FindSpot> all;
    std::vector<FindSpot> here;
    const float reach = island.radius + 60.0f;
    sim.colliders->layout(island);
    for (float z = -reach; z <= reach; z += 60.0f)
        for (float x = -reach; x <= reach; x += 60.0f) {
            const glm::vec2 p = island.center + glm::vec2(x, z);
            for (const float dz : {-40.0f, 0.0f, 40.0f})
                for (const float dx : {-40.0f, 0.0f, 40.0f}) sim.colliders->prefetch(p + glm::vec2(dx, dz), true);
            here.clear();
            const auto start = std::chrono::steady_clock::now();
            sim.forage->near(sim, p, 45.0f, here);
            if (slowest) *slowest = std::max(*slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            for (const FindSpot& s : here) all.emplace(s.key, s);
        }
    std::vector<FindSpot> out;
    for (const auto& [key, s] : all) out.push_back(s);
    return out;
}

// Every kind of island has things of its own, and all of them can be found.
void findsGrow(int type) {
    SessionConfig c;
    c.world.homeVillage = true;
    c.world.homeType = type;
    JobSystem jobs{2};
    SimulationWorld sim(c, jobs), other(c, jobs);
    const Island home = *sim.world->islandInCell(0, 0);
    double slowest = 0.0;
    const auto spots = findsOn(sim, home, &slowest);
    std::array<int, kFindKindCount> count{};
    int buried = 0, hives = 0, together = 0;
    const std::string& id = sim.world->type(home).id;
    std::vector<Solid> solids;
    for (const FindSpot& s : spots) {
        ++count[static_cast<size_t>(s.kind)], hives += s.hive;
        const glm::vec2 at{s.position.x, s.position.z};
        const float ground = sim.world->height(at);
        buried += s.hive || s.pool ? s.position.y < ground - 0.05f : std::abs(s.position.y - ground) > 0.05f || ground < 0.1f;
        for (const FindSpot& o : spots) together += &o != &s && o.target() == s.target() && glm::length(o.position - s.position) < 2.0f * kItemReach + 1.0f;
        const FindType& t = findType(s.kind);
        if (!t.island.empty() && t.island != id) check(false, t.id + " does not grow here");
    }
    std::printf("  %s, %.0f m across: %zu finds, %d at hives, slowest look %.1f ms\n   ", id.c_str(), d(2.0f * home.radius), spots.size(), hives, slowest);
    for (size_t k = 0; k < kFindKindCount; ++k)
        if (const FindType& t = findType(static_cast<FindKind>(k)); t.island.empty() || t.island == id) {
            std::printf(" %s %d", t.id.c_str(), count[k]);
            if (t.lives <= 0.0f || count[static_cast<size_t>(FindKind::Starfish)] > 0) check(count[k] >= (t.lives > 0.0f ? 1 : 2), "there is " + t.name); // not every island has rock pools
        }
    std::printf("\n");
    check(buried == 0, "everything lies on the ground, on land");
    check(together == 0, "no two in reach that a server could take for each other");
    check((hives >= 3) == (id == "temperate"), "beehives on temperate islands");
    int temperate = 0, kept = 0;
    std::vector<Island> islands;
    sim.world->islandsInBox(home.center - 14000.0f, home.center + 14000.0f, islands);
    for (const Island& i : islands) {
        if (sim.world->type(i).id != "temperate" || temperate == 14) continue;
        ++temperate, kept += !layoutIsland(*sim.world, i).hives.empty();
    }
    std::printf("  hives on %d of %d temperate islands\n", kept, temperate);
    check(temperate > 4 && 2 * kept > temperate, "most of them");
    const auto again = findsOn(other, home);
    check(std::ranges::equal(spots, again, [](const FindSpot& a, const FindSpot& b) { return a.key == b.key && a.kind == b.kind && a.position == b.position; }), "the same for everybody");
}

// Rock pools lie on the beaches of temperate islands. They hold water, and one can wade in them.
void rockPools() {
    SessionConfig c;
    c.world.homeType = 1;
    JobSystem jobs{2};
    SimulationWorld sim(c, jobs);
    const WorldGenerator& world = *sim.world;
    std::vector<Island> islands;
    world.islandsInBox(glm::vec2(-14000.0f), glm::vec2(14000.0f), islands);
    std::ranges::sort(islands, {}, [](const Island& i) { return glm::length(i.center); });
    int temperate = 0, with = 0, elsewhere = 0, pools = 0, dry = 0, drowned = 0, waters = 0, lodged = 0;
    std::map<uint32_t, int> looked;
    for (const Island& i : islands) {
        if (++looked[i.type] > 14) continue;
        const IslandLayout layout = layoutIsland(world, i);
        const bool home = world.type(i).id == "temperate";
        temperate += home, with += home && !layout.rockPools.empty(), elsewhere += !home && !layout.rockPools.empty();
        for (const PlacedProp& p : layout.props) waters += propDef(p.kind).water && p.kind != PropKind::PaddyWater;
        for (const RockPool& pool : layout.rockPools) {
            ++pools;
            drowned += pool.foot.y < 0.2f;
            for (int k = 0; k < 24; ++k)
                for (const float t : {0.0f, 0.4f, 0.7f, 0.9f}) {
                    const glm::vec3 bed = poolToWorld(pool, poolPoint(pool.size, 0.2618f * static_cast<float>(k), t));
                    dry += world.height(i, {bed.x, bed.z}) > bed.y + 0.04f;
                }
            for (const PlacedProp& p : layout.props)
                if (houseType(p.kind)) lodged += glm::length(glm::vec2(p.instance.positionScale.x - pool.foot.x, p.instance.positionScale.z - pool.foot.z)) < 6.0f;
        }
    }
    std::printf("  %d pools; on %d of %d temperate islands, %d others\n", pools, with, temperate, elsewhere);
    check(temperate > 4 && 2 * with > temperate && elsewhere == 0, "on most temperate islands, and only there");
    check(waters == pools, "each has its water");
    check(dry == 0, "no sand comes through the bed");
    check(drowned == 0 && lodged == 0, "above the sea, and not in a house");

    const Island home = *world.islandInCell(0, 0);
    const auto town = sim.colliders->layout(home);
    check(!town->rockPools.empty(), "the first island of this world has some");
    std::vector<BoatState> none;
    const PlayerEnvironment env{none, *sim.sea, world, *sim.colliders, {}};
    int in = 0, out = 0, walks = 0;
    for (const RockPool& pool : town->rockPools)
        for (int side = 0; side < 4; ++side) {
            const float a = 1.5708f * static_cast<float>(side) + 0.4f;
            PlayerState p;
            const glm::vec2 from = glm::vec2(pool.foot.x, pool.foot.z) + (kPoolRadius[pool.size] + 1.3f) * glm::vec2(std::sin(a), std::cos(a));
            p.position = {from.x, std::max(world.height(from), pool.foot.y) + 1.2f, from.y};
            sim.prefetch(p.position, true);
            const auto walk = [&](float yaw, int steps, float forward) {
                for (int k = 0; k < steps; ++k) {
                    PlayerInput input;
                    input.yaw = yaw, input.moveY = forward;
                    stepPlayer(p, input, env, kPlayerStep);
                }
            };
            const auto away = [&] { return glm::length(glm::vec2(p.position.x - pool.foot.x, p.position.z - pool.foot.z)); };
            walk(a + 3.14159f, 40, 0.0f);
            for (int k = 0; k < 240 && away() > 0.25f; ++k) walk(a + 3.14159f, 1, 1.0f);
            ++walks;
            in += away() < 0.6f && p.position.y < pool.foot.y + kPoolWater;
            walk(a, 200, 1.0f);
            out += away() > kPoolRadius[pool.size];
        }
    std::printf("  walked into them %d and out %d of %d times\n", in, out, walks);
    check(10 * in >= 9 * walks && 10 * out >= 9 * walks, "people can step in, and out again");
}

// Small creatures: slow ones by hand, quick ones with a net, by those who don't run.
void catching() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.world.homeType = 1;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    const auto spots = findsOn(t.sim, home);
    const auto atHour = [&](double hour, double after) {
        double time = after;
        while (std::abs(std::fmod(t.sim.clock.hoursAt(time), 24.0) - hour) > 0.1) time += 1.0;
        t.sim.sea->setTime(time);
    };
    atHour(12.0, 0.0);
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    a.fitOut(boats);
    PlayerState p;
    p.grounded = true;
    std::vector<Adventure::Person> people{{1, &p}};
    const auto step = [&](uint16_t pressed = 0, uint16_t target = 0) {
        PlayerInput in;
        in.frame = 1, in.buttons = pressed, in.target = target, in.yaw = p.yaw, in.pitch = p.pitch, in.tool = static_cast<uint8_t>(p.tool);
        t.sim.sea->setTime(t.sim.sea->time() + static_cast<double>(kPlayerStep));
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
    };
    const auto face = [&](const FindSpot& s, glm::vec3 off = glm::vec3(0.0f)) { // from a step away
        const glm::vec3 at = findNow(t.sim, s, t.sim.sea->time()).position;
        p.position = {at.x + 1.1f, std::max(t.sim.world->height({at.x + 1.1f, at.z}), s.pool ? s.position.y : -9.0f), at.z};
        const glm::vec3 to = at + off - p.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        p.yaw = std::atan2(to.x, to.z), p.pitch = std::atan2(to.y, std::hypot(to.x, to.z));
    };
    const auto swing = [&](const FindSpot& s, glm::vec3 off = glm::vec3(0.0f)) {
        face(s, off), step(buttons::Act);
        for (int k = 0; k < 45; ++k) face(s, off), step();
    };
    const auto wait = [&](double seconds) { t.sim.sea->setTime(t.sim.sea->time() + seconds), step(); };
    const auto first = [&](FindKind kind, size_t n = 0) -> const FindSpot& {
        for (const FindSpot& s : spots)
            if (s.kind == kind && n-- == 0) return s;
        std::printf("  too few of kind %d\n", static_cast<int>(kind));
        std::exit(1);
    };
    const auto shy = [&](const FindSpot& s) { return std::ranges::contains(a.state().startled, s.key, &Startled::key); };

    const FindSpot butterfly = first(FindKind::PeacockButterfly);
    face(butterfly), step(buttons::Grab, butterfly.target()), step();
    check(!a.forage().found(butterfly.kind), "a butterfly can't be had by hand");
    p.tool = Tool::Hands, swing(butterfly);
    check(!a.forage().found(butterfly.kind), "nor without the net");
    p.tool = Tool::Net;
    swing(butterfly, {0.0f, 1.3f, 0.0f});
    check(!a.forage().found(butterfly.kind) && shy(butterfly), "a miss frightens it");
    swing(butterfly);
    check(!a.forage().found(butterfly.kind), "then it is out of reach");
    wait(kShySeconds + 1.0);
    check(!shy(butterfly), "it calms down");
    swing(butterfly);
    check(a.forage().have(butterfly.kind) == 1 && a.forage().found(butterfly.kind) && !present(t.sim, butterfly), "and is caught");

    const FindSpot second = first(FindKind::PeacockButterfly, 1);
    face(second), p.velocity = {3.2f, 0.0f, 0.0f};
    for (int k = 0; k < 12; ++k) step();
    check(!shy(second), "it doesn't mind people who walk");
    p.velocity = {5.6f, 0.0f, 0.0f};
    for (int k = 0; k < 12; ++k) step();
    check(shy(second), "but those who run");
    p.velocity = glm::vec3(0.0f);

    const FindSpot firefly = first(FindKind::Firefly);
    check(!present(t.sim, firefly), "no fireflies at noon");
    swing(firefly);
    check(!a.forage().found(firefly.kind), "none to catch either");
    atHour(23.0, t.sim.sea->time()), step();
    check(present(t.sim, firefly) && !present(t.sim, first(FindKind::PeacockButterfly, 2)), "at night they are up, and butterflies asleep");
    swing(firefly);
    check(a.forage().found(firefly.kind), "and can be caught");

    // Both pages of creatures, as far as they live here
    int caught = 0, kinds = 0, tries = 0;
    for (size_t k = 0; k < kFindKindCount; ++k) {
        const auto kind = static_cast<FindKind>(k);
        const FindType& type = findType(kind);
        if (type.page.empty() || (!type.island.empty() && type.island != "temperate") || std::ranges::none_of(spots, [&](const FindSpot& s) { return s.kind == kind; })) continue;
        ++kinds;
        const FindSpot& s = first(kind);
        atHour(type.hours == UpAt::Night ? 23.0 : 12.0, t.sim.sea->time()), step();
        for (int go = 0; go < 6 && !a.forage().found(kind); ++go, ++tries) {
            wait(kShySeconds + 1.3);
            if (type.net) p.tool = Tool::Net, swing(s);
            else p.tool = Tool::Hands, face(s), step(buttons::Grab, s.target()), step();
        }
        if (!a.forage().found(kind)) std::printf("  %s got away\n", type.id.c_str());
        caught += a.forage().found(kind);
    }
    std::printf("  caught %d of %d kinds in %d tries\n", caught, kinds, tries);
    check(kinds >= 14 && caught == kinds, "all that live here can be caught");
    check(a.state().startled.size() <= kMaxStartled, "not too many to send");
    const auto& pages = bookPages();
    check(std::ranges::contains(pages, std::string("bugs"), [](const BookPage& b) { return std::string(b.island); }) && std::ranges::contains(pages, std::string("pools"), [](const BookPage& b) { return std::string(b.island); }), "they have pages in the book");
    WorldSave w, back;
    w.adventure = a.save();
    check(decodeWorldSave(encodeWorldSave(w), back) == LoadResult::Loaded && back.adventure.forage && back.adventure.forage->book == a.forage().book, "and are kept");
}

// The volcanic, the snowy and the cherry blossom islands: their ground, what stands on it and what it does.
glm::quat asQuat(const glm::vec4& r) { return {r.w, r.x, r.y, r.z}; }

void farIslands() {
    JobSystem jobs{2};
    for (int type = 2; type <= 4; ++type) {
        SessionConfig c;
        c.world.homeType = type;
        const WorldGenerator world(c.world);
        std::vector<Island> islands;
        world.islandsInBox(glm::vec2(-9000.0f), glm::vec2(9000.0f), islands);
        int looked = 0, smoking = 0, springs = 0, floes = 0, ponds = 0, streamsUp = 0, inTown = 0, wet = 0, withRice = 0, fields = 0, buried = 0, hollow = 0, flooded = 0;
        for (const Island& i : islands) {
            if (i.type != static_cast<uint32_t>(type) || looked == 24) continue;
            ++looked;
            const IslandLayout layout = layoutIsland(world, i);
            ponds += !layout.ponds.empty();
            const int before = fields;
            for (const PlacedProp& p : layout.props) {
                flooded += p.kind == PropKind::PaddyWater;
                if (p.kind == PropKind::PaddyYoung || p.kind == PropKind::PaddyLush) {
                    ++fields;
                    const glm::vec3 o{p.instance.positionScale};
                    for (const float x : {-0.9f, 0.0f, 0.9f})
                        for (const float z : {-0.9f, 0.0f, 0.9f}) {
                            const glm::vec3 q = o + asQuat(p.instance.rotation) * glm::vec3(x * kPaddyHalf.x, 0.0f, z * kPaddyHalf.y);
                            const float ground = world.height(i, {q.x, q.z}) - o.y;
                            buried += ground > kPaddyMud + 0.12f, hollow += ground < kPaddyFoot;
                        }
                }
                smoking += p.kind == PropKind::CraterSmoke, springs += p.kind == PropKind::HotSpring;
                const glm::vec3 at{p.instance.positionScale};
                if (p.kind == PropKind::HotSpring || p.kind == PropKind::KoiPond)
                    for (int k = 0; k < 12; ++k) wet += world.height(i, glm::vec2(at.x, at.z) + 1.9f * glm::vec2(std::cos(0.52f * static_cast<float>(k)), std::sin(0.52f * static_cast<float>(k)))) > at.y + 0.2f;
            }
            withRice += fields > before;
            if (i.craterRadius <= 0.0f) continue;
            check(world.lava(i, i.crater) > 0.0f && std::abs(world.height(i, i.crater) - i.lavaLevel) < 0.6f, "the crater holds lava, level");
            float rim = 1e9f;
            for (int k = 0; k < 24; ++k) rim = std::min(rim, world.height(i, i.crater + 1.05f * i.craterRadius * glm::vec2(std::cos(0.262f * static_cast<float>(k)), std::sin(0.262f * static_cast<float>(k)))));
            check(rim > i.lavaLevel + 1.0f, "below its rim");
            for (uint32_t s = 0; s < i.streamCount; ++s)
                for (float r = 1.1f * i.craterRadius; r < i.radius; r += 6.0f) streamsUp += world.height(i, WorldGenerator::lavaStream(i, s, r + 12.0f)) > world.height(i, WorldGenerator::lavaStream(i, s, r)) + 1.5f;
            for (const PlacedProp& h : layout.props) inTown += houseType(h.kind) && world.lava(i, {h.instance.positionScale.x, h.instance.positionScale.z}) > -2.0f;
            int thrown = 0, eruptions = 0;
            for (double t = 0.0; t < 3000.0; t += 5.0) eruptions += eruptionAt(i, t).has_value();
            for (const LavaBomb& b : lavaBombs(world, i, 7)) {
                const glm::vec3 end = b.at(b.start + b.flight);
                ++thrown;
                check(std::abs(end.y - std::max(world.height(i, {end.x, end.z}), -0.3f)) < 2.5f, "a rock comes down on the ground");
            }
            check(thrown >= 16 && eruptions > 20 && eruptions < 120, "it throws rocks now and then");
        }
        const Island home = *world.islandInCell(0, 0);
        const std::vector<Island> alone{home};
        const std::vector<std::shared_ptr<const IslandLayout>> layouts{std::make_shared<const IslandLayout>(layoutIsland(world, home))};
        const float reach = 1.3f * home.radius;
        int burnt = 0;
        for (float z = -reach; z < reach; z += 64.0f)
            for (float x = -reach; x < reach; x += 64.0f) {
                Heightfield heights;
                heights.resolution = 35, heights.origin = home.center + glm::vec2(x, z) - 2.0f, heights.size = 68.0f;
                heights.heights.resize(35 * 35);
                world.fillHeightfield(heights, 0, heights.resolution);
                ChunkScatter chunk;
                scatterChunk(world, heights, home.center + glm::vec2(x, z), 64.0f, alone, layouts, chunk);
                for (const PropInstance& ice : chunk.instances[static_cast<size_t>(PropKind::IceFloe)]) {
                    ++floes;
                    const glm::vec2 at{ice.positionScale.x, ice.positionScale.z};
                    for (const IslandLayout::Pier& pier : layouts[0]->piers) check(std::abs(glm::dot(at - glm::vec2(pier.root.x, pier.root.z), glm::vec2(-pier.way.y, pier.way.x))) > 10.0f || glm::length(at - glm::vec2(pier.root.x, pier.root.z)) > pier.length + 30.0f, "no ice at the piers");
                }
                for (const PropKind plant : {PropKind::Grass, PropKind::Fern, PropKind::JungleTree, PropKind::Bush0})
                    for (const PropInstance& i : chunk.instances[static_cast<size_t>(plant)]) burnt += world.lava(home, {i.positionScale.x, i.positionScale.z}) > 0.0f;
            }
        check(burnt == 0, "nothing grows in lava");
        std::printf("  %s: %d islands, %d smokes, %d springs, %d ponds, streams climb %d times\n", world.params().types[static_cast<size_t>(type)].id.c_str(), looked, smoking, springs, ponds, streamsUp);
        std::printf("  rice on %d of them: %d fields, %d corners under the ground, %d above it\n", withRice, fields, buried, hollow);
        check(looked >= 3, "there are some");
        check((withRice > 0) == (type == 4) && withRice < looked, "rice on some of the cherry islands");
        check(buried == 0 && hollow == 0 && flooded == fields, "the fields lie on the ground, under water");
        check(wet == 0, "no ground sticks out of a pool");
        check(inTown == 0, "no lava in town");
        check(streamsUp <= looked, "lava runs downhill");
        check((smoking > 0) == (type == 2) && (springs >= looked) == (type == 2), "volcanoes smoke, and warm the springs");
        check((ponds > 0) == (type == 4), "koi ponds under the cherry trees");
        check((floes > 0) == (type == 3), "ice on the northern sea");
    }
    // Lava is hot: nobody can stand on it. It does no harm.
    SessionConfig c;
    c.world.homeType = 2;
    SimulationWorld sim(c, jobs);
    const Island home = *sim.world->islandInCell(0, 0);
    check(sim.world->lava(home.crater) && !sim.world->lava(home.crater + glm::vec2(0.9f * home.craterRadius, 0.0f)), "one can ask about it anywhere");
    for (double t = 0.0; t < 1000.0; t += 1.0)
        if (const auto e = eruptionAt(home, t)) {
            std::printf("  the first eruption of the first volcano: after %.0f s (--clock)\n", t);
            break;
        }
    Adventure a(3);
    PlayerState p;
    std::vector<BoatState> none;
    const PlayerEnvironment env{none, *sim.sea, *sim.world, *sim.colliders, {}};
    const auto step = [&](uint16_t pressed, uint16_t target, float walk = 0.0f) {
        PlayerInput in;
        in.yaw = p.yaw, in.pitch = p.pitch, in.buttons = pressed, in.target = target, in.moveY = walk;
        stepPlayer(p, in, env, kPlayerStep);
        a.act(1, p, in, none, sim);
    };
    p.position = {home.crater.x, home.lavaLevel + 0.5f, home.crater.y};
    sim.prefetch(p.position, true);
    int stood = 0, hops = 0;
    float highest = 0.0f;
    for (int i = 0; i < 600; ++i) {
        const float before = p.velocity.y;
        step(0, 0);
        stood += p.grounded, hops += p.velocity.y > 4.0f && before < 2.0f, highest = std::max(highest, p.position.y - home.lavaLevel);
    }
    std::printf("  hopped %d times on the lava, up to %.1f m\n", hops, d(highest));
    check(hops >= 4 && highest < 3.5f && stood < 60, "hops about on lava");
    // A hot bath
    int baths = 0;
    const auto town = sim.colliders->layout(home);
    std::vector<Solid> solids;
    for (const PlacedProp& prop : town->props) {
        if (prop.kind != PropKind::HotSpring) continue;
        const glm::vec3 at{prop.instance.positionScale};
        sim.prefetch(at, true);
        sim.colliders->gather({at.x, at.z}, 4.0f, solids);
        const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
        for (size_t i = 0; i < uses().size(); ++i) {
            if (uses()[i].kind || uses()[i].prop != PropKind::HotSpring) continue;
            const auto from = reachUse(i, 0, at, yaw, {1.9f, 0.50f, 1.9f}, at.y, {}, {}, sim, solids);
            if (!from) continue;
            p = *from;
            step(0, 0);
            const auto what = findInteraction(1, p, a.state().items, a.ships(), none, sim);
            if (!what || what->kind != Interaction::Kind::Use) continue;
            step(buttons::Grab, what->target);
            for (int k = 0; k < 30; ++k) step(0, 0);
            const bool in = p.use == i + 1 && glm::length(glm::vec2(p.position.x - at.x, p.position.z - at.z)) < 1.9f;
            step(buttons::Jump, 0);
            for (int k = 0; k < 60; ++k) step(0, 0);
            baths += in && p.use == 0 && p.position.y > sim.world->height(glm::vec2(p.position.x, p.position.z)) - 0.1f;
        }
    }
    std::printf("  %d places in hot springs\n", baths);
    check(baths >= 4, "the hot springs can be bathed in");
}

// The village of a cherry island: its people have work in houses of paper, and one can cross the koi pond.
void paperVillage() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.world.homeType = 4;
    c.world.villageHouses = {20, 24};
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    const auto town = t.sim.colliders->layout(home);
    const auto life = t.sim.colliders->life(home, true);
    std::map<std::string, int> jobs;
    int asleep = 0, inWalls = 0, looked = 0;
    std::vector<Solid> solids;
    for (size_t i = 0; i < life->people.size(); ++i) {
        ++jobs[life->people[i].job().name];
        bool slept = false;
        for (double time = 0.0; time < 24.0 * 60.0; time += 1.0) {
            const VillagerPose p = life->pose(i, time, c.clock());
            slept |= p.lying, ++looked;
            if (!p.walking || p.position.y < 0.3f) continue;
            solids.clear();
            t.sim.colliders->gather({p.position.x, p.position.z}, 0.5f, solids);
            for (const Solid& s : solids) {
                const glm::vec2 q = glm::abs(s.toLocal({p.position.x, p.position.z}));
                if (s.top() < p.position.y + 0.50f || s.bottom() > p.position.y + 1.3f || q.x > s.half.x - 0.02f || q.y > s.half.z - 0.02f) continue;
                ++inWalls;
                break;
            }
        }
        asleep += slept;
    }
    for (const auto& [name, count] : jobs) std::printf("  %d x %s\n", count, name.c_str());
    std::printf("  %zu people, %d of them sleep lying down, %d times in the way of furniture\n", life->people.size(), asleep, inWalls);
    check(life->people.size() >= 12 && jobs.size() >= 6, "many trades in the village");
    check(asleep * 10 >= static_cast<int>(life->people.size()) * 8, "they sleep on the mats");
    check(inWalls * 200 < looked, "nobody walks through walls"); // as in villagers()

    const auto bridge = std::ranges::find(town->props, PropKind::ArchedBridge, &PlacedProp::kind);
    if (bridge == town->props.end()) return check(false, "a bridge over the pond");
    const glm::vec3 at{bridge->instance.positionScale}, way = asQuat(bridge->instance.rotation) * glm::vec3(0, 0, 1);
    t.sim.prefetch(at, true);
    const std::vector<BoatState> none;
    const PlayerEnvironment env{none, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}};
    PlayerState p;
    p.position = at - way * 5.2f;
    p.position.y = t.sim.world->height(glm::vec2(p.position.x, p.position.z)) + 0.1f;
    float highest = 0.0f;
    for (int i = 0; i < 420 && glm::dot(p.position - at, way) < 4.6f; ++i) {
        PlayerInput in;
        in.yaw = std::atan2(way.x, way.z), in.moveY = 1.0f;
        stepPlayer(p, in, env, kPlayerStep);
        highest = std::max(highest, p.position.y - at.y);
    }
    std::printf("  over the bridge: %.2f m up, %.1f m past the middle\n", d(highest), d(glm::dot(p.position - at, way)));
    check(highest > 0.9f && highest < 1.3f && glm::dot(p.position - at, way) >= 4.6f, "one walks over the bridge");
}

void gathering() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.world.homeType = 1;
    c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
    Tank t(c);
    const Island home = *t.sim.world->islandInCell(0, 0);
    const auto spots = findsOn(t.sim, home);
    const auto atHour = [&](double hour, double after) {
        double time = after;
        while (std::abs(std::fmod(t.sim.clock.hoursAt(time), 24.0) - hour) > 0.1) time += 1.0;
        t.sim.sea->setTime(time);
    };
    atHour(12.0, 0.0);
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    a.fitOut(boats);
    PlayerState p;
    p.grounded = true;
    std::vector<Adventure::Person> people{{1, &p}};
    std::vector<AdventureEvent> events;
    uint16_t seen = 0;
    const auto step = [&](PlayerInput in) {
        in.frame = 1;
        a.act(1, p, in, boats, t.sim);
        a.step(people, boats, t.sim, kPlayerStep);
        for (const AdventureEvent& e : a.state().events)
            if (static_cast<int16_t>(e.sequence - seen) > 0) events.push_back(e), seen = e.sequence;
    };
    const auto order = [&](Order what, uint8_t which) {
        PlayerInput in;
        in.buttons = buttons::Order, in.target = orderFor(what, which);
        step(in), step({});
    };
    const auto told = [&](EventKind kind) { return std::ranges::contains(events, kind, &AdventureEvent::kind); };
    const auto gather = [&](const FindSpot& s) {
        PlayerInput in;
        in.buttons = buttons::Grab, in.target = s.target();
        p.position = s.position + glm::vec3(0.6f, s.hive ? -kHiveHeight : 0.0f, 0.6f);
        const glm::vec3 to = s.position + glm::vec3(0.0f, 0.1f, 0.0f) - p.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        p.yaw = std::atan2(to.x, to.z), p.pitch = std::atan2(to.y, std::hypot(to.x, to.z));
        in.yaw = p.yaw, in.pitch = p.pitch;
        step(in), step({});
    };
    const auto first = [&](FindKind kind, size_t n = 0) -> const FindSpot& {
        for (const FindSpot& s : spots)
            if (s.kind == kind && n-- == 0) return s;
        std::printf("  too few of kind %d\n", static_cast<int>(kind));
        std::exit(1);
    };
    const FindSpot apple = first(FindKind::Apple);
    gather(apple);
    check(a.forage().have(FindKind::Apple) == 1 && a.forage().found(FindKind::Apple) && told(EventKind::Gathered) && (events.back().value & kFirstOfItsKind), "an apple goes into the basket and the book");
    gather(apple);
    check(a.forage().have(FindKind::Apple) == 1, "and is gone");
    order(Order::EatFind, static_cast<uint8_t>(FindKind::Apple));
    check(a.forage().have(FindKind::Apple) == 0 && p.fed > 0.0f && a.forage().found(FindKind::Apple), "it can be eaten, and stays in the book");
    order(Order::EatFind, static_cast<uint8_t>(FindKind::Apple));
    check(a.forage().have(FindKind::Apple) == 0, "but only once");
    PlayerState far = p;
    p.position += glm::vec3(30.0f, 0.0f, 0.0f);
    PlayerInput cheat;
    cheat.buttons = buttons::Grab, cheat.target = first(FindKind::Lavender).target();
    step(cheat), step({});
    check(!a.forage().found(FindKind::Lavender), "nothing from far away");
    p = far;

    // Bees: by day they come after the thief, until they are shaken off
    const FindSpot comb = first(FindKind::Honeycomb), second = first(FindKind::Honeycomb, 1);
    gather(comb);
    check(a.forage().have(FindKind::Honeycomb) == 1 && a.state().swarms.size() == 1, "one honeycomb, and the bees after them");
    gather(second);
    check(a.forage().have(FindKind::Honeycomb) == 1, "no more of it with bees around");
    p.mode = PlayerMode::Swim, step({}), p.mode = PlayerMode::Walk;
    check(a.state().swarms.empty(), "they don't follow into the water");
    atHour(23.0, t.sim.sea->time());
    gather(second);
    check(a.forage().have(FindKind::Honeycomb) == 4 && a.state().swarms.empty(), "asleep at night: three at once");

    // It grows again
    const double taken = t.sim.sea->time();
    gather(first(FindKind::Mushroom));
    check(a.forage().have(FindKind::Mushroom) == 1 && !t.sim.picked.empty(), "a mushroom");
    t.sim.sea->setTime(taken + kGrowSeconds + 5.0), step({});
    check(t.sim.picked.empty(), "after a while everything has grown again");
    gather(apple);
    check(a.forage().have(FindKind::Apple) == 1, "apples too");

    // The page
    const uint32_t gold = a.state().gold;
    for (size_t k = 0; k < kFindKindCount; ++k)
        if (const auto kind = static_cast<FindKind>(k); onPage(kind, bookPages()[0]) && !a.forage().found(kind)) {
            check(!told(EventKind::PageFilled), "the page is not full yet");
            atHour(23.0, t.sim.sea->time()), gather(first(kind));
        }
    check(told(EventKind::PageFilled) && a.state().gold == gold + bookPages()[0].reward && a.forage().pages == 1, "a full page earns its reward");

    // Selling
    const auto town = t.sim.colliders->layout(home);
    const auto merchant = std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
    if (merchant == town->people.end()) return check(false, "there is a merchant");
    atHour(12.0, t.sim.sea->time());
    const uint32_t before = a.state().gold;
    const uint8_t combs = a.forage().have(FindKind::Honeycomb);
    order(Order::SellFind, static_cast<uint8_t>(FindKind::Honeycomb));
    check(a.state().gold == before, "nobody buys it in the woods");
    p.position = merchant->position + glm::vec3(std::sin(merchant->yaw), 0.0f, std::cos(merchant->yaw)) * 1.2f;
    const uint16_t price = findPrice(FindKind::Honeycomb, home, t.sim, a.state().standings);
    order(Order::SellFind, static_cast<uint8_t>(FindKind::Honeycomb));
    check(a.state().gold == before + price && a.forage().have(FindKind::Honeycomb) == combs - 1, "a merchant buys one");
    order(Order::SellFind, static_cast<uint8_t>(static_cast<unsigned>(FindKind::Honeycomb) | kAllOfThem));
    check(a.state().gold == before + static_cast<uint32_t>(price) * combs && a.forage().have(FindKind::Honeycomb) == 0, "or all of them");
    check(findPrice(FindKind::Coconut, home, t.sim) > findType(FindKind::Coconut).price && findPrice(FindKind::Scallop, home, t.sim) == findType(FindKind::Scallop).price, "and pays more for what does not grow here");

    // Kept
    gather(first(FindKind::Clover, 1));
    WorldSave w, back;
    w.adventure = a.save();
    const auto bytes = encodeWorldSave(w);
    check(decodeWorldSave(bytes, back) == LoadResult::Loaded && back.adventure.forage && encodeWorldSave(back) == bytes, "it all comes back from the file");
    for (const bool same : {true, false}) {
        Adventure b(4);
        b.restore(back.adventure, same);
        check(b.forage().basket == a.forage().basket && b.forage().book == a.forage().book && b.forage().pages == a.forage().pages && b.forage().revision > a.forage().revision, "the basket and the book");
        check(b.forage().picked.size() == (same ? a.forage().picked.size() : 0) && !a.forage().picked.empty(), "and what is gone, in the same world");
    }
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(w, 5), old) == LoadResult::Loaded && !old.adventure.forage, "an older file is still read");
}

// Two of a crew: what one picks is gone for the other, and in the basket of both.
void sharedForaging() {
    SessionConfig c;
    c.world.homeVillage = true;
    c.docked = true;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.04f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    std::array<PlayerControls, 2> controls;
    auto run = [&](double seconds, const std::function<bool()>& until = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            for (size_t k = 0; k < 2; ++k) clients[k].update(0.01f, controls[k]), controls[k].use = false, controls[k].look = {}, controls[k].order = 0;
            if (until && until()) return true;
        }
        return false;
    };
    if (!run(20.0, [&] { return clients[0].playing() && clients[1].playing() && clients[0].simulation() && clients[1].forage().revision > 0; })) return check(false, "both get in");
    for (const GameClient& one : clients) giveEverything(server, one.id());
    const Island home = *clients[0].world()->islandInCell(0, 0);
    SimulationWorld mine(c, jobs);
    std::optional<FindSpot> spot;
    for (const FindSpot& s : findsOn(mine, home))
        if (!s.hive && s.position.y > 2.0f && clients[0].world()->normal({s.position.x, s.position.z}).y > 0.985f) spot = s;
    if (!spot) return check(false, "there is something to gather");
    const auto ashore = [&](size_t k, glm::vec3 to) {
        server.movePlayer(clients[k].id(), to, uint16_t{0}); // not by way of the ship: she moves
    };
    const auto look = [&](size_t k) {
        const glm::vec3 to = spot->position + glm::vec3(0.0f, 0.1f, 0.0f) - clients[k].predicted().position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        controls[k].look = {std::remainder(std::atan2(to.x, to.z) - clients[k].lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - clients[k].lookPitch()};
    };
    ashore(0, spot->position + glm::vec3(0.9f, 0.3f, 0.0f)), ashore(1, spot->position + glm::vec3(-0.9f, 0.3f, 0.0f));
    const auto sees = [&](size_t k) { return clients[k].interaction() && clients[k].interaction()->kind == Interaction::Kind::Gather && clients[k].interaction()->target == spot->target(); };
    check(run(15.0, [&] { look(0), look(1); return sees(0) && sees(1); }), "both see it");
    controls[0].use = true;
    check(run(3.0, [&] { return clients[0].forage().found(spot->kind) && clients[1].forage().found(spot->kind); }), "both have it in the book");
    run(0.3);
    check(!sees(0) && !sees(1), "and it is gone for both");
    check(clients[1].forage().have(spot->kind) == 1 && server.save().adventure.forage->have(spot->kind) == 1, "one in the basket");

    // With the net: one catches, both have it
    std::optional<FindSpot> quick;
    for (const FindSpot& s : findsOn(mine, home))
        if (findType(s.kind).net && !s.pool && s.position.y > 2.0f && !clients[0].forage().found(s.kind) && present(*clients[0].simulation(), s) && clients[0].world()->normal({s.position.x, s.position.z}).y > 0.97f) { quick = s; break; }
    if (!quick) return check(false, "there is something to catch");
    ashore(0, quick->position + glm::vec3(1.2f, 0.3f, 0.0f)), ashore(1, quick->position + glm::vec3(8.0f, 0.5f, 0.0f));
    controls[0].tool = Tool::Net;
    int ticks = 0;
    const bool both = run(30.0, [&] {
        const glm::vec3 at = findNow(*clients[0].simulation(), *quick, clients[0].adventure().time).position, to = at - clients[0].predicted().position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        controls[0].look = {std::remainder(std::atan2(to.x, to.z) - clients[0].lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - clients[0].lookPitch()};
        controls[0].act = ++ticks > 200 && ticks % 200 < 10;
        if (ticks % 200 == 20 && glm::length(to) > 2.6f) ashore(0, at + glm::vec3(1.2f, 0.3f, 0.0f));
        return clients[0].forage().found(quick->kind) && clients[1].forage().found(quick->kind);
    });
    check(both, "a catch is in the book of both");
}

// In a new world the first player picks the ship, at the pier of a big town; nobody else can.
void chosenShip() {
    SessionConfig c = game::makeSessionConfig({});
    c.docked = true;
    check(c.chooseShip && !game::makeSessionConfig({.ship = "sloop"}).chooseShip, "players choose, unless the command line has");
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    size_t here = 1;
    const auto run = [&](float seconds, const std::function<bool()>& until = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
            for (size_t k = 0; k < here; ++k) clients[k].update(0.01f, {});
            nextStep();
            if (until && until()) return true;
        }
        return false;
    };
    clients[0].connect({0x7f000001, server.port()}, "First");
    if (!run(10.0f, [&] { return clients[0].playing(); })) return check(false, "somebody plays");
    here = 2;
    clients[1].connect({0x7f000001, server.port()}, "Second");
    if (!run(10.0f, [&] { return clients[1].playing(); })) return check(false, "and another");
    check(clients[0].choosing() == clients[0].id() && clients[1].choosing() == clients[0].id(), "the first is asked, and the other knows");

    const auto island = clients[0].world()->islandInCell(0, 0);
    const IslandLayout town = layoutIsland(*clients[0].world(), *island);
    const auto houses = std::ranges::count_if(town.props, [](const PlacedProp& p) { return houseType(p.kind) != nullptr; });
    const auto atPier = [&](uint16_t type) {
        const BoatState& b = clients[0].boats().front();
        return b.type == type && linesTied(b) > 0 && glm::length(glm::vec2(b.position.x, b.position.z) - glm::vec2(town.head->edge.x, town.head->edge.z)) < 40.0f;
    };
    std::printf("  %td houses\n", houses);
    check(houses == 50 + static_cast<std::ptrdiff_t>(town.stores) && town.stores >= 5 && town.head && atPier(1), "a town of fifty houses, and a ship at its pier");
    clients[1].chooseShip(0, true);
    run(0.6f);
    check(server.boatsAt(server.time()).front().type == 1 && clients[1].choosing() != 0, "the other cannot choose");
    clients[0].chooseShip(0, false);
    check(run(4.0f, [&] { return atPier(0); }) && clients[0].choosing() == clients[0].id(), "the one they look at lies at the pier");
    clients[0].chooseShip(2, false);
    run(0.05f);
    clients[0].chooseShip(0, true);
    check(run(4.0f, [&] { return clients[1].choosing() == 0 && atPier(0); }), "and the one they take stays");
    run(1.0f);
    check(clients[0].playing() && clients[0].predicted().boat == 1 && clients[1].predicted().boat == 1 && clients[0].boats().size() >= 4 && atPier(0), "with everybody aboard");
    clients[0].chooseShip(1, true);
    run(0.6f);
    check(server.boatsAt(server.time()).front().type == 0, "there is no second choice");

    // If the first one leaves before choosing, the next is asked.
    {
        GameServer left(c);
        if (!left.start(0)) return check(false, "server starts");
        auto first = std::make_unique<GameClient>(jobs);
        GameClient second(jobs);
        const auto both = [&](float seconds, const std::function<bool()>& until) {
            for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
                if (first) first->update(0.01f, {});
                second.update(0.01f, {});
                nextStep();
                if (until()) return true;
            }
            return false;
        };
        first->connect({0x7f000001, left.port()}, "First");
        both(10.0f, [&] { return first->playing(); });
        second.connect({0x7f000001, left.port()}, "Second");
        check(both(10.0f, [&] { return second.playing(); }) && second.choosing() == first->id(), "the first is asked");
        first.reset();
        check(both(10.0f, [&] { return second.choosing() == second.id(); }), "and the next, once they are gone");
    }
    int full = 0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        WorldParams p = c.world;
        p.seed = seed * 977;
        const WorldGenerator world(p);
        const IslandLayout l = layoutIsland(world, *world.islandInCell(0, 0));
        full += l.berth && std::ranges::count_if(l.props, [](const PlacedProp& q) { return houseType(q.kind) != nullptr; }) == 50 + static_cast<std::ptrdiff_t>(l.stores);
    }
    check(full == 12, "the town is that large in every world");

    // After a restart she is still theirs; a world nobody has come to yet still asks.
    WorldSave s;
    check(decodeWorldSave(encodeWorldSave(server.save()), s) == LoadResult::Loaded && s.shipChosen, "it is saved");
    GameServer next(c);
    check(next.resume(s) && next.start(0) && next.boatsAt(0.0).size() + next.save().boats.size() >= 2 && next.save().boats.front().type == 0 && next.save().shipChosen, "and kept");
    s.shipChosen = false;
    GameServer unasked(c);
    check(unasked.resume(s) && unasked.start(0) && !unasked.save().shipChosen, "or still to be made");
}

// Ships that players have furnished: their files, and what strangers might send instead.
void shipDesigns() {
    const auto named = [](const char* id) { return static_cast<uint16_t>(std::ranges::find(shipTypes(), id, &BoatType::id) - shipTypes().begin()); };
    const uint16_t bare = named("royal-clipper-bare"), full = named("royal-clipper");
    check(boatTypes()[bare].name != boatTypes()[full].name && deliveredWith(boatTypes()[bare]).empty() && deliveredWith(boatTypes()[full]).size() > 200, "she comes furnished, or empty");
    ShipDesign d = designOf(bare, deliveredWith(boatTypes()[full]));
    d.id = 77, d.name = "Sea Cloud";
    const std::vector<uint8_t> data = encodeDesign(d);
    const auto back = decodeDesign(data);
    std::printf("  %zu pieces in %zu bytes\n", d.pieces.size(), data.size());
    if (!back) return check(false, "a design can be read again");
    check(back->id == 77 && back->name == "Sea Cloud" && back->type == bare && back->pieces.size() == d.pieces.size(), "a design can be read again");
    bool same = true;
    for (size_t i = 0; i < d.pieces.size() && same; ++i) same = d.pieces[i].type == back->pieces[i].type && glm::length(d.pieces[i].position - back->pieces[i].position) < 0.002f;
    check(same && encodeDesign(*back) == data, "with every piece in its place");
    check(data.size() < kMaxDesignBytes, "and there is room to spare");

    size_t cut = 0;
    for (size_t n = 0; n < data.size(); n += 7) cut += decodeDesign(std::span(data).first(n)).has_value();
    check(cut == 0 && !decodeDesign({}), "half a design is none");
    std::mt19937 dice(5);
    bool safe = true;
    for (int i = 0; i < 3000; ++i) {
        std::vector<uint8_t> bad = data;
        for (int k = 0; k < 4; ++k) bad[dice() % (i % 2 ? 200 : bad.size())] = static_cast<uint8_t>(dice());
        const auto got = decodeDesign(bad);
        if (!got) continue;
        safe &= got->type < shipTypes().size() && got->pieces.size() <= kMaxFittings && !got->name.empty() && got->name.size() <= kMaxDesignName;
        for (const Fitting& f : got->pieces) safe &= f.type < itemTypes().size() && f.spec().furniture() && f.worth == 0 && std::abs(f.position.x) < 30.0f && std::abs(f.position.z) < 80.0f;
    }
    check(safe, "whatever arrives, it is a ship with furniture in her");
    ShipDesign odd = d;
    odd.pieces = {{.type = itemType("sofa") < itemTypes().size() ? itemType("sofa") : pieceType("sofa"), .position = {0.0f, 2.0f, 0.0f}}, {.type = pieceType("sofa"), .position = {0.0f, 2.0f, 400.0f}}, {.type = pieceType("sofa"), .position = {20.0f, 2.0f, 0.0f}}, {.type = 0, .position = {0.0f, 2.0f, 0.0f}}};
    const auto kept = decodeDesign(encodeDesign(odd));
    check(kept && kept->pieces.size() == 1, "nothing hangs in the air beside her, and no treasure comes with her");

    const TestFolder folder;
    const auto place = folder.path / "ships";
    check(game::savedDesigns(place).empty() && game::saveDesign(place, d) && game::savedDesigns(place).size() == 1, "she is saved");
    const uint64_t id = game::savedDesigns(place).front().design.id;
    d.pieces.pop_back();
    check(game::saveDesign(place, d) && game::savedDesigns(place).size() == 1 && game::savedDesigns(place).front().design.id == id && game::savedDesigns(place).front().design.pieces.size() == d.pieces.size(), "and saved over, as the same ship");
    d.name = "../../Other";
    check(game::saveDesign(place, d) && game::savedDesigns(place).size() == 2 && game::savedDesigns(place).front().design.id != id, "another name is another ship");
    { std::ofstream(place / "ship-broken.ship") << "nothing"; }
    check(game::savedDesigns(place).size() == 2, "a broken file does no harm");
    check(!game::saveDesign({}, d) && game::freeDesignName(game::savedDesigns(place), "Royal Clipper") == "My Royal Clipper", "and she gets a name if nobody thinks of one");
}

// Somebody brings a ship of their own to the game of somebody else.
void broughtShips() {
    SessionConfig c;
    c.docked = true;
    c.world.homeVillage = true;
    GameServer server(c);
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    auto host = std::make_unique<GameClient>(jobs), guest = std::make_unique<GameClient>(jobs);
    const auto run = [&](float seconds, const std::function<bool()>& until = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
            if (host) host->update(0.01f, {});
            if (guest) guest->update(0.01f, {});
            nextStep();
            if (until && until()) return true;
        }
        return false;
    };
    NetConditions rough;
    rough.loss = 0.15f;
    host->connect({0x7f000001, server.port()}, "Host");
    guest->connect({0x7f000001, server.port()}, "Guest", rough);
    if (!run(15.0f, [&] { return host->playing() && guest->playing(); })) return check(false, "both play");

    const auto named = [](const char* id) { return static_cast<uint16_t>(std::ranges::find(shipTypes(), id, &BoatType::id) - shipTypes().begin()); };
    const uint16_t bare = named("royal-clipper-bare"), full = named("royal-clipper");
    ShipDesign mine = designOf(bare, deliveredWith(boatTypes()[full]));
    mine.id = 4711, mine.name = "Sea Cloud";
    const auto brought = [&] { return static_cast<size_t>(std::ranges::count_if(server.save().boats, [](const BoatState& b) { return b.design != 0; })); };
    guest->bringShip(mine);
    check(run(10.0f, [&] { return !guest->bringing(); }) && guest->brought() == BringResult::Welcome, "a guest brings a ship, over a bad line");
    const auto hers = [&](const GameClient& who) { return std::ranges::find(who.ships(), std::string("Sea Cloud"), &FittedBoat::title); };
    check(run(10.0f, [&] { return hers(*host) != host->ships().end() && hers(*guest) != guest->ships().end() && guest->predicted().boat == hers(*guest)->boat; }), "and stands aboard her");
    if (hers(*host) == host->ships().end()) return;
    const uint16_t boat = hers(*host)->boat;
    check(hers(*host)->fittings.size() == mine.pieces.size() && std::ranges::equal(hers(*host)->fittings, mine.pieces, [](const Fitting& a, const Fitting& b) { return a.type == b.type && glm::length(a.position - b.position) < 0.01f; }), "furnished as at home, for everybody to see");
    check(brought() == 1, "there is one more ship, and only one");
    check(host->predicted().boat == 1, "the host stays where they were");
    run(4.0f);
    const auto lying = server.boatsAt(server.time());
    const BoatState *own = findBoat(lying, boat), *flag = &lying.front();
    const float apart = glm::length(own->position - flag->position);
    std::printf("  she lies %.0f m from the other\n", static_cast<double>(apart));
    check(apart > boatModel(own->type).halfLength && apart < 1200.0f && own->water < 0.01f && (own->rotation * glm::vec3(0.0f, 1.0f, 0.0f)).y > 0.98f, "she lies at anchor nearby, and dry");

    // The same one again is not a second ship; with changes she is refitted
    guest->bringShip(mine);
    run(10.0f, [&] { return !guest->bringing(); });
    check(guest->brought() == BringResult::Welcome && brought() == 1, "brought again she is the same ship");
    mine.pieces.resize(50);
    guest->bringShip(mine);
    check(run(10.0f, [&] { return !guest->bringing() && hers(*host) != host->ships().end() && hers(*host)->fittings.size() == 50; }) && brought() == 1, "and changed at home she is refitted");
    ShipDesign theirs = mine;
    host->bringShip(theirs);
    run(10.0f, [&] { return !host->bringing(); });
    check(brought() == 2, "but nobody takes the ship of somebody else who is here");

    // After a restart they are all there, with their furniture
    WorldSave s;
    check(decodeWorldSave(encodeWorldSave(server.save()), s) == LoadResult::Loaded, "the world is saved");
    {
        GameServer next(c);
        check(next.resume(s) && next.start(0), "and goes on");
        const WorldSave again = next.save();
        const auto design = std::ranges::count_if(again.boats, [](const BoatState& b) { return b.design != 0; });
        const auto fitted = std::ranges::count_if(again.adventure.fitted, [](const FamilyFittings& f) { return f.design == 4711 && f.fittings.size() == 50 && f.title == "Sea Cloud"; });
        check(design == 2 && fitted == 2, "with the ships that were brought");
    }

    // There is an end to it, until somebody leaves
    for (int i = 0; i < 6; ++i) {
        ShipDesign more{.id = 9000u + static_cast<uint64_t>(i), .name = std::format("Number {}", i), .type = named("sloop"), .pieces = {}};
        guest->bringShip(more);
        run(10.0f, [&] { return !guest->bringing(); });
    }
    const auto titled = [&](const char* title) { return std::ranges::any_of(server.save().adventure.fitted, [&](const FamilyFittings& f) { return f.title == title; }); };
    check(guest->brought() == BringResult::Welcome && brought() == kMaxBrought && titled("Number 5") && !titled("Number 0"), "there is not room for any number of them: the oldest of their own makes way");
    check(std::ranges::any_of(server.save().boats, [&](const BoatState& b) { return b.id == host->predicted().boat && b.design != 0; }), "but never that of somebody else");
    guest.reset();
    run(1.0f);
    host->bringShip({.id = 9100, .name = "Late", .type = named("sloop"), .pieces = {}});
    run(10.0f, [&] { return !host->bringing(); });
    check(host->brought() == BringResult::Welcome, "but one whose owner has gone makes way");

    // Whoever chooses the ship can take one of their own
    c.chooseShip = true;
    GameServer fresh(c);
    if (!fresh.start(0)) return check(false, "server starts");
    host = std::make_unique<GameClient>(jobs);
    host->connect({0x7f000001, fresh.port()}, "Host");
    run(15.0f, [&] { return host->playing() && host->choosing() == host->id(); });
    host->bringShip(mine);
    check(run(10.0f, [&] { return host->choosing() == 0 && !host->ships().empty() && host->ships().front().title == "Sea Cloud"; }) && fresh.save().boats.front().design != 0 && fresh.save().boats.front().type == bare && host->predicted().boat == fresh.save().boats.front().id, "the first ship is one of their own");
    check(std::ranges::count_if(fresh.save().boats, [](const BoatState& b) { return !b.spec().tender; }) == 1, "and the only one");
}

// Furnishing a ship, where nothing costs anything; and nobody gets rich by bringing one.
void designing() {
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    const auto named = [](const char* id) { return static_cast<uint16_t>(std::ranges::find(shipTypes(), id, &BoatType::id) - shipTypes().begin()); };
    const uint16_t bare = named("royal-clipper-bare"), full = named("royal-clipper");
    const uint8_t sofa = pieceType("sofa");
    std::vector<BoatState> boats{makeBoat(bare, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    Adventure a(5);
    PlayerState p;
    p.boat = 1, p.grounded = true;
    const auto give = [&](Order order, uint8_t type) {
        PlayerInput in;
        in.buttons = buttons::Order;
        in.target = orderFor(order, type);
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
    };
    const auto stored = [&] {
        const auto it = std::ranges::find(a.state().store, sofa, &Stored::type);
        return it == a.state().store.end() ? 0 : static_cast<int>(it->count);
    };
    a.fitOut(boats);
    give(Order::TakeOut, sofa);
    give(Order::FurnishShip, 0);
    check(!p.carrying && a.ships().front().fittings.empty(), "at sea there is nothing for free");
    a.setDesigning(true);
    give(Order::TakeOut, sofa);
    check(p.carrying == sofa + 1, "in the shipyard there is");
    give(Order::PutAway, sofa);
    check(!p.carrying && stored() == 0, "and it goes back where it came from");
    give(Order::FurnishShip, 0);
    check(a.ships().front().fittings.size() == deliveredWith(boatTypes()[full]).size(), "she can be furnished at a stroke");
    give(Order::EmptyShip, 0);
    check(a.ships().front().fittings.empty(), "and emptied");
    a.setDesigning(false);

    // A ship full of sofas
    ShipDesign rich{.id = 3, .name = "Sofas", .type = bare, .pieces = {}};
    for (int i = 0; i < 20; ++i) rich.pieces.push_back({.type = sofa, .position = {0.0f, 2.0f, static_cast<float>(i)}});
    boats.front().design = a.addDesign(rich);
    a.fitOut(boats);
    check(a.ships().front().fittings.size() == 20 && a.ships().front().title == "Sofas", "a ship of somebody's own");
    const auto town = t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0));
    const auto seller = std::ranges::find(town->people, TownRole::FurnitureSeller, &Townsperson::role);
    if (seller == town->people.end()) return check(false, "there is a furniture seller");
    const auto ashore = [&] { p.boat = 0, p.position = seller->position + glm::vec3(1.2f, 0.0f, 0.0f), p.yaw = std::atan2(-1.0f, 0.0f); };
    const auto strip = [&] {
        p.boat = 1;
        const Fitting f = a.ships().front().fittings.front();
        p.position = f.position + glm::vec3(1.6f, 0.0f, 0.0f), p.tool = Tool::Hammer;
        lookAt(p, boats[0], f.position + glm::vec3(0.0f, 0.4f, 0.0f));
        const auto what = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
        if (!what || what->kind != Interaction::Kind::PickUp) return check(false, "a sofa can be taken up");
        PlayerInput in;
        in.buttons = buttons::Grab;
        in.target = what->target;
        a.act(1, p, in, boats, t.sim);
        a.act(1, p, {}, boats, t.sim);
        give(Order::PutAway, sofa);
    };
    strip(), strip();
    ashore();
    check(stored() == 2, "her furniture can be put in the store");
    const uint32_t gold = a.state().gold;
    give(Order::SellBack, sofa);
    check(stored() == 2 && a.state().gold == gold && a.state().events.back().kind == EventKind::NotForSale, "but not sold");
    a.stow(sofa);
    give(Order::SellBack, sofa);
    give(Order::SellBack, sofa);
    check(stored() == 2 && a.state().gold == gold + furnitureReturn(sofa), "only what the crew had besides");
    rich.pieces.resize(5);
    a.refit(boats.front().design, rich);
    give(Order::SellBack, sofa);
    check(stored() == 2, "nor after she has been refitted");
    a.forgetDesigns({});
    give(Order::SellBack, sofa);
    check(stored() == 2, "nor after she has gone");
    Adventure later(5);
    later.restore(a.save(), true);
    check(later.save().strays.size() == 1 && later.save().strays.front().count == 2, "nor after a restart");
}

// The harbour towns: the biggest ship lies across the end of the main pier, out past the side piers, and
// galleons at all the others, without touching each other, a pier or the ground.
void bigHarbours() {
    constexpr std::array<uint32_t, 8> kSeeds{1337u, 977u, 4242u, 16u, 9u, 33u, 1954u, 2931u};
    struct Found {
        bool grand = false;
        size_t quays = 0, lines = 0;
        float past = 1e9f, bed = -100.0f, width = 0.0f, length = 0.0f, apart = 1e9f;
        int inPiers = 0;
        float side = 1e9f, deepest = 0.0f; // from the main pier to the others; the bed under all of them
    };
    std::array<Found, kSeeds.size()> found;
    const auto big = static_cast<uint16_t>(std::ranges::find(shipTypes(), "great-britain", &BoatType::id) - shipTypes().begin());
    {
        std::vector<std::jthread> surveyors;
        for (size_t part = 0; part < 4; ++part)
            surveyors.emplace_back([&, part] {
                for (size_t k = part; k < kSeeds.size(); k += 4) {
                    Found& f = found[k];
                    JobSystem jobs{1};
                    SimulationWorld sim(game::makeSessionConfig({.seed = kSeeds[k]}), jobs);
                    const auto layout = sim.colliders->layout(*sim.world->islandInCell(0, 0));
                    if (!layout->head) continue;
                    const Berth& head = *layout->head;
                    f.grand = true, f.quays = layout->berths.size() - 1, f.length = layout->piers.front().length, f.width = 2.0f * head.head;
                    for (size_t i = 1; i < layout->berths.size(); ++i) {
                        const Berth& b = layout->berths[i];
                        f.past = std::min(f.past, glm::dot(glm::vec2(head.edge.x - b.edge.x, head.edge.z - b.edge.z), head.out) - b.head);
                    }
                    for (size_t i = 0; i < layout->piers.size(); ++i) {
                        const IslandLayout::Pier &pier = layout->piers[i], &main = layout->piers.front();
                        const glm::vec2 foot{pier.root.x, pier.root.z}, apart = foot - glm::vec2(main.root.x, main.root.z);
                        if (i && glm::dot(pier.way, main.way) > 0.9f) f.side = std::min(f.side, std::abs(apart.x * main.way.y - apart.y * main.way.x));
                        for (float s = 0.0f; s <= pier.length; s += 2.0f) f.deepest = std::min(f.deepest, sim.world->height(foot + pier.way * s));
                    }
                    std::vector<BoatState> ships;
                    const auto lie = [&](uint16_t type, const Berth& berth) {
                        sim.prefetch(berth.edge, true);
                        BoatState b = makeBoat(type, static_cast<uint16_t>(ships.size() + 1), {}, 0.0f);
                        moorAlongside(b, berth, *sim.colliders);
                        ships.push_back(b);
                    };
                    lie(big, head);
                    f.lines = linesTied(ships.front());
                    for (const Berth& b : layout->berths) lie(1, b);
                    for (const glm::vec3& p : boatModel(big).keelPoints) f.bed = std::max(f.bed, sim.world->height({ships.front().toWorld(p).x, ships.front().toWorld(p).z}));
                    for (const BoatState& b : ships) {
                        std::vector<Solid> solids;
                        sim.colliders->prefetch({b.position.x, b.position.z}, true);
                        sim.colliders->gather({b.position.x, b.position.z}, boatModel(b.type).halfLength, solids);
                        for (const BoatState& o : ships)
                            if (o.id != b.id) appendHullBoxes(o, solids);
                        for (size_t s = 0; s < solids.size(); ++s)
                            for (const glm::vec3& p : boatModel(b.type).sidePoints) {
                                const glm::vec3 w = b.toWorld(p);
                                const glm::vec2 q = glm::abs(solids[s].toLocal({w.x, w.z})) - glm::vec2(solids[s].half.x, solids[s].half.z);
                                if (solids[s].top() > 0.3f && q.x < -0.05f && q.y < -0.05f) ++f.inPiers;
                            }
                        if (b.id != ships.front().id)
                            for (const glm::vec3& p : boatModel(big).sidePoints)
                                for (const glm::vec3& q : boatModel(b.type).sidePoints) {
                                    const glm::vec3 d3 = ships.front().toWorld(p) - b.toWorld(q);
                                    f.apart = std::min(f.apart, glm::length(glm::vec2(d3.x, d3.z)));
                                }
                    }
                }
            });
    }
    for (size_t k = 0; k < kSeeds.size(); ++k) {
        const Found& f = found[k];
        std::printf("  seed %4u: pier %.0f m, %.0f m wide at its end, %.0f m past %zu side piers; the big ship %zu lines, %.1f m deep, %.0f m from the others, %d points in something\n", kSeeds[k], d(f.length), d(f.width), d(f.past), f.quays, f.lines, d(-f.bed), d(f.apart), f.inPiers);
        check(f.grand && f.quays == 2, "a harbour town with a pier on either side");
        check(f.past > 25.0f && f.width > 60.0f, "the main pier reaches out furthest, and is wide there");
        check(f.lines == 2 && f.bed < -5.0f, "the biggest ship is tied up at its end, in deep water");
        check(f.inPiers == 0 && f.apart > 20.0f, "clear of the piers and of the ships at them");
        check(f.side > 80.0f && f.deepest > -9.5f, "wide apart, on piles that reach the bed");
    }
}

// Round the shore of every large harbour: a wall or landing stages, cranes and warehouses. The small ones have none of it.
void harbourFronts() {
    struct Front {
        bool walled = false, large = false;
        int walls = 0, stairs = 0, cranes = 0, stores = 0, beacons = 0, inTheWay = 0, dry = 0, gaps = 0, low = 0;
        std::string name;
    };
    std::vector<Front> fronts;
    std::mutex mutex;
    {
        std::vector<std::jthread> surveyors;
        for (uint32_t seed = 1; seed <= 6; ++seed)
            surveyors.emplace_back([&, seed] {
                WorldParams params;
                params.seed = seed * 977;
                const WorldGenerator world(params);
                for (int x = -9; x <= 9; ++x)
                    for (int z = -9; z <= 9; ++z) {
                        const auto is = world.islandInCell(x, z);
                        if (!is || !is->village || (!is->largeHarbour() && (x + z) % 4)) continue;
                        const IslandLayout layout = layoutIsland(world, *is);
                        Front f;
                        f.large = is->largeHarbour(), f.name = world.type(*is).id;
                        std::vector<glm::vec2> wall;
                        const auto across = [&](glm::vec2 p, float half) { // on a pier, or on the way to one
                            return std::ranges::any_of(layout.piers, [&](const IslandLayout::Pier& q) {
                                const glm::vec2 d = p - glm::vec2(q.root.x, q.root.z);
                                const float s = glm::dot(d, q.way);
                                return s > -3.0f && s < q.length && std::abs(d.x * q.way.y - d.y * q.way.x) < q.half + half;
                            });
                        };
                        for (const PlacedProp& prop : layout.props) {
                            const glm::vec2 p{prop.instance.positionScale.x, prop.instance.positionScale.z};
                            const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
                            const glm::vec2 out{std::sin(yaw), std::cos(yaw)};
                            switch (prop.kind) {
                            case PropKind::QuayWall: ++f.walls, wall.push_back(p), f.dry += world.height(*is, p + out * 0.5f) > -0.15f, f.low += world.height(*is, p - out * 11.0f) < 0.75f; break;
                            case PropKind::QuayStairs: ++f.stairs, f.inTheWay += across(p, 2.0f), f.dry += world.height(*is, p + out * 1.0f) > -0.3f; break;
                            case PropKind::QuayCrane: ++f.cranes, f.inTheWay += across(p, 1.0f), f.dry += world.height(*is, p + out * 5.9f) > -0.8f; break;
                            case PropKind::HarbourBeacon: ++f.beacons; break;
                            case PropKind::Warehouse: ++f.stores, f.inTheWay += across(p, 4.0f), f.dry += is->bayDistance(p) > 35.0f; break;
                            default: break;
                            }
                        }
                        for (size_t i = 1; i < wall.size(); ++i) f.gaps += glm::length(wall[i] - wall[i - 1]) > 4.26f;
                        f.walled = f.walls > 0;
                        std::scoped_lock lock(mutex);
                        fronts.push_back(f);
                    }
            });
    }
    int large = 0, walled = 0, small = 0;
    for (const Front& f : fronts) {
        if (!f.large) {
            ++small;
            if (f.walls + f.stairs + f.cranes + f.stores + f.beacons > 0) check(false, "small harbours are as they were");
            continue;
        }
        ++large, walled += f.walled;
        std::printf("  %-10s %s: %2d m of wall, %d stairs, %d cranes, %d warehouses, %d in the way, %d on dry land, %d gaps, %d without land behind\n", f.name.c_str(), f.walled ? "wall " : "beach", 4 * f.walls, f.stairs, f.cranes, f.stores, f.inTheWay, f.dry, f.gaps, f.low);
        check(f.cranes >= 2 && f.stores >= 3, "cranes and warehouses along the shore");
        check(f.walled ? f.walls >= 40 && f.stairs >= 2 && f.beacons == 2 : f.walls + f.stairs + f.beacons == 0, "a wall round the bay with ways out of the water, or none of it");
        check(f.inTheWay == 0 && f.dry == 0 && f.gaps == 0 && f.low == 0, "all in its place");
    }
    std::printf("  %d large harbours, %d of them with a wall; %d small ones\n", large, walled, small);
    check(large >= 10 && walled >= 3 && large - walled >= 3 && small > 20, "some have a wall, some have not");
}

// Whoever falls off a quay gets out again by the steps.
void quayStairs() {
    Tank t(game::makeSessionConfig({.seed = 1337}));
    const auto layout = t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0));
    int tried = 0, out = 0;
    for (const PlacedProp& prop : layout->props) {
        if (prop.kind != PropKind::QuayStairs) continue;
        ++tried;
        const glm::vec3 at{prop.instance.positionScale};
        const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
        const glm::vec3 x{std::cos(yaw), 0.0f, -std::sin(yaw)}, z{std::sin(yaw), 0.0f, std::cos(yaw)};
        t.sim.prefetch(at, true);
        t.sim.colliders->prefetch({at.x, at.z}, true);
        PlayerState p;
        p.position = at + 4.5f * x + 0.7f * z - glm::vec3(0.0f, at.y + 1.38f, 0.0f);
        p.mode = PlayerMode::Swim;
        PlayerInput in;
        in.moveY = 1.0f, in.yaw = p.yaw = std::atan2(-x.x, -x.z);
        for (float s = 0.0f; s < 9.0f && !(p.position.y > at.y - 0.37f && p.grounded); s += kPlayerStep) stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
        in.yaw = std::atan2(-z.x, -z.z); // up to the top, and on to the quay
        for (float s = 0.0f; s < 1.0f; s += kPlayerStep) stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
        out += p.grounded && p.position.y > at.y - 0.1f && glm::dot(p.position - at, z) < -0.5f;
        if (!(p.position.y > at.y - 0.1f)) {
            const glm::vec3 l = p.position - at;
            std::printf("  steps %d: stuck %.2f m along, %.2f m out, at a height of %.2f m; bed %.2f m at the start, mode %d\n", tried, d(glm::dot(l, x)), d(glm::dot(l, z)), d(p.position.y), d(t.sim.world->height(glm::vec2(at.x, at.z) + 4.5f * glm::vec2(x.x, x.z) + 0.7f * glm::vec2(z.x, z.z))), static_cast<int>(p.mode));
        }
    }
    std::printf("  %d of %d flights of steps lead out of the water\n", out, tried);
    check(tried >= 2 && out == tried, "out of the water by the steps");
}

// From the end of the big pier every ship gets away: cast off, sails down, and steer for the open sea.
void castingOff() {
    constexpr std::array<uint32_t, 4> kSeeds{1337u, 977u, 4242u, 16u};
    struct Trip {
        size_t lines = 0;
        float bed = -100.0f, took = 0.0f, knock = 0.0f;
    };
    std::array<std::vector<Trip>, kSeeds.size()> trips;
    {
        std::vector<std::jthread> crews;
        for (size_t k = 0; k < kSeeds.size(); ++k)
            crews.emplace_back([&, k] {
                SessionConfig c = game::makeSessionConfig({.seed = kSeeds[k]});
                c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
                Tank t(c);
                const auto layout = t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0));
                if (!layout->head) return;
                const Berth berth = *layout->head;
                t.sim.prefetch(berth.edge, true);
                for (uint16_t type = 0; type < shipTypes().size(); ++type) {
                    Trip trip;
                    t.boat = makeBoat(type, 1, {}, 0.0f);
                    moorAlongside(t.boat, berth, *t.sim.colliders);
                    trip.lines = linesTied(t.boat);
                    for (const glm::vec3& p : boatModel(type).keelPoints) trip.bed = std::max(trip.bed, t.sim.world->height({t.boat.toWorld(p).x, t.boat.toWorld(p).z}));
                    t.run(3.0f);
                    t.boat.lines = {};
                    for (SailState& s : t.boat.sails) s.lowered = 1.0f;
                    for (float away = 0.0f; away < 80.0f && trip.took < 90.0f; trip.took += 1.0f) {
                        t.sim.colliders->prefetch({t.boat.position.x, t.boat.position.z}, true);
                        t.run(1.0f, [&] {
                            const float off = std::remainder(std::atan2(berth.out.x, berth.out.y) - t.boat.heading(), glm::two_pi<float>());
                            t.boat.wheel = std::clamp(-2.0f * off, -1.0f, 1.0f);
                            trip.knock = std::max(trip.knock, t.boat.blow.speed), t.boat.blow = {};
                        });
                        away = glm::dot(glm::vec2(t.boat.position.x - berth.edge.x, t.boat.position.z - berth.edge.z), berth.out);
                    }
                    trips[k].push_back(trip);
                }
            });
    }
    for (size_t k = 0; k < kSeeds.size(); ++k) {
        check(trips[k].size() == shipTypes().size(), "the pier has a place at its end");
        for (size_t type = 0; type < trips[k].size(); ++type) {
            const Trip& trip = trips[k][type];
            std::printf("  seed %4u, %-18s: %zu lines, %.1f m deep, 80 m out after %2.0f s, hardest knock %.1f m/s\n", kSeeds[k], shipTypes()[type].name.c_str(), trip.lines, d(-trip.bed), d(trip.took), d(trip.knock));
            check(trip.lines == 2 && trip.bed < -4.0f, "tied up at the end of the pier, in deep water");
            check(trip.took < 75.0f && trip.knock < 1.5f, "and soon out at sea, without running into anything");
        }
    }
}

// Whoever falls off a pier swims to a ladder and is back on the deck.
void pierLadders() {
    int piers = 0, bare = 0, tried = 0, up = 0, small = 0;
    for (const float radius : {620.0f, 210.0f}) {
        SessionConfig c = game::makeSessionConfig({.seed = 1337});
        c.world.homeRadius = radius, c.world.homeHouses = 0;
        Tank t(c);
        std::vector<Island> villages = villagesAround(*t.sim.world, t.sim.world->islandInCell(0, 0)->square);
        for (const Island& is : villages) {
            const auto layout = t.sim.colliders->layout(is);
            std::vector<PlacedProp> ladders;
            for (const PlacedProp& p : layout->props)
                if (p.kind == PropKind::PierLadder) ladders.push_back(p);
            for (const IslandLayout::Pier& pier : layout->piers) {
                const auto own = std::ranges::count_if(ladders, [&](const PlacedProp& l) {
                    const glm::vec2 d = glm::vec2(l.instance.positionScale.x - pier.root.x, l.instance.positionScale.z - pier.root.z);
                    const float s = glm::dot(d, pier.way);
                    return s > 0.0f && s < pier.length && std::abs(std::abs(d.x * pier.way.y - d.y * pier.way.x) - pier.half) < 0.05f;
                });
                ++piers, bare += own == 0;
                if (own == 0) std::printf("  %s: a pier of %.0f m without a ladder\n", is.town().name, d(pier.length));
            }
            if (is.id() != t.sim.world->islandInCell(0, 0)->id() && small++ > 3) continue;
            for (const PlacedProp& prop : ladders) {
                ++tried;
                const glm::vec3 at{prop.instance.positionScale};
                const float yaw = 2.0f * std::atan2(prop.instance.rotation.y, prop.instance.rotation.w);
                const glm::vec3 out{std::sin(yaw), 0.0f, std::cos(yaw)};
                t.sim.prefetch(at, true);
                PlayerState p;
                p.position = at + 2.6f * out - glm::vec3(0.0f, at.y + 1.38f, 0.0f);
                p.mode = PlayerMode::Swim;
                PlayerInput in;
                in.moveY = 1.0f, in.yaw = p.yaw = std::atan2(-out.x, -out.z);
                bool climbed = false;
                float took = 0.0f;
                for (; took < 10.0f && !(climbed && p.mode == PlayerMode::Walk); took += kPlayerStep) {
                    stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
                    climbed = climbed || p.mode == PlayerMode::Climb;
                }
                in.moveY = 0.0f;
                for (float s = 0.0f; s < 0.5f; s += kPlayerStep) stepPlayer(p, in, {{}, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}}, kPlayerStep);
                const bool good = climbed && p.grounded && std::abs(p.position.y - at.y) < 0.12f && glm::dot(p.position - at, out) < -0.2f;
                up += good;
                if (!good) std::printf("  %s: failed after %.1f s, %.2f m out, height %.2f m, mode %d, climbed %d\n", is.town().name, d(took), d(glm::dot(p.position - at, out)), d(p.position.y), static_cast<int>(p.mode), climbed);
            }
        }
    }
    std::printf("  %d piers, %d without a ladder; %d of %d ladders lead up on deck\n", piers, bare, up, tried);
    check(piers > 12 && bare == 0, "every pier has a ladder");
    check(tried > 20 && up == tried, "up every one of them");
}

// Wrecks and hollow rocks: where they lie, and that the ways of ships are clear of them.
void sunkenPlaces() {
    int islands = 0, wrecks = 0, caves = 0, badDepth = 0, inTheWay = 0, differ = 0, homes = 0, twins = 0;
    for (const uint32_t seed : {1337u, 7u, 90210u, 4242u}) {
        const SessionConfig c = game::makeSessionConfig({.seed = seed});
        const WorldGenerator world(c.world), again(c.world);
        std::vector<Island> all;
        world.islandsInBox({-6000.0f, -6000.0f}, {6000.0f, 6000.0f}, all);
        std::set<uint32_t> keys;
        for (const Island& island : all) {
            const auto sites = sunkenSites(world, island), same = sunkenSites(again, island);
            ++islands;
            if (island.cellX == 0 && island.cellZ == 0) homes += sites.size() == 2;
            differ += sites.size() != same.size();
            for (size_t i = 0; i < sites.size(); ++i) {
                const SunkenSite& s = sites[i];
                const bool wreck = s.kind == SunkenSite::Kind::Wreck;
                differ += i < same.size() && (same[i].position != s.position || same[i].key != s.key || same[i].yaw != s.yaw);
                (wreck ? wrecks : caves)++;
                twins += !keys.insert(s.key).second || s.key == 0;
                const glm::vec2 p{s.position.x, s.position.z};
                badDepth += wreck ? world.height(p) > -7.5f || world.height(p) < -13.0f : world.height(p) > -4.0f || world.height(p) < cave::kFoot + 0.8f;
                if (!island.village) continue;
                const glm::vec2 way = p - island.bay;
                const float out = glm::dot(way, island.villageDir), aside = std::abs(way.x * island.villageDir.y - way.y * island.villageDir.x);
                inTheWay += out > 0.0f && aside < island.channel + 30.0f;
            }
        }
    }
    std::printf("  %d islands: %d wrecks, %d hollow rocks; %d of 4 homes have both\n", islands, wrecks, caves, homes);
    check(wrecks * 4 > islands && caves * 6 > islands, "there is plenty to dive for");
    check(homes == 4, "and one of each near the start");
    check(badDepth == 0 && inTheWay == 0, "as deep as they should be, and not where ships go");
    check(differ == 0 && twins == 0, "everybody finds the same, and no two chests are taken for one");
}

// In, to the chest, and out again; and what happens to those who stay too long.
void diving() {
    const SessionConfig c = game::makeSessionConfig({.seed = 1337});
    Tank t(c);
    Adventure a(5);
    std::vector<Island> all;
    t.sim.world->islandsInBox({-4000.0f, -4000.0f}, {4000.0f, 4000.0f}, all);
    std::array<int, 2> tried{}, good{};
    float longest = 0.0f;
    bool refilled = true;
    std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    const PlayerEnvironment env{boats, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}};
    for (const Island& island : all) {
        const auto layout = t.sim.colliders->layout(island);
        for (const SunkenSite& site : layout->sunken) {
            const auto k = static_cast<size_t>(site.kind);
            if (tried[k] >= 9) continue;
            ++tried[k];
            t.sim.prefetch(site.position, true);
            const auto in = wayIn(site.kind);
            std::vector<glm::vec3> way(in.begin(), in.end());
            PlayerState p;
            p.position = site.toWorld(way.front());
            p.position.y = -1.38f;
            p.mode = PlayerMode::Swim;
            float held = 0.0f, least = kLungs, took = 0.0f;
            const auto swim = [&](glm::vec3 to, float close) {
                for (float s = 0.0f; s < 25.0f; s += kPlayerStep) {
                    const glm::vec3 d = to - p.position;
                    const bool wades = p.mode != PlayerMode::Swim || (!p.under && d.y > -0.3f); // the waves say how high
                    if (glm::length(wades ? glm::vec3(d.x, 0.0f, d.z) : d) < close) return true;
                    PlayerInput i;
                    i.yaw = p.yaw = std::atan2(d.x, d.z);
                    i.pitch = p.pitch = std::clamp(std::atan2(d.y, std::hypot(d.x, d.z)), -1.4f, 1.4f);
                    i.moveY = 1.0f;
                    if (!p.under && d.y < -0.2f) i.buttons = buttons::Dive;
                    stepPlayer(p, i, env, kPlayerStep);
                    took += kPlayerStep, held = p.under ? held + kPlayerStep : 0.0f, least = std::min(least, p.air);
                }
                return false;
            };
            bool there = true;
            for (size_t i = 1; i < way.size() && there; ++i) there = swim(site.toWorld(way[i]), 0.5f);
            // Look at the chest, and take it
            bool taken = false, floats = false;
            if (there) {
                const glm::vec3 look = site.chest() + glm::vec3(0.0f, 0.3f, 0.0f) - p.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
                p.yaw = std::atan2(look.x, look.z), p.pitch = std::atan2(look.y, std::hypot(look.x, look.z));
                const auto can = findInteractions(1, p, a.state().items, a.ships(), boats, t.sim);
                const auto it = std::ranges::find(can, Interaction::Kind::Salvage, &Interaction::kind);
                if (it != can.end()) {
                    PlayerInput i;
                    i.yaw = p.yaw, i.pitch = p.pitch, i.buttons = buttons::Grab, i.target = it->target;
                    a.act(1, p, i, boats, t.sim);
                    taken = p.carrying && std::ranges::contains(a.forage().salvaged, site.key) && a.state().items.back().worth >= 40;
                    const auto after = findInteractions(1, p, a.state().items, a.ships(), boats, t.sim);
                    taken = taken && std::ranges::find(after, Interaction::Kind::Salvage, &Interaction::kind) == after.end();
                }
            }
            if (site.kind == SunkenSite::Kind::Cave) {
                const float before = p.air;
                for (int i = 0; i < 600; ++i) stepPlayer(p, {}, env, kPlayerStep);
                refilled = refilled && p.air >= std::max(before, 0.95f * kLungs) && p.grounded;
            }
            bool out = there;
            for (size_t i = way.size() - 1; i-- > 0 && out;) out = swim(site.toWorld(way[i]), 0.6f);
            PlayerInput rise;
            rise.buttons = buttons::Jump;
            for (int i = 0; i < 900 && p.under; ++i) stepPlayer(p, rise, env, kPlayerStep), least = std::min(least, p.air);
            floats = p.mode == PlayerMode::Swim && !p.under;
            longest = std::max(longest, kLungs - least);
            const bool all_ = there && taken && out && floats && least > 5.0f;
            good[k] += all_;
            if (!all_) std::printf("  %s at %.0f, %.0f: there %d, taken %d, out %d, afloat %d, %.0f s of air left, at %.1f %.1f %.1f\n", k ? "cave" : "wreck", d(site.position.x), d(site.position.z), there, taken, out, floats, d(least), d(p.position.x - site.position.x), d(p.position.y), d(p.position.z - site.position.z));
            a.drop(1, p, boats, t.sim);
        }
    }
    std::printf("  %d of %d wrecks and %d of %d caves; the longest dive took %.0f s\n", good[0], tried[0], good[1], tried[1], d(longest));
    check(tried[0] >= 5 && good[0] == tried[0], "every wreck can be emptied in one breath");
    check(tried[1] >= 3 && good[1] == tried[1], "and every cave");
    check(refilled, "there is air in the caves");

    // Held down until it runs out
    for (const float lungs : {kLungs, kHelmetLungs}) {
        glm::vec2 sea{4000.0f, 4000.0f};
        while (t.sim.world->height(sea) > -20.0f) sea.x += 50.0f;
        t.sim.prefetch({sea.x, 0.0f, sea.y}, true);
        std::vector<BoatState> ship{makeBoat(1, 1, {sea.x - 60.0f, 0.0f, sea.y}, 0.0f)};
        const PlayerEnvironment deep{ship, *t.sim.sea, *t.sim.world, *t.sim.colliders, {}, nullptr, lungs};
        PlayerState p;
        p.position = {sea.x, -1.38f, sea.y}, p.mode = PlayerMode::Swim, p.air = lungs;
        PlayerInput down;
        down.buttons = buttons::Dive;
        float s = 0.0f, lowest = 0.0f;
        for (; s < 400.0f && p.air > 0.0f; s += kPlayerStep) stepPlayer(p, down, deep, kPlayerStep), lowest = std::min(lowest, p.position.y);
        check(std::abs(s - lungs) < 2.5f && lowest < -10.0f, "a breath lasts as long as it should");
        const float then = p.position.y;
        for (int i = 0; i < 120; ++i) stepPlayer(p, down, deep, kPlayerStep);
        check(p.position.y > then + 1.0f, "without one they are carried up");
        for (int i = 0; i < 600 && !p.boat; ++i) p.position.y = -12.0f, stepPlayer(p, down, deep, kPlayerStep); // something holds them
        check(p.boat == 1 && p.mode == PlayerMode::Walk && p.air > 0.0f, "and if that is too far, the crew comes for them");
        for (int i = 0; i < 400; ++i) stepPlayer(p, {}, deep, kPlayerStep);
        check(p.air > lungs - 0.1f, "on deck they get their breath back");
    }
}

// What has been brought up stays up: for everybody, after a restart; and there are maps to it.
void salvage() {
    WorldSave w, back;
    w.adventure = Adventure(3).save();
    w.adventure.forage.emplace();
    w.adventure.forage->salvaged = {11u, 0xfedcba98u};
    check(decodeWorldSave(encodeWorldSave(w), back) == LoadResult::Loaded && back.adventure.forage && back.adventure.forage->salvaged == w.adventure.forage->salvaged, "the file knows which chests are gone");
    check(decodeWorldSave(encodeWorldSave(w, 8), back) == LoadResult::Loaded && back.adventure.forage->salvaged.empty(), "older files are still read");
    Adventure same(4), other(4);
    same.restore(w.adventure, true), other.restore(w.adventure, false);
    check(same.forage().salvaged.size() == 2 && other.forage().salvaged.empty(), "another world has its own");

    SessionConfig c;
    c.world.homeVillage = true;
    c.docked = true;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.04f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{3};
    std::array<GameClient, 2> clients{GameClient(jobs), GameClient(jobs)};
    for (auto& cl : clients) cl.connect({0x7f000001, server.port()}, "Tester", {});
    std::array<PlayerControls, 2> controls;
    auto run = [&](double seconds, const std::function<bool()>& until = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            for (size_t k = 0; k < 2; ++k) clients[k].update(0.01f, controls[k]), controls[k].use = false, controls[k].look = {};
            if (until && until()) return true;
        }
        return false;
    };
    if (!run(20.0, [&] { return clients[0].playing() && clients[1].playing() && clients[0].simulation() && clients[1].forage().revision > 0; })) return check(false, "both get in");
    const Island home = *clients[0].world()->islandInCell(0, 0);
    std::optional<SunkenSite> wreck;
    for (const SunkenSite& s : sunkenSites(*clients[0].world(), home))
        if (s.kind == SunkenSite::Kind::Wreck) wreck = s;
    if (!wreck) return check(false, "there is a wreck at home");
    int maps = 0;
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        for (int i = 0; i < 40 && maps == 0; ++i) {
            AdventureSave s = a.save();
            s.state.hunts.clear();
            a.restore(s, true);
            a.giveMap(0, clients[0].id(), home.center, sim);
            for (const Hunt& h : a.state().hunts) maps += sim.world->height(h.spot) < -3.0f;
        }
    });
    check(maps > 0, "some maps lead to the bottom of the sea");
    const glm::vec3 beside = wreck->toWorld(wayIn(wreck->kind).back());
    server.movePlayer(clients[0].id(), beside, uint16_t{0});
    const auto sees = [&] { return clients[0].interaction() && clients[0].interaction()->kind == Interaction::Kind::Salvage; };
    controls[0].dive = true;
    check(run(20.0, [&] {
        const glm::vec3 to = wreck->chest() + glm::vec3(0.0f, 0.3f, 0.0f) - clients[0].predicted().position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        controls[0].look = {std::remainder(std::atan2(to.x, to.z) - clients[0].lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - clients[0].lookPitch()};
        return sees();
    }), "the diver sees the chest");
    const float air = clients[0].predicted().air;
    run(1.0);
    check(clients[0].predicted().under && clients[0].predicted().air < air - 0.5f, "and feels it");
    controls[0].use = true;
    check(run(4.0, [&] { return std::ranges::all_of(clients, [&](const GameClient& cl) { return std::ranges::contains(cl.forage().salvaged, wreck->key) && std::ranges::contains(cl.simulation()->salvaged, wreck->key); }); }), "it is gone for both");
    check(run(3.0, [&] { return clients[0].predicted().carrying != 0; }) && !sees(), "and in their arms");
    controls[0].dive = false, controls[0].jump = true;
    check(run(20.0, [&] { return !clients[0].predicted().under; }) && clients[0].predicted().carrying, "they bring it up");
}

// Whales, orcas and dolphins of the open sea; turtles and rays by the tropical islands.
void seaLife() {
    std::array<int, static_cast<size_t>(SeaCreature::Count)> pods{};
    int shallow = 0, jerks = 0, stuck = 0, breaches = 0, blows = 0, differ = 0, near = 0, called = 0, watched = 0;
    float fastest = 0.0f, highest = -100.0f;
    JobSystem jobs{2};
    for (const uint32_t seed : {1337u, 7u, 90210u}) {
        SessionConfig c = game::makeSessionConfig({.seed = seed});
        c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
        SimulationWorld sim(c, jobs);
        const WorldGenerator again(c.world);
        std::vector<Pod> all, same;
        podsNear(*sim.world, {0.0f, 0.0f}, 6000.0f, all), podsNear(again, {0.0f, 0.0f}, 6000.0f, same);
        differ += all.size() != same.size();
        std::array<bool, 2> close{};
        for (const Pod& pod : all) {
            ++pods[static_cast<size_t>(pod.kind)];
            if (glm::length(pod.centre) < 2300.0f) close[pod.kind == SeaCreature::Dolphin] = true;
            const float length = creatureLength(pod.kind);
            for (int member = 0; member < std::min(pod.members, 3); ++member) {
                SwimPose last = swim(pod, member, 5000.0);
                glm::vec3 before{0.0f};
                float top = -100.0f;
                int leaps = 0;
                for (int i = 1; i <= 4 * 30 * 60; i += 1) {
                    const double t = 5000.0 + i / 30.0;
                    const SwimPose p = swim(pod, member, t);
                    const float v = 30.0f * glm::length(p.position - last.position);
                    fastest = std::max(fastest, v), top = std::max(top, p.position.y), highest = std::max(highest, p.position.y);
                    const glm::vec3 now = 30.0f * (p.position - last.position);
                    jerks += (i > 1 && glm::length(now - before) > (pod.kind == SeaCreature::Dolphin ? 8.0f : 4.0f)) || v > 19.0f || glm::dot(p.forward, last.forward) < 0.90f || !std::isfinite(v);
                    blows += p.blow >= 0.0f && last.blow < 0.0f;
                    if (p.splash >= 0.0f && last.splash < 0.0f && pod.kind != SeaCreature::Dolphin) {
                        if (!leaps++ && seed == 1337u && member == 0 && watched++ < 3) std::printf("  %s leaps at %.1f s, round %.0f, %.0f\n", creatureName(pod.kind, false), t, d(pod.centre.x), d(pod.centre.y));
                        ++breaches;
                    }
                    before = now;
                    if (i % 300 == 0) shallow += sim.world->height({p.position.x, p.position.z}) > -0.8f * length - 1.0f;
                    last = p;
                }
                stuck += top < -0.7f; // never came up for air
            }
            if (pod.kind == SeaCreature::Dolphin) continue;
            // Somebody on a ship 400 m away sees them, but only when they are up
            for (double t = 5000.0; t < 5080.0; t += 1.0) {
                sim.sea->setTime(t);
                const glm::vec2 at = podPosition(pod, t), eye = pod.centre + (1.0f + 400.0f / pod.radius) * (at - pod.centre), way = glm::normalize(at - eye);
                const Sight s = lookOut({eye.x, 6.0f, eye.y}, {way.x, 0.0f, way.y}, false, 0, {}, *sim.world, *sim.sea);
                if (s.kind != SightKind::Whales) continue;
                ++called;
                near += !podShows(*s.pod, t);
            }
        }
        check(close[0] && close[1], "whales and dolphins not far from home");
    }
    std::printf("  pods: %d of humpbacks, %d of orcas, %d of dolphins; %d breaths, %d leaps; at most %.1f m/s, up to %.1f m\n", pods[0], pods[1], pods[2], blows, breaches, d(fastest), d(highest));
    check(differ == 0, "the same for everybody");
    check(pods[0] > 5 && pods[1] > 0 && pods[2] > 5, "there are some of each");
    std::printf("  %d too shallow, %d jerks, %d without air\n", shallow, jerks, stuck);
    check(shallow == 0, "always in deep water");
    check(jerks == 0 && highest < 4.5f, "they swim smoothly");
    check(stuck == 0 && blows > 100 && breaches > 3, "all come up to breathe, and some leap");
    check(called > 50 && near == 0, "the lookout sees them blow");

    // A ship under way over deep water: dolphins come to her bow now and then, and never through her side; whales wait below until she is gone
    const WorldGenerator open(WorldParams{});
    std::vector<Pod> pod;
    podsNear(open, {0.0f, 0.0f}, 6000.0f, pod);
    const Pod whales = *std::ranges::find_if(pod, [](const Pod& p) { return p.kind == SeaCreature::Humpback; });
    BoatState ship;
    ship.type = 0, ship.id = 1;
    SeaLifeView view;
    int visits = 0, inside = 0, under = 0;
    bool company = false;
    for (int i = 0; i < 20 * 60 * 40; ++i) {
        const double t = i / 20.0;
        const glm::vec2 at = podPosition(whales, t), way = glm::normalize(podPosition(whales, t + 1.0) - at);
        ship.rotation = glm::angleAxis(std::atan2(way.x, way.y), glm::vec3(0, 1, 0));
        ship.position = {at.x, 0.0f, at.y}, ship.velocity = {6.0f * way.x, 0.0f, 6.0f * way.y};
        view.update(open, nullptr, std::span(&ship, 1), ship.position + glm::vec3(0, 6, 0), t, 0.05f, 0.0f);
        const HullShape& hull = ship.spec().hull;
        int beside = 0;
        for (const PropInstance& p : view.instances(PropKind::Dolphin)) {
            const glm::vec3 local = glm::conjugate(ship.rotation) * (glm::vec3(p.positionScale) - ship.position);
            beside += std::abs(local.x) < 15.0f && local.z > 0.0f && local.z < hull.zMax() + 6.0f;
            inside += local.z > hull.zMin() && local.z < hull.zMax() && std::abs(local.x) < hull.at(local.z).halfBeam + 0.3f;
        }
        for (const PropInstance& p : view.instances(PropKind::Humpback)) {
            const glm::vec3 local = glm::conjugate(ship.rotation) * (glm::vec3(p.positionScale) - ship.position);
            under += std::abs(local.x) < 5.0f && local.z > hull.zMin() && local.z < hull.zMax() && p.positionScale.y > -6.0f;
        }
        visits += beside >= 3 && !company;
        company = beside >= 3 || (company && beside > 0);
    }
    std::printf("  40 minutes under way: dolphins came %d times; %d in her hull, %d whales up beneath her\n", visits, inside, under);
    check(visits >= 2 && visits < 40, "dolphins ride the bow wave now and then");
    check(inside == 0 && under == 0, "nobody swims through the ship");

    WorldParams tropical;
    tropical.homeType = 0;
    while (static_cast<size_t>(tropical.homeType) < tropical.types.size() && tropical.types[static_cast<size_t>(tropical.homeType)].id != "tropical") ++tropical.homeType;
    const auto world = std::make_shared<const WorldGenerator>(tropical);
    Fauna fauna(world);
    const Island home = *world->islandInCell(0, 0);
    SkyState sky{};
    int turtles = 0, rays = 0, breathing = 0;
    for (int i = 0; i < 12; ++i) {
        const float a = 0.5236f * static_cast<float>(i);
        const glm::vec2 at = home.center + 1.15f * home.radius * glm::vec2(std::cos(a), std::sin(a));
        for (double t = 0.0; t < 60.0; t += 5.0) {
            fauna.update({at.x, 2.0f, at.y}, 100.0 + t, 0.0f, sky, 0.0f);
            const auto all = fauna.instances(PropKind::Turtle);
            turtles = std::max(turtles, static_cast<int>(all.size())), rays = std::max(rays, static_cast<int>(fauna.instances(PropKind::Manta).size()));
            breathing += static_cast<int>(std::ranges::count_if(all, [](const PropInstance& p) { return p.positionScale.y > -0.2f; }));
        }
    }
    std::printf("  %d turtles and %d rays at once by a tropical island, %d times one at the surface\n", turtles, rays, breathing);
    check(turtles >= 3 && breathing > 5, "turtles by the tropical islands, that come up for air");
}

// Several things in one place: all are offered, and the one that is chosen is the one that is done.
void optionsInOnePlace() {
    {
        SessionConfig c;
        c.world.homeVillage = true;
        Tank t(c);
        const auto town = t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0));
        const auto who = std::ranges::find(town->people, TownRole::Weaponsmith, &Townsperson::role);
        if (who == town->people.end()) return check(false, "there is a weaponsmith");
        const std::vector<BoatState> boats{makeBoat(1, 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
        Adventure a(5);
        const glm::vec3 to{std::sin(who->yaw), 0.0f, std::cos(who->yaw)};
        PlayerState p;
        p.position = who->position + 1.5f * to;
        p.yaw = std::atan2(-to.x, -to.z), p.pitch = -0.3f, p.grounded = true;
        const uint16_t chest = a.spawn(itemType("captain-chest"), who->position + 0.4f * to, 0, 350)->id, far = a.spawn(itemType("rum-keg"), p.position + 6.0f * to)->id;
        const auto all = stacked(findInteractions(1, p, a.state().items, a.ships(), boats, t.sim));
        const auto usual = findInteraction(1, p, a.state().items, a.ships(), boats, t.sim);
        for (const Interaction& i : all) std::printf("  kind %d, target %x, aim %.2f\n", static_cast<int>(i.kind), i.target, d(i.aim));
        check(all.size() == 2 && usual && usual->kind == Interaction::Kind::Browse && all[0].target == usual->target, "the weaponsmith comes first, as ever");
        check(std::ranges::contains(all, chest, &Interaction::target), "and the chest at their feet is offered too");
        PlayerInput in;
        in.buttons = buttons::Grab, in.yaw = p.yaw, in.pitch = p.pitch;
        in.target = far;
        a.act(1, p, in, boats, t.sim);
        check(!p.carrying, "what is out of reach cannot be chosen");
        in.target = chest;
        a.act(1, p, in, boats, t.sim);
        check(p.carrying == itemType("captain-chest") + 1, "the chest can");
    }
    // Over the network, at the helm: two things on deck, and the wheel
    SessionConfig c;
    c.ship = 1;
    GameServer server(c);
    server.setConditions({.latency = 0.03f, .jitter = 0.01f, .loss = 0.03f});
    if (!server.start(0)) return check(false, "server starts");
    JobSystem jobs{2};
    GameClient client(jobs);
    client.connect({0x7f000001, server.port()}, "Tester");
    PlayerControls controls;
    const auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            client.update(0.01f, controls);
            controls.use = false, controls.look = {};
        }
    };
    run(3.0);
    if (!client.playing()) return check(false, "somebody plays");
    const StationSpec& helm = client.boats().front().spec().stations.front();
    server.movePlayer(client.id(), helm.stand);
    const glm::vec3 back = helm.stand - glm::vec3(0.0f, 0.0f, 0.9f);
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld&) {
        a.spawn(itemType("captain-chest"), back + glm::vec3(0.35f, 0.05f, 0.0f), boats.front().id, 99);
        a.spawn(itemType("rum-keg"), back + glm::vec3(-0.35f, 0.05f, 0.0f), boats.front().id);
    });
    controls.look = {std::remainder(glm::pi<float>() - client.lookYaw(), glm::two_pi<float>()), -0.8f - client.lookPitch()};
    run(1.0);
    const auto has = [&](const GameClient::Options& o, uint8_t type) {
        return std::ranges::find_if(o.list, [&](const Option& x) { return x.what && client.item(x.what->target) && client.item(x.what->target)->type == type; }) - o.list.begin();
    };
    const auto pick = [&](ptrdiff_t wanted) { client.choose(static_cast<int>(wanted) - static_cast<int>(client.options().chosen)); };
    const auto o = client.options();
    for (const Option& x : o.list) std::printf("  option %x\n", x.key());
    const auto wheel = std::ranges::find(o.list, Gear::Station, &Option::gear) - o.list.begin(), keg = has(o, itemType("rum-keg")), n = std::ssize(o.list);
    if (n < 3 || wheel == n || keg == n || has(o, itemType("captain-chest")) == n) return check(false, "the helm, a chest and a keg");
    check(true, "the helm, a chest and a keg");
    pick(keg);
    controls.look = {0.05f, 0.03f};
    run(0.2);
    check(client.interaction() && client.item(client.interaction()->target)->type == itemType("rum-keg"), "what is chosen stays chosen while they look about");
    client.choose(-100);
    check(client.options().chosen == 0, "the list has a beginning");
    client.choose(100);
    check(client.options().chosen + 1 == client.options().list.size(), "and an end");
    pick(wheel);
    check(!client.interaction(), "the helm is no thing");
    const uint32_t before = client.stats().corrections;
    controls.use = true;
    run(0.5);
    check(client.predicted().station == 0 && client.options().list.empty(), "they take the helm");
    controls.use = true;
    run(0.5);
    check(client.predicted().station < 0, "and let go of it again");
    const auto again = client.options();
    pick(has(again, itemType("rum-keg")));
    controls.use = true;
    run(0.6);
    check(client.predicted().carrying == itemType("rum-keg") + 1, "and pick up the keg, not the chest");
    std::printf("  %u corrections\n", client.stats().corrections - before);
    check(client.stats().corrections - before < 4, "as predicted");
}

// --- Hired hands

// A ship with somebody to command her, and time that flies.
struct Company {
    SessionConfig config;
    std::unique_ptr<GameServer> server;
    JobSystem jobs{2};
    GameClient client{jobs};

    explicit Company(uint16_t ship, bool docked = true, double hours = 9.5, bool damage = false, bool town = false) {
        config.world.homeVillage = true;
        if (town) config.world.homeRadius = 620.0f, config.world.homeHouses = 50; // as in a game that is hosted: with a harbour master
        config.ship = ship, config.docked = docked, config.hoursAtBase = hours;
        config.damage = damage;
        server = std::make_unique<GameServer>(config);
        check(server->start(0), "server starts");
        client.connect({0x7f000001, server->port()}, "Tester", {});
        look(2.5);
        check(client.playing(), "somebody commands her");
    }
    void look(double seconds, PlayerControls controls = {}) { // in real time
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            client.update(0.01f, controls);
            controls.order = 0, controls.look = {}, controls.use = false;
        }
    }
    void hire(Temper temper, CrewTask task) {
        server->modifyCrew([&](CrewMind& m, double time) {
            const auto key = static_cast<uint32_t>(m.book().hands.size() + 1);
            m.hire({.key = key, .name = std::format("Hand {}", key), .temper = temper, .look = Appearance::random(key)}, time);
            m.assign(m.book().hands.back().id, task);
        });
    }
    BoatState ship() const { return server->boatsAt(server->time()).front(); }
    // Until that is so, or it has taken too long. Seconds of the world's time
    double until(double most, const std::function<bool()>& done) {
        const double start = server->time();
        while (server->time() - start < most && !done()) server->hurry(0.5), std::this_thread::sleep_for(std::chrono::microseconds(500)); // the islands ahead are made meanwhile
        return server->time() - start;
    }
};

const char* const kDoings[]{"Idle", "ComingAboard", "CastingOff", "Weighing", "Setting", "Steering", "Anchoring", "WaitingForMark", "WaitingForCaptain", "HelmTaken", "Trimming", "Furling", "Fishing", "Cooking", "Stowing", "LarderFull", "Climbing", "LookingOut", "Eating", "Sleeping", "Strolling", "Resting", "Misbehaving", "Plank", "Overboard", "Patching", "Bailing", "Pumping", "AllSound", "Loading", "GunsReady", "Firing", "Following", "Digging", "Carrying", "Gathering", "Chatting", "Quarrelling", "Sulking", "Playing", "Dancing", "Striking", "Castaway", "Retiring", "Starving", "Dining", "Mooring"};

bool furled(const BoatState& b) { return std::ranges::all_of(std::span(b.sails).first(b.spec().sails.size()), [](const SailState& s) { return s.lowered < 0.06f; }); }

// On a calm day nobody gets wet feet on a pier; in a storm they may
void dryPiers() {
    const auto measure = [](WeatherMode weather) {
        SessionConfig c;
        c.sea.weather.mode = c.sea.weather.previous = weather;
        Tank t(c);
        std::vector<float> over; // how far the water stands above or below the deck
        float highest = -1e9f;
        for (int cx = -1; cx <= 1; ++cx)
            for (int cz = -1; cz <= 1; ++cz) {
                const auto island = t.sim.world->islandInCell(cx, cz);
                if (!island) continue;
                const auto layout = t.sim.colliders->layout(*island);
                for (const IslandLayout::Pier& pier : layout->piers) {
                    const glm::vec2 root{pier.root.x, pier.root.z}, across{-pier.way.y, pier.way.x};
                    t.sim.prefetch({root.x, 0.0f, root.y}, true);
                    for (double time = 1000.0; time < 1300.0; time += 0.5) {
                        t.sim.sea->setTime(time);
                        for (float s = 2.0f; s < pier.length; s += 6.0f)
                            for (const float side : {-pier.half, 0.0f, pier.half}) {
                                const glm::vec2 p = root + pier.way * s + across * side;
                                const SeaSample w = t.sim.sea->sample(p, 0.0f);
                                if (w.bed > -0.2f) continue; // on the beach
                                over.push_back(w.height - pier.root.y), highest = std::max(highest, w.height);
                            }
                    }
                }
            }
        if (over.empty()) return 1.0f;
        const size_t wet = static_cast<size_t>(std::ranges::count_if(over, [](float h) { return h > -0.05f; }));
        std::ranges::sort(over);
        const float share = static_cast<float>(wet) / static_cast<float>(over.size());
        std::printf("  %s: highest wave %.2f m, 999 in 1000 below %.2f m, %.3f %% reach the deck\n", weatherModeName(weather), d(highest), d(highest - over.back() + over[over.size() * 999 / 1000]), d(100.0f * share));
        return share;
    };
    { // Out at sea they are as large as ever
        SessionConfig c;
        c.sea.weather.mode = c.sea.weather.previous = WeatherMode::Clear;
        Tank t(c);
        const Island home = *t.sim.world->islandInCell(0, 0);
        float near = 0.0f, far = 0.0f;
        for (const float out : {60.0f, 120.0f, 200.0f, 300.0f, 450.0f, 600.0f}) {
            const glm::vec2 p = home.square + home.villageDir * (out + 60.0f);
            t.sim.prefetch({p.x, 0.0f, p.y}, true);
            double sum = 0.0;
            int n = 0;
            for (double time = 1000.0; time < 1400.0; time += 0.5)
                for (const float aside : {-30.0f, 0.0f, 30.0f}) {
                    t.sim.sea->setTime(time);
                    const auto h = static_cast<double>(t.sim.sea->sample(p + aside * glm::vec2(home.villageDir.y, -home.villageDir.x), 0.0f).height);
                    sum += h * h, ++n;
                }
            const auto high = static_cast<float>(4.0 * std::sqrt(sum / n)); // significant height
            std::printf("  %.0f m out: waves of %.2f m\n", d(out), d(high));
            (out < 100.0f ? near : far) = high;
        }
        check(far > 1.6f * near, "the further out, the higher the waves");
    }
    check(measure(WeatherMode::Clear) < 0.0001f, "on a calm day the waves stay below the piers");
    check(measure(WeatherMode::Rain) < 0.01f, "in the rain almost always");
    check(measure(WeatherMode::Storm) > 0.0f, "in a storm they break over them");
}

// A cabin of one's own grows by a bedroom and a floor, with the others looking on
void houseExtension() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    const uint16_t kind = buildableIndex("house:settler's cabin"), bed = buildableIndex("piece:country-bed"), chair = buildableIndex("piece:armchair");
    uint16_t id = 0;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        const auto& [island, landing] = *found;
        lands.settle(island, landing.office, landing.yaw);
        for (const char* what : {"timber", "stone", "iron"}) lands.stock(island.cellX, island.cellZ, what, 200);
        const glm::vec2 along{landing.sea.y, -landing.sea.x};
        for (float out = 0.0f; out > -40.0f && !id; out -= 4.0f)
            for (const float side : {-12.0f, -17.0f, 20.0f, 25.0f})
                if (!id) id = lands.put(island.cellX, island.cellZ, "house:settler's cabin", landing.office + along * side + landing.sea * out, landing.yaw);
    });
    if (!found || !id) return check(false, "there is a cabin");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(5000); });
    const auto land = [&] { return server.homesteads().front(); };
    const auto cabin = [&] { const Homestead h = land(); return *h.find(id); };
    const auto inside = [&](glm::vec3 p) { const Built b = cabin(); const float cy = std::cos(b.yaw), sy = std::sin(b.yaw); return b.position + glm::vec3(cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z); };
    const auto enter = [&](glm::vec3 p) { server.movePlayer(me, inside(p) + glm::vec3(0.0f, 0.08f, 0.0f), uint16_t{0}); c.look(0.8); };
    PlayerControls order;
    const auto say = [&](Order what, uint8_t which = 0) { order.order = orderFor(what, which), c.look(1.0, order); };
    const float floor = buildables()[kind].house->level(0);
    enter({1.0f, floor, 0.6f});
    check(mayBuild(land(), c.client.predicted().position), "one may build from one's own home");
    const auto put = [&](uint16_t what, glm::vec3 p) { const glm::vec3 at = inside(p); order.extra = what, order.mark = {at.x, at.z}, order.height = at.y, order.angle = cabin().yaw; const size_t had = land().pieces.size(); say(Order::Build); return land().pieces.size() > had; };
    check(put(chair, {2.0f, floor, 1.0f}), "a chair goes into the main room");
    check(!put(chair, {-0.74f, floor, -0.9f}), "but not into a wall");
    const glm::vec3 before = land().pieces.back().position;
    const Homestead was = land();

    order.extra = id;
    const HousePlan plan = HousePlan{}.with(AnnexSide::Right, Annex::Bedroom).withFloors(1);
    say(Order::ExtendHouse, plan.code);
    const Homestead now = land();
    check(cabin().plan == plan.code && cabin().spec().house->storeys == 2, "a bedroom and a floor");
    check(now.stocked(itemType("timber")) < was.stocked(itemType("timber")), "for timber");
    check(std::ranges::any_of(now.pieces, [&](const Built& p) { return p.kind == chair && p.position == before; }) || now.stocked(itemType(kPieces[static_cast<size_t>(buildables()[chair].piece)].id)) == 1, "the chair stays, or waits in the yard");
    const Homestead* seen = c.client.homestead();
    check(seen && seen->find(id) && seen->find(id)->plan == plan.code && seen->find(id)->position == cabin().position, "everybody sees it");
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) { check(settlerBeds(lands.lands().front(), *sim.world).size() == 2, "two villagers can sleep there now"); });

    // Up there
    const HouseType& tall = *cabin().spec().house;
    const float up = tall.level(1);
    glm::vec3 spot{0.0f, up, 0.0f};
    const glm::vec4 hole = tall.stairwell();
    spot.z = hole.y > -hole.w ? hole.y - 1.6f : hole.w + 1.6f;
    enter(spot);
    check(std::abs(c.client.predicted().position.y - cabin().position.y - up) < 0.2f, "one can stand on the upper floor");
    check(put(bed, spot), "and put a bed there");
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) { check(settlerBeds(lands.lands().front(), *sim.world).size() == 3, "for a third"); });

    // Saved and loaded
    const WorldSave save = server.save();
    const auto data = encodeWorldSave(save);
    WorldSave again;
    check(decodeWorldSave(data, again) == LoadResult::Loaded && again.land.lands.front().find(id)->plan == plan.code, "it is still like that after a restart");

    // Off again
    enter({0.5f, floor, 1.2f});
    order.extra = id;
    const int timber = land().stocked(itemType("timber"));
    say(Order::ExtendHouse, 0);
    check(cabin().plan == 0 && land().stocked(itemType("timber")) > timber, "and can be taken off again, for the timber");

    // Somebody else sees what is about to be built
    GameClient friendly(c.jobs);
    friendly.connect({0x7f000001, server.port()}, "Anna", {});
    const auto both = [&](double seconds, bool sketching) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            if (sketching) c.client.sketch({.doing = BuildSketch::Doing::Placing, .kind = bed, .fits = true, .at = {1.0f, 2.0f, 3.0f}, .yaw = 0.5f});
            c.client.update(0.01f, {}), friendly.update(0.01f, {});
        }
    };
    both(3.0, true);
    const std::vector<BuildSketch> told = friendly.sketches();
    check(told.size() == 1 && told[0].player == me && told[0].kind == bed && told[0].fits && glm::length(told[0].at - glm::vec3(1, 2, 3)) < 0.01f, "the others see what somebody is about to put down");
    check(c.client.sketches().empty(), "but nobody is told of their own");
    both(1.0, false);
    check(friendly.sketches().empty(), "and no longer once it is done");
}

// A ship on the beach: whoever stands beside her pushes her off, slowly, and nobody else does
void pushingOff(const char* type) {
    Company c(shipType(type), false);
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    glm::vec2 beach{0.0f}, sea{0.0f, 1.0f};
    bool found = false;
    const float draught = -boatModel(shipType(type)).lowest, half = boatModel(shipType(type)).halfLength;
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
        const auto landing = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!landing) return;
        found = true, sea = landing->second.sea;
        for (beach = landing->second.root; sim.world->height(beach + sea * (0.6f * half)) > -0.4f * draught; beach += sea) {}
    });
    if (!found) return check(false, "there is a beach");
    server.modifyBoats([&](std::vector<BoatState>& boats) {
        BoatState& b = boats.front();
        b.position = {beach.x, 0.3f, beach.y}, b.rotation = glm::angleAxis(std::atan2(-sea.x, -sea.y), glm::vec3(0, 1, 0)), b.velocity = b.spin = glm::vec3(0.0f); // bow first
        b.holding = false, b.cable = 0.0f;
        for (SailState& s : b.sails) s.lowered = 0.0f;
        for (const glm::vec3& k : boatModel(b.type).keelPoints) // set down on it, not into it
            if (const glm::vec3 p = b.toWorld(k); p.y < c.client.world()->height(glm::vec2(p.x, p.z))) b.position.y += c.client.world()->height(glm::vec2(p.x, p.z)) - p.y;
    });
    const auto world = c.client.world();
    c.until(5.0, [] { return false; });
    c.until(40.0, [&] { return stranded(c.ship(), *world) && glm::length(c.ship().velocity) < 0.1f; });
    c.look(0.5);
    check(stranded(c.ship(), *world), "she lies on the beach");
    const glm::vec3 lay = c.ship().position;
    PlayerControls order;
    const auto push = [&](double seconds) {
        for (double t = 0.0; t < seconds; t += 0.2) order.order = orderFor(Order::PushShip, 0), order.extra = c.ship().id, c.look(0.2, order);
    };
    check(!pushable(c.client.predicted(), c.client.boats(), *world), "nobody pushes her from on deck");
    const auto beside = [&] { // wherever one can stand or swim
        const BoatState b = c.ship();
        glm::vec3 at = b.toWorld({boatModel(b.type).halfBeam + 1.0f, 0.0f, 0.0f});
        at.y = std::max(world->height(glm::vec2(at.x, at.z)), -1.0f) + 0.1f;
        server.movePlayer(me, at, uint16_t{0});
        c.look(0.2);
    };
    beside();
    check(pushable(c.client.predicted(), c.client.boats(), *world) != nullptr, "beside her one can");
    double took = 0.0;
    float fastest = 0.0f;
    for (; took < 140.0 && stranded(c.ship(), *world, 0.9f); took += 1.5) beside(), push(1.3), fastest = std::max(fastest, glm::length(glm::vec2(c.ship().velocity.x, c.ship().velocity.z)));
    const glm::vec3 moved = c.ship().position - lay;
    std::printf("  %s: afloat after %.0f s and %.1f m, at most %.2f m/s\n", type, took, d(glm::length(glm::vec2(moved.x, moved.z))), d(fastest));
    check(!stranded(c.ship(), *world, 0.3f) && glm::dot(glm::vec2(moved.x, moved.z), sea) > 0.5f, "and out she goes");
    check(glm::length(glm::vec2(moved.x, moved.z)) < 1.1f * static_cast<float>(took) && fastest < 2.2f, "slowly"); // a swell may lift her along for a moment
}

// The captain steers, and calls for more sail or less: the hands see to it
void sailOrders() {
    Company c(shipType("sloop"), false);
    c.server->modifyBoats([](std::vector<BoatState>& boats) { boats.front().holding = false, boats.front().cable = 0.0f, boats.front().position = {6000.0f, 0.0f, 6000.0f}; });
    c.hire(Temper::Sunny, CrewTask::Sails);
    c.look(0.5);
    const auto lowered = [&] { float most = 0.0f, least = 1.0f; const BoatState b = c.ship(); for (size_t i = 0; i < b.spec().sails.size(); ++i) most = std::max(most, b.sails[i].lowered), least = std::min(least, b.sails[i].lowered); return std::pair{least, most}; };
    const auto at = [&](float canvas) { const auto [least, most] = lowered(); return least > canvas - 0.07f && most < canvas + 0.07f; };
    PlayerControls order, use;
    use.use = true;
    const auto call = [&](uint8_t steps) { order.order = orderFor(Order::SetSails, steps), c.look(0.4, order); };
    c.until(90.0, [&] { return at(1.0f); });
    check(at(1.0f), "left to themselves they set all of it");
    call(0), c.until(6.0, [] { return false; });
    check(at(1.0f), "nobody gives orders but from the helm");
    c.server->movePlayer(c.client.id(), c.ship().spec().stations.front().stand);
    c.look(0.4), c.look(0.1, use), c.look(0.5);
    check(c.client.predicted().station == 0, "at the helm");
    call(2);
    const double took = c.until(60.0, [&] { return at(0.5f); });
    c.look(0.5);
    std::printf("  half sail after %.0f s: %.2f to %.2f, asked for %d, %s\n", took, d(lowered().first), d(lowered().second), c.client.crew().canvas, c.client.crew().hands.empty() ? "" : doingWords(c.client.crew().hands.front().doing));
    check(at(0.5f) && c.client.crew().canvas == 2, "half sail is half sail, and everybody can see what was asked for");
    c.until(30.0, [] { return false; });
    const float half = glm::length(c.ship().velocity);
    call(4), c.until(60.0, [&] { return at(1.0f); }), c.until(30.0, [] { return false; });
    const float full = glm::length(c.ship().velocity);
    std::printf("  %.1f m/s with half, %.1f m/s with all of it\n", d(half), d(full));
    check(at(1.0f) && full > half + 0.3f, "she goes faster with all of it");
    call(0), c.until(60.0, [&] { return furled(c.ship()); });
    check(furled(c.ship()), "and all of it can come in");
    c.server->modifyCrew([](CrewMind& m, double) { m.assign(m.book().hands.front().id, CrewTask::Navigate); });
    call(3), c.until(90.0, [&] { return at(0.75f); });
    check(at(0.75f), "whoever steers otherwise does it as well, if there is nobody else");
    call(9), c.look(0.3);
    check(c.client.crew().canvas == 3, "there is no more than all of it");
}

// From the pier to a mark two islands on: everybody at their work, by the rules everybody plays by.
void crewSails(const char* type, bool alone) {
    Company c(shipType(type), !alone); // or from her anchor
    c.hire(Temper::OldSalt, CrewTask::Navigate);
    if (!alone) c.hire(Temper::Sunny, CrewTask::Sails), c.hire(Temper::Grump, CrewTask::Sails);
    c.until(3.0, [] { return false; });
    const glm::vec3 from = c.ship().position;
    glm::vec2 mark{0.0f};
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        const auto way = villagesAround(*sim.world, {from.x, from.z});
        for (const Island& i : way)
            if (const float away = glm::length(i.center - glm::vec2(from.x, from.z)); away > 500.0f && mark == glm::vec2(0.0f)) mark = i.center;
        a.addMark(mark);
    });
    std::printf("  %s%s, %.0f m to go\n", type, alone ? ", alone" : "", d(glm::length(mark - glm::vec2(from.x, from.z))));
    float fastest = 0.0f, nearest = 1e9f;
    bool begun = false;
    std::map<std::pair<int, int>, double> spent;
    double last = c.server->time(), told = last;
    const double took = c.until(900.0, [&] {
        const BoatState b = c.ship();
        fastest = std::max(fastest, glm::length(b.velocity));
        nearest = std::min(nearest, glm::length(mark - glm::vec2(b.position.x, b.position.z)));
        const CrewBook book = c.server->crew();
        for (const Hand& h : book.hands) spent[{h.id, static_cast<int>(h.doing)}] += c.server->time() - last;
        last = c.server->time();
        if (std::getenv("CREW_LOG") && last - told > 10.0) {
            told = last;
            const auto r = c.server->crewReport();
            std::printf("  %5.0f  at %.0f %.0f  %.1f m/s  wheel %.2f cable %.0f lines %d  way %zu legs, shoves %d, canvas %.1f sails", last, d(b.position.x), d(b.position.z), d(glm::length(b.velocity)), d(b.wheel), d(b.cable), linesTied(b), r.legs, r.shoves, d(r.canvas));
            for (size_t i = 0; i < b.spec().sails.size(); ++i) std::printf(" %.2f", d(b.sails[i].lowered));
            for (const Hand& h : book.hands) {
                const auto p = c.server->handState(h.id);
                std::printf(" | %s boat %d st %d %.1f %.1f %.1f", kDoings[static_cast<int>(h.doing)], p->boat, p->station, d(p->position.x), d(p->position.y), d(p->position.z));
            }
            std::printf("\n");
        }
        begun = begun || c.server->crewReport().voyage;
        return begun && !c.server->crewReport().voyage;
    });
    const BoatState b = c.ship();
    const auto r = c.server->crewReport();
    for (const auto& [what, seconds] : spent) std::printf("    hand %d %s: %.0f s\n", what.first, kDoings[what.second], seconds);
    std::printf("  %.0f s, up to %.1f m/s, %.0f m from the mark, %d shoves\n", took, d(fastest), d(glm::length(mark - glm::vec2(b.position.x, b.position.z))), r.shoves);
    check(!r.voyage && fastest > 0.5f * b.spec().topSpeed, "she gets under way, and there");
    check(glm::length(mark - glm::vec2(b.position.x, b.position.z)) < 0.45f * glm::length(mark - glm::vec2(from.x, from.z)) + 350.0f, "to the island that was marked");
    c.until(60.0, [&] { return c.ship().holding && furled(c.ship()); });
    check(c.ship().holding, "at anchor");
    check(furled(c.ship()), "with her sails furled");
    check(c.server->crewReport().shoves <= 3, "and nobody got stuck");
    if (alone) return;
    bool chart = false;
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { chart = a.chart().course.empty(); });
    check(chart, "and the mark is off the chart");
}

// Into port and alongside, out again and round to a mark on the far side of the island, and back to the pier.
void crewPort(const char* type, bool large = false) {
    Company c(shipType(type), false, 9.5, true);
    c.hire(Temper::OldSalt, CrewTask::Navigate), c.hire(Temper::Sunny, CrewTask::Sails), c.hire(Temper::Grump, CrewTask::Sails);
    c.until(3.0, [] { return false; });
    const auto flat = [](glm::vec3 p) { return glm::vec2(p.x, p.z); };
    const glm::vec2 from = flat(c.ship().position);
    const WorldGenerator world(c.config.world);
    Island home;
    for (const Island& i : villagesAround(world, from, large ? 9000.0f : kTradeReach))
        if (!home.village && (i.largeHarbour() || !large)) home = i;
    if (large) // off that one, on the open sea
        c.server->modifyBoats([&](std::vector<BoatState>& boats) {
            glm::vec2 at = home.bay + 500.0f * home.villageDir;
            while (world.height(at) > -12.0f) at += 20.0f * home.villageDir;
            BoatState& b = boats.front();
            b.position = {at.x, b.position.y, at.y}, b.velocity = b.spin = glm::vec3(0.0f), b.cable = 0.0f, b.holding = b.dropping = false;
        });
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.addMark(*portOf(home, nullptr), true); });
    std::set<CrewDoing> seen;
    double told = 0.0;
    float nearest = 1e9f;
    std::ptrdiff_t holed = 0;
    const auto sail = [&](double most) {
        bool begun = false;
        return c.until(most, [&] {
            const BoatState b = c.ship();
            const auto r = c.server->crewReport();
            const CrewDoing doing = c.server->crew().hands.front().doing;
            seen.insert(doing);
            nearest = std::min(nearest, -world.height(flat(b.position)));
            if (const auto holes = std::ranges::count_if(b.leaks, [](uint8_t l) { return l > 0 && l < kPatched; }); holes > holed) {
                float shallow = 1e9f;
                for (const glm::vec3& k : boatModel(b.type).keelPoints) shallow = std::min(shallow, b.toWorld(k).y - world.height(flat(b.toWorld(k))));
                float weather = 0.0f;
                c.server->modifyAdventure([&](Adventure&, const std::vector<BoatState>&, SimulationWorld& sim) { weather = sim.sea->weather(flat(b.position)).x; });
                std::printf("  holed at %.0f s, %.0f %.0f, %.1f m/s, %.1f m under the keel, weather %.2f, %s\n", c.server->time(), d(b.position.x), d(b.position.z), d(glm::length(b.velocity)), d(shallow), d(weather), kDoings[static_cast<int>(doing)]);
            }
            holed = std::ranges::count_if(b.leaks, [](uint8_t l) { return l > 0 && l < kPatched; });
            if (std::getenv("CREW_LOG") && c.server->time() - told > 5.0) {
                told = c.server->time();
                std::printf("  %5.0f  at %.0f %.0f  heading %.2f  %.1f m/s  lines %d cable %.0f  %zu legs  canvas %.1f%s  %s  tired %d\n", told, d(b.position.x), d(b.position.z), d(b.heading()), d(glm::length(b.velocity)), static_cast<int>(linesTied(b)), d(b.cable), r.legs, d(r.canvas), r.warping ? "  warping" : "", kDoings[static_cast<int>(doing)], c.server->crew().hands.front().tired);
            }
            begun = begun || r.voyage;
            return begun && !r.voyage;
        });
    };
    const auto marks = [&] {
        size_t n = 0;
        c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { n = a.chart().course.size(); });
        return n;
    };
    const auto moored = [&](const char* what, double took) {
        c.until(30.0, [] { return false; });
        const BoatState b = c.ship();
        std::printf("  %s %s after %.0f s, %d lines, %.0f m from the port\n", type, what, took, static_cast<int>(linesTied(b)), d(glm::length(flat(b.position) - *portOf(home, nullptr))));
        check(linesTied(b) >= 2 && !c.server->crewReport().warping, "made fast at the pier");
        float drift = 0.0f; // she rides the swell, but stays where she is
        c.until(10.0, [&] { return drift = std::max(drift, glm::length(flat(c.ship().position - b.position))), false; });
        if (!furled(b) || drift >= 2.5f) {
            std::printf("  drifts %.2f m, cable %.1f, canvas %.1f, sails", d(drift), d(b.cable), d(c.server->crewReport().canvas));
            for (size_t i = 0; i < b.spec().sails.size(); ++i) std::printf(" %.2f", d(b.sails[i].lowered));
            for (const Hand& h : c.server->crew().hands) std::printf("  %s", kDoings[static_cast<int>(h.doing)]);
            std::printf("\n");
        }
        check(drift < 2.5f && b.cable == 0.0f && furled(b), "she lies still, with her sails furled");
        check(std::ranges::none_of(b.leaks, [](uint8_t l) { return l > 0 && l < kPatched; }), "and nothing is broken");
        check(marks() == 0, "the mark is off the chart");
    };
    moored("in port", sail(700.0));
    check(seen.contains(CrewDoing::Mooring), "she was warped in");

    // The far side: what used to be reached as soon as she lay off any shore of it
    const glm::vec2 far = home.center - 0.75f * home.radius * home.villageDir;
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.addMark(far); });
    const double round = sail(900.0);
    const glm::vec2 there = flat(c.ship().position) - home.center;
    std::printf("  on the other side after %.0f s, %.0f m from the mark, island %.0f m\n", round, d(glm::length(flat(c.ship().position) - far)), d(home.radius));
    c.until(60.0, [&] { return c.ship().holding && furled(c.ship()); });
    check(c.ship().holding, "round the island, and at anchor there");
    check(glm::dot(glm::normalize(there), -home.villageDir) > 0.7f, "on the side of the mark");
    float under = 1e9f;
    c.until(20.0, [&] {
        const BoatState b = c.ship();
        for (const glm::vec3& k : boatModel(b.type).keelPoints) under = std::min(under, b.toWorld(k).y - world.height(flat(b.toWorld(k))));
        return false;
    });
    std::printf("  %.1f m of water under the keel there\n", d(under));
    check(under > 0.5f, "with water under the keel");
    check(marks() == 0, "that one is done as well");

    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.addMark(*portOf(home, nullptr), true); });
    c.server->modifyCrew([&](CrewMind& m, double) { for (int i = 0; i < 3; ++i) m.tire(static_cast<uint8_t>(kFirstHand + i), 0), m.upset(static_cast<uint8_t>(kFirstHand + i), 0); });
    moored("back", sail(900.0));
    std::printf("  never in less than %.1f m of water\n", d(nearest));
}

// A port on the way to somewhere else: she puts in, stays a while, and goes on. And a ship too long for the
// pier anchors off it.
void crewPortCall() {
    const auto marks = [](Company& c) {
        size_t n = 0;
        c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { n = a.chart().course.size(); });
        return n;
    };
    const auto mark = [](Company& c, bool further) {
        const glm::vec3 at = c.ship().position;
        c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
            const Island home = villagesAround(*sim.world, {at.x, at.z}).front();
            a.addMark(*portOf(home, nullptr), true);
            if (further) a.addMark(home.bay + 900.0f * home.villageDir);
        });
    };
    {
        Company c(shipType("sloop"), false);
        c.hire(Temper::OldSalt, CrewTask::Navigate), c.hire(Temper::Sunny, CrewTask::Sails);
        mark(c, true);
        c.until(400.0, [&] { return linesTied(c.ship()) > 0; });
        check(linesTied(c.ship()) > 0 && marks(c) == 1, "she puts in on the way");
        const double stay = c.until(200.0, [&] { return linesTied(c.ship()) == 0; });
        std::printf("  in port for %.0f s\n", stay);
        check(stay > 60.0 && stay < 150.0, "stays a while");
        c.until(400.0, [&] { return marks(c) == 0 && c.ship().holding; });
        check(marks(c) == 0 && c.ship().holding, "and goes on to the next mark");

        // What a restart, and an older file, know of it
        mark(c, false);
        const WorldSave save = c.server->save();
        WorldSave read, older;
        check(decodeWorldSave(encodeWorldSave(save), read) == LoadResult::Loaded && read.adventure.chart.course == save.adventure.chart.course && read.adventure.chart.course.back().port, "a port is saved as one");
        check(decodeWorldSave(encodeWorldSave(save, 17), older) == LoadResult::Loaded && older.adventure.chart.course.size() == save.adventure.chart.course.size() && !older.adventure.chart.course.back().port, "older files have plain marks");
    }
    Company c(shipType("great-britain"), false);
    c.hire(Temper::OldSalt, CrewTask::Navigate), c.hire(Temper::Sunny, CrewTask::Sails);
    mark(c, false);
    c.until(300.0, [&] { return marks(c) == 0 && c.ship().holding; });
    check(marks(c) == 0 && c.ship().holding && linesTied(c.ship()) == 0, "too long for a small pier, she anchors off it");
    check(!c.server->crewReport().warping, "and is not hauled at any more");
}

// Which ships can go alongside where
void portsForAll() {
    JobSystem jobs{2};
    SessionConfig config;
    config.world.homeVillage = true;
    SimulationWorld sim(config, jobs);
    std::map<std::string, int> room, large, moored;
    int ports = 0, larges = 0;
    for (const Island& island : villagesAround(*sim.world, {0.0f, 0.0f}, 9000.0f)) {
        const auto layout = sim.colliders->layout(island);
        const auto harbour = surveyHarbour(*sim.world, island, *layout);
        if (!harbour) { std::printf("  no harbour: %s\n", island.town().name); continue; }
        ++ports, larges += island.largeHarbour();
        for (const char* type : {"sloop", "galleon", "barge", "junk", "war-galleon", "great-britain"}) {
            std::vector<Berth> all = harbour->berths;
            if (harbour->head) all.insert(all.begin(), *harbour->head);
            const auto n = std::ranges::count_if(all, [&](const Berth& b) { return approachTo(*sim.world, *harbour, b, shipType(type), 0.0f).has_value(); });
            // And do her lines reach a bollard there?
            size_t lines = 0;
            for (const Berth& b : all)
                if (const auto in = approachTo(*sim.world, *harbour, b, shipType(type), 0.0f); in && lines < 2) {
                    const glm::vec2 keel = in->lies.b - in->lies.a, at = 0.5f * (in->lies.a + in->lies.b);
                    sim.prefetch({at.x, 0.0f, at.y}, true);
                    BoatState boat;
                    boat.type = shipType(type), boat.position = {at.x, 0.0f, at.y}, boat.rotation = glm::angleAxis(std::atan2(keel.x, keel.y), glm::vec3(0.0f, 1.0f, 0.0f));
                    tieAlongside(boat, in->side, *sim.colliders);
                    lines = std::max(lines, linesTied(boat));
                    if (lines < 2) {
                        std::vector<glm::vec3> posts;
                        sim.colliders->gatherPosts(at, 90.0f, posts);
                        float nearest = 1e9f;
                        for (const glm::vec3& c : boat.spec().cleats) for (const glm::vec3& p : posts) if (c.x * in->side > 0.0f) nearest = std::min(nearest, glm::length(glm::vec2(boat.toWorld(c).x - p.x, boat.toWorld(c).z - p.z)));
                        std::printf("  %s, %s: %zu lines, %zu posts around, the nearest %.1f m from a cleat\n", island.town().name, type, linesTied(boat), posts.size(), d(nearest));
                    }
                }
            moored[type] += lines >= 2;
            room[type] += n > 0, large[type] += n > 0 && island.largeHarbour();
            if (n == 0) {
                const Berth& b = all.front();
                const BerthPlace at = placeAt(b, shipType(type));
                std::printf("  %s, %s%s: none of %zu berths, keel %.1f, fits %d, depth %.1f at the pier, %.1f abreast, %.1f outside\n", island.town().name, type, harbour->head ? " (head)" : "", all.size(), d(boatModel(shipType(type)).lowest), fits(shipType(type), b), d(sim.world->height(at.at)), d(sim.world->height(at.abreast)), d(sim.world->height(at.gate)));
            }
        }
    }
    for (const auto& [type, n] : room) {
        std::printf("  %s: %d of %d ports, %d with bollards in reach, %d of %d large ones\n", type.c_str(), n, ports, moored[type], large[type], larges);
        check(large[type] == larges && moored[type] == n, "there is room for her in every large harbour, and a bollard in reach wherever she fits");
        check(type == "great-britain" || n == ports, "and for all but the greatest in the small ones");
    }
}

// Ways across half the sea: there always is one, and it keeps off the land.
void seaRoutes() {
    SessionConfig config;
    const WorldGenerator world(config.world);
    int found = 0, asked = 0, ashore = 0;
    double longest = 0.0;
    for (const float half : {0.0f, 49.0f})
        for (int i = 0; i < 10; ++i) {
            const float a = 0.7f * static_cast<float>(i), reach = 2500.0f + 1100.0f * static_cast<float>(i);
            glm::vec2 from{300.0f * static_cast<float>(i), -5000.0f}, to = from + reach * glm::vec2(std::cos(a), std::sin(a));
            const auto roomy = [&](glm::vec2 p) {
                for (int k = 0; k < 9; ++k)
                    if (world.height(p + (k ? 45.0f : 0.0f) * glm::vec2(std::cos(0.785f * static_cast<float>(k)), std::sin(0.785f * static_cast<float>(k)))) > -6.5f) return false;
                return true;
            };
            while (!roomy(from)) from.x += 30.0f;
            while (!roomy(to)) to.x += 30.0f;
            Stopwatch watch;
            const auto way = planRoute(world, from, to, {}, half);
            longest = std::max(longest, watch.milliseconds());
            ++asked, found += !way.empty();
            glm::vec2 last = way.empty() ? from : way.front();
            for (const glm::vec2 p : way) {
                const int steps = static_cast<int>(glm::length(p - last) / 6.0f) + 1;
                for (int k = 1; k <= steps; ++k) if (const glm::vec2 q = glm::mix(last, p, static_cast<float>(k) / static_cast<float>(steps)); world.height(q) > -3.5f) ++ashore, std::printf("  way %d, half %.0f: %.1f m at %.0f %.0f\n", i, d(half), d(world.height(q)), d(q.x), d(q.y));
                last = p;
            }
        }
    std::printf("  %d of %d ways found, %d steps of them too shallow, the longest took %.0f ms to find\n", found, asked, ashore, longest);
    check(found == asked, "there is a way");
    check(ashore == 0, "through deep water");
}

// Everybody at everything there is aboard: to every sail and the capstan, up to the crow's nest and down
// again, into the bunks. And no ship without the two boards' places.
// Eight of them with time off, up and down all the stairs: nobody may go on walking without getting anywhere
void crewStairs(const char* type, double seconds = 300.0) {
    Company c(shipType(type));
    for (int i = 0; i < 8; ++i) c.hire(static_cast<Temper>(i), CrewTask::Relax);
    struct Trace {
        glm::vec3 at{0.0f};
        double since = 0.0;
        int walking = 0, samples = 0;
    };
    std::map<int, Trace> traces;
    int stuck = 0;
    c.until(seconds, [&] {
        for (const Hand& h : c.server->crew().hands) {
            const auto p = c.server->handState(h.id);
            Trace& t = traces[h.id];
            ++t.samples, t.walking += glm::length(glm::vec2(p->velocity.x, p->velocity.z)) > 0.2f || !p->grounded;
            if (glm::length(p->position - t.at) > 0.7f) t = {p->position, c.server->time(), 0, 0};
            else if (c.server->time() - t.since > 12.0) {
                if (2 * t.walking > t.samples) ++stuck, std::printf("  %s: hand %d walks on the spot at %.2f %.2f %.2f\n", type, h.id, d(p->position.x), d(p->position.y), d(p->position.z));
                t = {p->position, c.server->time(), 0, 0};
            }
        }
        return false;
    });
    std::printf("  %s: %d shoves\n", type, c.server->crewReport().shoves);
    check(stuck == 0, "nobody is stuck at the stairs");
    check(c.server->crewReport().shoves <= 8, "and hardly anybody has to be helped");
}
// The fish chest and the ice box have their places by the stove, also on ships from before that
void galleys() {
    const uint8_t chest = itemType("fish-chest"), ice = itemType("ice-box");
    for (const BoatType& ship : shipTypes()) {
        const auto now = deliveredWith(ship);
        if (ship.bare) { check(now.empty(), ship.id + ": comes with empty rooms"); continue; }
        const auto fish = std::ranges::find(now, chest, &Fitting::type);
        float fire = 1e9f, cold = 1e9f;
        for (const Fitting& f : now) {
            if (!f.spec().furniture()) continue;
            const Furniture kind = kPieces[static_cast<size_t>(f.spec().piece)].kind;
            if (kind == Furniture::Stove || kind == Furniture::Range) fire = std::min(fire, glm::length(f.position - fish->position));
            if (f.type == ice) cold = std::min(cold, glm::length(f.position - fish->position));
        }
        if (ship.id == "sloop") continue; // no galley
        check(fire < 12.0f && cold < 4.0f, ship.id + ": the fish chest is in the galley, by the ice box");
        for (const Fitting& mine : now) {
            if (&mine != &*fish && (mine.type != ice || cold != glm::length(mine.position - fish->position))) continue;
            const Solid room = roomOf(mine.spec(), mine.position, mine.yaw);
            for (const Fitting& f : now)
                if (&f != &mine && f.spec().solid().y > 0.0f && pushOut(room, roomOf(f.spec(), f.position, f.yaw))) check(false, ship.id + ": nothing stands in " + mine.spec().id + " but " + f.spec().id);
            for (const Solid& s : ship.solids)
                if (const auto push = pushOut(room, s); push && glm::length(*push) > 0.12f) check(false, std::format("{}: {} stands in a wall at {:.2f} {:.2f} {:.2f}, by {:.2f}", ship.id, mine.spec().id, s.center.x, s.center.y, s.center.z, glm::length(*push)));
        }
        if (ship.family == "royal-clipper") continue; // she never had it anywhere else
        // An old ship, with a fish in the chest
        const float z = ship.family == "barge" ? -14.45f : ship.family == "junk" ? -12.10f : ship.family == "great-britain" ? -47.1f : -13.1f, x = ship.family == "barge" ? -1.40f : ship.family == "junk" ? -1.55f : ship.family == "great-britain" ? -1.85f : -1.8f;
        WorldSave save;
        FamilyFittings old{ship.family, now};
        const bool had = ship.family == "barge" || ship.family == "great-britain";
        if (!had) std::erase_if(old.fittings, [&](const Fitting& f) { return f.type == ice; });
        uint16_t id = 0;
        for (Fitting& f : old.fittings) {
            f.id = ++id;
            if (f.type == chest) f.position = {x, 5.0f, z}, f.worth = 7;
        }
        save.adventure.nextItem = 1, save.adventure.nextChest = 8;
        save.adventure.tackle.emplace().larder = {{7, fishItem(FishKind::Cod), packFish(3.0f)}};
        const auto resumed = [&](uint32_t version) {
            WorldSave back;
            check(decodeWorldSave(encodeWorldSave(save, version), back) == LoadResult::Loaded, "the file is read");
            Adventure a(1);
            a.restore(back.adventure, true);
            return a.save();
        };
        save.adventure.fitted = {old};
        const AdventureSave then = resumed(16);
        const auto& list = then.fitted.front().fittings;
        const auto moved = std::ranges::find(list, chest, &Fitting::type);
        check(glm::length(moved->position - fish->position) < 0.01f && moved->worth == 7 && then.tackle->larder.size() == 1, ship.id + ": in an older world it is moved there, with the fish");
        check(std::ranges::contains(list, ice, &Fitting::type) && list.size() == now.size(), ship.id + ": and there is an ice box");
        std::set<uint16_t> ids;
        for (const Fitting& f : list) ids.insert(f.id);
        check(ids.size() == list.size() && !ids.contains(0), "each thing with its own number");
        for (Fitting& f : save.adventure.fitted.front().fittings)
            if (f.type == chest) f.position.x += 0.5f;
        const AdventureSave own = resumed(16);
        check(std::abs(std::ranges::find(own.fitted.front().fittings, chest, &Fitting::type)->position.z - z) < 0.01f, ship.id + ": but not if the players have put it somewhere");
    }
}
// What the ship lives on: half full to begin with, kept on shelves, used for meals and for holes, and bought again.
void shipStores() {
    constexpr auto F = Provision::Food, W = Provision::Wood;
    SessionConfig c;
    c.world.homeVillage = true;
    Tank t(c);
    for (size_t i = 0; i < shipTypes().size(); ++i) {
        const BoatType& ship = shipTypes()[i];
        Adventure a(5);
        std::vector<BoatState> boats{makeBoat(static_cast<uint16_t>(i), 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
        a.fitOut(boats);
        const Stores& s = a.state().stores;
        std::printf("  %-16s %3d of %3d meals, %2d of %2d planks\n", ship.id.c_str(), s.of(F), ship.stockpile.food, s.of(W), ship.stockpile.wood);
        check(s.of(F) >= 20 && s.of(W) >= 8 && s.of(F) == ship.stockpile.food / 2 && s.of(W) == ship.stockpile.wood / 2, "she starts half full");
        bool food = false, wood = false;
        for (const Fitting& f : a.ships()[0].fittings)
            if (f.spec().furniture()) food = food || keeps(kPieces[static_cast<size_t>(f.spec().piece)].kind, F), wood = wood || keeps(kPieces[static_cast<size_t>(f.spec().piece)].kind, W);
        check(((food && wood) || ship.bare) && ship.manifest, "with shelves for both, and a board that says so");
    }
    check(provisionsIn(itemType("timber")).kind == W && provisionsIn(itemType("timber")).units && provisionsIn(itemType("fruit-crate")).units && !provisionsIn(itemType("rum-keg")).units, "timber and fruit are provisions, rum is not");
    check(seenOf(9, 0.0f) == 0 && seenOf(9, 0.01f) == 1 && seenOf(9, 0.5f) == 5 && seenOf(9, 1.0f) == 9, "the shelves show how much there is");

    // Another ship at the beginning is half full as well; later on what there is stays
    std::vector<BoatState> sloop{makeBoat(shipType("sloop"), 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)}, galleon{makeBoat(shipType("galleon"), 1, {9000.0f, 0.0f, 9000.0f}, 0.0f)};
    const BoatType &small = sloop[0].spec(), &large = galleon[0].spec();
    Adventure a(5);
    const Stores& s = a.state().stores;
    a.fitOut(sloop), a.fitOut(galleon);
    check(s.of(F) == large.stockpile.food / 2, "so is another one chosen at the beginning");
    check(a.ration() && s.of(F) == large.stockpile.food / 2 - 1, "a meal is one less");
    a.fitOut(sloop);
    check(s.of(F) == large.stockpile.food / 2 - 1, "later on, what there is comes along");

    const auto told = [&](EventKind kind) { return std::ranges::count(a.state().events, kind, &AdventureEvent::kind); };
    a.setStores(1, 0);
    check(a.ration() && told(EventKind::StoresLow) == 1 && !a.ration() && s.of(F) == 0, "the last one is announced, and then there are none");

    // Out of the hold, and from the merchant
    PlayerState p;
    p.boat = 1, p.position = small.spawns.front();
    const auto order = [&](Order what, uint8_t which) {
        PlayerInput in;
        in.buttons = buttons::Order, in.target = orderFor(what, which);
        a.act(1, p, in, sloop, t.sim);
    };
    const uint8_t fruit = itemType("fruit-crate"), rum = itemType("rum-keg");
    a.stow(fruit), a.stow(rum);
    order(Order::UseAsStores, fruit), order(Order::UseAsStores, fruit), order(Order::UseAsStores, rum);
    check(s.of(F) == provisionsIn(fruit).units && !std::ranges::contains(a.state().store, fruit, &Stored::type) && std::ranges::contains(a.state().store, rum, &Stored::type), "a crate of fruit goes on the shelf, once");
    order(Order::EatStores, 0);
    check(p.fed > 60.0f && s.of(F) == provisionsIn(fruit).units - 1, "one can have a bite");
    a.earn(1000);
    order(Order::BuyStores, 1);
    check(s.of(W) == 0 && a.state().gold == 1000, "nobody sells anything out at sea");
    const auto town = t.sim.colliders->layout(*t.sim.world->islandInCell(0, 0));
    const auto m = std::ranges::find(town->people, TownRole::Merchant, &Townsperson::role);
    if (m == town->people.end()) return check(false, "there is a merchant");
    p.boat = 0, p.position = m->position + glm::vec3(std::sin(m->yaw), 0.0f, std::cos(m->yaw));
    order(Order::BuyStores, 1);
    check(s.of(W) == provisionInfo(W).lot && a.state().gold == 1000 - provisionInfo(W).price, "a merchant does");
    for (int i = 0; i < 30; ++i) order(Order::BuyStores, 0), order(Order::BuyStores, 1);
    const uint32_t gold = a.state().gold;
    order(Order::BuyStores, 0);
    check(s.of(F) == small.stockpile.food && s.of(W) == small.stockpile.wood && a.state().gold == gold && told(EventKind::StoresFull) > 0, "until she is full, and then no gold is taken");
    for (uint32_t before = 0; before != a.state().gold;) before = a.state().gold, a.setStores(0, 0), order(Order::BuyStores, 0);
    check(a.state().gold < provisionInfo(F).price && s.of(F) == 0, "and not without gold");

    // Kept with the world; ships from before get shelves, half full
    a.fitOut(galleon);
    a.setStores(11, 7);
    WorldSave w, back;
    w.adventure = a.save();
    const auto bytes = encodeWorldSave(w);
    check(decodeWorldSave(bytes, back) == LoadResult::Loaded && encodeWorldSave(back) == bytes, "a file with stores can be read");
    Adventure b(6);
    b.restore(back.adventure, true), b.fitOut(galleon);
    check(b.state().stores.of(F) == 11 && b.state().stores.of(W) == 7, "and has them");
    const auto shelves = [](const Adventure& of) { return std::ranges::count_if(of.ships()[0].fittings, [](const Fitting& f) { return f.spec().furniture() && keepsStores(kPieces[static_cast<size_t>(f.spec().piece)].kind); }); };
    for (FamilyFittings& own : w.adventure.fitted) std::erase_if(own.fittings, [](const Fitting& f) { return f.spec().furniture() && keepsStores(kPieces[static_cast<size_t>(f.spec().piece)].kind); });
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(w, 19), old) == LoadResult::Loaded && old.adventure.noShelves, "an older file is still read");
    Adventure o(7);
    o.restore(old.adventure, true), o.fitOut(galleon);
    check(shelves(o) == 2 && o.state().stores.of(F) == large.stockpile.food / 2, "and gets shelves, half full");
    std::set<uint16_t> ids;
    for (const Fitting& f : o.ships()[0].fittings) ids.insert(f.id);
    check(ids.size() == o.ships()[0].fittings.size(), "everything aboard has a number of its own");
}

// The shelves and the board can be got at on every ship, and the crew eats from them when the stove is cold.
void crewStores(const char* type) {
    Company c(shipType(type), false, 9.5);
    const BoatState b = c.ship();
    const auto stores = [&] { Stores s; c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { s = a.state().stores; }); return s; };
    c.server->modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { while (a.dishUp()) {} a.setStores(6, 5); });
    // Each place from in front of it
    struct Place { glm::vec3 foot; float yaw, up; };
    std::vector<Place> places{{glm::vec3(*b.spec().manifest), b.spec().manifest->w, 1.35f}};
    for (const Furnishing& f : b.spec().furnishings) if (keepsStores(f.kind)) places.push_back({f.at, f.yaw, 0.6f * furnitureSize(f.kind).y});
    check(places.size() >= 2, "there is a board, and somewhere to keep things");
    for (const auto& at : b.spec().stations) {
        const glm::vec3 to = at.stand - glm::vec3(*b.spec().manifest);
        const float yaw = b.spec().manifest->w, across = std::abs(to.x * std::cos(yaw) - to.z * std::sin(yaw)), along = std::abs(to.x * std::sin(yaw) + to.z * std::cos(yaw));
        if (std::abs(to.y) < 1.5f && across < 0.62f + 0.25f && along < 1.0f) std::printf("  a station at %.2f %.2f\n", d(at.stand.x), d(at.stand.z)), check(false, "nobody works where the board is, or looks at the back of it");
    }
    for (const Place& place : places) {
        bool reached = false;
        for (const auto& [side, away] : {std::pair(0.0f, 1.15f), std::pair(0.35f, 1.15f), std::pair(-0.35f, 1.15f), std::pair(0.0f, 0.82f)}) {
            PlayerState p = *c.server->handState(c.client.id());
            p.boat = b.id, p.mode = PlayerMode::Walk, p.station = -1;
            p.position = place.foot + away * glm::vec3(std::sin(place.yaw + side), 0.0f, std::cos(place.yaw + side));
            Body body{p.position, {}};
            resolveSolids(b.spec().solids, {0.3f, 1.7f, 0.3f}, body);
            if (glm::length(body.position - p.position) > 0.1f) continue; // no room to stand
            const glm::vec3 to = place.foot + glm::vec3(0.0f, place.up - kEyeHeight, 0.0f) - p.position;
            p.yaw = std::atan2(to.x, to.z), p.pitch = std::atan2(to.y, glm::length(glm::vec2(to.x, to.z)));
            c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld& sim) {
                reached = reached || std::ranges::contains(findInteractions(c.client.id(), p, a.state().items, a.ships(), boats, sim), Interaction::Kind::Manifest, &Interaction::kind);
            });
        }
        if (!reached) std::printf("  nothing to press F on at %.2f %.2f %.2f\n", d(place.foot.x), d(place.foot.y), d(place.foot.z));
        check(reached, "the manifest can be read there");
    }
    PlayerState behind = *c.server->handState(c.client.id());
    const glm::vec4 board = *b.spec().manifest;
    behind.boat = b.id, behind.position = glm::vec3(board) - 1.1f * glm::vec3(std::sin(board.w), 0.0f, std::cos(board.w));
    check(!atManifest(behind, std::span(&b, 1)), "but not from behind: who stands there wants something else");
    c.hire(Temper::Sunny, CrewTask::Relax), c.hire(Temper::OldSalt, CrewTask::Sails);
    c.until(5.0, [] { return false; });
    c.server->modifyCrew([](CrewMind& m, double) { m.upset(kFirstHand, 90), m.upset(kFirstHand + 1, 90); });
    c.until(0.5, [] { return false; });
    const double took = c.until(120.0, [&] { return std::ranges::all_of(c.server->crew().hands, [](const Hand& h) { return h.hunger < 30; }); });
    std::printf("  %s: both have eaten after %.0f s, %d meals left, %d shoves\n", type, took, stores().of(Provision::Food), c.server->crewReport().shoves);
    check(took < 115.0 && stores().of(Provision::Food) == 4, "the hungry take a meal each from the shelf");
    check(c.server->crewReport().shoves <= 3, "nobody gets stuck");
}

// Each in a room of their own, where they go when they are worn out or starving. The cook goes on.
void crewCabins() {
    const uint16_t type = shipType("great-britain");
    const BoatType& ship = shipTypes()[type];
    std::set<const Cabin*> rooms;
    const auto things = deliveredWith(ship);
    for (uint8_t i = 0; i < kMostHands; ++i) {
        const Cabin* room = cabinOf(ship, static_cast<uint8_t>(kFirstHand + i));
        if (!room) return check(false, "there is a room for everybody");
        rooms.insert(room);
        check(std::ranges::any_of(things, [&](const Fitting& f) {
            return room->holds(f.position) && f.spec().furniture() && std::ranges::any_of(uses(), [&](const FurnitureUse& u) { return u.kind == kPieces[static_cast<size_t>(f.spec().piece)].kind && u.stance == Stance::Lie; });
        }), room->name + " has a bed");
    }
    check(rooms.size() == kMostHands && !cabinOf(shipTypes()[shipType("sloop")], kFirstHand), "each their own, and none on a sloop");

    Company c(type, false, 9.5);
    const std::array<CrewTask, 8> tasks{CrewTask::Sails, CrewTask::Galley, CrewTask::Lookout, CrewTask::Carpenter, CrewTask::Navigate, CrewTask::Sails, CrewTask::Relax, CrewTask::Gunner};
    for (size_t i = 0; i < tasks.size(); ++i) c.hire(static_cast<Temper>(i), tasks[i]);
    c.until(20.0, [] { return false; });
    const auto everybody = [&](bool starving) {
        c.server->modifyCrew([&](CrewMind& m, double) { for (size_t i = 0; i < tasks.size(); ++i) m.tire(static_cast<uint8_t>(kFirstHand + i), starving ? 0 : 97, starving); });
    };
    const auto home = [&](const Hand& h) { return cabinOf(ship, h.id)->holds(c.server->handState(h.id)->position); };
    std::set<uint8_t> slept;
    bool cook = true, strange = false;
    everybody(false);
    const double took = c.until(260.0, [&] {
        for (const Hand& h : c.server->crew().hands) {
            if (h.task == CrewTask::Galley) cook = cook && h.doing != CrewDoing::Retiring && h.doing != CrewDoing::Sleeping;
            else if (h.doing == CrewDoing::Sleeping) (home(h) ? void(slept.insert(h.id)) : void(strange = true));
        }
        return slept.size() == tasks.size() - 1;
    });
    std::printf("  %zu asleep in their rooms after %.0f s\n", slept.size(), took);
    for (const Hand& h : c.server->crew().hands)
        if (!slept.contains(h.id) && h.task != CrewTask::Galley) { const auto p = c.server->handState(h.id); std::printf("  hand %d is %s at %.1f %.1f %.1f\n", h.id, kDoings[static_cast<int>(h.doing)], d(p->position.x), d(p->position.y), d(p->position.z)); }
    check(slept.size() == tasks.size() - 1 && !strange, "worn out, all of them go to sleep in their own rooms");
    check(cook, "but the cook goes on");
    c.until(330.0, [&] { return std::ranges::none_of(c.server->crew().hands, [](const Hand& h) { return h.task != CrewTask::Relax && (h.doing == CrewDoing::Sleeping || h.doing == CrewDoing::Retiring); }); });
    check(std::ranges::none_of(c.server->crew().hands, [](const Hand& h) { return h.task != CrewTask::Relax && (h.doing == CrewDoing::Sleeping || h.doing == CrewDoing::Retiring); }), "rested, they are back at work");

    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { while (a.dishUp()) {} a.setStores(0, 0); });
    everybody(true);
    std::set<uint8_t> sit;
    c.until(200.0, [&] {
        c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { while (a.dishUp()) {} });
        for (const Hand& h : c.server->crew().hands)
            if (h.doing == CrewDoing::Starving && home(h)) sit.insert(h.id);
        return sit.size() == tasks.size() - 1;
    });
    std::printf("  %zu in their rooms, hungry\n", sit.size());
    check(sit.size() == tasks.size() - 1, "without food they stay in their rooms");
    c.server->modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.stockGalley(10); });
    c.until(240.0, [&] { return std::ranges::none_of(c.server->crew().hands, [](const Hand& h) { return h.doing == CrewDoing::Starving; }); });
    check(std::ranges::none_of(c.server->crew().hands, [](const Hand& h) { return h.doing == CrewDoing::Starving; }), "and come out again when there is some");
    check(c.server->crewReport().shoves <= 6, "nobody gets stuck");
}
// At dinner time they sit down together. Whoever steers goes on steering, and gets a plate.
void crewDinner(const char* type, size_t places) {
    Company c(shipType(type), false, 16.6);
    const std::array<CrewTask, 6> tasks{CrewTask::Navigate, CrewTask::Sails, CrewTask::Galley, CrewTask::Relax, CrewTask::Lookout, CrewTask::Carpenter};
    for (size_t i = 0; i < tasks.size(); ++i) c.hire(static_cast<Temper>(i), tasks[i]);
    const glm::vec3 from = c.ship().position;
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        for (const Island& i : villagesAround(*sim.world, {from.x, from.z}))
            if (glm::length(i.center - glm::vec2(from.x, from.z)) > 1500.0f) { a.addMark(i.center); break; }
        a.stockGalley(6);
    });
    const auto hours = [&] { return c.config.hoursAt(c.server->time()); };
    c.until(200.0, [&] { return hours() > kDinnerFrom - 0.05; });
    c.server->modifyCrew([&](CrewMind& m, double) { for (size_t i = 0; i < tasks.size(); ++i) m.upset(static_cast<uint8_t>(kFirstHand + i), 50); });
    c.until(0.5, [] { return false; });
    size_t most = 0, together = 0;
    bool steers = true, seen = false, facing = true;
    std::set<uint8_t> fed;
    std::optional<Mess> mess;
    std::vector<glm::vec3> tables;
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { mess = messOf(a.ships()[0].fittings);
        for (const Fitting& f : a.ships()[0].fittings)
            if (f.spec().furniture() && kPieces[static_cast<size_t>(f.spec().piece)].kind == Furniture::MessTable) tables.push_back(f.position);
    });
    if (!mess) return check(false, "there is a table");
    c.until(200.0, [&] {
        size_t seated = 0, there = 0;
        for (const Hand& h : c.server->crew().hands) {
            const auto p = c.server->handState(h.id);
            if (h.hunger < 20) fed.insert(h.id);
            if (h.task == CrewTask::Navigate) steers = steers && h.doing != CrewDoing::Dining, seen = seen || h.doing == CrewDoing::Steering;
            else if (h.doing == CrewDoing::Dining && glm::length(p->position - mess->table) < 6.0f) ++there, seated += p->use && uses()[p->use - 1u].stance == Stance::Sit;
            if (h.doing == CrewDoing::Dining && p->use)
                facing = facing && std::ranges::any_of(tables, [&](glm::vec3 t) { return glm::length(t - p->position) < 2.2f && glm::dot(glm::vec2(t.x - p->position.x, t.z - p->position.z), glm::vec2(std::sin(p->useYaw), std::cos(p->useYaw))) > 0.2f; });
        }
        most = std::max(most, seated), together = std::max(together, there);
        return hours() > kDinnerTo;
    });
    std::printf("  %s: %zu at the table together, %zu of them sitting, %zu have eaten\n", type, together, most, fed.size());
    for (const Hand& h : c.server->crew().hands) { const auto p = c.server->handState(h.id); std::printf("    %s is %s, hunger %d, at %.1f %.1f %.1f\n", crewTask(h.task).name, kDoings[static_cast<int>(h.doing)], h.hunger, d(p->position.x), d(p->position.y), d(p->position.z)); }
    check(together == tasks.size() - 1, "everybody else comes to the table");
    check(most >= places, "and sits down, as long as there are seats");
    check(facing, "facing it");
    check(steers && seen, "whoever steers stays at the wheel");
    check(fed.size() == tasks.size(), "and all of them eat");
    c.until(20.0, [] { return false; });
    check(std::ranges::none_of(c.server->crew().hands, [](const Hand& h) { return h.doing == CrewDoing::Dining; }), "then it is back to work");
    check(c.server->crewReport().shoves <= 3, "nobody gets stuck");
}
void crewAboard(const char* type) {
    Company c(shipType(type), false, 23.0); // at night they sleep
    const BoatState b = c.ship();
    check(b.spec().crewBoard.has_value(), "there is a board for the crew");
    check(plankOf(b.type).has_value(), "and a place for the plank");
    for (const Temper t : {Temper::Sunny, Temper::Peacock, Temper::Timid, Temper::Dreamer}) c.hire(t, CrewTask::Relax);
    std::map<uint8_t, std::set<CrewDoing>> seen;
    const auto watch = [&] { for (const Hand& h : c.server->crew().hands) seen[h.id].insert(h.doing); };
    const auto count = [&](CrewDoing what) { return std::ranges::count_if(seen, [&](const auto& e) { return e.second.contains(what); }); };
    const auto asleep = [&] {
        size_t n = 0;
        for (const Hand& h : c.server->crew().hands)
            if (const auto p = c.server->handState(h.id); p && p->use && uses()[p->use - 1u].stance == Stance::Lie) ++n;
        return n;
    };
    const float beds = static_cast<float>(c.until(120.0, [&] { return watch(), asleep() >= 4; }));
    std::printf("  %s: %zu asleep after %.0f s, %d shoves\n", type, asleep(), d(beds), c.server->crewReport().shoves);
    if (std::string_view(type) != "sloop") check(asleep() >= 3, "they find their bunks at night");
    c.server->modifyCrew([](CrewMind& m, double) { m.assign(kFirstHand, CrewTask::Lookout), m.assign(kFirstHand + 1, CrewTask::Sails); });
    const auto aloft = [&] { return c.server->handState(kFirstHand)->position.y > b.spec().nests.front().floor.y - 0.3f && c.server->handState(kFirstHand)->mode == PlayerMode::Walk; };
    const double climb = c.until(120.0, aloft);
    std::printf("  aloft after %.0f s\n", climb);
    if (const auto p = c.server->handState(kFirstHand); !aloft()) std::printf("  at %.2f %.2f %.2f, looking %.2f, mode %d, station %d, use %d\n", d(p->position.x), d(p->position.y), d(p->position.z), d(p->yaw), static_cast<int>(p->mode), p->station, p->use);
    check(aloft(), "one of them climbs up to the crow's nest");
    c.until(20.0, [] { return false; });
    check(aloft() && c.server->crew().hands.front().doing == CrewDoing::LookingOut, "and keeps a lookout there");
    c.server->modifyCrew([](CrewMind& m, double) { m.assign(kFirstHand, CrewTask::Sails); });
    const double down = c.until(120.0, [&] { return c.server->handState(kFirstHand)->position.y < b.spec().spawns.front().y + 3.0f && c.server->handState(kFirstHand)->mode == PlayerMode::Walk; });
    std::printf("  down after %.0f s, %d shoves\n", down, c.server->crewReport().shoves);
    check(down < 115.0, "and comes down again");
    check(c.server->crewReport().shoves <= 4, "nobody gets stuck");

    // What a full crew costs: they must not hold up the clock
    const auto cost = [&] {
        Stopwatch watch;
        c.server->hurry(6.0);
        return watch.milliseconds() / 360.0;
    };
    const double some = cost();
    for (int i = 0; i < 4; ++i) c.hire(static_cast<Temper>(i + 2), static_cast<CrewTask>(i + 1));
    const double all = cost();
    std::printf("  a step takes %.2f ms with four of them, %.2f ms with eight\n", some, all);
    check(all < 8.0, "eight hands leave time to spare in a step of 16.7 ms");
}

// The galley: fish are caught, fried and put by, and the hungry eat them. All by itself, and nothing of
// it lands in the players' book.
void crewGalley(const char* type) {
    Company c(shipType(type), false);
    c.hire(Temper::Glutton, CrewTask::Galley);
    c.hire(Temper::Sunny, CrewTask::Relax);
    std::map<int, double> spent;
    double last = c.server->time();
    TackleBox box;
    size_t most = 0;
    bool ate = false, hungry = false;
    const auto look = [&] {
        for (const Hand& h : c.server->crew().hands) {
            if (h.id == kFirstHand) spent[static_cast<int>(h.doing)] += c.server->time() - last;
            if (h.id == kFirstHand + 1 && h.hunger < 20 && hungry) ate = true;
        }
        last = c.server->time();
        c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { box = a.tackle(); });
        most = std::max(most, box.larder.size());
        return false;
    };
    const auto cooked = [&] { return std::ranges::count_if(box.larder, [](const Stowed& f) { return fishDone(f.worth) == Doneness::Cooked; }); };
    const double first = c.until(700.0, [&] { return look(), cooked() >= 2; });
    for (const auto& [what, seconds] : spent) std::printf("    %s: %.0f s\n", kDoings[what], seconds);
    const auto p = c.server->handState(kFirstHand);
    std::printf("  %zu in the chest after %.0f s, %td of them cooked; the cook is at %.1f %.1f %.1f with %d in their arms\n", box.larder.size(), first, cooked(), d(p->position.x), d(p->position.y), d(p->position.z), p->carrying);
    check(cooked() >= 2, "fish is caught, cooked and put away");
    c.server->modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) {
        for (const Stowed& f : box.larder)
            for (const Fitting& chest : a.ships()[0].fittings)
                if (chest.worth == f.chest && chest.spec().furniture()) {
                    const Furniture kind = kPieces[static_cast<size_t>(chest.spec().piece)].kind;
                    if (kind == Furniture::FishChest || kind == Furniture::IceBox) check((kind == Furniture::IceBox) == (fishDone(f.worth) == Doneness::Cooked), "raw in the fish chest, cooked in the ice box");
                }
    });
    check(std::ranges::all_of(box.book, [](const CatchRecord& r) { return r.count == 0; }), "which is nothing for the players' book");
    c.server->modifyCrew([](CrewMind& m, double) { m.upset(kFirstHand + 1, 90); });
    hungry = true;
    c.until(0.5, [] { return false; });
    c.until(90.0, [&] { return look(), ate; });
    check(ate, "whoever is hungry goes and eats");
    check(c.server->crewReport().shoves <= 4, "nobody gets stuck");
    // The cook is hungry as well: what they take out is eaten, not put back
    c.server->modifyCrew([](CrewMind& m, double) { m.upset(kFirstHand, 95); });
    size_t before = 0;
    c.until(0.5, [&] { return look(), before = static_cast<size_t>(cooked()), false; });
    bool fed = false;
    int taken = 0;
    size_t last2 = before;
    c.until(120.0, [&] {
        look();
        taken += static_cast<size_t>(cooked()) < last2, last2 = static_cast<size_t>(cooked());
        for (const Hand& h : c.server->crew().hands) fed = fed || (h.id == kFirstHand && h.hunger < 20);
        return fed;
    });
    check(fed && taken <= 1, "a hungry cook takes one and eats it");
}

// What there is to see from the crow's nest is called out, once.
void crewLookout() {
    Company c(shipType("sloop"), false);
    c.hire(Temper::OldSalt, CrewTask::Lookout);
    std::set<uint16_t> called;
    std::map<int, int> kinds;
    const double t = c.until(240.0, [&] {
        for (const Sighting& s : c.server->adventure().sightings)
            if (called.insert(s.id).second) ++kinds[static_cast<int>(s.kind)];
        return false;
    });
    for (const auto& [kind, n] : kinds) std::printf("  sight %d: %d times in %.0f s\n", kind, n, t);
    check(kinds[static_cast<int>(SightKind::Land)] >= 1, "land is called out");
    check(called.size() <= 14, "and they do not go on about it");
}

// Holes are nailed up, and the water goes overboard.
void crewCarpenter(const char* type) {
    Company c(shipType(type), false, 9.5, true);
    c.hire(Temper::Grump, CrewTask::Carpenter);
    c.hire(Temper::Sunny, CrewTask::Relax);
    c.until(3.0, [] { return false; });
    size_t holes = 0;
    c.server->modifyBoats([&](std::vector<BoatState>& boats) {
        BoatState& b = boats.front();
        const size_t n = b.spec().leakSites.size();
        for (const size_t i : {n / 5, n / 2, 4 * n / 5}) b.leaks[i] = 1, ++holes;
        b.water = 0.10f;
    });
    c.until(1.0, [] { return false; });
    std::map<std::pair<int, int>, double> spent;
    double last = c.server->time();
    const double dry = c.until(300.0, [&] {
        const BoatState b = c.ship();
        for (const Hand& h : c.server->crew().hands) spent[{h.id, static_cast<int>(h.doing)}] += c.server->time() - last;
        last = c.server->time();
        return openLeaks(b) == 0 && b.water < 0.015f;
    });
    for (const auto& [what, seconds] : spent) std::printf("    %d %s: %.0f s\n", what.first, kDoings[what.second], seconds);
    const BoatState b = c.ship();
    std::printf("  %s: %d of %zu holes open and %.3f of water after %.0f s\n", type, openLeaks(b), holes, d(b.water), dry);
    check(openLeaks(b) == 0, "all holes are mended");
    check(b.water < 0.015f, "and she is dry");
    check(spent.contains({kFirstHand + 1, static_cast<int>(CrewDoing::Bailing)}) || spent.contains({kFirstHand + 1, static_cast<int>(CrewDoing::Pumping)}) || spent.contains({kFirstHand + 1, static_cast<int>(CrewDoing::Patching)}), "whoever has time off lends a hand");
}

// Cannons are loaded, and fired where the captain points.
void crewGunner() {
    Company c(shipType("war-galleon"), false);
    c.hire(Temper::Grump, CrewTask::Gunner), c.hire(Temper::OldSalt, CrewTask::Gunner);
    c.hire(Temper::Sunny, CrewTask::Navigate);
    const size_t guns = c.ship().spec().guns.size();
    const auto loaded = [&](float side) {
        const BoatState b = c.ship();
        int n = 0;
        for (size_t i = 0; i < guns; ++i) n += b.guns[i].load >= 1.0f && b.spec().guns[i].side == side;
        return n;
    };
    c.server->modifyBoats([](std::vector<BoatState>& boats) { for (GunState& g : boats.front().guns) g.load = 0.0f; });
    c.until(1.0, [] { return false; });
    const double took = c.until(400.0, [&] { return loaded(1.0f) + loaded(-1.0f) == static_cast<int>(guns); });
    std::printf("  %d of %zu guns loaded after %.0f s\n", loaded(1.0f) + loaded(-1.0f), guns, took);
    check(loaded(1.0f) + loaded(-1.0f) == static_cast<int>(guns), "all guns are loaded");
    c.server->movePlayer(c.client.id(), c.ship().spec().spawns.front(), c.ship().id);
    c.look(0.4);
    PlayerControls controls;
    controls.look = {glm::half_pi<float>() - c.client.lookYaw(), -0.05f - c.client.lookPitch()}; // out over her port side
    c.look(0.05, controls);
    c.look(0.2);
    controls = {};
    controls.order = orderFor(Order::Broadside, 0);
    c.look(0.3, controls);
    int most = 0;
    std::set<uint32_t> balls;
    const double fired = c.until(60.0, [&] {
        for (const Shot& s : c.server->shots()) balls.insert(s.id);
        most = std::max(most, static_cast<int>(balls.size()));
        return loaded(1.0f) == 0 || most >= static_cast<int>(guns) / 2;
    });
    std::printf("  %d shots in %.0f s, %d left to port and %d to starboard\n", most, fired, loaded(1.0f), loaded(-1.0f));
    check(most >= static_cast<int>(guns) / 2 - 1, "a broadside is fired");
    check(loaded(-1.0f) == static_cast<int>(guns) / 2, "on that side alone");
}

// Ashore with the captain: they come along, carry what is found, and go aboard again.
void crewShore() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    c.hire(Temper::Sunny, CrewTask::Shore);
    c.until(3.0, [] { return false; });
    check(server.handState(kFirstHand)->boat == c.ship().id, "with the captain aboard they are aboard");
    const Island home = *c.client.world()->islandInCell(0, 0);
    std::vector<glm::vec3> way;
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>& boats, SimulationWorld& sim) {
        const auto layout = sim.colliders->layout(home);
        const IslandLayout::Pier* at = nullptr;
        for (const auto& p : layout->piers) {
            const auto away = [&](const IslandLayout::Pier& q) { return glm::length(glm::vec2(boats.front().position.x - q.root.x, boats.front().position.z - q.root.z) - q.way * 0.6f * q.length); };
            if (!at || away(p) < away(*at)) at = &p;
        }
        const float along = glm::clamp(glm::dot(glm::vec2(boats.front().position.x - at->root.x, boats.front().position.z - at->root.z), at->way), 1.0f, at->length - 1.0f);
        const glm::vec2 in = glm::normalize(home.square - glm::vec2(at->root.x, at->root.z));
        for (float d = along; d > 0.0f; d -= 0.9f) way.push_back({at->root.x + at->way.x * d, at->root.y + 0.05f, at->root.z + at->way.y * d});
        for (float d = 0.5f; d < 16.0f; d += 0.9f) {
            const glm::vec2 p = glm::vec2(at->root.x, at->root.z) + in * d;
            way.push_back({p.x, std::max(sim.world->height(p), at->root.y - 1.5f) + 0.05f, p.y});
        }
        sim.prefetch(way.back(), true);
    });
    for (const glm::vec3 p : way) server.movePlayer(c.client.id(), p, uint16_t{0}), c.look(0.12);
    const auto away = [&] {
        const auto p = server.handState(kFirstHand);
        return p->boat ? 999.0f : glm::length(p->position - way.back());
    };
    const double came = c.until(90.0, [&] { return away() < 9.0f; });
    const auto p = server.handState(kFirstHand);
    std::printf("  %.1f m from the captain after %.0f s, %s\n", d(away()), came, kDoings[static_cast<size_t>(server.crew().hands.front().doing)]);
    check(away() < 9.0f, "they come ashore with the captain");
    uint16_t chest = 0;
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { chest = a.spawn(1, p->position + glm::vec3(2.0f, 0.4f, 0.0f), 0, 200)->id; });
    const auto stowed = [&] {
        for (const ItemState& i : server.adventure().items)
            if (i.id == chest) return i.boat == c.ship().id && i.holder == 0;
        return false;
    };
    const double took = c.until(180.0, stowed);
    std::printf("  the chest is %s after %.0f s\n", stowed() ? "aboard" : "not aboard", took);
    check(stowed(), "a chest is carried aboard");
    server.movePlayer(c.client.id(), c.ship().spec().spawns.front(), c.ship().id);
    c.look(0.3);
    c.until(90.0, [&] { return server.handState(kFirstHand)->boat == c.ship().id; });
    check(server.handState(kFirstHand)->boat == c.ship().id, "and they are aboard again when the captain is");
}

// In harbour: goods that have been bought are brought aboard, and what fetches a good price is sold.
void crewMate() {
    Company c(shipType("galleon"));
    GameServer& server = *c.server;
    c.hire(Temper::Grump, CrewTask::Mate);
    c.until(3.0, [] { return false; });
    std::vector<uint16_t> bought;
    uint16_t dear = 0;
    const double now = server.time();
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld& sim) {
        const Island home = *sim.world->nearestIsland({boats.front().position.x, boats.front().position.z}, 260.0f);
        const auto layout = sim.colliders->layout(home);
        const auto merchant = std::ranges::find(layout->people, TownRole::Merchant, &Townsperson::role);
        const glm::vec3 shop = merchant->position + 1.8f * glm::vec3(std::sin(merchant->yaw), 0.0f, std::cos(merchant->yaw));
        float best = 0.0f, worst = 9.0f;
        uint8_t sell = 0, keep = 0;
        for (size_t i = 0; i < itemTypes().size(); ++i) {
            const ItemType& t = itemTypes()[i];
            if (!t.goods()) continue;
            const float worth = static_cast<float>(quote(*sim.world, home, static_cast<uint8_t>(i), now, a.state().gluts, a.state().standings).sell) / static_cast<float>(t.price);
            if (worth > best) best = worth, sell = static_cast<uint8_t>(i);
            if (worth < worst) worst = worth, keep = static_cast<uint8_t>(i);
        }
        std::printf("  %s fetches %.2f of its price, %s %.2f\n", std::string(itemTypes()[sell].name).c_str(), d(best), std::string(itemTypes()[keep].name).c_str(), d(worst));
        for (int i = 0; i < 2; ++i) bought.push_back(a.spawn(keep, shop + glm::vec3(0.8f * static_cast<float>(i), 0.3f, 0.5f), 0, 0)->id);
        const auto deck = boats.front().spec().spawns.front() + glm::vec3(0.0f, 0.2f, 0.8f);
        if (best > 1.25f) dear = a.spawn(sell, deck, boats.front().id, 0)->id;
    });
    const auto find = [&](uint16_t id) -> std::optional<ItemState> {
        for (const ItemState& i : server.adventure().items)
            if (i.id == id) return i;
        return std::nullopt;
    };
    const auto aboard = [&] { return std::ranges::count_if(bought, [&](uint16_t id) { const auto i = find(id); return i && i->boat == c.ship().id && !i->holder; }); };
    const uint32_t gold = server.adventure().gold;
    std::map<CrewDoing, double> spent;
    double last = server.time();
    const double took = c.until(400.0, [&] {
        const auto p = server.handState(kFirstHand);
        spent[server.crew().hands.front().doing] += server.time() - last;
        if (std::getenv("CREW_LOG") && std::fmod(last, 10.0) < 0.5) std::printf("    %.0f %s on %d at %.1f %.1f %.1f carrying %d\n", last, kDoings[static_cast<size_t>(server.crew().hands.front().doing)], p->boat, d(p->position.x), d(p->position.y), d(p->position.z), p->carrying);
        last = server.time();
        return aboard() == 2 && (!dear || !find(dear));
    });
    for (const auto& [what, seconds] : spent) std::printf("    %s: %.0f s\n", kDoings[static_cast<size_t>(what)], seconds);
    std::printf("  %td of 2 aboard after %.0f s, %u gold earned\n", aboard(), took, server.adventure().gold - gold);
    check(aboard() == 2, "what was bought is carried aboard");
    if (dear) check(!find(dear) && server.adventure().gold > gold, "and what is wanted here is sold");
    check(server.crew().owed > 0 || !dear, "of which they get a share");
}

// Learning, wishing, being paid, dressed alike, making music, quarrelling, and mutiny.
void crewLife() {
    Company c(shipType("galleon"), false, 19.2);
    GameServer& server = *c.server;
    c.hire(Temper::Sunny, CrewTask::Relax), c.hire(Temper::Grump, CrewTask::Relax), c.hire(Temper::Peacock, CrewTask::Relax);
    const auto order = [&](Order what, uint8_t which) {
        PlayerControls controls;
        controls.order = orderFor(what, which);
        c.look(0.6, controls);
    };
    const auto with = [&](auto change) { server.modifyCrew([&](CrewMind& m, double) { change(m); }); };

    // An evening on deck
    std::set<CrewDoing> seen;
    const auto watch = [&] {
        for (const Hand& h : server.crew().hands) seen.insert(h.doing);
        return seen.contains(CrewDoing::Playing) && seen.contains(CrewDoing::Dancing);
    };
    c.until(200.0, watch);
    check(seen.contains(CrewDoing::Playing) && seen.contains(CrewDoing::Dancing), "in the evening somebody plays and others dance");

    // Friends and foes
    check(bond(Temper::Grump, Temper::Peacock) == bond(Temper::Peacock, Temper::Grump), "feelings are mutual");
    for (int a = 0; a < static_cast<int>(Temper::Count); ++a) {
        bool likes = false, loathes = false;
        for (int b = 0; b < static_cast<int>(Temper::Count); ++b) likes |= bond(static_cast<Temper>(a), static_cast<Temper>(b)) > 0, loathes |= bond(static_cast<Temper>(a), static_cast<Temper>(b)) < 0;
        check(likes || loathes, "nobody is indifferent to everybody");
    }

    // Practice
    const Hand first = server.crew().hands.front();
    const int before = first.stars(CrewTask::Lookout);
    with([](CrewMind& m) { m.drill(kFirstHand, CrewTask::Lookout, 29), m.assign(kFirstHand, CrewTask::Lookout); });
    c.until(150.0, [&] { return server.crew().hands.front().stars(CrewTask::Lookout) > before; });
    check(server.crew().hands.front().stars(CrewTask::Lookout) == before + 1, "whoever works at something gets better at it");

    // A wish
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>& boats, SimulationWorld& sim) {
        const Island near = *sim.world->nearestIsland({boats.front().position.x, boats.front().position.z}, 2000.0f);
        std::printf("  the nearest island is %.0f m off\n", d(glm::length(near.center - glm::vec2(boats.front().position.x, boats.front().position.z)) - near.radius));
    });
    const Island home = *c.client.world()->islandInCell(0, 0);
    with([&](CrewMind& m) { m.longFor(kFirstHand + 1, {.kind = CrewWish::Kind::Village, .what = static_cast<uint8_t>(home.type), .at = home.center, .until = 1e12}), m.cheer(kFirstHand + 1, 0.4f); });
    check(!wishWords(server.crew().hands[1].wish, *c.client.world()).empty(), "a wish can be put into words");
    const uint32_t poor = server.adventure().gold;
    server.modifyBoats([&](std::vector<BoatState>& boats) { boats.front().position.x = home.center.x + home.radius + 130.0f, boats.front().position.z = home.center.y; });
    c.until(10.0, [&] { return server.crew().hands[1].wish.kind == CrewWish::Kind::None; });
    check(server.crew().hands[1].wish.kind == CrewWish::Kind::None && server.crew().hands[1].mood > 80 && server.adventure().gold > poor, "a wish come true makes them happy, and generous");

    // Shares
    const uint32_t owed = server.crew().owed;
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(1000); });
    c.until(2.0, [] { return false; });
    std::printf("  of 1000 gold they get %u\n", server.crew().owed - owed);
    check(server.crew().owed - owed == 120, "three hands get their share of what is earned");
    server.movePlayer(c.client.id(), c.ship().spec().spawns.front(), c.ship().id);
    c.look(0.3);
    const uint32_t rich = server.adventure().gold;
    order(Order::ShareOut, 0);
    check(server.crew().owed == 0 && server.adventure().gold < rich, "and it is paid out");

    // Clothes
    const Uniform jackets{2, 12};
    order(Order::ChooseUniform, uniformOf(jackets));
    check(!(server.crew().uniform == jackets), "clothes are chosen at the board");
    const glm::vec4 board = *c.ship().spec().crewBoard;
    server.movePlayer(c.client.id(), glm::vec3(board) + 1.3f * glm::vec3(std::sin(board.w), 0.0f, std::cos(board.w)) + glm::vec3(0.0f, 0.1f, 0.0f), c.ship().id);
    c.look(0.3);
    order(Order::ChooseUniform, uniformOf(jackets));
    c.look(0.6);
    const auto body = std::ranges::find(c.client.others(), kFirstHand, &PlayerSnapshot::id);
    check(server.crew().uniform == jackets && body != c.client.others().end() && body->look == inUniform(first.look, jackets), "and everybody sees them");

    // Mutiny
    server.modifyBoats([&](std::vector<BoatState>& boats) { boats.front().position.x += 900.0f, boats.front().lines = {}, boats.front().holding = false, boats.front().cable = 0.0f; });
    const double rose = c.until(200.0, [&] {
        with([](CrewMind& m) { for (uint8_t i = 0; i < 3; ++i) m.cheer(static_cast<uint8_t>(kFirstHand + i), 0.1f); });
        return server.crew().mutiny;
    });
    std::printf("  mutiny after %.0f s\n", rose);
    check(server.crew().mutiny, "a crew that is unhappy for long takes the ship");
    order(Order::AssignHand, assignment(kFirstHand, CrewTask::Galley));
    check(server.crew().hands.front().task != CrewTask::Galley, "and does as it likes");
    bool steers = false;
    c.until(120.0, [&] {
        with([](CrewMind& m) { for (uint8_t i = 0; i < 3; ++i) m.cheer(static_cast<uint8_t>(kFirstHand + i), 0.1f); });
        for (const Hand& h : server.crew().hands) steers |= h.doing == CrewDoing::Steering;
        return steers;
    });
    check(steers, "with one of them at the helm");
    order(Order::ShareOut, 0);
    check(!server.crew().mutiny, "gold ends it");

    // All of it is remembered
    WorldSave read;
    check(decodeWorldSave(encodeWorldSave(server.save()), read) == LoadResult::Loaded && read.crew.uniform == jackets && read.crew.hands.front().practice == server.crew().hands.front().practice, "and all this is in the file");
}

// Hiring at the board, giving tasks, telling off, the plank, and what of it outlives a restart.
void crewBoards() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const Island home = *c.client.world()->islandInCell(0, 0);
    std::optional<glm::vec4> board;
    bool right = true;
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>& boats, SimulationWorld& sim) {
        for (const Island& i : villagesAround(*sim.world, {boats.front().position.x, boats.front().position.z}, 9000.0f)) {
            const auto layout = sim.colliders->layout(i);
            right = right && layout->jobBoard.has_value() == i.largeHarbour();
            if (layout->jobBoard && !board) board = layout->jobBoard;
        }
    });
    check(right, "a job board where there is a large harbour, and only there");
    if (!board) return check(false, "there is a job board somewhere");
    const auto order = [&](Order what, uint8_t which) {
        PlayerControls controls;
        controls.order = orderFor(what, which);
        c.look(0.6, controls);
    };
    const auto gold = [&] { return server.adventure().gold; };
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(5000); });
    order(Order::HireHand, 0);
    check(server.crew().hands.empty(), "nobody is hired from aboard");
    const glm::vec3 stand = glm::vec3(*board) + 1.4f * glm::vec3(std::sin(board->w), 0.0f, std::cos(board->w)) + glm::vec3(0.0f, 0.3f, 0.0f);
    server.movePlayer(c.client.id(), stand, uint16_t{0});
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>&, SimulationWorld& sim) { sim.prefetch(stand, true); });
    c.look(1.5);
    const uint32_t before = gold();
    order(Order::HireHand, 1);
    if (server.crew().hands.size() != 1) return check(false, "one is hired at the board");
    check(gold() < before, "one is hired at the board, for gold");
    order(Order::HireHand, 1);
    check(server.crew().hands.size() == 1, "and only once");
    order(Order::HireHand, 2);
    order(Order::HireHand, 0);
    c.look(0.5);
    check(c.client.crew().hands.size() == 3, "the client knows of all three");
    check(std::ranges::count_if(c.client.others(), [](const PlayerSnapshot& p) { return isHand(p.id) && p.state.boat != 0; }) == 3, "and sees them on the ship");
    std::set<Temper> tempers;
    for (const Hand& h : server.crew().hands) tempers.insert(h.temper), std::printf("  %s, %s\n", h.name.c_str(), h.character().name);
    check(tempers.size() == 3, "no two are alike");
    check(server.playerCount() == 1, "they are no players");
    order(Order::AssignHand, assignment(kFirstHand, CrewTask::Lookout));
    check(server.crew().hands.front().task != CrewTask::Lookout, "ashore nobody is told what to do");
    order(Order::DismissHand, 2);
    check(server.crew().hands.size() == 2, "one is dismissed at the board");
    server.movePlayer(c.client.id(), c.ship().spec().spawns.front(), c.ship().id);
    c.look(1.0);
    order(Order::AssignHand, assignment(kFirstHand, CrewTask::Lookout));
    check(server.crew().hands.front().task == CrewTask::Lookout, "aboard they get a task");
    order(Order::AssignHand, assignment(kFirstHand + 7, CrewTask::Lookout));
    order(Order::PlankHand, 0);
    c.look(0.5);
    server.modifyCrew([](CrewMind& m, double time) { m.provoke(kFirstHand + 1, Mischief::Bell, time); });
    server.hurry(8.0);
    c.look(0.3);
    check(c.ship().bell > 0, "somebody up to mischief rings the bell");
    order(Order::ScoldHand, 1);
    check(server.crew().hands[1].mischief == Mischief::None && server.crew().hands[1].strikes > 0, "until they are told off");
    order(Order::PlankHand, 1);
    server.hurry(5.0);
    check(server.crew().hands[1].doing != CrewDoing::Plank, "nobody walks the plank at the pier");

    // What a restart remembers
    const WorldSave save = server.save();
    WorldSave read;
    check(decodeWorldSave(encodeWorldSave(save), read) == LoadResult::Loaded && read.crew.hands.size() == 2 && read.crew.gone.size() == 1, "the crew is in the file");
    check(read.crew.hands[0].name == save.crew.hands[0].name && read.crew.hands[0].task == CrewTask::Lookout && read.crew.hands[1].temper == save.crew.hands[1].temper && read.crew.hands[0].look == save.crew.hands[0].look && read.crew.hands[1].strikes == save.crew.hands[1].strikes, "with their names, tasks, characters and looks");
    WorldSave older;
    check(decodeWorldSave(encodeWorldSave(save, 9), older) == LoadResult::Loaded && older.crew.hands.empty(), "older files know of none");
    check(decodeWorldSave(encodeWorldSave(save, 10), older) == LoadResult::Loaded && older.crew.hands.size() == 2 && older.crew.hands[0].name == save.crew.hands[0].name && older.crew.hands[0].practice[1] == 0, "those of before they could learn have the crew");
    {
        GameServer again(c.config);
        check(again.resume(read) && again.start(0), "another server goes on with it");
        again.hurry(2.0);
        check(again.crew().hands.size() == 2 && again.handState(kFirstHand), "and they are aboard again");
    }

    // Out at sea
    server.modifyBoats([&](std::vector<BoatState>& boats) {
        BoatState& b = boats.front();
        b.lines = {};
        for (float r = 0.0f; r < 4000.0f && !outAtSea(b, *c.client.world()); r += 50.0f) b.position.x += 50.0f;
    });
    c.look(0.5);
    check(outAtSea(c.ship(), *c.client.world()), "out at sea");
    order(Order::PlankHand, 0);
    server.hurry(2.0);
    check(server.crew().hands.front().doing != CrewDoing::Plank, "who has done nothing does not walk the plank");
    order(Order::PlankHand, 1);
    bool out = false;
    const double walk = c.until(90.0, [&] {
        const auto p = server.handState(kFirstHand + 1);
        out = out || (p && p->boat != 0 && std::abs(p->position.x) > c.ship().spec().hull.at(p->position.z).halfBeam + 1.2f);
        return server.crew().hands.size() == 1;
    });
    std::printf("  gone after %.0f s\n", walk);
    check(out, "who has misbehaved walks out on the plank");
    const CrewBook after = server.crew();
    if (after.hands.size() != 1 || after.castaways.size() != 1) return check(false, "and wash up on a beach");
    const Castaway& washed = after.castaways.front();
    std::printf("  washed up at %.0f %.1f %.0f\n", d(washed.beach.x), d(washed.beach.y), d(washed.beach.z));
    check(washed.beach.y > 0.5f && washed.beach.y < 3.0f, "and wash up on a beach");
    server.hurry(2.0);
    const auto there = server.handState(washed.hand.id);
    check(there && !there->boat && glm::length(there->position - washed.beach) < 2.0f, "where they stand about");
    server.movePlayer(c.client.id(), washed.beach + glm::vec3(1.5f, 0.3f, 0.0f), uint16_t{0});
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>&, SimulationWorld& sim) { sim.prefetch(washed.beach, true); });
    c.look(1.0);
    order(Order::TakeBack, static_cast<uint8_t>(washed.hand.id - kFirstHand));
    server.hurry(1.0);
    check(server.crew().hands.size() == 2 && server.crew().castaways.empty() && server.crew().hands.back().name == washed.hand.name, "from where one can take them back");
    // Left where they are, they come to a harbour
    server.maroon(kFirstHand + 1, washed.beach, true, 20.0);
    check(server.crew().castaways.size() == 1, "and the next time");
    server.hurry(23.0);
    const CrewBook left = server.crew();
    const auto listed = onTheBoard(home, 3, left, server.time());
    check(listed.size() == kApplicants + 1 && listed.back().name == washed.hand.name && available(listed.back(), left), "whoever is left there is on the job boards after that");
    check(listed.front().price > applicantsAt(home, 3).front().price, "and has told everybody");

    // The button that hires anybody: until the crew is full, no two of one name
    CrewBook crowd;
    std::set<std::string> names;
    for (uint32_t i = 0; i < kMostHands; ++i) {
        const Applicant who = anybody(crowd, 5); // the same throw of the dice every time
        Hand h;
        h.key = who.key, h.name = who.name;
        crowd.hands.push_back(h);
        names.insert(who.name);
    }
    check(names.size() == kMostHands, "anybody is always somebody new");
    server.movePlayer(c.client.id(), stand, uint16_t{0});
    c.look(1.0);
    order(Order::HireHand, static_cast<uint8_t>(kApplicants));
    check(server.crew().hands.size() == 2 && server.crew().castaways.empty(), "and can be hired there");
}

// --- An island of one's own

void buildTable() {
    std::set<std::string> ids;
    std::map<BuildGroup, int> groups;
    bool sound = true;
    for (const Buildable& b : buildables()) {
        const bool fine = ids.insert(b.id).second && !b.name.empty() && !b.about.empty() && (b.build || b.furniture() || (b.plan && std::ranges::all_of(b.plan->parts, [](const PlanPart& part) { return buildableIndex(part.what) != kNoBuildable; }))) && b.half.x > 0.0f && b.half.y > 0.0f && (b.fixed || b.gold > 0 || !b.cost.empty()) &&
                          std::ranges::all_of(b.cost, [](const Material& m) { return m.count > 0 && itemTypes()[m.type()].goods(); }) && (!b.produce || itemTypes()[itemType(std::string(b.produce->item))].goods());
        if (!fine) std::printf("  something is wrong with %s\n", b.id.c_str());
        sound = sound && fine;
        ++groups[b.group];
    }
    std::printf("  %zu things to build:", buildables().size());
    for (const auto& [group, count] : groups) std::printf(" %s %d", buildGroupName(group), count);
    std::printf("\n");
    check(sound, "every row of the table is complete");
    check(groups.size() == static_cast<size_t>(BuildGroup::Count), "there is something in every group");
}

// Edits of the land: smooth, only where they were made, and gone when they are taken back
void landscaping() {
    SessionConfig c;
    JobSystem jobs{2};
    SimulationWorld sim(c, jobs);
    const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
    if (!found) return check(false, "there is an island to settle on");
    const auto& [island, landing] = *found;
    const WorldGenerator& world = *sim.world;
    const glm::vec2 beach = landing.root + landing.sea * 6.0f;
    Homestead land{.cellX = static_cast<int16_t>(island.cellX), .cellZ = static_cast<int16_t>(island.cellZ)};
    const float before = world.height(beach), far = world.height(island.center);
    for (int i = 0; i < 40; ++i) world.edits().setPoints(strokePoints(land, world, {Brush::Lower, beach, 10.0f, 0.0f}));
    std::printf("  the beach was at %.2f m, now it is at %.2f m; %zu tiles\n", d(before), d(world.height(beach)), world.edits().tiles().size());
    check(world.height(beach) < -4.8f && world.height(beach) > kBrushDepth - 0.6f, "a harbour can be dug, but not without end");
    check(world.height(island.center) == far && world.asMade().height(beach) == before, "the rest of the island is as it was");
    float steepest = 0.0f, last = world.height(beach - glm::vec2(30.0f, 0.0f));
    for (float x = -30.0f; x < 30.0f; x += 0.25f) {
        const float y = world.height(beach + glm::vec2(x, 0.0f));
        steepest = std::max(steepest, std::abs(y - last) / 0.25f), last = y;
    }
    check(steepest < 3.0f, "with banks, not walls");
    // Filled up again, and level
    for (int i = 0; i < 60; ++i) world.edits().setPoints(strokePoints(land, world, {Brush::Level, beach, 10.0f, 1.0f}));
    float most = 0.0f;
    for (float x = -2.5f; x <= 2.5f; x += 0.5f) most = std::max(most, std::abs(world.height(beach + glm::vec2(x, 0.0f)) - 1.0f));
    std::printf("  filled up again: at most %.2f m off\n", d(most));
    check(most < 0.25f, "or land made where there was none");
    // The sea around knows of it
    sim.prefetch({beach.x, 0.0f, beach.y}, true);
    for (int i = 0; i < 30; ++i) world.edits().setPoints(strokePoints(land, world, {Brush::Lower, beach, 10.0f, 0.0f}));
    Heightfield hf{.resolution = 33, .origin = beach - 8.0f, .size = 16.0f, .heights = std::vector<float>(33 * 33)};
    world.fillHeightfield(hf, 0, 33);
    check(std::abs(hf.heights[16 * 33 + 16] - world.height(beach)) < 0.05f, "terrain and simulation agree");
}

// Everything one can build, on real islands
void homestead() {
    int settled = 0, berths = 0;
    for (const uint32_t seed : {1337u, 4242u, 9u}) {
        SessionConfig c;
        c.world.seed = seed;
        JobSystem jobs{3};
        SimulationWorld sim(c, jobs);
        Adventure purse(seed);
        Homesteads lands(purse);
        lands.attach(sim);
        const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return check(false, "there is an island to settle on");
        const auto& [island, landing] = *found;
        if (!showHomestead(lands, *sim.world, island, landing, true)) return check(false, "it can be settled");
        ++settled;
        const Homestead& h = lands.lands().front();
        const auto layout = sim.colliders->layout(island);
        std::printf("  seed %u: %s, claim %u gold, %d pier sections, %zu pieces, %zu places for ships\n", seed, islandName(*sim.world, island).c_str(), claimPrice(island), landing.sections, h.pieces.size(), layout->berths.size());
        berths += !layout->berths.empty();
        const auto harbour = surveyHarbour(*sim.world, island, *layout);
        check(harbour.has_value(), "ships of the islanders can come");
        // The ground does not show through the soil
        for (const Built& p : h.pieces) {
            if (!p.spec().field) continue;
            float low = 1e9f, high = -1e9f;
            for (const glm::vec2 k : {glm::vec2(-1, -1), {1, -1}, {-1, 1}, {1, 1}, {0, 0}}) {
                const glm::vec2 e = 0.9f * k * p.spec().half, c{std::cos(p.yaw), std::sin(p.yaw)};
                const float y = sim.world->height(glm::vec2(p.position.x + c.x * e.x + c.y * e.y, p.position.z - c.y * e.x + c.x * e.y)) - p.position.y;
                low = std::min(low, y), high = std::max(high, y);
            }
            check(low > -0.25f && high < 0.17f, std::format("the soil of a field lies on the ground: {:.2f} to {:.2f} m", d(low), d(high)));
        }
        // One can walk from the pier into the office
        for (const Built& p : h.pieces) sim.colliders->prefetch({p.position.x, p.position.z}, true);
        std::vector<Solid> solids;
        sim.colliders->gather(landing.office, 60.0f, solids);
        WalkMap map({.min = glm::min(landing.office, landing.root) - 14.0f, .max = glm::max(landing.office, landing.root) + 14.0f, .ground = [&](glm::vec2 p) { return sim.world->height(p); }, .solids = solids, .paths = {}, .avoid = {},
                     .centre = {landing.root.x, kPierDeck, landing.root.y}});
        const Built& office = h.pieces.front();
        const float cy = std::cos(office.yaw), sy = std::sin(office.yaw);
        const glm::vec3 table = kPlanTable + glm::vec3(0.0f, 0.0f, 1.0f), desk = office.position + glm::vec3(cy * table.x + sy * table.z, table.y, -sy * table.x + cy * table.z);
        const auto way = map.route({landing.root.x + landing.sea.x * 3.0f, kPierDeck, landing.root.y + landing.sea.y * 3.0f}, desk);
        check(!way.empty(), "one can walk from the pier to the plans in the office");
        const Built& yard = h.pieces[1];
        check(!map.route(desk, yard.position + glm::vec3(0.0f, 0.2f, 0.0f)).empty(), "and to the yard");
        // Nothing stands in the air, or in the ground
        bool grounded = true;
        for (const Built& p : h.pieces)
            if (p.spec().footing == Footing::Level) {
                const float off = sim.world->height(glm::vec2(p.position.x, p.position.z)) - p.position.y;
                if (std::abs(off) > 0.45f) std::printf("    %s is %.2f m off the ground\n", p.spec().id.c_str(), d(-off)), grounded = false;
            }
        check(grounded, "the ground is level under what needs it");
        // Rules of the place
        const Buildable& cabin = buildables()[buildableIndex("house:settler's cabin")];
        check(roomFor(h, *sim.world, island, cabin, office.site()) == Obstacle::Occupied, "two houses can't stand in one place");
        check(roomFor(h, *sim.world, island, cabin, {{island.center.x + 5.0f * island.radius, 0.0f, island.center.y}, 0.0f}) == Obstacle::NotHere, "nor off the island");
        const Buildable& pier = buildables()[buildableIndex("pier")];
        const glm::vec2 out = landing.root + landing.sea * 20.0f + glm::vec2(landing.sea.y, -landing.sea.x) * 25.0f;
        check(roomFor(h, *sim.world, island, pier, {{out.x, kPierDeck, out.y}, 0.0f}) == Obstacle::NeedsShore, "a pier begins on the beach");
        // The same from the same state, wherever it is worked out
        const auto a = layoutOf(h, *sim.world, island), b = layoutOf(h, *sim.world, island);
        check(a->props.size() == b->props.size() && std::ranges::equal(a->props, b->props, [](const PlacedProp& x, const PlacedProp& y) { return x.kind == y.kind && x.instance.positionScale == y.instance.positionScale && x.instance.params == y.instance.params; }), "it looks the same to everybody");
    }
    check(settled == 3 && berths == 3, "with a pier for ships at each of them");
}

// By hand, over the network: an axe, a claim, a yard, creator mode, and all of it again after a restart
void sharedHomestead() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    std::optional<Felled> tree;
    glm::vec3 stand{0.0f};
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        std::vector<Felled> all;
        for (float r = 0.0f; r < 0.8f * found->first.radius && !tree; r += 20.0f)
            for (float a = 0.0f; a < 6.28f && !tree; a += 20.0f / std::max(r, 20.0f)) {
                const glm::vec2 p = found->first.center + r * glm::vec2(std::cos(a), std::sin(a));
                sim.colliders->prefetch(p, true);
                all.clear(), sim.colliders->gatherRaw(p, 20.0f, all);
                for (const Felled& f : all)
                    if (rawOf(f.kind) == Raw::Timber && f.kind != PropKind::Log && std::abs(sim.world->height(f.at + glm::vec2(0.0f, 1.6f)) - sim.world->height(f.at)) < 0.3f) tree = f;
            }
        if (tree) stand = {tree->at.x, sim.world->height(tree->at + glm::vec2(0.0f, 1.7f)) + 0.1f, tree->at.y + 1.7f};
    });
    if (!found || !tree) return check(false, "there is an island with trees on it");
    const auto& [island, landing] = *found;
    const auto facing = [&](float yaw) { c.look(0.05, {.look = {std::remainder(yaw - c.client.lookYaw(), glm::two_pi<float>()), -0.3f - c.client.lookPitch()}}); };

    // --- An axe
    server.movePlayer(me, stand, uint16_t{0});
    c.look(1.5);
    facing(glm::pi<float>());
    const auto give = [&](Tool gear) { server.givePack(me, [&](Pack& p) { p.add(gearItem(gear)); }); };
    give(Tool::Axe), give(Tool::Pickaxe), give(Tool::WateringCan);
    PlayerControls axe;
    axe.tool = Tool::Axe, axe.act = true;
    const auto felled = [&] { size_t n = 0; server.modifyLand([&](Homesteads& h, SimulationWorld&) { n = h.felled().size(); }); return n; };
    double chopped = 0.0;
    for (; chopped < 12.0 && felled() == 0; chopped += 0.5) c.look(0.5, axe);
    std::printf("  a tree %.2f times its usual size falls after %.1f s\n", d(tree->scale), chopped);
    check(felled() == 1, "a tree falls");
    const uint8_t timber = itemType("timber");
    check(std::ranges::count(server.adventure().items, timber, &ItemState::type) >= 1, "and leaves timber");
    c.look(1.5);
    check(c.client.world()->edits().felled()->contains(tree->key()), "the client knows that it is gone");
    std::vector<Felled> left;
    c.client.colliders()->gatherRaw(tree->at, 0.3f, left);
    check(left.empty(), "and has a stump there");

    // --- The claim
    PlayerControls order;
    const auto say = [&](Order what, uint8_t which = 0, double wait = 0.5) { order.order = orderFor(what, which), c.look(wait, order); };
    const glm::vec2 near = landing.office + landing.sea * 9.0f;
    float ground = 0.0f;
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) { sim.colliders->prefetch(near, true), ground = sim.world->height(near); });
    server.movePlayer(me, {near.x, ground + 0.2f, near.y}, uint16_t{0});
    c.look(1.0);
    order.mark = landing.office, order.angle = landing.yaw;
    say(Order::ClaimIsland);
    check(server.homesteads().empty(), "an island costs something");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(2000); });
    say(Order::ClaimIsland, 0, 1.2);
    if (server.homesteads().size() != 1) return check(false, "it is claimed");
    check(server.adventure().gold == 2000 - claimPrice(island), "it is claimed, for gold");
    check(c.client.homesteads().size() == 1 && c.client.homestead() != nullptr, "the client knows whose island this is");
    say(Order::ClaimIsland);
    check(server.homesteads().size() == 1, "once is enough");
    const auto land = [&] { return server.homesteads().front(); };

    // --- Creator mode: standing in the office
    const Built office = land().pieces.front(), yard = land().pieces[1];
    server.movePlayer(me, office.position + glm::vec3(0.0f, 0.7f, 0.0f), uint16_t{0});
    c.look(0.8);
    { // over the counter there
        const uint32_t had = server.adventure().gold;
        const uint8_t jar = gearItem(Tool::Lantern, 4);
        say(Order::BuyGear, jar);
        check(c.client.predicted().pack.has(Tool::Lantern, 4) && server.adventure().gold == had - itemTypes()[jar].cost, "the main building sells lanterns");
        order.extra = jar;
        say(Order::SellGear, static_cast<uint8_t>(c.client.predicted().pack.find(jar).value_or(29)));
        check(!c.client.predicted().pack.has(Tool::Lantern) && server.adventure().gold == had - itemTypes()[jar].cost + gearReturn(jar), "and buys them back");
        server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(had - a.state().gold); });
    }
    const glm::vec2 along{landing.sea.y, -landing.sea.x};
    glm::vec2 spot = landing.office;
    server.modifyLand([&](Homesteads& h, SimulationWorld& sim) {
        const Buildable& cabin = buildables()[buildableIndex("house:settler's cabin")];
        for (const float out : {0.0f, -6.0f, -12.0f, -18.0f})
            for (const float side : {-10.0f, -14.0f, 18.0f})
                if (const glm::vec2 p = landing.office + along * side + landing.sea * out; spot == landing.office && roomFor(h.lands().front(), *sim.world, island, cabin, settled(h.lands().front(), *sim.world, cabin, {{p.x, 0.0f, p.y}, landing.yaw}, 0.0f)) == Obstacle::None) spot = p;
    });
    order.extra = buildableIndex("house:settler's cabin"), order.mark = spot, order.angle = landing.yaw;
    const int had = land().stocked(timber);
    server.modifyLand([&](Homesteads& h, SimulationWorld&) { h.stock(island.cellX, island.cellZ, "timber", 60), h.stock(island.cellX, island.cellZ, "stone", 30), h.stock(island.cellX, island.cellZ, "iron", 5); });
    say(Order::Build, 0, 1.2);
    check(land().pieces.size() == 4 && land().stocked(timber) < had + 60, "a cabin, for timber");
    say(Order::Build);
    check(land().pieces.size() == 4, "but not two in the same place");
    order.extra = buildableIndex("piece:armchair"), order.height = land().pieces.back().position.y + 0.42f;
    const uint32_t gold = server.adventure().gold;
    say(Order::Build, 0, 1.0);
    check(land().pieces.size() == 5 && server.adventure().gold < gold, "an armchair in it, for gold");
    for (int i = 0; i < 3; ++i) {
        order.extra = buildableIndex("pier"), order.mark = landing.root + landing.sea * (4.0f * static_cast<float>(i) + 1.0f + 0.7f), order.angle = landing.yaw;
        say(Order::Build);
    }
    check(land().pieces.size() == 8, "and the beginnings of a pier, the sections of which find each other");
    order.mark = landing.root + along * 20.0f, order.height = 0.0f;
    const float before = c.client.world()->height(order.mark);
    for (int i = 0; i < 12; ++i) say(Order::Landscape, static_cast<uint8_t>(static_cast<int>(Brush::Lower) | 8 << 4), 0.1);
    c.look(1.0);
    float there = 0.0f;
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) { there = sim.world->height(order.mark); });
    std::printf("  dug from %.2f m to %.2f m; at the server %.2f m\n", d(before), d(c.client.world()->height(order.mark)), d(there));
    const glm::vec2 hole = order.mark;
    check(there < before - 2.0f && std::abs(there - c.client.world()->height(order.mark)) < 0.011f, "both see the same hole");
    const auto pieceNamed = [&](std::string_view id) { const auto l = land(); const Built* b = l.first(id); return b ? *b : Built{}; };
    { // A house takes along what is in it
        const Built house = pieceNamed("house:settler's cabin"), chair = pieceNamed("piece:armchair");
        const glm::vec3 inside = chair.position - house.position;
        bool moved = false;
        for (const float back : {4.0f, 8.0f, 12.0f, 16.0f}) {
            if (moved) break;
            order.extra = house.id, order.mark = glm::vec2(house.position.x, house.position.z) - landing.sea * back, order.angle = house.yaw;
            say(Order::MovePiece, 0, 1.0);
            const Built now = pieceNamed("house:settler's cabin"), with = pieceNamed("piece:armchair");
            if (now.position == house.position) continue;
            moved = glm::length(with.position - now.position - inside) < 0.01f;
            check(moved, "a house that is moved takes the armchair along");
        }
        check(moved, "a house can be moved");
    }
    order.extra = pieceNamed("house:settler's cabin").id;
    const int stocked = land().stocked(timber);
    say(Order::TakeDown);
    check(land().pieces.size() == 6 && land().stocked(timber) > stocked && land().stocked(itemType("armchair")) == 1, "what is taken down gives its material back, and the armchair");

    // --- The yard
    server.movePlayer(me, yard.position + glm::vec3(0.0f, 0.6f, 0.0f), uint16_t{0});
    c.look(0.8);
    const int here = land().stocked(timber);
    say(Order::Collect, timber);
    check(c.client.predicted().carrying == timber + 1 && land().stocked(timber) == here - 1, "a bundle of timber is taken from the yard");
    say(Order::Deposit);
    check(c.client.predicted().carrying == 0 && land().stocked(timber) == here, "and put back");
    order.extra = static_cast<uint16_t>(static_cast<int>(StockRule::Sell) << 14 | 10);
    say(Order::SetRule, timber, 0.8);
    check(land().line(timber)->rule == StockRule::Sell && land().line(timber)->level == 10 && c.client.homestead() && c.client.homestead()->line(timber)->rule == StockRule::Sell, "traders may have what is over ten");
    // From the ship
    server.modifyBoats([&](std::vector<BoatState>& boats) {
        boats.front().lines = {};
        boats.front().position = glm::vec3(landing.root.x, boats.front().position.y, landing.root.y) + glm::vec3(landing.sea.x, 0.0f, landing.sea.y) * 70.0f;
    });
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>& boats, SimulationWorld&) {
        a.stow(itemType("stone"), 7);
        a.spawn(timber, {0.0f, 1.5f, 0.0f}, boats.front().id);
    });
    c.look(0.5);
    const int stone = land().stocked(itemType("stone"));
    say(Order::UnloadShip);
    check(land().stocked(itemType("stone")) == stone + 7 && land().stocked(timber) == here + 1, "the ship is unloaded into the yard");

    // --- Afterwards
    const WorldSave save = server.save();
    WorldSave loaded;
    if (decodeWorldSave(encodeWorldSave(save), loaded) != LoadResult::Loaded) return check(false, "it can be saved");
    GameServer again(c.config);
    check(again.resume(loaded) && again.start(0), "a server goes on from there");
    const auto now = again.homesteads();
    check(now.size() == 1 && now.front().pieces.size() == 6 && now.front().stocked(timber) == here + 1, "with everything where it was");
    again.modifyLand([&](Homesteads& h, SimulationWorld& sim) {
        check(h.felled().size() == 1 && std::abs(sim.world->height(hole) - there) < 0.011f, "the hole and the stump too");
        check(sim.colliders->layout(island)->piers.size() == 1, "and the pier");
    });
    { // Piers were lower once
        WorldSave low = save, high;
        const auto deck = [](const Built& p) { return p.spec().footing == Footing::Deck; };
        size_t piers = 0;
        for (Built& p : low.land.lands.front().pieces) if (deck(p)) p.position.y = 1.15f, ++piers;
        check(piers > 0 && decodeWorldSave(encodeWorldSave(low, 22), high) == LoadResult::Loaded && std::ranges::all_of(high.land.lands.front().pieces, [&](const Built& p) { return !deck(p) || std::abs(p.position.y - kPierDeck) < 0.001f; }), "the piers of older worlds come up");
    }
    std::vector<uint8_t> old = encodeWorldSave(save, 11);
    check(decodeWorldSave(old, loaded) == LoadResult::Loaded && loaded.land.lands.empty(), "worlds from before that can be read");
}

// Sown, watered with a can, grown and brought in; over the network, as people do it
void farming() {
    for (const CropType& crop : crops()) {
        const bool known = std::ranges::contains(itemTypes(), crop.item, &ItemType::id);
        check(known && crop.yield > 0 && crop.seconds > 60.0f, crop.id + " can be harvested");
        if (!known) continue;
        const int worth = crop.yield * traderPays(itemType(crop.item));
        std::printf("  %-10s %4.1f min, seed %2d, worth %3d: %.1f gold a minute\n", crop.id.c_str(), d(crop.seconds / 60.0f), crop.seed, worth, d(static_cast<float>(crop.stays() ? worth : worth - crop.seed) / (crop.seconds * (crop.stays() ? 1.0f - crop.again : 1.0f) / 60.0f)));
        check(worth > crop.seed, "and is worth it");
    }
    { // How a field is follows from the time
        Plot p{.piece = 1, .crop = 0, .grown = 10.0f, .wet = 50.0f, .since = 100.0};
        check(std::abs(p.grownAt(130.0) * p.spec().seconds - 40.0f) < 0.01f && p.wetAt(130.0) == 20.0f, "it grows while it is wet");
        check(p.wetAt(500.0) == 0.0f && std::abs(p.grownAt(500.0) * p.spec().seconds - 60.0f) < 0.01f && p.grownAt(9000.0) == p.grownAt(500.0), "and waits when it is dry");
        Plot q = p;
        q.settle(120.0);
        check(std::abs(q.grownAt(140.0) - p.grownAt(140.0)) < 1e-5f && std::abs(q.wetAt(140.0) - p.wetAt(140.0)) < 1e-3f, "told from another moment it is the same");
    }

    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    SessionConfig dry = server.config();
    dry.sea.weather.mode = dry.sea.weather.previous = WeatherMode::Clear;
    server.setConfig(dry);
    giveEverything(server, c.client.id());
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    std::vector<Built> fields;
    Built barrel, cart;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        const auto& [island, at] = *found;
        lands.settle(island, at.office, at.yaw);
        const glm::vec2 along{at.sea.y, -at.sea.x};
        const auto put = [&](const char* what, glm::vec2 p) { return lands.put(island.cellX, island.cellZ, what, p, at.yaw); };
        for (float back = 8.0f; back < 50.0f && fields.size() < 2; back += 3.0f)
            for (float side = -20.0f; side < 21.0f && fields.size() < 2; side += 4.0f) {
                const glm::vec2 p = at.office - at.sea * back + along * side;
                const uint16_t a = put("field", p), b = a ? put("field", p + along * 4.3f + at.sea * 0.4f) : uint16_t{0}, w = b ? put("rain-barrel", p + at.sea * 3.2f) : uint16_t{0};
                fields.clear();
                if (w) for (const uint16_t id : {a, b}) fields.push_back(*lands.lands().front().find(id));
                if (w) barrel = *lands.lands().front().find(w);
            }
    });
    if (fields.size() < 2) return check(false, "there is room for two fields and a barrel");
    const auto& [island, at] = *found;
    const glm::vec3 beside = fields[1].position - fields[0].position;
    check(std::abs(glm::length(beside) - 4.0f) < 0.01f && beside.y == 0.0f && fields[0].yaw == fields[1].yaw, "fields join on to each other, at one height");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(100); });
    const auto land = [&] { return server.homesteads().front(); };
    const auto plot = [&](const Built& field) { const Homestead h = land(); const Plot* p = h.plot(field.id); return p ? *p : Plot{.piece = 0, .wet = -1.0f}; };
    const auto stand = [&](glm::vec3 there, glm::vec2 from, float up) { // in front of something, looking at it
        server.movePlayer(me, there + glm::vec3(from.x, up, from.y), uint16_t{0});
        c.look(0.6);
        c.look(0.1, {.look = {std::remainder(std::atan2(-from.x, -from.y) - c.client.lookYaw(), glm::two_pi<float>()), -0.4f - c.client.lookPitch()}});
    };
    using Kind = Interaction::Kind;
    const auto offered = [&](Kind kind) { const auto what = c.client.interaction(); return what && what->kind == kind ? static_cast<int>(what->target) : 0; };

    // --- Sowing
    stand(fields[0].position, -1.9f * at.sea, 0.3f);
    check(offered(Kind::Sow) == fields[0].id, "an empty field can be sown");
    PlayerControls order;
    const uint8_t carrots = cropIndex("carrots"), tea = cropIndex("tea");
    order.order = orderFor(Order::Sow, carrots), order.extra = 0;
    c.look(0.8, order);
    check(land().plots.size() == 2 && server.adventure().gold == 100u - 2u * crops()[carrots].seed, "both are sown at once, for gold");
    check(c.client.homestead() && c.client.homestead()->plots.size() == 2, "the client knows");
    server.hurry(400.0);
    c.look(0.5);
    check(land().plots[0].grownAt(server.adventure().time) < 0.001f, "nothing grows in dry soil");

    // --- Water
    PlayerControls can;
    can.tool = Tool::WateringCan;
    can.act = true;
    c.look(1.5, can);
    check(land().plots[0].wet == 0.0f, "an empty can waters nothing");
    stand(barrel.position, 1.1f * at.sea, 0.3f);
    c.look(1.6, can);
    check(c.client.predicted().canful == kCanful, "it is filled at the barrel");
    stand(fields[0].position, -1.9f * at.sea, 0.3f);
    c.look(1.6, can);
    check(c.client.predicted().canful == kCanful - 1, "one field takes one part of it, once");
    const Plot* seen = c.client.homestead() ? c.client.homestead()->plot(fields[0].id) : nullptr;
    check(plot(fields[0]).wet > 0.0f && plot(fields[1]).wet == 0.0f && seen && seen->wet > 0.0f, "the one in front of them");
    check(offered(Kind::Harvest) == 0, "it is not ripe at once");

    // --- The harvest
    server.hurry(static_cast<double>(crops()[carrots].seconds) + 5.0);
    c.look(1.0);
    check(offered(Kind::Harvest) == fields[0].id, "ripe when it has had its time");
    const uint8_t crate = itemType(crops()[carrots].item);
    const auto lying = [&] { return std::ranges::count(server.adventure().items, crate, &ItemState::type); };
    PlayerControls use;
    use.use = true;
    c.look(0.1, use), c.look(0.8);
    check(lying() == crops()[carrots].yield && land().plots.size() == 1, "the crates stand beside the empty field");
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        const glm::vec2 along{at.sea.y, -at.sea.x}, p{fields[0].position.x, fields[0].position.z};
        uint16_t id = 0;
        for (const float side : {-4.5f, 9.0f, -7.0f, 12.0f})
            for (const float out : {0.0f, 4.0f, -5.0f, 8.0f})
                if (!id) id = lands.put(island.cellX, island.cellZ, "hand-cart", p + along * side + at.sea * out, at.yaw);
        if (id) cart = *lands.lands().front().find(id);
        lands.plant(island.cellX, island.cellZ, fields[1].id, "tea", 1.0f, 0.0f);
    });
    if (!cart.id) return check(false, "there is room for a cart");
    stand(fields[1].position, -1.9f * at.sea, 0.3f);
    check(offered(Kind::Harvest) == fields[1].id, "the tea is ripe");
    c.look(0.1, use), c.look(0.8);
    check(land().stocked(itemType("tea-chest")) == crops()[tea].yield, "with a cart about, the harvest goes to the yard");
    check(plot(fields[1]).piece && std::abs(plot(fields[1]).grownAt(server.adventure().time) - crops()[tea].again) < 0.01f, "and the bushes stay");

    // --- Rain, saving, and taking it down
    SessionConfig rain = server.config();
    rain.sea.weather.mode = rain.sea.weather.previous = WeatherMode::Rain;
    server.setConfig(rain);
    c.look(1.5);
    check(plot(fields[1]).wet > 0.0f, "rain waters it");
    const WorldSave save = server.save();
    WorldSave loaded;
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && loaded.land.lands.size() == 1 && loaded.land.lands[0].plots.size() == 1 && loaded.land.lands[0].plots[0].crop == tea && loaded.land.lands[0].plots[0].grown == save.land.lands[0].plots[0].grown, "it is all saved");
    check(decodeWorldSave(encodeWorldSave(save, 12), loaded) == LoadResult::Loaded && loaded.land.lands.size() == 1 && loaded.land.lands[0].plots.empty() && loaded.land.lands[0].pieces.size() == save.land.lands[0].pieces.size(), "islands from before there were fields can be read");
    server.movePlayer(me, land().pieces.front().position + glm::vec3(0.0f, 0.7f, 0.0f), uint16_t{0});
    c.look(0.8);
    order.order = orderFor(Order::TakeDown, 0), order.extra = fields[1].id;
    c.look(0.8, order);
    check(!plot(fields[1]).piece && land().plots.empty(), "a field that is taken away takes along what grew in it");
}

// Bread out of wheat, planks out of timber: by a player at the bench, over the network
void crafting() {
    std::set<std::string> ids;
    for (const Recipe& r : recipes()) {
        check(ids.insert(r.id).second && std::ranges::contains(itemTypes(), r.gives, &ItemType::id), r.id + " gives something there is");
        int cost = 0;
        for (const Material& m : r.takes) {
            const bool known = std::ranges::contains(itemTypes(), std::string(m.item), &ItemType::id);
            check(known && m.count > 0, r.id + " takes what there is");
            if (known) cost += m.count * traderPays(m.type());
        }
        const ItemType& made = itemTypes()[r.product()];
        const int worth = made.furniture() ? 0 : traderPays(r.product());
        if (worth) std::printf("  %-14s %3d gold out of %3d, %3.0f s\n", r.id.c_str(), worth, cost, d(r.seconds));
        check(made.furniture() || worth > cost, r.id + " is worth the work");
    }
    { // How far it is follows from the time
        Job j{.recipe = recipeIndex("bread"), .begun = true, .done = 9.0f, .rate = 1.0f, .since = 100.0};
        check(std::abs(j.doneAt(109.0) - 18.0f / 45.0f) < 1e-4f && j.doneAt(1000.0) == 1.0f, "bread bakes while somebody is there");
        Job k = j;
        k.settle(105.0);
        check(std::abs(k.doneAt(120.0) - j.doneAt(120.0)) < 1e-4f, "told from another moment it is the same");
    }

    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<Island> island;
    Workplace saw, stove;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        island = found->first;
        const Landing& at = found->second;
        lands.settle(*island, at.office, at.yaw);
        const glm::vec2 along{at.sea.y, -at.sea.x};
        for (const char* what : {"saw-bench", "house:bakery"}) {
            bool there = false;
            for (float back = 8.0f; back < 60.0f && !there; back += 3.0f)
                for (float side = -30.0f; side < 31.0f && !there; side += 4.0f) there = lands.put(island->cellX, island->cellZ, what, at.office - at.sea * back + along * side, at.yaw) != 0;
        }
        for (const Workplace& w : workplaces(lands.lands().front(), *sim.world)) (w.bench == Bench::Saw ? saw : w.bench == Bench::Stove ? stove : saw) = w;
        for (const auto& [what, count] : {std::pair("timber", 5), {"flour-sack", 2}, {"wheat-sheaf", 1}}) lands.stock(island->cellX, island->cellZ, what, count);
    });
    if (!saw.piece || !stove.piece) return check(false, "there is room for a saw bench and a bakery");
    const auto land = [&] { return server.homesteads().front(); };
    const auto stock = [&](const char* item) { return land().stocked(itemType(item)); };
    const auto mine = [&](const Homestead& h) { // at the saw bench: somebody may have moved in, and cook for themselves
        std::vector<Job> all;
        std::ranges::copy_if(h.jobs, std::back_inserter(all), [&](const Job& j) { return j.piece == saw.piece; });
        return all;
    };
    PlayerControls order;
    const auto say = [&](Order what, const char* recipe, const Workplace& w, float count) {
        order.order = orderFor(what, recipeIndex(recipe)), order.extra = w.piece, order.height = count;
        c.look(0.7, order);
    };

    // --- At the saw bench
    const int timber = stock("timber");
    const auto stand = [&](const Workplace& w) {
        server.movePlayer(me, w.stand + glm::vec3(0.0f, 0.4f, 0.0f), uint16_t{0});
        c.look(0.8);
        const glm::vec3 to = w.origin - c.client.predicted().position;
        c.look(0.1, {.look = {std::remainder(std::atan2(to.x, to.z) - c.client.lookYaw(), glm::two_pi<float>()), -0.5f - c.client.lookPitch()}});
    };
    stand(saw);
    const auto what = c.client.interaction();
    check(what && what->kind == Interaction::Kind::Craft && (what->target & 0xffu) == saw.use, "something can be made at the saw bench");
    say(Order::Craft, "planks", stove, 1.0f);
    check(mine(land()).empty(), "but no planks at the stove");
    say(Order::Craft, "planks", saw, 2.0f);
    check(mine(land()).size() == 1 && mine(land())[0].begun && stock("timber") == timber - 2, "the timber for the first ones is taken from the yard");
    check(c.client.predicted().use == saw.use + 1, "and they set to work");
    server.hurry(recipes()[recipeIndex("planks")].seconds + 1.0);
    c.look(0.8);
    check(stock("planks") == 1 && mine(land())[0].left == 1 && c.client.homestead() && c.client.homestead()->stocked(itemType("planks")) == 1, "planks in the yard, and the client knows");
    const float halfway = mine(land())[0].doneAt(server.time());
    PlayerControls walk;
    walk.move = {0.0f, -1.0f};
    c.look(0.8, walk);
    const float left = mine(land())[0].doneAt(server.time());
    server.hurry(60.0);
    c.look(0.5);
    check(c.client.predicted().use == 0 && stock("planks") == 1 && left >= halfway && mine(land())[0].doneAt(server.time()) - left < 0.06f, "nothing goes on when they walk away");
    WorldSave loaded;
    check(decodeWorldSave(encodeWorldSave(server.save()), loaded) == LoadResult::Loaded && mine(loaded.land.lands[0]).size() == 1 && mine(loaded.land.lands[0])[0].begun && mine(loaded.land.lands[0])[0].left == 1, "a job begun is saved");
    check(decodeWorldSave(encodeWorldSave(server.save(), 14), loaded) == LoadResult::Loaded && loaded.land.lands[0].jobs.empty() && loaded.land.lands[0].pieces.size() == land().pieces.size(), "islands from before there were any can be read");
    server.movePlayer(me, saw.stand + glm::vec3(0.0f, 0.4f, 0.0f), uint16_t{0});
    c.look(0.6);
    say(Order::StopCraft, "planks", saw, 0.0f);
    check(mine(land()).empty() && stock("timber") == timber - 2, "what has been begun is given back");

    // --- Something to eat
    stand(stove);
    say(Order::Craft, "bread", stove, -1.0f);
    server.hurry(2.0 * static_cast<double>(recipes()[recipeIndex("bread")].seconds) + 8.0);
    c.look(0.6);
    check(stock("bread-basket") == 2 && stock("flour-sack") == 0 && land().jobs.size() == 1 && land().jobs[0].left == Job::kAlways && !land().jobs[0].begun, "bread for as long as there is flour");
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stock(island->cellX, island->cellZ, "flour-sack", 1); });
    server.hurry(static_cast<double>(recipes()[recipeIndex("bread")].seconds) + 3.0);
    c.look(0.6);
    check(stock("bread-basket") == 3, "and again when there is more");
    c.look(0.5, walk);
    server.movePlayer(me, land().pieces[1].position + glm::vec3(0.0f, 0.6f, 0.0f), uint16_t{0});
    c.look(0.8);
    order.order = orderFor(Order::Collect, itemType("bread-basket")), c.look(0.8, order);
    check(c.client.predicted().carrying == itemType("bread-basket") + 1, "a basket of it to take along");
    order.order = orderFor(Order::Eat, 0), c.look(0.8, order);
    check(c.client.predicted().carrying == 0 && c.client.predicted().fed > 100.0f, "it can be eaten");
}

// In every kind of house one can get to the stove, the anvil and the beds
void villageHouses() {
    JobSystem jobs;
    SessionConfig config;
    SimulationWorld sim(config, jobs);
    Adventure purse(5);
    const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
    if (!found) return check(false, "there is an island");
    const auto& [island, at] = *found;
    const glm::vec2 along{at.sea.y, -at.sea.x};
    size_t tried = 0, places = 0;
    for (const Buildable& b : buildables()) {
        const bool wanted = b.house && !b.fixed && std::ranges::any_of(b.house->furniture, [](const Furnishing& f) {
            return std::ranges::any_of(uses(), [&](const FurnitureUse& u) { return u.kind == f.kind && (benchFor(u) || u.stance == Stance::Lie); });
        });
        if (!wanted) continue;
        Homesteads lands(purse);
        lands.attach(sim);
        if (!lands.settle(island, at.office, at.yaw)) return check(false, "it can be settled");
        uint16_t id = 0;
        for (float back = 15.0f; back < 60.0f && !id; back += 4.0f)
            for (const float side : {0.0f, 12.0f, -12.0f, 20.0f, -20.0f, 28.0f, -28.0f})
                if (!id) id = lands.put(island.cellX, island.cellZ, b.id, at.office - at.sea * back + along * side, at.yaw);
        if (!id) {
            std::printf("  no room for: %s\n", b.name.c_str());
            continue;
        }
        sim.colliders->forget();
        for (int i = 0; i < 2000 && !lands.charted(island.cellX, island.cellZ); ++i) lands.step({}, 0.26f), std::this_thread::sleep_for(std::chrono::milliseconds(2));
        const auto lost = lands.outOfReach(island.cellX, island.cellZ);
        for (const std::string& what : lost) std::printf("  no way to: %s\n", what.c_str());
        places += workplaces(lands.lands().front(), *sim.world).size() + settlerBeds(lands.lands().front(), *sim.world).size();
        check(lost.empty(), "everything in the " + b.name + " is within reach");
        ++tried;
    }
    std::printf("  %zu houses, %zu benches and beds\n", tried, places);
    check(tried > 10, "most of them have been tried");
}

// People come to live on an island of one's own, and work there
void livestockOnTheIsland() {
    for (const LivestockType& kind : livestock()) {
        const PenType* pen = penType(kind.pen);
        const bool known = pen && std::ranges::contains(itemTypes(), kind.item, &ItemType::id);
        check(known && kind.yield > 0 && kind.price > 0, kind.id + " has a pen, and gives something");
        if (!known) continue;
        const float gold = static_cast<float>(kind.yield * traderPays(itemType(kind.item))) / (kind.seconds / 60.0f);
        std::printf("  %-6s %3d gold, %.1f gold a minute: paid back after %.0f minutes\n", kind.id.c_str(), kind.price, d(gold), d(static_cast<float>(kind.price) / gold));
        check(static_cast<float>(kind.price) / gold > 5.0f && static_cast<float>(kind.price) / gold < 60.0f, "it pays, in time");
    }
    for (const PenType& pen : penTypes()) {
        check(buildableIndex(pen.id) != kNoBuildable && buildables()[buildableIndex(pen.id)].pen == &pen && buildables()[buildableIndex(pen.id)].half == pen.half, pen.id + " can be built");
        for (const std::string_view item : pen.eats) check(std::ranges::contains(itemTypes(), item, &ItemType::id), "there is something they eat");
    }
    { // How they are follows from the time
        Beast b{.id = 1, .pen = 7, .kind = livestockIndex("goat"), .love = 0, .grown = 100.0f, .fed = 200.0f, .since = 50.0};
        check(std::abs(b.grownAt(150.0) * b.spec().seconds - 200.0f) < 0.05f && b.fedAt(150.0) == 100.0f, "milk comes while it has been fed");
        check(b.fedAt(900.0) == 0.0f && b.grownAt(900.0) == b.grownAt(5000.0) && !b.ripeAt(5000.0), "and then no more");
        Beast fond = b;
        fond.love = 100;
        check(fond.grownAt(250.0) > b.grownAt(250.0), "more of it from one that is loved");
        Beast later = b;
        later.settle(120.0);
        check(std::abs(later.grownAt(200.0) - b.grownAt(200.0)) < 1e-4f && std::abs(later.fedAt(200.0) - b.fedAt(200.0)) < 1e-3f, "told from another moment it is the same");
        Beast young = b;
        young.born = 50.0;
        check(young.young(100.0) && !young.ripeAt(949.0) && young.sizeAt(100.0) < 0.6f && young.sizeAt(2000.0) == young.spec().size, "young ones grow up first");
    }
    // They stay inside, apart from each other, and nobody jumps
    for (const PenType& pen : penTypes()) {
        const Built place{.id = 312, .kind = buildableIndex(pen.id), .position = {40.0f, 3.0f, -20.0f}, .yaw = 0.7f};
        const DayClock clock{.base = 0.0, .hoursAtBase = 8.0, .dayMinutes = 30.0f};
        std::vector<Beast> all;
        for (uint8_t i = 0; i < pen.holds; ++i)
            all.push_back({.id = static_cast<uint16_t>(i + 1), .pen = 312, .kind = static_cast<uint8_t>(std::ranges::find(livestock(), pen.id, &LivestockType::pen) - livestock().begin()), .slot = i, .seed = 77u * i + 5u});
        float fastest = 0.0f, outside = 0.0f, walked = 0.0f;
        int close = 0, looks = 0, away = 0;
        std::vector<glm::vec3> before(all.size());
        for (double t = 0.0; t < 1800.0; t += 0.1) {
            std::vector<glm::vec3> now;
            for (const Beast& b : all) {
                const BeastPose p = beastPose(b, place, t, clock);
                const glm::vec3 w = p.position - place.position;
                const glm::vec2 local{std::cos(place.yaw) * w.x - std::sin(place.yaw) * w.z, std::sin(place.yaw) * w.x + std::cos(place.yaw) * w.z};
                outside = std::max({outside, std::abs(local.x) - pen.half.x + 0.3f, std::abs(local.y) - pen.half.y + 0.3f});
                away += p.away;
                now.push_back(p.position);
            }
            if (t > 0.0)
                for (size_t i = 0; i < all.size(); ++i) fastest = std::max(fastest, glm::length(now[i] - before[i]) / 0.1f), walked += glm::length(now[i] - before[i]);
            for (size_t i = 0; i < all.size(); ++i)
                for (size_t k = i + 1; k < all.size(); ++k) ++looks, close += !(pen.indoors && now[i].y > place.position.y + 0.1f) && glm::length(now[i] - now[k]) < 0.45f;
            before = now;
        }
        std::printf("  %-8s fastest %.2f m/s, too close %.1f%% of the time, %.0f m walked each in half an hour\n", pen.id.c_str(), d(fastest), 100.0 * close / looks, d(walked / static_cast<float>(all.size())));
        check(outside <= 0.0f, "they stay in their pen");
        check(fastest < 1.3f && walked > 30.0f, "they walk about, and nobody jumps");
        check(close < looks / 25, "and don't stand in each other");
        check(!pen.indoors || away > 0, "hens sleep indoors");
    }

    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found && !showHomestead(lands, *sim.world, found->first, found->second, true)) found.reset();
    });
    if (!found) return check(false, "there is an island to live on");
    const Island island = found->first;
    const auto land = [&] { return server.homesteads().front(); };
    const Built *run = land().first("hen-run") ? new Built(*land().first("hen-run")) : nullptr, *field = land().first("paddock") ? new Built(*land().first("paddock")) : nullptr;
    const std::unique_ptr<const Built> keepRun(run), keepField(field);
    if (!run || !field) return check(false, "there is room for both pens");
    check(beastsIn(land(), run->id).size() == 4 && beastsIn(land(), field->id).size() == 4, "there are animals in them");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(500); });
    SessionConfig config = server.config();
    config.setHours(server.time(), 9.0);
    server.setConfig(config);
    const auto lookAt = [&](glm::vec3 p) {
        const glm::vec3 to = p - c.client.predicted().position - glm::vec3(0.0f, kEyeHeight, 0.0f);
        c.look(0.1, {.look = {std::remainder(std::atan2(to.x, to.z) - c.client.lookYaw(), glm::two_pi<float>()), std::atan2(to.y, std::hypot(to.x, to.z)) - c.client.lookPitch()}});
    };
    const auto stand = [&](const Built& pen, glm::vec3 local, glm::vec3 look) {
        server.movePlayer(me, inPen(pen, local) + glm::vec3(0.0f, 0.2f, 0.0f), uint16_t{0});
        c.look(0.7), lookAt(inPen(pen, look)), c.look(0.2);
    };
    using Kind = Interaction::Kind;
    const auto choose = [&](Kind kind) { // of all that there is to do
        for (int i = 0; i < 12; ++i) {
            const auto what = c.client.interaction();
            if (what && what->kind == kind) return true;
            c.client.choose(1), c.look(0.05);
        }
        return false;
    };
    PlayerControls use;
    use.use = true;
    const uint8_t eggs = itemType("egg-basket"), wheat = itemType("wheat-sheaf");
    const auto lying = [&](uint8_t type) { return static_cast<int>(std::ranges::count(server.adventure().items, type, &ItemState::type)); };

    // --- Eggs, over the fence
    const PenType& runType = *penOf(*run);
    stand(*run, {runType.half.x + 0.7f, 0.0f, runType.nests.z}, runType.nests);
    const int before = lying(eggs) + land().stocked(eggs);
    check(choose(Kind::Tend), "there are eggs to be gathered");
    c.look(0.1, use), c.look(0.6);
    check(lying(eggs) + land().stocked(eggs) == before + 2, "of the two hens that had laid");
    check(std::ranges::none_of(land().beasts, [&](const Beast& b) { return b.pen == run->id && b.ripeAt(server.time()); }), "and then there are none");
    check(c.client.homestead() && c.client.homestead()->beasts.size() == 8, "the client knows all of them");

    // --- Feeding, with what they carry and from the yard
    const auto change = [&](auto&& how) { server.modifyLand([&](Homesteads& lands, SimulationWorld&) { for (Beast& b : *lands.beasts(island.cellX, island.cellZ)) how(b); }); };
    change([](Beast& b) { b.fed = 5.0f; });
    server.hurry(8.0), c.look(0.6);
    check(hungry(land(), run->id, server.time()) && land().beasts.front().fedAt(server.time()) == 0.0f, "after a while they are hungry");
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.hand(me, wheat, 0); });
    stand(*run, {runType.trough.x, 0.0f, runType.half.y + 0.8f}, runType.trough);
    check(c.client.predicted().carrying == wheat + 1 && choose(Kind::Feed), "wheat can be given to them");
    c.look(0.1, use), c.look(0.6);
    check(!hungry(land(), run->id, server.time()) && !c.client.predicted().carrying, "all of them eat of it");
    check(hungry(land(), field->id, server.time()), "but not those in the other pen");
    stand(*field, {-1.6f, 0.0f, 4.7f}, penOf(*field)->trough);
    check(choose(Kind::Pen), "the trough is where one looks after them");
    PlayerControls order;
    const int sheaves = land().stocked(wheat);
    order.order = orderFor(Order::FeedPen, 0), order.extra = field->id;
    c.look(0.5, order);
    check(!hungry(land(), field->id, server.time()) && land().stocked(wheat) == sheaves - 1, "they get something out of the yard");

    // --- Buying and selling
    const uint32_t gold = server.adventure().gold;
    order.order = orderFor(Order::BuyBeast, livestockIndex("cow"));
    c.look(0.5, order);
    check(land().beasts.size() == 8 && server.adventure().gold == gold, "the paddock is full");
    const Beast first = *beastsIn(land(), field->id).front();
    order.order = orderFor(Order::SellBeast, 0), order.extra = first.id;
    c.look(0.5, order);
    check(land().beasts.size() == 7 && server.adventure().gold == gold + worthOf(first, server.time()), "one is sold");
    order.order = orderFor(Order::BuyBeast, livestockIndex("goat")), order.extra = field->id;
    c.look(0.5, order);
    check(land().beasts.size() == 8 && server.adventure().gold == gold + worthOf(first, server.time()) - livestock()[livestockIndex("goat")].price, "and another one bought");
    order.order = orderFor(Order::BuyBeast, livestockIndex("hen"));
    c.look(0.5, order);
    check(land().beasts.size() == 8, "hens don't live in a paddock");

    // --- Stroking and milking
    const auto near = [&](uint16_t id) { // stand before it, wherever it is
        const Homestead h = land();
        const Beast* b = h.beast(id);
        const BeastPose p = beastPose(*b, *field, server.time(), server.config().clock());
        server.movePlayer(me, p.position + 1.25f * glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw)) + glm::vec3(0.0f, 0.15f, 0.0f), uint16_t{0});
        c.look(0.4);
        const Homestead now = land();
        lookAt(beastPose(*now.beast(id), *field, server.time(), server.config().clock()).position + glm::vec3(0.0f, 0.6f, 0.0f)), c.look(0.05);
    };
    const uint16_t goat = land().beasts.back().id;
    const int love = land().beasts.back().love;
    near(goat);
    check(choose(Kind::Beast), "it can be stroked");
    c.look(0.1, use), c.look(0.5);
    const Homestead fondled = land();
    const auto stroked = std::ranges::max_element(fondled.beasts, {}, &Beast::calm);
    check(stroked->calm > server.time() && stroked->pen == field->id, "it stands still for them");
    check(stroked->id != goat || stroked->love > love, "and likes it");
    change([](Beast& b) { b.grown = b.spec().seconds; });
    c.look(0.6);
    bool milked = false;
    for (int i = 0; i < 6 && !milked; ++i) {
        near(goat);
        if (!choose(Kind::Tend)) continue;
        const int all = lying(itemType("milk-churn")) + lying(itemType("wool-bale")) + land().stocked(itemType("milk-churn")) + land().stocked(itemType("wool-bale"));
        c.look(0.1, use), c.look(0.5);
        milked = lying(itemType("milk-churn")) + lying(itemType("wool-bale")) + land().stocked(itemType("milk-churn")) + land().stocked(itemType("wool-bale")) > all;
    }
    check(milked, "and gives something");

    // --- Saving, and older saves
    const WorldSave save = server.save();
    WorldSave loaded;
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && loaded.land.lands[0].beasts.size() == 8 && loaded.land.lands[0].beasts[3].seed == save.land.lands[0].beasts[3].seed && loaded.land.lands[0].beasts[3].kind == save.land.lands[0].beasts[3].kind, "they are saved");
    check(decodeWorldSave(encodeWorldSave(save, 15), loaded) == LoadResult::Loaded && loaded.land.lands[0].beasts.empty() && loaded.land.lands[0].settlers.size() == save.land.lands[0].settlers.size(), "older worlds have none");
}

// What they give is brought in by somebody else; and there are young ones
void herdOfOnesOwn() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found && !showHomestead(lands, *sim.world, found->first, found->second, true)) found.reset();
        if (found)
            for (Beast& b : *lands.beasts(found->first.cellX, found->first.cellZ)) b.fed = 60.0f, b.grown = b.spec().seconds - 40.0f, b.born = -1e9;
    });
    if (!found) return check(false, "there is an island to live on");
    const Island island = found->first;
    const auto land = [&] { return server.homesteads().front(); };
    const Homestead start = land();
    const Built *run = start.first("hen-run"), *field = start.first("paddock");
    if (!run || !field) return check(false, "there is room for both pens");
    SessionConfig config = server.config();
    const uint8_t eggs = itemType("egg-basket"), wheat = itemType("wheat-sheaf");
    PlayerControls order;

    // --- Somebody to look after them
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        lands.stock(island.cellX, island.cellZ, "wheat-sheaf", 20);
        lands.welcome(island.cellX, island.cellZ, SettlerTrade::Herder);
    });
    server.movePlayer(me, land().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0});
    for (int i = 0; i < 400; ++i) {
        bool ready = false;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) { ready = lands.charted(island.cellX, island.cellZ); });
        if (ready) break;
        server.hurry(0.5), std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    config = server.config();
    config.setHours(server.time(), 8.0);
    config.clockPaused = true;
    server.setConfig(config);
    const auto things = [&] { return land().stocked(eggs) + land().stocked(itemType("milk-churn")) + land().stocked(itemType("wool-bale")); };
    const int had = things(), feed = land().stocked(wheat);
    bool fed = false;
    for (double t = 0.0; t < 900.0 && !(fed && things() > had + 2); t += 5.0) {
        server.hurry(5.0), c.look(0.03);
        if (static_cast<int>(t) % 50 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(15)); // time to think
        fed = fed || land().stocked(wheat) < feed;
    }
    std::printf("  a herder has brought in %d things, and fed %d sheaves\n", things() - had, feed - land().stocked(wheat));
    check(fed, "a herder feeds them");
    check(things() > had + 2, "and brings in what they give");

    // --- Young ones
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stock(island.cellX, island.cellZ, "wheat-sheaf", 100); });
    server.movePlayer(me, inPen(*run, {1.55f, 0.2f, 1.0f}), uint16_t{0});
    c.look(0.5);
    order.order = orderFor(Order::SellBeast, 0);
    const Homestead full = land();
    for (int i = 0; i < 2; ++i) order.extra = beastsIn(full, run->id)[static_cast<size_t>(i)]->id, c.look(0.5, order);
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (int i = 0; i < 2; ++i) lands.keep(island.cellX, island.cellZ, run->id, "hen", 0.0f, 1.0f, 90);
    });
    check(beastsIn(land(), run->id).size() == 4, "two that are fond of them");
    size_t most = 0;
    for (double t = 0.0; t < 1600.0 && most < 5; t += 10.0) {
        server.hurry(10.0), c.look(0.03);
        most = std::max(most, beastsIn(land(), run->id).size());
    }
    check(most == 5 && land().beasts.back().young(server.time()), "have a young one before long");

    // --- The pen is taken down
    server.movePlayer(me, land().pieces.front().position + glm::vec3(0.0f, 0.7f, 0.0f), uint16_t{0});
    c.look(0.8);
    order.order = orderFor(Order::TakeDown, 0), order.extra = run->id;
    c.look(0.8, order);
    check(!land().find(run->id) && beastsIn(land(), run->id).empty() && !land().beasts.empty(), "who lived in it goes with it");
}

void petsAtHeel() {
    for (const auto& [id, type] : petTypes()) check(std::ranges::contains(itemTypes(), id, &ItemType::id) && itemTypes()[itemType(id)].pet == &type && !itemTypes()[itemType(id)].goods() && !storable(itemType(id)), id + " is nobody's merchandise");
    Company c(shipType("galleon"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found) lands.settle(found->first, found->second.office, found->second.yaw);
    });
    if (!found) return check(false, "there is an island");
    const Landing& at = found->second;
    const glm::vec2 along{at.sea.y, -at.sea.x}, yard = at.office + at.sea * 12.0f;
    const auto ground = [&](glm::vec2 p, float up) { return glm::vec3(p.x, c.client.world()->height(p) + up, p.y); };
    server.movePlayer(me, ground(yard, 0.3f), uint16_t{0});
    c.look(0.8);
    uint16_t dog = 0, cat = 0;
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) {
        if (const ItemState* i = a.spawn(itemType("pet-golden-dog"), ground(yard + along * 1.4f, 0.1f), 0, 7)) dog = i->id;
        if (const ItemState* i = a.spawn(itemType("pet-grey-cat"), ground(yard - along * 6.0f, 0.1f), 0, 9)) cat = i->id;
    });
    const auto pet = [&](uint16_t id) { const auto& items = server.adventure().items; const auto it = std::ranges::find(items, id, &ItemState::id); return it == items.end() ? ItemState{} : *it; };
    c.look(0.6);
    PlayerControls order;
    order.order = orderFor(Order::CallPet, 0), order.extra = dog;
    c.look(0.4, order);
    check(pet(dog).follows == me && pet(cat).follows == 0, "the dog comes along, the cat has not been asked");
    check(c.client.item(dog) && c.client.item(dog)->follows == me && itemName(c.client.item(dog)->type, 7) == petName(7), "the client knows");
    const auto behind = [&](uint16_t id) { return glm::length(glm::vec2(pet(id).position.x - c.client.predicted().position.x, pet(id).position.z - c.client.predicted().position.z)); };
    PlayerControls walk;
    walk.move = {0.0f, 1.0f};
    float farthest = 0.0f;
    for (int i = 0; i < 8; ++i) c.look(0.5, walk), farthest = std::max(farthest, behind(dog));
    c.look(1.5);
    std::printf("  %.1f m behind at the most, %.1f m when they stop\n", d(farthest), d(behind(dog)));
    check(farthest < 7.0f && behind(dog) < 2.6f, "it keeps up, and stops with them");
    const glm::vec3 catAt = pet(cat).position;
    check(glm::length(catAt - ground(yard - along * 6.0f, 0.0f)) < 0.6f, "the cat is where it was");
    order.extra = dog;
    c.look(0.4, order);
    check(pet(dog).follows == 0, "it stays when it is told to");
    c.look(0.4, order);

    // Aboard with them, however they got there
    const BoatState ship = c.client.boats().front();
    const glm::vec3 deck = ship.spec().spawns.front();
    server.movePlayer(me, deck, ship.id);
    c.look(3.5);
    check(pet(dog).boat == ship.id && glm::length(pet(dog).position - c.client.predicted().position) < 4.0f, "it is aboard a moment after them");
    check(pet(cat).boat == 0 && pet(cat).id == cat, "and the cat ashore");

    // In somebody's arms: set down gently
    server.movePlayer(me, catAt + glm::vec3(0.0f, 0.2f, 1.2f), uint16_t{0});
    c.look(0.8);
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.hand(me, itemType("pet-tuxedo-cat"), 11); });
    c.look(0.4);
    check(c.client.predicted().carrying == itemType("pet-tuxedo-cat") + 1, "a cat in their arms");
    PlayerControls act;
    act.act = true;
    c.look(0.1, act), c.look(0.9);
    const auto& items = server.adventure().items;
    const auto tuxedo = std::ranges::find(items, itemType("pet-tuxedo-cat"), &ItemState::type);
    check(tuxedo != items.end() && !tuxedo->holder && glm::length(tuxedo->position - c.client.predicted().position) < 1.6f, "nobody throws a cat");

    // Whatever else there is lying about, nobody loses a pet to it
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { for (int i = 0; i < 90; ++i) a.spawn(itemType("timber"), ground(yard + along * (0.2f * static_cast<float>(i)), 0.4f)); });
    c.look(0.3);
    check(pet(dog).id && pet(cat).id, "they are not cleared away");

    // A dog has a nose
    ItemState nose = pet(dog);
    nose.boat = 0, nose.position = {10.0f, 2.0f, 10.0f};
    const std::array hunts{Hunt{.id = 1, .spot = {22.0f, 10.0f}}, Hunt{.id = 2, .spot = {90.0f, 10.0f}}};
    ItemState purring = nose;
    purring.type = itemType("pet-grey-cat");
    check(sniffedOut(nose, hunts) == glm::vec2(22.0f, 10.0f) && !sniffedOut(nose, std::span(hunts).subspan(1)) && !sniffedOut(purring, hunts), "a dog smells treasure that is near, a cat does not care");

    const WorldSave save = server.save();
    WorldSave loaded;
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && std::ranges::any_of(loaded.adventure.state.items, [&](const ItemState& i) { return i.id == dog && i.worth == 7; }), "they are there again tomorrow");
}

// Tunes fit together, whoever plays by themselves or joins in, and a village likes it
void music() {
    for (size_t t = 0; t < tunes().size(); ++t) {
        const Score& s = score(static_cast<int>(t));
        for (const bool second : {false, true}) {
            const auto bars = second ? s.louder : s.under;
            float at = 0.0f;
            int fits = 0, downbeats = 0;
            for (const Note& n : second ? s.second : s.first) {
                const float bar = at / static_cast<float>(s.inBar);
                if (n.key && std::abs(bar - std::round(bar)) < 1e-3f && static_cast<size_t>(std::lround(bar)) < bars.size()) {
                    const auto& chord = bars[static_cast<size_t>(std::lround(bar))];
                    ++downbeats, fits += std::ranges::any_of(chord, [&](int k) { return (k - n.key) % 12 == 0; });
                }
                at += n.beats;
            }
            const double seconds = static_cast<double>(at * s.beat), whole = static_cast<double>(static_cast<float>(bars.size() * static_cast<size_t>(s.inBar)) * s.beat);
            std::printf("  %s, %s half: %.2f s, chords for %.2f s, %d of %d downbeats in the chord\n", std::string(tunes()[t].name).c_str(), second ? "second" : "first", seconds, whole, fits, downbeats);
            check(seconds <= 0.5 * kTuneSeconds + 0.01 && std::abs(whole - 0.5 * kTuneSeconds) < 0.01, "it is as long as all the others");
            check(3 * fits >= 2 * downbeats, "the melody goes with its chords");
        }
    }
    for (const InstrumentType& i : instruments()) {
        const uint8_t type = itemType(std::string(i.id));
        check(instrumentOf(static_cast<uint8_t>(type + 1)) == &i - instruments().data() && itemTypes()[type].kept() && !itemTypes()[type].goods(), "every instrument can be carried");
    }
    check(programme(70.0, {}).since == 64.0 && programme(70.0, {}).tune == 1 && programme(600.0, {}).tune < tunes().size(), "a programme for those who cannot choose");

    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    JobSystem jobs{1};
    GameClient mate{jobs};
    mate.connect({0x7f000001, server.port()}, "Mate", {});
    const auto both = [&](double seconds, uint16_t mine = 0, uint16_t theirs = 0) {
        PlayerControls a, b;
        a.order = mine, b.order = theirs;
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) nextStep(), c.client.update(0.01f, a), mate.update(0.01f, b), a.order = b.order = 0;
    };
    both(2.0);
    if (!mate.playing()) return check(false, "two of them aboard");
    const uint8_t me = c.client.id(), other = mate.id();
    const auto give = [&](uint8_t who, const char* what) { server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.hand(who, itemType(what), 0); }); };
    const auto of = [&](uint8_t who) -> std::optional<Performance> {
        const auto& all = c.client.adventure().performances;
        const auto it = std::ranges::find(all, who, &Performance::player);
        return it == all.end() ? std::nullopt : std::optional(*it);
    };
    both(0.4, orderFor(Order::Play, 1));
    check(!of(me), "no music without an instrument");
    give(me, "fiddle"), give(other, "hand-drum");
    both(0.5);
    both(1.2, orderFor(Order::Play, 1));
    check(of(me) && of(me)->tune == 1, "one of them plays");
    both(0.6, 0, orderFor(Order::Play, kAnyTune));
    check(of(me) && of(other) && of(other)->tune == 1 && of(other)->since == of(me)->since, "and the other one joins in, in time");
    both(0.6, orderFor(Order::Play, 2));
    check(of(me) && of(other) && of(me)->tune == 2 && of(other)->tune == 2 && of(other)->since == of(me)->since, "another tune takes the whole band along");
    both(0.6, 0, orderFor(Order::StopPerforming, 0));
    check(of(me) && !of(other), "either can stop");
    both(0.6, orderFor(Order::Emote, 0));
    check(of(me) && of(me)->tune == 2, "nobody waves with a fiddle in their arms");

}

// A village, at noon, and a fiddler
void busking() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    const auto plays = [&] { return std::ranges::contains(c.client.adventure().performances, me, &Performance::player); };
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.hand(me, itemType("fiddle"), 0); });
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(10); });
    SessionConfig config = server.config();
    config.setHours(server.time(), 12.0);
    server.setConfig(config);
    Island home;
    std::shared_ptr<const VillageLife> life;
    const glm::vec3 berth = c.ship().position;
    for (int i = 0; i < 2000 && !life; ++i) {
        server.modifyAdventure([&](Adventure&, const std::vector<BoatState>&, SimulationWorld& sim) {
            home = villagesAround(*sim.world, {berth.x, berth.z}).front();
            life = sim.colliders->life(home);
        });
        if (!life) server.hurry(0.1), c.look(0.01);
    }
    if (!life) return check(false, "there is a village");
    const glm::vec2 square = home.square + 3.0f * home.villageDir;
    server.movePlayer(me, {square.x, c.client.world()->height(square) + 0.1f, square.y}, uint16_t{0});
    c.look(1.0);
    c.look(0.5, {.order = orderFor(Order::Play, 1)});
    check(plays(), "music on the square");
    const uint32_t before = c.client.adventure().gold;
    size_t held = 0;
    for (int i = 0; i < 60 && (c.client.adventure().gold == before || !held); ++i) server.hurry(3.0), c.look(0.03), held = std::max(held, c.client.adventure().chats.size());
    std::printf("  %u gold from the audience, %zu stopped to listen\n", c.client.adventure().gold - before, held);
    check(c.client.adventure().gold > before, "a coin for the fiddler");
    check(held > 0 && held <= kMaxChats, "somebody stops to listen");
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0, after = 0; i < 130 && after < 20; ++i) server.hurry(5.0), c.look(0.03), after += c.client.adventure().gold >= before + 60; // what a day brings, and a while longer
    const uint32_t earned = c.client.adventure().gold - before;
    std::printf("  %u gold in the end, %.1f s\n", earned, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
    check(earned <= 120, "but nobody gets rich that way");
}

void gestures() {
    check(emotes().size() == 10 && std::ranges::all_of(emotes(), [](const EmoteType& e) { return e.motion != Motion::None && (e.seconds == 0.0f || e.seconds < 5.0f); }), "gestures");
    Company c(shipType("sloop"));
    const auto doing = [&]() -> int {
        const auto& all = c.client.adventure().performances;
        return all.empty() ? -1 : all.front().emote;
    };
    const auto which = [](Motion m) { return static_cast<uint8_t>(std::ranges::find(emotes(), m, &EmoteType::motion) - emotes().begin()); };
    c.look(0.6, {.order = orderFor(Order::Emote, which(Motion::Wave))});
    check(doing() == which(Motion::Wave), "they wave");
    c.look(3.0);
    check(doing() == -1, "and are done with it after a moment");
    c.look(2.6, {.order = orderFor(Order::Emote, which(Motion::Dance))});
    c.look(2.0);
    check(doing() == which(Motion::Dance), "a dance goes on and on");
    c.look(0.8, {.move = {0.0f, 1.0f}});
    c.look(0.3);
    check(doing() == -1, "until they walk away");
    c.look(0.5, {.order = orderFor(Order::Emote, 200)});
    check(doing() == -1, "nonsense is not for showing");

    // Who sees it: a hired hand waves back, and dances when there is music
    ItemView view;
    AdventureState news;
    PlayerState p;
    p.grounded = true;
    std::vector<ItemView::Person> all{{.id = 1, .state = p}, {.id = kFirstHand, .state = p}, {.id = static_cast<uint8_t>(kFirstHand + 1), .state = p}};
    all[1].state.position.x = 3.0f, all[2].state.position.x = 40.0f;
    const auto start = all;
    news.performances = {{.player = 1, .emote = which(Motion::Wave), .since = 100.0}};
    view.concert(all, news, {}, 101.5);
    check(all[0].performs == Motion::Wave && all[1].performs == Motion::Wave && all[1].since > 100.0 && all[2].performs == Motion::None, "a wave is waved back");
    all = start;
    all[0].state.carrying = static_cast<uint8_t>(itemType("concertina") + 1);
    news.performances = {{.player = 1, .tune = 0, .since = 100.0}};
    view.concert(all, news, {}, 110.0);
    check(all[0].performs == Motion::Concertina && all[1].performs == movedBy({.tune = 0}, kFirstHand * 37u) && all[1].since == 100.0 && all[2].performs == Motion::None, "music moves whoever is near");
    all = start;
    all[1].instrument = 1, all[1].state.carrying = 0;
    view.concert(all, {}, {}, 200.0);
    check(all[1].performs == Motion::PlayFiddle && all[1].since == programme(200.0, {}).since && all[0].performs == Motion::None, "a hand plays what everybody else does");
}

// An evening on an island of their own
void villageDance() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    std::optional<std::pair<Island, Landing>> found;
    bool stage = false;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found || !showHomestead(lands, *sim.world, found->first, found->second, true)) return;
        stage = lands.lands().front().first("bandstand");
        for (size_t t = 0; t < 5; ++t) lands.welcome(found->first.cellX, found->first.cellZ, static_cast<SettlerTrade>(t));
    });
    if (!stage) return check(false, "there is room for a bandstand");
    const auto land = [&] { return server.homesteads().front(); };
    server.movePlayer(c.client.id(), land().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0});
    c.look(0.8);
    SessionConfig config = server.config();
    config.setHours(server.time(), 18.5);
    server.setConfig(config);
    const auto count = [&](Chore chore) { const Homestead h = land(); return std::ranges::count_if(h.settlers, [&](const Settler& s) { return s.now.chore == chore && s.there(server.time()); }); };
    int most = 0, dancers = 0;
    for (int i = 0; i < 400 && (most < 3 || dancers < 1); ++i) {
        server.hurry(0.5), c.look(0.03);
        most = std::max(most, static_cast<int>(count(Chore::Perform))), dancers = std::max(dancers, static_cast<int>(count(Chore::Revel)));
    }
    const Homestead h = land();
    const Built& at = *h.first("bandstand");
    std::printf("  %zu villagers: %d play, %d dance\n", h.settlers.size(), most, dancers);
    check(most >= 2 && dancers >= 1, "they play and dance in the evening");
    { // What the crew gets to see of it: they really play
        c.look(0.3);
        std::vector<ItemView::Person> people;
        for (const Settler& s : c.client.homestead()->settlers) {
            const SettlerBody body = bodyOf(s, c.client.viewTime());
            people.push_back({.id = s.id, .state = body.state, .pose = body.pose, .instrument = body.instrument});
        }
        ItemView view;
        view.concert(people, {}, {}, 200.0);
        const auto holds = std::ranges::count_if(people, [](const ItemView::Person& p) { return p.instrument >= 0; });
        check(holds >= 2 && std::ranges::all_of(people, [](const ItemView::Person& p) { return p.instrument < 0 || p.performs == instruments()[static_cast<size_t>(p.instrument)].plays; }), "whoever has an instrument plays it");
    }
    std::set<int> with;
    for (const Settler& s : h.settlers)
        if (s.now.chore == Chore::Perform && s.there(server.time())) {
            const SettlerBody body = bodyOf(s, server.time());
            check(body.instrument >= 0 && with.insert(body.instrument).second, "each with another instrument");
            check(glm::length(glm::vec2(body.state.position.x - at.position.x, body.state.position.z - at.position.z)) < kStageRadius && std::abs(body.state.position.y - at.position.y - kStageFloor) < 0.08f, "on the stage");
        }
    config = server.config();
    config.setHours(server.time(), 22.5);
    server.setConfig(config);
    for (int i = 0; i < 400 && count(Chore::Perform) + count(Chore::Revel) > 0; ++i) server.hurry(1.0), c.look(0.03);
    check(count(Chore::Perform) + count(Chore::Revel) == 0, "and go home at night");
    for (const InstrumentType& i : instruments()) check(land().stocked(itemType(std::string(i.id))) == 0, "their instruments are not for the yard");
}

// From a camp to a hamlet, and what comes with it
void town() {
    for (uint8_t i = 1; i < static_cast<uint8_t>(TownStage::Count); ++i) { // the table makes sense
        const auto stage = static_cast<TownStage>(i);
        const StageInfo &info = stageInfo(stage), &before = stageInfo(static_cast<TownStage>(i - 1));
        check(info.room > before.room && info.room <= kMostSettlers, std::format("a {} has room for more than a {}", info.id, before.id));
        for (const Ask& a : info.asks) {
            if (a.kind == GoalKind::People) check(static_cast<size_t>(a.count) <= before.room, std::format("the people a {} asks for fit into a {}", info.id, before.id));
            if (a.kind == GoalKind::Building) check(buildableIndex(a.what) != kNoBuildable && buildables()[buildableIndex(a.what)].stage < stage, std::format("a {} asks for a {} that can be built by then", info.id, a.what));
            if (a.kind == GoalKind::Goods) check(std::ranges::contains(itemTypes(), std::string(a.what), &ItemType::id), std::format("there is such a thing as {}", a.what));
            if (a.kind != GoalKind::Goods) continue;
            for (const Recipe& r : recipes()) // somewhere to make it
                if (r.gives == a.what) check(std::ranges::any_of(buildables(), [&](const Buildable& b) { return b.stage < stage && ((b.id == "saw-bench" && r.bench == Bench::Saw) || (b.house && std::ranges::any_of(b.house->furniture, [&](const Furnishing& f) { FurnitureUse u; u.kind = f.kind; return benchFor(u) == r.bench; }))); }), std::format("{} can be made before the town is a {}", r.id, info.id));
        }
    }
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        showHomestead(lands, *sim.world, found->first, found->second, false);
    });
    if (!found) return check(false, "there is an island to settle on");
    const Island island = found->first;
    const auto land = [&] { return server.homesteads().front(); };
    const auto near = [&](const char* what) { // wherever there is room
        uint16_t id = 0;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
            const glm::vec2 sea = found->second.sea, along{sea.y, -sea.x};
            for (float back = 8.0f; back < 60.0f && !id; back += 3.0f)
                for (float side = -30.0f; side < 31.0f && !id; side += 4.0f) id = lands.put(island.cellX, island.cellZ, what, found->second.office - sea * back + along * side, found->second.yaw);
        });
        return id != 0;
    };
    check(land().stage == TownStage::Camp && berthsOf(land(), *c.client.world()) <= 2, "it begins as a camp");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(3000); });
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (const auto& [what, count] : {std::pair("timber", 200), {"stone", 200}, {"iron", 50}}) lands.stock(island.cellX, island.cellZ, what, count);
    });
    PlayerControls order;
    const auto say = [&](Order what, uint8_t which, uint16_t extra = 0) {
        order = {};
        order.order = orderFor(what, which), order.extra = extra;
        c.look(0.7, order);
        c.look(0.3);
    };
    // The plans know
    const auto build = [&](const char* what) {
        const size_t before = land().pieces.size();
        for (float back = 8.0f; back < 60.0f && land().pieces.size() == before; back += 6.0f)
            for (float side = -24.0f; side < 25.0f && land().pieces.size() == before; side += 12.0f) {
                const glm::vec2 sea = found->second.sea, p = found->second.office - sea * back + glm::vec2(sea.y, -sea.x) * side;
                if (roomFor(land(), *c.client.world(), island, buildables()[buildableIndex(what)], {{p.x, c.client.world()->height(p), p.y}, found->second.yaw}) != Obstacle::None) continue;
                order = {.mark = p, .height = c.client.world()->height(p), .angle = found->second.yaw};
                order.order = orderFor(Order::Build, 0), order.extra = buildableIndex(what);
                c.look(0.4, order), c.look(0.2);
                if (land().pieces.size() == before) return false;
            }
        return land().pieces.size() > before;
    };
    server.movePlayer(me, planTable(land().pieces.front()) + glm::vec3(0.0f, 0.3f, 1.0f), uint16_t{0});
    c.look(0.8);
    check(!build("house:smithy"), "no smithy for a camp");
    check(build("house:settler's cabin"), "but a cabin");
    server.movePlayer(me, land().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0});
    c.look(0.8);
    say(Order::BuildFreely, 1);
    check(land().freely && opened(land(), buildables()[buildableIndex("lighthouse")]), "everything can be opened");
    say(Order::BuildFreely, 0);
    check(!land().freely && !opened(land(), buildables()[buildableIndex("lighthouse")]), "and closed again");

    // What a hamlet asks for
    say(Order::HoldFeast, 0);
    check(land().stage == TownStage::Camp, "no feast without anything to eat");
    check(near("well"), "there is room for a well");
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (int i = 0; i < 3; ++i) lands.welcome(island.cellX, island.cellZ, SettlerTrade::Rest);
        lands.stock(island.cellX, island.cellZ, "carrot-crate", 5), lands.stock(island.cellX, island.cellZ, "fish-barrel", 3);
    });
    c.look(1.2);
    for (const Goal& g : goalsFor(land(), TownStage::Hamlet, 1)) check(g.met(), std::format("{}: {} of {}", g.text, g.have, g.want));
    check(std::ranges::contains(server.adventure().events, EventKind::TownReady, &AdventureEvent::kind), "the crew hears that it could be one");
    for (int i = 0; i < 400; ++i) { // they have to know their way about
        bool ready = false;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) { ready = lands.charted(island.cellX, island.cellZ); });
        if (ready) break;
        server.hurry(0.5), std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    say(Order::HoldFeast, 0);
    check(land().stage == TownStage::Hamlet, "then it is a hamlet");
    check(land().stocked(itemType("carrot-crate")) + land().stocked(itemType("fish-barrel")) == 2, "and the food has been eaten");
    check(feasting(land(), server.time()), "they celebrate");
    size_t most = 0;
    for (int i = 0; i < 60; ++i) {
        server.hurry(1.0), c.look(0.05);
        most = std::max(most, static_cast<size_t>(std::ranges::count_if(land().settlers, [](const Settler& s) { return s.now.chore == Chore::Perform || s.now.chore == Chore::Revel; })));
    }
    check(most >= 3, std::format("with music, and they dance: {} of {}", most, land().settlers.size()));
    const Homestead* seen = c.client.homestead();
    check(seen && seen->stage == TownStage::Hamlet, "the players see it");

    WorldSave loaded;
    WorldSave save = server.save();
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && loaded.land.lands.front().stage == TownStage::Hamlet, "it is saved");
    check(decodeWorldSave(encodeWorldSave(save, 20), loaded) == LoadResult::Loaded && loaded.land.lands.front().settlers.size() == land().settlers.size() && loaded.land.lands.front().settlers.front().id == land().settlers.front().id, "an older file is still read");
    GameServer again(server.config());
    check(again.resume(loaded) && again.start(0) && !again.homesteads().empty() && again.homesteads().front().stage == TownStage::Hamlet, "and its town is what it has earned");
}

// Twenty-four villagers: what it costs to run them, and to tell everybody about them
void fullTown() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found && !showHomestead(lands, *sim.world, found->first, found->second, true)) found.reset();
        if (!found) return;
        lands.stage(found->first.cellX, found->first.cellZ, TownStage::Port);
        for (const char* what : {"carrot-crate", "fish-barrel", "bread-basket"}) lands.stock(found->first.cellX, found->first.cellZ, what, 90);
    });
    if (!found) return check(false, "there is an island to live on");
    const Island island = found->first;
    server.movePlayer(c.client.id(), server.homesteads().front().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0});
    for (int i = 0; i < 400; ++i) {
        bool ready = false;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) { ready = lands.charted(island.cellX, island.cellZ); });
        if (ready) break;
        server.hurry(0.5), std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    Stranger listener(server.port());
    listener.hello(0), listener.listen(0.1f), listener.hello(listener.token);
    const auto measure = [&] { // bytes a second to one player, and milliseconds of work for a second of the world
        size_t bytes = 0;
        constexpr int kSteps = 800;
        for (int i = 0; i < kSteps; ++i) {
            if (i % 50 == 0) listener.hello(listener.token);
            c.client.update(0.01f, {}), nextStep();
            while (const auto packet = listener.socket.receive()) bytes += packet->second.size();
        }
        const auto before = std::chrono::steady_clock::now();
        server.hurry(20.0);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count() / 20.0;
        for (int i = 0; i < 50; ++i) c.look(0.01), listener.listen(0.0f);
        return std::pair(static_cast<double>(bytes) / (0.01 * kSteps), ms);
    };
    const auto empty = measure();
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (size_t i = lands.lands().front().settlers.size(); i < kMostSettlers; ++i) lands.welcome(island.cellX, island.cellZ, static_cast<SettlerTrade>(i % kSettlerTrades));
    });
    c.look(2.0);
    check(server.homesteads().front().settlers.size() == kMostSettlers, "a full town");
    const auto full = measure();
    std::printf("  nobody: %.1f kB/s, %.1f ms of work a second; twenty-four: %.1f kB/s, %.1f ms\n", empty.first / 1000.0, empty.second, full.first / 1000.0, full.second);
    check(c.client.homestead() && c.client.homestead()->settlers.size() == kMostSettlers && c.client.playing(), "the players see all of them");
    check(full.first - empty.first < 20'000.0, "they take little of the line");
    check(full.second - empty.second < 250.0, "and little of the server's time");
}

// Paths that lie as the ground does, and a harbour front made of blocks
void pathsAndQuays() {
    SessionConfig config;
    JobSystem jobs{2};
    SimulationWorld sim(config, jobs);
    Adventure adventure(1);
    Homesteads lands(adventure);
    lands.attach(sim);
    const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
    if (!found || !showHomestead(lands, *sim.world, found->first, found->second, false)) return check(false, "there is an island to settle on");
    const auto& [island, at] = *found;
    const WorldGenerator& world = *sim.world;
    const auto land = [&]() -> const Homestead& { return lands.lands().front(); };
    const size_t before = land().pieces.size();

    // --- Paths
    const int laid = showPaths(lands, island, at.office + at.sea * 7.0f, at.yaw);
    std::printf("  %d pieces of path\n", laid);
    for (const char* what : {"stepping-stones", "flagstones", "gravel-trail", "gravel-path", "plank-trail", "boardwalk"}) check(std::ranges::count(land().pieces, buildableIndex(what), &Built::kind) >= 3, std::format("a {} can be laid", what)); // there are other things in the way
    float apart = 0.0f;
    for (size_t i = before + 1; i < land().pieces.size(); ++i) { // each begins where the one before it ends
        const Built &a = land().pieces[i - 1], &b = land().pieces[i];
        if (a.kind != b.kind) continue;
        float nearest = 1e9f;
        for (const float s : {-1.0f, 1.0f})
            for (const float t : {-1.0f, 1.0f}) nearest = std::min(nearest, glm::length(glm::vec2(a.position.x - b.position.x, a.position.z - b.position.z) + s * a.spec().half.y * glm::vec2(std::sin(a.yaw), std::cos(a.yaw)) + t * b.spec().half.y * glm::vec2(std::sin(b.yaw), std::cos(b.yaw))));
        if (nearest < 1.0f) apart = std::max(apart, nearest);
    }
    check(apart < 0.02f, std::format("without gaps, also round corners: {:.3f} m", apart));
    const auto layout = layoutOf(land(), world, island);
    float through = -1e9f, over = -1e9f;
    int tiles = 0;
    for (const PlacedProp& p : layout->props) {
        if (p.kind != PropKind::Flagstones && p.kind != PropKind::GravelPath && p.kind != PropKind::Boardwalk) continue;
        ++tiles;
        const glm::quat q(p.instance.rotation.w, p.instance.rotation.x, p.instance.rotation.y, p.instance.rotation.z);
        for (const float x : {-0.9f, -0.45f, 0.0f, 0.45f, 0.9f})
            for (const float z : {-0.55f, 0.0f, 0.55f}) {
                const glm::vec3 top = glm::vec3(p.instance.positionScale) + q * glm::vec3(x, 0.03f, z);
                const float ground = world.height({top.x, top.z});
                through = std::max(through, ground - top.y), over = std::max(over, top.y - ground);
            }
    }
    std::printf("  %d pieces that cover the ground: it is at most %.3f m above them, and %.3f m below\n", tiles, d(through), d(over));
    check(tiles > 20 && through < 0.02f, "no ground comes through those that cover it");
    check(over < 0.3f, "and they do not float: their sides reach into it");

    // --- The harbour front
    const int blocks = showQuay(lands, island, at);
    std::printf("  %d blocks\n", blocks);
    check(blocks == 20, "a harbour front on both sides of the pier");
    for (const Built& p : land().pieces) {
        if (!p.spec().quay) continue;
        check(p.position.y == kPierDeck, "as high as the pier");
        float high = -1e9f;
        for (float x = -1.9f; x < 2.0f; x += 0.38f)
            for (float z = -1.9f; z < 2.0f; z += 0.38f) high = std::max(high, world.height({p.position.x + std::cos(p.yaw) * x + std::sin(p.yaw) * z, p.position.z - std::sin(p.yaw) * x + std::cos(p.yaw) * z}));
        if (p.spec().step > 0.0f) check(high < kPierDeck, std::format("no sand on top of it: {:.2f} m", high));
    }
    // Down to the sea bed
    const auto made = layoutOf(land(), world, island);
    check(std::ranges::none_of(made->props, [&](const PlacedProp& o) { // on the pier, where the quay joins on to it
              const glm::vec2 d = glm::vec2(o.instance.positionScale.x, o.instance.positionScale.z) - at.root;
              return o.kind == PropKind::Bollard && std::abs(glm::dot(d, glm::vec2(at.sea.y, -at.sea.x))) < kPierHalf && glm::dot(d, at.sea) > 3.5f && glm::dot(d, at.sea) < 10.5f;
          }),
          "no bollards in the middle of the floor");
    int posts = 0;
    for (const Built& p : land().pieces)
        if (p.spec().quay) {
            float low = 1e9f;
            for (const PlacedProp& o : made->props)
                if (o.kind >= PropKind::StoneQuay && o.kind <= PropKind::WoodenQuaySteps && std::abs(o.instance.positionScale.x - p.position.x) + std::abs(o.instance.positionScale.z - p.position.z) < 0.01f) low = std::min(low, o.instance.positionScale.y - kQuayBlock);
            check(low < world.height({p.position.x, p.position.z}), "it stands on the sea bed");
            for (const PlacedProp& o : made->props) posts += o.kind == PropKind::Bollard && p.spec().step > 0.0f && glm::length(glm::vec2(o.instance.positionScale.x - p.position.x, o.instance.positionScale.z - p.position.z)) < 1.8f;
        }
    check(posts >= 4, std::format("with {} bollards to tie up at", posts));
    sim.colliders->forget();
    sim.prefetch({at.root.x, 0.0f, at.root.y}, true);
    BoatState ship{.type = shipType("sloop")};
    const glm::vec2 off = at.root + at.sea * 13.0f + glm::vec2(at.sea.y, -at.sea.x) * 8.0f;
    ship.position = {off.x, 0.0f, off.y}, ship.rotation = glm::angleAxis(at.yaw + 0.5f * glm::pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
    check(pierWithinReach(ship, *sim.colliders), "a ship beside it can tie up");
    // Somebody comes up the steps out of the water
    const auto step = std::ranges::find_if(land().pieces, [](const Built& p) { return p.spec().quay && p.spec().step <= 0.0f; });
    check(step != land().pieces.end(), "there are steps");
    if (step != land().pieces.end()) {
        const glm::vec2 out{std::sin(step->yaw), std::cos(step->yaw)};
        check(glm::dot(out, at.sea) > 0.99f, "they go down towards the sea, as they were turned");
        std::vector<Solid> solids;
        sim.colliders->gather({step->position.x, step->position.z}, 6.0f, solids);
        float last = kPierDeck, worst = 0.0f;
        for (float z = -1.95f; z < 1.95f; z += 0.1f) {
            const glm::vec2 p = glm::vec2(step->position.x, step->position.z) + out * z;
            float top = -1e9f;
            for (const Solid& s : solids) {
                const glm::vec2 q = Solid{{}, {}, -s.yaw}.directionToWorld({p.x - s.center.x, p.y - s.center.z});
                if (std::abs(q.x) < s.half.x && std::abs(q.y) < s.half.z) top = std::max(top, s.top());
            }
            worst = std::max(worst, std::abs(last - top)), last = top;
        }
        check(worst < 0.25f && last < -0.7f, std::format("one can walk down them into the water: {:.2f} m at a time, to {:.2f} m", worst, last));
    }
    // Saved and read again
    WorldSave save, loaded;
    save.land = lands.save();
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && !loaded.land.lands.empty() && loaded.land.lands[0].pieces.size() == land().pieces.size(), "all of it is saved");
}

// What a town that has grown can do: tavern, shipyard, visitors, people with a story, rare plans, great works, fame
void townWorks() {
    const auto obtainable = [](std::string_view item) { // bought from traders or made there, and kept in the yard: a parcel for somebody is not
        const auto it = std::ranges::find(itemTypes(), std::string(item), &ItemType::id);
        return it != itemTypes().end() && it->goods() && storable(itemType(std::string(item)));
    };
    std::set<int> bits;
    for (const Buildable& b : buildables()) {
        if (b.rare >= 0) check(b.rare < 32 && bits.insert(b.rare).second, std::format("the plan of the {} has a bit of its own", b.name));
        check(b.work.empty() || b.work.size() == 3, "a great work has three steps, as its meshes do");
        for (const auto& step : b.work) check(step.size() <= Work{}.brought.size() && std::ranges::all_of(step, [&](const Material& m) { return obtainable(m.item); }), std::format("what the {} takes can be had", b.name));
    }
    for (const Story& s : stories()) {
        check(std::ranges::all_of(s.wants, [&](const Material& m) { return obtainable(m.item); }), std::format("there is what {} asks for", s.name));
        check(s.plan.empty() || (buildableIndex(s.plan) != kNoBuildable && buildables()[buildableIndex(s.plan)].rare >= 0), std::format("{} brings a plan that there is", s.name));
    }
    Company c(shipType("sloop"), true, 9.5, true);
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found) showHomestead(lands, *sim.world, found->first, found->second, false);
    });
    if (!found) return check(false, "there is an island to settle on");
    const Island island = found->first;
    const int x = island.cellX, z = island.cellZ;
    const auto land = [&] { return server.homesteads().front(); };
    const auto near = [&](const char* what) {
        uint16_t id = 0;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
            const glm::vec2 sea = found->second.sea, along{sea.y, -sea.x};
            for (float back = 8.0f; back < 100.0f && !id; back += 4.0f)
                for (float side = -60.0f; side < 61.0f && !id; side += 5.0f) id = lands.put(x, z, what, found->second.office - sea * back + along * side, found->second.yaw);
        });
        return id;
    };
    const auto stock = [&](std::string_view what, int count) { server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stock(x, z, what, count); }); };
    const auto gold = [&] { return server.adventure().gold; };
    const auto heard = [&](EventKind kind) { return std::ranges::contains(server.adventure().events, kind, &AdventureEvent::kind); };
    const auto say = [&](Order what, uint16_t extra = 0) {
        PlayerControls order;
        order.order = orderFor(what, 0), order.extra = extra;
        c.look(0.7, order), c.look(0.3);
    };
    const auto hours = [&](double h) {
        SessionConfig config = server.config();
        config.setHours(server.time(), h);
        server.setConfig(config);
    };
    const auto yard = [&] { server.movePlayer(me, land().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0}), c.look(0.8); };
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(2000); });
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stage(x, z, TownStage::Port); });

    // --- A great work, step by step. The large one first, while there is room
    const uint16_t cathedral = near("cathedral"), light = near("great-lighthouse");
    check(cathedral && light, "there is room for two great works");
    c.look(1.0);
    yard();
    check(land().work(light) && land().work(light)->step == 0 && !workDone(land(), "great-lighthouse"), "it begins with its foundations");
    stock("stone", 25), stock("timber", 0);
    const int stones = land().stocked(itemType("stone"));
    say(Order::GiveToWork, light);
    check(land().work(light)->step == 0 && missingFor(land(), *land().work(light), 0) == std::max(40 - stones, 0), std::format("some of the stone is there: {} of 40", stones));
    for (int step = 0; step < 3; ++step) {
        for (const Material& m : land().find(light)->spec().work[static_cast<size_t>(step)]) stock(m.item, m.count);
        say(Order::GiveToWork, light);
        check(land().work(light)->step == step + 1, std::format("step {} is done", step + 1));
        c.look(1.0);
        const auto layout = c.client.simulation()->colliders->layoutIfReady(island);
        const auto kind = static_cast<PropKind>(static_cast<size_t>(PropKind::GreatLight0) + static_cast<size_t>(step) + 1);
        for (int i = 0; i < 100 && !(c.client.homestead() && c.client.homestead()->work(light)->step == step + 1); ++i) c.look(0.05);
        check(c.client.homestead() && c.client.homestead()->work(light)->step == step + 1, std::format("the players see it grow ({})", static_cast<int>(kind) - static_cast<int>(PropKind::GreatLight0)));
    }
    check(workDone(land(), "great-lighthouse") && heard(EventKind::WorkDone), "then it is finished");
    check(callsOn(land()) > 1.9f, "and ships like to come");
    const Homestead before = land();
    say(Order::GiveToWork, light);
    check(land().stock.size() == before.stock.size() && land().work(light)->step == 3, "nothing more goes into it");

    // --- The tavern: practised hands at the board, a round, a rumour
    check(near("house:tavern") != 0, "there is room for a tavern");
    std::optional<glm::vec4> board;
    for (int i = 0; i < 200 && !board; ++i) {
        c.look(0.05);
        server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
            if (const auto layout = sim.colliders->layoutIfReady(island)) board = layout->jobBoard;
        });
    }
    check(board.has_value(), "it has a board");
    if (!board) return;
    server.movePlayer(me, glm::vec3(*board) + glm::vec3(std::sin(board->w), 0.3f, std::cos(board->w)), uint16_t{0});
    c.look(0.8);
    const auto hands = onTheBoard(island, 3, {}, server.time());
    check(!hands.empty() && std::ranges::all_of(hands, [](const Applicant& a) { return a.practice == kPractised; }), "those on it know their trade");
    hours(8.0);
    const size_t maps = server.adventure().hunts.size();
    uint32_t had = gold();
    say(Order::BuyRound);
    check(gold() == had - roundPrice(land()) && heard(EventKind::RoundStood), "a round for everybody costs a little");
    check(server.adventure().hunts.size() == maps + 1, "and somebody knows of a treasure");
    had = gold();
    say(Order::BuyRound);
    check(gold() == had, "once a day");
    yard();

    // --- People with a story
    check(near("well") != 0 && near("house:bakery") != 0, "there is room for a bakery");
    uint8_t cook = 0;
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stock(x, z, "fish-barrel", 20); });
    hours(8.0);
    for (int i = 0; i < 400 && !cook; ++i) {
        server.hurry(3.0), c.look(0.05);
        for (const Settler& s : land().settlers)
            if (const Story* story = storyOf(s); story && story->id == "cook") cook = s.id;
    }
    check(cook != 0, "the cook has heard of the bakery");
    if (cook) {
        const Settler who = *land().settler(cook);
        check(who.name == "Bastian" && who.trade == SettlerTrade::Cook && !who.granted && !blessed(land(), "cook"), "and has something to ask");
        say(Order::GrantStory, cook);
        check(!land().settler(cook)->granted, "not for nothing");
        stock("honey-crate", 2), stock("egg-basket", 2);
        say(Order::GrantStory, cook);
        check(blessed(land(), "cook") && heard(EventKind::StoryThanks), "who gets it is grateful");
        for (int i = 0; i < 40; ++i) server.hurry(3.0), c.look(0.03);
        const Homestead h = land();
        check(std::ranges::count_if(h.settlers, [](const Settler& s) { const Story* story = storyOf(s); return story && story->id == "cook"; }) == 1, "there is only one of them");
    }

    // --- Rare plans
    check(!opened(land(), buildables()[buildableIndex("pagoda")]), "the pagoda has to be found");
    const size_t unknown = plansToFind(0).size();
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.found(1u << buildables()[buildableIndex("snowman")].rare, 1); });
    check(opened(land(), buildables()[buildableIndex("snowman")]) && plansToFind(land().plans).size() + 1 == unknown, "what has been found can be built");
    check(std::ranges::none_of(plansToFind(0), [](uint16_t i) { return buildables()[i].id == "slipway"; }), "what somebody brings is in no chest");

    // --- Fame
    for (int i = 0; i < 15; ++i) {
        stock("fish-barrel", 1);
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
            lands.rule(x, z, "fish-barrel", StockRule::Sell, 0);
            lands.give({x, z}, itemType("fish-barrel"));
        });
    }
    const Fame fame = fameOf(land());
    check(fame.level == 1 && fame.type == itemType("fish-barrel") && fame.sold == 15, std::format("known for its fish: {} sold", fame.sold));
    check(paysHere(land(), fame.type) >= traderPays(fame.type) && paysHere(land(), itemType("bread-basket")) == traderPays(itemType("bread-basket")), "and only for that");
    for (const ItemType& t : itemTypes()) {
        const auto type = itemType(t.id);
        if (!t.goods() || t.price == 0) continue;
        Homestead h = land();
        h.sold = {{type, 999}};
        check(paysHere(h, type) <= traderAsks(type), std::format("nobody gets rich by buying {} and selling it again", t.name));
    }

    // --- Visitors, in the morning
    check(near("market-stall") != 0 && near("house:museum") != 0 && near("house:schoolhouse") != 0, "there is room for a market, a museum and a school");
    c.look(1.0);
    const int pay = visitorsGold(land(), 10);
    check(pay > 10 && visitorsGold(land(), 30) > pay, "more finds, more gold");
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.rule(x, z, "fish-barrel", StockRule::Keep, 0); });
    const int day = land().marketDay;
    hours(24.0 * (day + 1) + 9.1);
    for (int i = 0; i < 20 && land().marketDay == day; ++i) server.hurry(1.0), c.look(0.05);
    check(land().marketDay == day + 1 && heard(EventKind::MarketDay), "they come the next morning");
    const int then = land().marketDay;
    for (int i = 0; i < 5; ++i) server.hurry(1.0), c.look(0.05);
    check(land().marketDay == then, "and only once");

    // --- The shipyard: a master to buy from, and ships are mended
    const auto hole = [&](bool tied) {
        server.modifyBoats([&](std::vector<BoatState>& boats) {
            BoatState& b = boats.front();
            const Landing& l = found->second;
            const glm::vec2 end = l.root + l.sea * (4.0f * static_cast<float>(l.sections) - 8.0f), at = end + glm::vec2(l.sea.y, -l.sea.x) * 6.0f;
            b.position = {at.x, b.position.y, at.y}, b.velocity = {}, b.holding = true;
            b.leaks = {}, b.leaks[0] = 2, b.water = 0.1f;
            b.lines = {};
            if (tied) b.lines[0] = {.tied = true, .post = {end.x, kPierDeck + 0.5f, end.y}, .length = 11.0f};
        });
    };
    const auto leaking = [&] { int n = 0; server.modifyBoats([&](std::vector<BoatState>& boats) { n = openLeaks(boats.front()); }); return n; };
    hole(true);
    c.look(25.0);
    check(leaking() == 1, "without a shipyard a hole stays a hole");
    check(near("house:harbour master's office") != 0 && hasShipyard(land()), "there is room for a shipyard");
    hole(true);
    for (int i = 0; i < 80 && leaking(); ++i) c.look(1.0);
    check(leaking() == 0 && heard(EventKind::ShipMended), "with one it is mended at the pier");
    bool master = false;
    for (int i = 0; i < 200 && !master; ++i) {
        c.look(0.05);
        server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
            if (const auto layout = sim.colliders->layoutIfReady(island)) master = std::ranges::contains(layout->people, TownRole::HarbourMaster, &Townsperson::role);
        });
    }
    check(master, "and somebody stands behind its counter");

    // --- All of it is saved
    WorldSave loaded;
    const WorldSave save = server.save();
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded, "it is saved");
    const Homestead &a = save.land.lands.front(), &b = loaded.land.lands.front();
    check(b.works.size() == 2 && b.work(light) && b.work(light)->step == 3 && b.plans == a.plans && loaded.land.treasures == 1, "great works and plans");
    check(b.roundDay == a.roundDay && b.marketDay == a.marketDay && fameOf(b).sold == fameOf(a).sold, "what has been sold, and the days");
    check(blessed(b, "cook") == blessed(a, "cook"), "and who has been given what they wanted");
    const Homestead* seen = c.client.homestead();
    check(seen && seen->plans == a.plans && seen->works.size() == 2 && fameOf(*seen).sold == fameOf(a).sold, "the players see the same");
}

void ownVillagers() {
    { // Where they are follows from the errand
        Settler s{.id = kFirstSettler, .now = {.chore = Chore::Stroll, .start = 10.0, .way = {{0, 0, 0}, {3, 0, 0}, {3, 0, 4}}, .pace = 1.0f, .stay = 5.0f, .yaw = 1.0f}};
        check(glm::length(s.position(14.0) - glm::vec3(3, 0, 1)) < 1e-4f && s.now.arrives() == 17.0 && s.now.ends() == 22.0 && !s.there(16.0) && s.there(17.5), "they walk along their way");
        check(bodyOf(s, 12.0).state.velocity.x > 0.9f && glm::length(bodyOf(s, 18.0).state.velocity) == 0.0f && bodyOf(s, 18.0).state.yaw == 1.0f, "and stand still at the end of it");
        std::vector<glm::vec3> way;
        for (int i = 0; i < 900; ++i) way.push_back({0.4f * static_cast<float>(i), 0.0f, 9.0f * std::sin(0.05f * static_cast<float>(i))});
        const auto fewer = thinned(way);
        check(fewer.size() <= kMostCorners && fewer.front() == way.front() && fewer.back() == way.back(), "a long way is told with a few corners");
    }
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    SessionConfig dry = server.config();
    dry.sea.weather.mode = dry.sea.weather.previous = WeatherMode::Clear; // in the rain nobody would have to water anything
    server.setConfig(dry);
    const uint8_t me = c.client.id();
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found && !showHomestead(lands, *sim.world, found->first, found->second, true)) found.reset();
    });
    if (!found) return check(false, "there is an island to live on");
    const Island island = found->first;
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(200); });
    const auto land = [&] { return server.homesteads().front(); };
    const auto pass = [&](double seconds) { // time to think as well
        for (double t = 0.0; t < seconds; t += 5.0) server.hurry(5.0), c.look(0.03); // the client has to keep up, or its socket runs over
    };
    server.movePlayer(me, land().pieces[2].position + glm::vec3(0.0f, 0.8f, 0.0f), uint16_t{0});
    c.look(0.8);
    const size_t beds = [&] {
        size_t n = 0;
        server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) { n = settlerBeds(lands.lands().front(), *sim.world).size(); });
        return n;
    }();
    for (int i = 0; i < 400; ++i) { // the first look round
        bool ready = false;
        server.modifyLand([&](Homesteads& lands, SimulationWorld&) { ready = lands.charted(island.cellX, island.cellZ); });
        if (ready) break;
        server.hurry(0.5), std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    SessionConfig config = server.config();
    config.setHours(server.time(), 8.0);
    server.setConfig(config);
    pass(60.0);
    std::printf("  %zu beds, %zu villagers after a minute\n", beds, land().settlers.size());
    check(beds >= 2 && land().settlers.size() == 1, "somebody comes to live there");
    if (land().settlers.empty()) return;
    check(land().settlers[0].home != 0, "and has a bed");
    // The rest of them, one for every trade
    std::array<uint8_t, kSettlerTrades> who{};
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        for (size_t t = 1; t < kSettlerTrades; ++t) who[t] = lands.welcome(island.cellX, island.cellZ, static_cast<SettlerTrade>(t));
        lands.stock(island.cellX, island.cellZ, "wheat-sheaf", 4);
        for (const Workplace& w : workplaces(lands.lands().front(), *sim.world))
            if (w.bench == Bench::Saw) lands.order(island.cellX, island.cellZ, w.piece, "planks", 3);
    });
    const Homestead before = land();
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) { // left lying about, by a wagon with something in it
        const auto on = [&](float right, float out) {
            const glm::vec2 along{found->second.sea.y, -found->second.sea.x}, p = found->second.office + along * right + found->second.sea * out;
            return glm::vec3(p.x, sim.world->height(p) + 0.1f, p.y);
        };
        a.spawn(itemType("rum-keg"), on(-16.0f, 12.0f));
        if (ItemState* w = a.spawn(itemType("wagon"), on(-19.0f, 9.0f))) w->load.assign(4, {itemType("honey-crate"), 0});
    });
    std::set<Chore> seen;
    size_t stuck = 0;
    const auto stock = [&](const char* item) { const Homestead h = land(); return h.stocked(itemType(item)) - before.stocked(itemType(item)); };
    const auto allDone = [&] { // how long it takes depends on how quickly their ways are found, in the background
        return std::ranges::all_of(std::array{Chore::Chop, Chore::Quarry, Chore::Harvest, Chore::Water}, [&](Chore chore) { return seen.contains(chore); }) && stock("planks") == 3 && stock("stone") > 0 && stock("fish-barrel") > 0 && stock("honey-crate") == 4 && stock("rum-keg") == 1;
    };
    for (int i = 0; i < 100 || (i < 200 && !allDone()); ++i) {
        pass(5.0);
        for (const Settler& s : land().settlers) {
            if (s.there(server.time())) seen.insert(s.now.chore);
            const glm::vec3 p = s.position(server.time());
            const float ground = c.client.world()->height({p.x, p.z});
            if ((p.y < ground - 1.0f || p.y > std::max(ground, 0.0f) + 9.0f) && stuck++ < 6) std::printf("  %s %.1f above the ground, %s, way %zu\n", s.name.c_str(), d(p.y - ground), choreInfo(s.now.chore).words, s.now.way.size());
        }
    }
    const Homestead after = land();
    const auto more = [&](const char* item) { return after.stocked(itemType(item)) - before.stocked(itemType(item)); };
    std::printf("  after eight minutes: timber %+d, stone %+d, planks %+d, fish %+d, honey %+d, rum %+d, flour %+d, bread %+d, stew %+d; seen", more("timber"), more("stone"), more("planks"), more("fish-barrel"), more("honey-crate"), more("rum-keg"), more("flour-sack"), more("bread-basket"), more("stew-pot"));
    for (const Chore chore : seen) std::printf(" '%s'", choreInfo(chore).words);
    std::printf("\n");
    check(stuck == 0, "nobody walks under the ground or in the air");
    check(more("planks") == 3, "the crafter saws the planks that were ordered");
    check(more("stone") > 0, "stone is brought to the yard");
    check(seen.contains(Chore::Chop) && seen.contains(Chore::Quarry), "trees and rocks are worked on");
    check(seen.contains(Chore::Harvest) && seen.contains(Chore::Water), "the fields are looked after");
    check(more("fish-barrel") > 0, "there is fish");
    check(more("honey-crate") == 4 && more("rum-keg") == 1, "the wagon is wheeled home, and the keg carried there");
    check(more("flour-sack") + more("bread-basket") + more("stew-pot") + more("pie-tray") > 0, "the cook makes something for everybody");
    c.until(3.0, [&] { return c.client.homestead() && c.client.homestead()->settlers.size() == after.settlers.size(); });
    const Homestead* mine = c.client.homestead();
    std::printf("  %zu at the server, %zu at the client\n", after.settlers.size(), mine ? mine->settlers.size() : 0);
    check(mine && mine->settlers.size() == after.settlers.size(), "the client knows them all");
    if (mine) {
        const double now = c.client.viewTime();
        size_t alike = 0;
        const Homestead there = land();
        for (const Settler& s : mine->settlers)
            if (const Settler* o = there.settler(s.id)) alike += glm::length(o->position(now) - s.position(now)) < 0.5f;
        check(alike + 1 >= mine->settlers.size(), "and sees them where they are");
    }
    // Another trade, from the board
    PlayerControls order;
    const uint8_t porter = who[static_cast<size_t>(SettlerTrade::Porter)];
    order.order = orderFor(Order::GiveTrade, static_cast<uint8_t>(SettlerTrade::Fisher)), order.extra = porter;
    c.look(0.6, order);
    check(land().settler(porter) && land().settler(porter)->trade == SettlerTrade::Fisher, "somebody can be given another trade");

    // --- Night
    config = server.config();
    config.setHours(server.time(), 23.0);
    server.setConfig(config);
    pass(110.0);
    const auto asleep = [&] {
        const Homestead h = land();
        return static_cast<size_t>(std::ranges::count_if(h.settlers, [&](const Settler& s) { return s.now.chore == Chore::Sleep && s.there(server.time()); }));
    };
    const auto housed = [&] {
        const Homestead h = land();
        return static_cast<size_t>(std::ranges::count_if(h.settlers, [](const Settler& s) { return s.home != 0; }));
    };
    for (int i = 0; i < 40 && asleep() < housed(); ++i) pass(5.0), std::this_thread::sleep_for(std::chrono::milliseconds(20)); // on a slow machine their ways take longer to find
    std::printf("  at night %zu of %zu with a bed are asleep\n", asleep(), housed());
    check(housed() == std::min(beds, land().settlers.size()) && asleep() + 1 >= housed(), "those who have a bed are in it");

    // --- Saved, and gone on from there
    const WorldSave save = server.save();
    WorldSave loaded;
    if (decodeWorldSave(encodeWorldSave(save), loaded) != LoadResult::Loaded) return check(false, "it can be saved");
    check(loaded.land.lands[0].settlers.size() == land().settlers.size() && loaded.land.lands[0].settlers[0].name == land().settlers[0].name && loaded.land.lands[0].sown == land().sown, "with everybody who lives there");
    GameServer again(c.config);
    check(again.resume(loaded) && again.start(0), "a server goes on from there");
    for (int i = 0; i < 12; ++i) again.hurry(5.0), std::this_thread::sleep_for(std::chrono::milliseconds(20));
    check(again.homesteads().front().settlers.size() == land().settlers.size(), "and they are still there");
    // --- Goodbye
    order.order = orderFor(Order::SendAway, 0), order.extra = porter;
    c.look(0.6, order);
    config = server.config();
    config.setHours(server.time(), 9.0);
    server.setConfig(config);
    pass(150.0);
    check(land().settler(porter) == nullptr, "whoever is asked to leaves");
}

// A wagon: out of the hold, filled in the woods, emptied into the yard and into the ship
void wagon() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id(), kind = itemType("wagon"), timber = itemType("timber"), stone = itemType("stone"), chest = itemType("castaway-chest");
    const auto stored = [&](uint8_t type) { const AdventureState a = server.adventure(); const auto it = std::ranges::find(a.store, type, &Stored::type); return it == a.store.end() ? 0 : static_cast<int>(it->count); };
    const auto cart = [&] { const AdventureState a = server.adventure(); const auto it = std::ranges::find(a.items, kind, &ItemState::type); return it == a.items.end() ? ItemState{} : *it; };
    const auto lying = [&](uint8_t type) { return std::ranges::count(server.adventure().items, type, &ItemState::type); };
    using Kind = Interaction::Kind;
    const auto offered = [&](Kind what) { return std::ranges::any_of(c.client.options().list, [&](const Option& o) { return o.what && o.what->kind == what; }); };
    const auto first = [&](Kind what) { const auto i = c.client.interaction(); return i && i->kind == what; };
    PlayerControls use, act, order;
    use.use = act.act = true;
    check(stored(kind) == 1, "there is one in the ship's store from the first day");
    order.order = orderFor(Order::TakeOut, kind);
    c.look(0.8, order);
    check(c.client.predicted().carrying == kind + 1 && stored(kind) == 0 && cart().holder == me && cart().boat, "it can be taken out on deck");
    check(!c.client.placement(), "it is not furniture");

    // --- Ashore, among what somebody has felled
    std::optional<std::pair<Island, Landing>> found;
    glm::vec3 yard{0.0f};
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found) lands.settle(found->first, found->second.office, found->second.yaw), yard = lands.lands().front().pieces[1].position;
    });
    if (!found) return check(false, "there is an island");
    const glm::vec2 along{found->second.sea.y, -found->second.sea.x};
    glm::vec3 spot{0.0f};
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        const glm::vec2 p = found->second.office + found->second.sea * 13.0f;
        spot = {p.x, sim.world->height(p) + 0.1f, p.y};
        const auto put = [&](uint8_t type, float x, float z, uint16_t worth) { const glm::vec2 q = p + along * x + found->second.sea * z; a.spawn(type, {q.x, sim.world->height(q) + 0.1f, q.y}, 0, worth); };
        put(timber, 1.5f, 1.0f, 0), put(timber, -1.5f, 1.0f, 0), put(timber, 0.5f, 2.3f, 0), put(stone, 1.2f, -0.6f, 0), put(chest, -1.0f, -0.8f, 77);
    });
    server.movePlayer(me, spot, uint16_t{0});
    c.look(1.2);
    const PlayerState pushing = c.client.predicted();
    check(pushing.carrying == kind + 1 && !cart().boat && std::abs(glm::length(glm::vec2(cart().position.x - pushing.position.x, cart().position.z - pushing.position.z)) - itemTypes()[kind].wagon->ahead()) < 0.05f, "it goes where they go");
    check(first(Kind::LoadUp), "what lies about can be loaded");
    c.look(0.1, use), c.look(0.6);
    check(cart().load.size() == 5 && lying(timber) == 0 && lying(chest) == 0, "all of it, at once");
    const ItemState* seen = c.client.item(cart().id);
    check(seen && seen->load.size() == 5, "the client knows what is in it");
    check(first(Kind::PutDown), "and there is nothing left to load");
    PlayerControls on;
    on.move.y = 1.0f;
    c.look(1.5, on);
    c.look(0.4);
    const glm::vec3 there = cart().position;
    const float walked = glm::length(c.client.predicted().position - pushing.position);
    float ground = 0.0f;
    server.modifyAdventure([&](Adventure&, const std::vector<BoatState>&, SimulationWorld& sim) { ground = sim.world->height({there.x, there.z}); });
    std::printf("  pushed %.1f m in 1.5 s, the wheels %.2f m off the ground\n", d(walked), d(there.y - ground));
    check(walked > 2.0f && std::abs(there.y - ground) < 0.1f, "it rolls over the ground");

    // --- Round its wheels
    const auto wheels = [&] { const PlayerState& p = c.client.predicted(); return p.position + itemTypes()[kind].wagon->pivot() * glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw)); };
    const glm::vec3 pivot = wheels(), stood = c.client.predicted().position;
    const float faced = c.client.predicted().yaw;
    PlayerControls turning;
    for (int i = 0; i < 15; ++i) turning.look = {0.1f, 0.0f}, c.look(0.06, turning);
    c.look(0.5);
    const glm::vec2 drift{wheels().x - pivot.x, wheels().z - pivot.z};
    const PlayerState round = c.client.predicted();
    std::printf("  turned by %.2f: the wheels moved %.2f m, who pushes it %.2f m\n", d(std::remainder(round.yaw - faced, glm::two_pi<float>())), d(glm::length(drift)), d(glm::length(round.position - stood)));
    check(std::abs(std::remainder(round.yaw - faced, glm::two_pi<float>()) - 1.5f) < 0.05f, "it comes round as far as they look");
    check(glm::length(drift) < 0.15f && glm::length(round.position - stood) > 1.2f, "the wheels stay where they are, and they walk round them");
    turning.look = {3.0f, 0.0f}, c.look(0.1, turning);
    check(std::abs(std::remainder(c.client.predicted().yaw - round.yaw, glm::two_pi<float>())) < 0.4f, "it does not spin round at once");
    for (int i = 0; i < 60; ++i) { // and back to how it stood
        turning.look = {std::clamp(std::remainder(faced - c.client.predicted().yaw, glm::two_pi<float>()), -0.1f, 0.1f), 0.0f}, c.look(0.06, turning);
    }
    c.look(0.5);

    // --- In and out by hand
    c.look(0.1, act), c.look(1.0);
    check(!c.client.predicted().carrying && !cart().holder && cart().load.size() == 5 && cart().velocity == glm::vec3(0.0f), "let go of, it stands");
    check(first(Kind::PickUp) && offered(Kind::TakeFrom), "one can take the handle, or something out of it");
    const uint8_t last = cart().load.back().type;
    order.order = orderFor(Order::TakeFromWagon, 0), order.extra = cart().id;
    c.look(0.8, order);
    check(c.client.predicted().carrying == last + 1 && cart().load.size() == 4, "the last thing comes out first");
    check(first(Kind::Load), "and can go in again");
    c.look(0.1, use), c.look(0.6);
    check(!c.client.predicted().carrying && cart().load.size() == 5 && std::ranges::any_of(cart().load, [&](const Loaded& l) { return l.type == chest && l.worth == 77; }), "with all that it is worth");
    const WorldSave save = server.save();
    WorldSave loaded;
    const auto kept = [&] { return std::ranges::find(loaded.adventure.state.items, kind, &ItemState::type); };
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && kept() != loaded.adventure.state.items.end() && kept()->load.size() == 5, "the load is saved");
    check(decodeWorldSave(encodeWorldSave(save, 13), loaded) == LoadResult::Loaded && std::ranges::contains(loaded.adventure.state.store, kind, &Stored::type), "who sailed before there were any gets one");

    // --- Home with it
    c.look(0.1, use), c.look(0.6);
    server.movePlayer(me, yard + glm::vec3(0.0f, 0.3f, 0.0f), uint16_t{0});
    c.look(0.8);
    check(first(Kind::Yard), "it can be unloaded at the yard");
    const Homestead before = server.homesteads().front();
    c.look(0.1, use), c.look(0.8);
    const Homestead after = server.homesteads().front();
    check(after.stocked(timber) == before.stocked(timber) + 3 && after.stocked(stone) == before.stocked(stone) + 1, "timber and stone are in the yard");
    check(c.client.predicted().carrying == kind + 1 && cart().load.size() == 1, "the wagon stays in hand, and the chest in it");
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        for (int i = 0; i < 14; ++i) { const float r = 0.13f * static_cast<float>(i) - 0.9f; a.spawn(timber, {yard.x + r, sim.world->height({yard.x, yard.z}) + 0.4f, yard.z + r}); }
    });
    c.look(0.5);
    check(first(Kind::LoadUp), "with nothing in it for the yard, what lies there can be loaded");
    server.movePlayer(me, spot, uint16_t{0});
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) {
        for (int i = 0; i < 14; ++i) a.spawn(timber, spot + glm::vec3(0.1f * static_cast<float>(i) - 0.7f, 0.2f, 0.12f * static_cast<float>(i) - 0.8f));
    });
    c.look(0.8);
    c.look(0.1, use), c.look(0.8);
    check(cart().load.size() == itemTypes()[kind].wagon->holds, "no more than it holds");
    server.movePlayer(me, glm::vec3(server.boatsAt(server.time()).front().spec().spawns.front()), server.boatsAt(server.time()).front().id);
    c.look(0.8);
    const int had = stored(timber);
    order.order = orderFor(Order::PutAway, kind), order.extra = 0;
    c.look(0.8, order);
    check(stored(timber) == had + 11 && cart().load.size() == 1 && c.client.predicted().carrying == kind + 1, "aboard it is unloaded into the hold");

    // --- What a merchant gives for it, and that nothing makes it disappear
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld& sim) {
        const auto villages = villagesAround(*sim.world, {0.0f, 0.0f});
        if (villages.empty()) return check(false, "there is a village");
        const int one = quote(*sim.world, villages[0], timber, sim.sea->time(), {}).sell;
        const int four = loadOffer({.type = kind, .load = {{timber, 0}, {timber, 0}, {timber, 0}, {chest, 77}, {timber, 0}}}, sim, villages[0], {}, {});
        check(four > 2 * one && four <= 4 * one, "a load is worth about what is in it");
        check(quote(*sim.world, villages[0], kind, sim.sea->time(), {}).buy == itemTypes()[kind].wagon->price, "every merchant has a wagon");
        for (int i = 0; i < 90; ++i) a.spawn(stone, spot);
        check(std::ranges::contains(a.state().items, kind, &ItemState::type), "a wagon does not make room for other things");
    });
}

// The main building: wagons are ordered there, and it is made larger or given another style
void mainBuilding() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    const uint8_t me = c.client.id(), chair = itemType(kPieces[static_cast<size_t>(buildables()[buildableIndex("piece:armchair")].piece)].id);
    std::optional<std::pair<Island, Landing>> found;
    const auto land = [&] { return server.homesteads().front(); };
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (!found) return;
        lands.settle(found->first, found->second.office, found->second.yaw);
        for (const char* what : {"timber", "stone", "iron"}) lands.stock(found->first.cellX, found->first.cellZ, what, 200);
    });
    if (!found) return check(false, "there is an island");
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(5000); });
    const auto at = [&](std::string_view house) { return static_cast<uint8_t>(std::ranges::find(offices(), house, &Office::house) - offices().begin()); };
    for (const Office& o : offices()) check(o.kind != kNoBuildable && buildables()[o.kind].fixed, "every one of them is a house, and stays");
    for (const Office& a : offices())
        for (const Office& b : offices())
            if (a.size == b.size) check(buildables()[a.kind].house->half == buildables()[b.kind].house->half && buildables()[a.kind].house->floor == buildables()[b.kind].house->floor && buildables()[a.kind].house->storey == buildables()[b.kind].house->storey, "all of one size are alike inside");
    server.movePlayer(me, beforeTable(land().pieces[0]) + glm::vec3(0.0f, 0.1f, 0.0f), uint16_t{0});
    c.look(0.8);
    PlayerControls order, look;
    const glm::vec3 to = planTable(land().pieces[0]) + glm::vec3(0.0f, 0.85f, 0.0f) - beforeTable(land().pieces[0]);
    look.look = {std::remainder(std::atan2(to.x, to.z) - c.client.predicted().yaw, glm::two_pi<float>()), -0.5f - c.client.predicted().pitch};
    c.look(0.02, look), c.look(0.8);
    const std::vector<Option> options = c.client.options().list;
    const auto offered = [&](Interaction::Kind k) { return std::ranges::any_of(options, [&](const Option& o) { return o.what && o.what->kind == k; }); };
    check(offered(Interaction::Kind::Plans) && offered(Interaction::Kind::Office), "the plans and the book lie on the table");

    // --- Wagons
    uint32_t gold = server.adventure().gold;
    int bought = 0;
    for (const auto& [id, type] : wagonTypes()) {
        order.order = orderFor(Order::BuyWagon, itemType(id));
        c.look(0.6, order);
        const AdventureState a = server.adventure();
        const auto it = std::ranges::find_if(a.items, [&](const ItemState& i) { return i.type == itemType(id) && !i.boat; });
        check(it != a.items.end() && a.gold == gold - type.price, std::format("one can order {}", itemTypes()[itemType(id)].name));
        gold = a.gold, bought += it != a.items.end();
        for (const ItemState& other : a.items)
            if (it != a.items.end() && other.id != it->id && !other.boat && other.spec().wagon) check(glm::length(glm::vec2(other.position.x - it->position.x, other.position.z - it->position.z)) > 1.3f, "they do not stand in each other");
    }
    check(bought == static_cast<int>(wagonTypes().size()) && std::ranges::all_of(wagonTypes(), [](const auto& w) { return w.second.holds <= kMostLoad; }), "all of them");

    // --- Another style: what is in it stays
    const auto inside = [&](glm::vec3 p) { const Built o = land().pieces[0]; const float cy = std::cos(o.yaw), sy = std::sin(o.yaw); return o.position + glm::vec3(cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z); };
    const uint16_t armchair = buildableIndex("piece:armchair");
    order.order = orderFor(Order::Build, 0), order.extra = armchair;
    const glm::vec3 corner = inside({-2.0f, 0.42f, -1.3f});
    order.mark = {corner.x, corner.z}, order.height = corner.y, order.angle = 0.0f;
    c.look(0.6, order);
    const auto chairs = [&] { return std::ranges::count(land().pieces, armchair, &Built::kind); };
    check(chairs() == 1, "a chair stands in it");
    order = {};
    order.order = orderFor(Order::RebuildOffice, at("stone office"));
    const Homestead before = land();
    c.look(0.6, order);
    check(land().pieces[0].kind == offices()[at("stone office")].kind && land().pieces[0].position == before.pieces[0].position && chairs() == 1, "in stone, with the chair where it was");
    check(land().stocked(itemType("stone")) < before.stocked(itemType("stone")), "it takes stone");

    // --- Larger
    for (const char* house : {"timber lodge", "grand villa", "tiled hall", "paper office", "land office"}) {
        const Homestead was = land();
        order.order = orderFor(Order::RebuildOffice, at(house));
        c.look(1.2, order);
        const Homestead now = land();
        check(now.pieces[0].kind == offices()[at(house)].kind && now.pieces[0].id == was.pieces[0].id, std::format("now it is a {}", house));
        const HouseType &h = *now.pieces[0].spec().house, &o = *was.pieces[0].spec().house;
        const PlayerState p = c.client.predicted();
        if (h.half != o.half) check(glm::length(glm::vec2(p.position.x - beforeTable(now.pieces[0]).x, p.position.z - beforeTable(now.pieces[0]).z)) < 0.3f && std::abs(p.position.y - now.pieces[0].position.y - h.floor) < 0.1f, "who was in it stands before the table");
    }
    check(chairs() == 0 && land().stocked(chair) == before.stocked(chair) + 1, "when the walls move, furniture goes to the yard");
    check(glm::length(land().pieces[0].position - before.pieces[0].position) < 0.02f, "and back again it stands where it stood");
    // What stands in the way stays, and the building too
    uint16_t hut = 0;
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (float back = 6.5f; back < 9.0f && !hut; back += 0.5f) hut = lands.put(found->first.cellX, found->first.cellZ, "house:settler's cabin", found->second.office - found->second.sea * back, found->second.yaw);
    });
    if (hut) {
        order.order = orderFor(Order::RebuildOffice, at("stone manor"));
        c.look(0.6, order);
        check(land().pieces[0].kind == offices()[0].kind && land().find(hut), "not through a house behind it");
    }
    const WorldSave save = server.save();
    WorldSave loaded;
    check(decodeWorldSave(encodeWorldSave(save), loaded) == LoadResult::Loaded && loaded.land.lands.front().pieces.front().kind == offices()[0].kind, "it is saved");
}

// How many ships there is room for beside a pier, and how large they may be
void berthSizes() {
    for (size_t i = 0; i < boatTypes().size(); ++i) {
        const auto size = berthFor(static_cast<uint16_t>(i));
        check(boatTypes()[i].tender || (size && 2.0f * boatModel(static_cast<uint16_t>(i)).halfLength <= berthClass(*size).longest), boatTypes()[i].id + " has a size of berth");
    }
    check(berthFor(shipType("sloop")) == BerthSize::Small && berthFor(shipType("galleon")) == BerthSize::Medium && berthFor(shipType("royal-clipper")) == BerthSize::Large && berthFor(shipType("great-britain")) == BerthSize::Large, "sloops, galleons and the very long ones");
    const auto piers = [](std::initializer_list<float> at, int count) {
        Homestead h;
        for (const float x : at)
            for (int i = 0; i < count; ++i) h.pieces.push_back({.id = static_cast<uint16_t>(h.pieces.size() + 1), .kind = buildableIndex("pier"), .position = {x, kPierDeck, 4.0f * (static_cast<float>(i) + 0.5f)}});
        return h;
    };
    const auto shelf = [](float deep) { return [deep](glm::vec2 p) { return p.y < 0.0f ? 1.0f : deep; }; }; // the shore is at z = 0
    const auto sizes = [&](const Homestead& h, const Depths& sea) { return countSizes(moorages(berthsAt(h, pierRuns(h, sea), sea))); };
    using Count = std::array<int, 3>;
    check(sizes(piers({0.0f}, 3), shelf(-8.0f)) == Count{0, 0, 0}, "three sections are too short for anything");
    check(sizes(piers({0.0f}, 4), shelf(-2.5f)) == Count{2, 0, 0}, "four: a sloop on either side, in two metres of water");
    check(sizes(piers({0.0f}, 4), shelf(-1.5f)) == Count{0, 0, 0}, "but not in less");
    check(sizes(piers({0.0f}, 8), shelf(-2.5f)) == Count{2, 0, 0}, "nothing large where it is shallow");
    const Depths bay = [](glm::vec2 p) { return p.y < 0.0f ? 1.0f : p.y < 60.0f ? -6.0f : -2.5f; };
    check(sizes(piers({0.0f}, 10), bay) == Count{0, 2, 0}, "galleons in a basin, which has no room for a longer ship");
    check(sizes(piers({0.0f}, 8), shelf(-8.0f)) == Count{0, 2, 0} && sizes(piers({0.0f}, 10), shelf(-8.0f)) == Count{0, 0, 2}, "and the longest at a long pier where it is deep all the way out");
    const Count twin = sizes(piers({0.0f, 28.0f}, 10), shelf(-8.0f)), far = sizes(piers({0.0f, 60.0f}, 10), shelf(-8.0f));
    std::printf("  two piers 28 m apart: %d medium, %d large; 60 m apart: %d large\n", twin[1], twin[2], far[2]);
    check(twin == Count{0, 2, 2} && far == Count{0, 0, 4}, "between two piers the longest ships are in each other's way");
    const Homestead h = piers({0.0f}, 4);
    const std::vector<Berth> small = berthsAt(h, pierRuns(h, shelf(-2.5f)), shelf(-2.5f));
    check(!small.empty() && fits(shipType("sloop"), small.front()) && !fits(shipType("galleon"), small.front()), "a galleon is not sent to the berth of a sloop");
    for (const Moorage& m : moorages(berthsAt(h, pierRuns(h, shelf(-2.5f)), shelf(-2.5f)))) check(std::abs(std::abs(m.middle.x) - (kPierHalf + 0.3f + boatModel(shipType("sloop")).halfBeam)) < 0.01f && std::abs(m.middle.y - 8.0f) < 0.01f, "she is drawn where she would lie");
}

// Harbours put down in one go, on islands of all kinds, and changed afterwards
void harbourPlansFit() {
    int tried = 0;
    for (const uint32_t seed : {1337u, 4242u, 9u}) {
        for (const HarbourPlan& plan : harbourPlans()) {
            SessionConfig c;
            c.world.seed = seed;
            JobSystem jobs{3};
            SimulationWorld sim(c, jobs);
            Adventure purse(seed);
            Homesteads lands(purse);
            lands.attach(sim);
            const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
            if (!found || !lands.settle(found->first, found->second.office, found->second.yaw)) return check(false, "there is an island to settle on");
            const auto& [island, landing] = *found;
            const Homestead before = lands.lands().front();
            const glm::vec2 near = landing.root - landing.sea * 3.0f;
            const Site site{{near.x, 0.0f, near.y}, seaward(*sim.world, near)};
            const PlannedHarbour first = plannedHarbour(before, *sim.world, island, plan, site), again = plannedHarbour(before, *sim.world, island, plan, first.site);
            check(first.obstacle == Obstacle::None, std::format("{} fits on seed {}: {}", plan.name, seed, obstacleText(first.obstacle)));
            check(again.site.position == first.site.position && again.parts.size() == first.parts.size(), "and stays where it was shown");
            if (!lands.put(island.cellX, island.cellZ, "plan:" + plan.id, {first.site.position.x, first.site.position.z}, first.site.yaw)) {
                check(false, "it can be built");
                continue;
            }
            ++tried;
            const Homestead h = lands.lands().front();
            const auto layout = sim.colliders->layout(island);
            const auto survey = surveyHarbour(*sim.world, island, *layout);
            std::printf("  seed %u, %-17s %2zu of %2zu pieces, %zu places for ships%s\n", seed, plan.name.c_str(), first.parts.size(), plan.parts.size(), layout->berths.size(), survey ? ", ships find the way" : "");
            check(h.pieces.size() == before.pieces.size() + first.parts.size(), "all of it is there, piece by piece");
            const std::vector<Moorage> places = moorages(layout->berths);
            const auto sizes = countSizes(places);
            std::printf("    at once: %d small, %d medium, %d large\n", sizes[0], sizes[1], sizes[2]);
            check(static_cast<int>(places.size()) >= plan.berths, std::format("the {} has room for {} ships at the same time", plan.name, plan.berths));
            check(plan.id != "grand" || sizes[2] >= 2, "and the grand harbour for two of the longest");
            check(plan.id == "jetty" ? sizes[0] >= 2 : sizes[1] + sizes[2] >= plan.berths && survey.has_value(), "sloops at the jetty, larger ones elsewhere, which can come in");
            { // What is shown before it is built is what there will be
                Homestead with = before;
                for (const Built& p : first.parts) with.pieces.push_back(p);
                const Depths dug = [&](glm::vec2 p) { return dugOut(plan, first.site, p, sim.world->asMade().height(p)); };
                check(moorages(berthsAt(with, pierRuns(with, dug), dug)).size() == places.size(), "as many as the plan showed");
            }
            check(10 * first.parts.size() >= 9 * plan.parts.size(), "little is left out");
            for (const PlanPart& part : plan.parts)
                if (part.at.y > 8.0f) check(std::ranges::any_of(first.parts, [&](const Built& p) {
                    const glm::vec2 w = glm::vec2(p.position.x - first.site.position.x, p.position.z - first.site.position.z);
                    const float cy = std::cos(first.site.yaw), sy = std::sin(first.site.yaw);
                    return p.spec().id == part.what && glm::length(glm::vec2(cy * w.x - sy * w.y, sy * w.x + cy * w.y) - part.at) < 0.05f;
                }), std::format("nothing is left out on the piers: {} at {:.1f}, {:.1f}", part.what, d(part.at.x), d(part.at.y)));
            std::set<uint16_t> ids;
            for (const Built& p : h.pieces) ids.insert(p.id), check(!p.spec().plan, "no plan stands there itself");
            check(ids.size() == h.pieces.size(), "each has a name of its own");
        }
    }
    std::printf("  %d harbours built\n", tried);

    // --- Over the network, paid for, and then changed
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    std::optional<std::pair<Island, Landing>> found;
    server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
        found = nearestLanding(*sim.world, {0.0f, 0.0f});
        if (found) lands.settle(found->first, found->second.office, found->second.yaw);
    });
    if (!found) return check(false, "there is an island");
    server.movePlayer(c.client.id(), beforeTable(server.homesteads().front().pieces[0]) + glm::vec3(0.0f, 0.1f, 0.0f), uint16_t{0});
    c.look(0.8);
    const auto pieces = [&] { return server.homesteads().front().pieces.size(); };
    const auto timber = [&] { return server.homesteads().front().stocked(itemType("timber")); };
    const size_t none = pieces();
    PlayerControls order;
    order.order = orderFor(Order::Build, 0), order.extra = buildableIndex("plan:pier");
    order.mark = found->second.root, order.angle = found->second.yaw;
    c.look(0.6, order);
    check(pieces() == none, "not without the material");
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) {
        for (const char* what : {"timber", "stone", "iron"}) lands.stock(found->first.cellX, found->first.cellZ, what, 80);
    });
    const int had = timber();
    c.look(1.5, order);
    check(pieces() > none + 11 && timber() <= had - 11, "with it, there it stands");
    const Homestead* mine = c.client.homestead();
    check(mine && mine->pieces.size() == pieces(), "and everybody sees it");
    const Homestead h = server.homesteads().front();
    const auto crane = std::ranges::find(h.pieces, buildableIndex("crane"), &Built::kind);
    if (crane == h.pieces.end()) return check(false, "it has a crane");
    const int left = timber();
    const size_t all = pieces();
    order = {};
    order.order = orderFor(Order::TakeDown, 0), order.extra = crane->id;
    c.look(0.8, order);
    check(pieces() == all - 1 && timber() == left + 3, "any part of it can be taken down again");
}

// The ships of the islanders at a port of one's own
void homesteadTrade() {
    SessionConfig c;
    JobSystem jobs{3};
    SimulationWorld sim(c, jobs);
    Adventure purse(5);
    purse.earn(3000);
    Homesteads lands(purse);
    lands.attach(sim);
    const auto found = nearestLanding(*sim.world, {0.0f, 0.0f});
    if (!found) return check(false, "there is an island to settle on");
    const auto& [island, landing] = *found;
    showHomestead(lands, *sim.world, island, landing, false);
    const uint8_t timber = itemType("timber"), stone = itemType("stone"), iron = itemType("iron");
    lands.stock(island.cellX, island.cellZ, "timber", 60);
    lands.rule(island.cellX, island.cellZ, "timber", StockRule::Sell, 20);
    lands.rule(island.cellX, island.cellZ, "iron", StockRule::Buy, 9);
    const uint32_t gold = purse.state().gold;
    const std::vector<glm::vec2> people{landing.root};
    TradeFleet fleet(jobs);
    fleet.clear(3);
    constexpr float kStep = 0.05f;
    std::map<uint16_t, TradeTask> before;
    int calls = 0, aground = 0, soldFirst = -1, boughtFirst = -1;
    bool overdrawn = false;
    for (int i = 0; i < static_cast<int>(3600.0f / kStep); ++i) {
        if (i < 400) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        sim.sea->setTime(static_cast<double>(kStep) * i);
        fleet.step(6, {sim, {}, people, {}, &lands}, kStep);
        if (i % 4 == 0) lands.step({}, 4.0f * kStep);
        const Homestead& h = lands.lands().front();
        if (soldFirst < 0 && h.earned) soldFirst = static_cast<int>(kStep * static_cast<float>(i));
        if (boughtFirst < 0 && h.spent) boughtFirst = static_cast<int>(kStep * static_cast<float>(i));
        overdrawn = overdrawn || h.stocked(iron) > 9 || h.stocked(timber) < 20;
        const auto reports = fleet.reports();
        for (size_t k = 0; k < fleet.ships().size(); ++k) {
            const BoatState& b = fleet.ships()[k];
            const bool here = reports[k].port == std::pair(island.cellX, island.cellZ);
            if (const auto was = before.find(b.id); here && b.trading.task == TradeTask::Unloading && was != before.end() && was->second != TradeTask::Unloading) ++calls;
            before[b.id] = b.trading.task;
            if (i % 20 == 0 && here)
                for (const glm::vec3& p : boatModel(b.type).keelPoints)
                    if (const glm::vec3 w = b.toWorld(p); sim.world->height(glm::vec2(w.x, w.z)) > w.y) {
                        if (aground++ < 4) std::printf("    %.0f s: ship %d aground, task %d\n", d(kStep * static_cast<float>(i)), b.id, static_cast<int>(b.trading.task));
                        break;
                    }
        }
    }
    const Homestead& h = lands.lands().front();
    std::printf("  in an hour: %d calls, timber down to %d (first sold after %d s), iron up to %d (%d s); %u gold earned, %u spent, purse %u -> %u\n", calls, h.stocked(timber), soldFirst, h.stocked(iron), boughtFirst, h.earned, h.spent, gold, purse.state().gold);
    check(calls >= 2, "ships call at the island");
    check(h.stocked(timber) < 60 && h.stocked(iron) > 0, "they fetch what is for sale, and bring what is wanted");
    check(!overdrawn, "and keep to the rules of the yard");
    check(purse.state().gold == gold + h.earned - h.spent, "every coin is accounted for");
    check(h.stocked(stone) == 3, "nobody touches the rest");
    check(aground == 0, "none runs aground");
}

// What goes into a bag, and what somebody can take out of it
void pack() {
    const Pack first = firstPack();
    check(!first.anything && first.at(0) && first.at(0)->gear == Tool::Shovel && first.has(Tool::Bucket) && first.has(Tool::Hammer) && !first.has(Tool::Axe) && !first.has(Tool::Lantern), "somebody new has the few things that a ship needs");
    for (size_t g = 1; g < static_cast<size_t>(Tool::Count); ++g) {
        const auto of = std::ranges::count(itemTypes(), static_cast<Tool>(g), &ItemType::gear);
        const auto kinds = static_cast<Tool>(g) == Tool::Weapon ? weapons().size() : static_cast<Tool>(g) == Tool::Rod ? kRodCount : static_cast<Tool>(g) == Tool::Lantern ? lanterns().size() : static_cast<Tool>(g) == Tool::Instrument ? instruments().size() : size_t{1};
        check(static_cast<size_t>(of) == kinds, "every tool is a thing that can be picked up");
    }
    for (size_t i = 0; i < itemTypes().size(); ++i)
        if (const ItemType& t = itemTypes()[i]; t.packed()) {
            check(gearItem(t.gear, t.kind) == i && t.kept() && t.lasting() && !t.goods() && !t.about.empty() && gearReturn(static_cast<uint8_t>(i)) <= t.cost / 2, "and is described: " + t.name);
            check(t.cost > 0 || t.gear == Tool::Rod || t.gear == Tool::Weapon, "it has a price: " + t.name);
        }
    check(lanterns().size() >= 5, "there are lanterns to choose from");
    for (const LanternType& l : lanterns()) check(l.radius >= 6.0f && l.intensity > 1.0f && !buildPropMesh(l.mesh, 0).vertices.empty(), "each gives light: " + std::string(l.id));

    Pack p = firstPack();
    const uint8_t candle = gearItem(Tool::Lantern, 0), paper = gearItem(Tool::Lantern, 2);
    check(p.add(paper) && p.find(paper) == size_t{4} && p.find(Tool::Lantern) == size_t{4} && !p.find(Tool::Lantern, 0), "the first free place");
    while (!p.full()) check(p.add(candle), "there is room");
    check(!p.add(candle) && std::ranges::count(p.slots, static_cast<uint8_t>(candle + 1)) == static_cast<long>(kPackSlots - 5), "until there is none");

    Tank t(SessionConfig{});
    std::vector<BoatState> boats{makeBoat(shipType("sloop"), 1, {4000.0f, 0.0f, 4000.0f}, 0.0f)};
    PlayerState s;
    s.pack = firstPack();
    placeOnBoat(s, boats.front(), 0);
    check(s.pack == firstPack(), "coming aboard leaves the bag as it is");
    const auto wants = [&](Tool tool, uint8_t which) {
        PlayerInput in;
        in.tool = static_cast<uint8_t>(tool), in.weapon = which, in.frame = s.boat;
        stepPlayer(s, in, {boats, *t.sim.sea, *t.sim.world, *t.sim.colliders}, kPlayerStep);
        return s.tool;
    };
    check(wants(Tool::Shovel, 0) == Tool::Shovel && wants(Tool::Axe, 0) == Tool::Hands && wants(Tool::Lantern, 1) == Tool::Hands && wants(Tool::Rod, 0) == Tool::Hands, "only what they have");
    s.pack.add(paper), s.pack.add(gearItem(Tool::Rod, 2)), s.pack.add(gearItem(Tool::Instrument, 1));
    check(wants(Tool::Lantern, 2) == Tool::Lantern && s.held == 2 && wants(Tool::Lantern, 1) == Tool::Lantern && s.held == 2, "a lantern: if not that one, then the one that they have");
    check(wants(Tool::Rod, 0) == Tool::Rod && s.rod == 3, "the rod is the one in the bag");
    check(wants(Tool::Instrument, 1) == Tool::Instrument && instrumentOf(s) == 1, "a fiddle to play");
    s.carrying = 1;
    check(wants(Tool::Lantern, 2) == Tool::Hands, "nothing is held out with both arms full");
}

// Dropped by one and picked up by another, bought, sold, and still there after a restart
void sharedPack() {
    Company c(shipType("sloop"), true, 9.5, false, true);
    GameServer& server = *c.server;
    const uint8_t me = c.client.id();
    GameClient friendly(c.jobs);
    friendly.connect({0x7f000001, server.port()}, "Mate", {});
    PlayerControls own;
    const auto run = [&](double seconds, PlayerControls mine = {}, PlayerControls theirs = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            c.client.update(0.01f, mine), friendly.update(0.01f, theirs);
            for (PlayerControls* k : {&mine, &theirs}) k->order = 0, k->look = {}, k->use = false;
        }
    };
    const auto order = [](Order what, size_t slot, int extra) { PlayerControls k; k.order = orderFor(what, static_cast<uint8_t>(slot)), k.extra = static_cast<uint16_t>(extra); return k; };
    const auto gold = [&](uint32_t g) { server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(g); }); };
    const auto pack = [&]() -> const Pack& { return c.client.predicted().pack; };
    run(2.0);
    check(friendly.playing() && pack() == firstPack() && friendly.predicted().pack == firstPack(), "both begin with the same few things");

    // --- On an island
    const auto around = [&](const Interaction& i) { return i.kind == Interaction::Kind::PickUp; };
    glm::vec3 stand{0.0f};
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
        const Island home = *sim.world->islandInCell(0, 0);
        const auto town = sim.colliders->layout(home);
        const auto master = std::ranges::find(town->people, TownRole::HarbourMaster, &Townsperson::role);
        stand = master->position + 2.0f * glm::vec3(std::sin(master->yaw), 0.05f, std::cos(master->yaw)); // at the counter
    });
    server.movePlayer(me, stand, uint16_t{0});
    run(1.0);
    const uint8_t storm = gearItem(Tool::Lantern, 5), axe = gearItem(Tool::Axe);
    const uint32_t before = server.adventure().gold;
    gold(300);
    run(0.3, order(Order::BuyGear, storm, 0));
    check(pack().find(storm) == size_t{4} && server.adventure().gold == before + 300 - itemTypes()[storm].cost, "the harbour master sells lanterns");
    run(0.3, order(Order::BuyGear, storm, 0));
    check(std::ranges::count(pack().slots, static_cast<uint8_t>(storm + 1)) == 1 && server.adventure().events.back().kind == EventKind::CannotAfford, "for gold");
    run(0.3, order(Order::BuyGear, itemType("armchair"), 0));
    check(server.adventure().gold == before + 300 - itemTypes()[storm].cost, "and no furniture");
    own.tool = Tool::Lantern, own.weapon = 5;
    run(0.5, own, {});
    const auto seen = std::ranges::find(friendly.others(), me, &PlayerSnapshot::id);
    check(seen != friendly.others().end() && seen->state.tool == Tool::Lantern && seen->state.held == 5, "the other sees which lantern is held out");
    check(seen != friendly.others().end() && seen->state.pack == Pack{}, "but not what else is in the bag");

    run(0.3, order(Order::PackMove, 4, 9));
    check(pack().at(9) && pack().at(9)->lantern && !pack().at(4), "it can be put elsewhere on the belt");
    run(0.3, order(Order::PackDrop, 9, axe));
    check(pack().at(9) != nullptr, "what is not there any more cannot be dropped");
    run(0.3, order(Order::PackDrop, 200, 0));
    run(0.3, order(Order::PackMove, 9, 5000));
    check(pack().at(9) != nullptr, "nonsense changes nothing");
    run(1.2, order(Order::PackDrop, 9, storm));
    const auto lies = [&] { return std::ranges::count(server.adventure().items, storm, &ItemState::type); };
    check(!pack().at(9) && lies() == 1, "dropped, it lies on the ground");

    const std::vector<ItemState>& about = c.client.adventure().items;
    const auto dropped = std::ranges::find(about, storm, &ItemState::type);
    const glm::vec3 there = dropped != about.end() ? dropped->position : stand;
    server.movePlayer(friendly.id(), there + glm::vec3(0.0f, 0.15f, -0.9f), uint16_t{0});
    run(0.8);
    PlayerControls look;
    look.look = {std::remainder(-friendly.lookYaw(), glm::two_pi<float>()), -1.0f - friendly.lookPitch()};
    run(0.4, {}, look);
    const auto options = friendly.options();
    const auto thing = std::ranges::find_if(options.list, [&](const Option& o) { return o.what && around(*o.what) && friendly.item(o.what->target) && friendly.item(o.what->target)->type == storm; });
    if (thing == options.list.end()) return check(false, "the other can reach it");
    friendly.choose(static_cast<int>(thing - options.list.begin()) - static_cast<int>(options.chosen));
    PlayerControls use;
    use.use = true;
    run(0.5, {}, use);
    check(friendly.predicted().pack.has(Tool::Lantern, 5) && lies() == 0 && friendly.predicted().carrying == 0, "and the other has it in their bag");

    // --- Full, and sold
    server.givePack(friendly.id(), [&](Pack& p) { while (p.add(axe)) {} });
    gold(500);
    server.movePlayer(friendly.id(), stand + glm::vec3(1.3f, 0.1f, 0.0f), uint16_t{0});
    run(0.8);
    const uint32_t rich = server.adventure().gold;
    run(0.3, {}, order(Order::BuyGear, axe, 0));
    check(server.adventure().gold == rich && server.adventure().events.back().kind == EventKind::PackFull, "nothing more goes into a full bag, and it costs nothing");
    const size_t place = *friendly.predicted().pack.find(storm);
    run(0.3, {}, order(Order::SellGear, place, storm));
    check(server.adventure().gold == rich + gearReturn(storm) && !friendly.predicted().pack.has(Tool::Lantern), "the harbour master takes it back for half");
    run(0.3, {}, order(Order::SellGear, place, storm));
    check(server.adventure().gold == rich + gearReturn(storm), "once");
    server.movePlayer(friendly.id(), stand + glm::vec3(60.0f, 30.0f, 0.0f), uint16_t{0});
    run(0.2);
    run(0.3, {}, order(Order::SellGear, 0, *friendly.predicted().pack.find(Tool::Shovel) == 0 ? gearItem(Tool::Shovel) : 0));
    check(server.adventure().gold == rich + gearReturn(storm), "only at the counter");

    // --- Into the ship's store, and out again
    server.movePlayer(me, server.boatsAt(server.time()).front().spec().stations.front().stand, server.boatsAt(server.time()).front().id);
    run(0.8);
    const auto stored = [&](uint8_t type) { const auto s = server.adventure().store; const auto it = std::ranges::find(s, type, &Stored::type); return it == s.end() ? 0 : static_cast<int>(it->count); };
    const uint8_t shovel = gearItem(Tool::Shovel), cutlass = gearItem(Tool::Weapon);
    run(0.3, order(Order::PackStow, 0, shovel));
    check(!pack().has(Tool::Shovel) && stored(shovel) == 1, "stowed with the ship's other things");
    run(0.3, order(Order::TakeOut, shovel, 0));
    check(pack().has(Tool::Shovel) && stored(shovel) == 0 && c.client.predicted().carrying == 0, "and taken out again, into the bag");
    check(stored(cutlass) == 1, "the crew's cutlass is there");
    run(0.3, order(Order::TakeOut, cutlass, 0));
    own.tool = Tool::Weapon, own.weapon = 3;
    run(0.3, own);
    check(pack().has(Tool::Weapon, 0) && c.client.predicted().tool == Tool::Weapon && c.client.predicted().weapon == 0, "whoever takes it has it in hand, and nothing else that they ask for");

    // --- The same things under the same name
    const Pack mine = pack();
    const auto bytes = encodeWorldSave(server.save());
    WorldSave w;
    check(decodeWorldSave(bytes, w) == LoadResult::Loaded && w.packs.size() == 2 && encodeWorldSave(w) == bytes, "both bags are in the file");
    WorldSave old;
    check(decodeWorldSave(encodeWorldSave(w, 23), old) == LoadResult::Loaded && old.packs.empty() && std::ranges::count(old.adventure.state.store, cutlass, &Stored::type) == 1, "in a world of before, weapons come into the ship's store");
    GameClient twin(c.jobs);
    twin.connect({0x7f000001, server.port()}, "Tester", {});
    for (int i = 0; i < 200; ++i) nextStep(), c.client.update(0.01f, {}), friendly.update(0.01f, {}), twin.update(0.01f, {});
    check(twin.playing() && twin.predicted().pack == firstPack(), "a second one of that name does not get a second set of everything");
    GameServer again(c.config);
    again.resume(w);
    if (!again.start(0)) return check(false, "the server starts again");
    GameClient back(c.jobs);
    back.connect({0x7f000001, again.port()}, "Tester", {});
    for (int i = 0; i < 250; ++i) nextStep(), back.update(0.01f, {});
    check(back.playing() && back.predicted().pack == mine, "after a restart they have what they had");
}

// Who sails on whose ship, and what becomes of it when they leave, and after a restart.
void shipmates() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    GameClient& anna = c.client;
    std::vector<std::unique_ptr<GameClient>> others;
    const auto run = [&](double seconds, GameClient* who = nullptr, PlayerControls keys = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            anna.update(0.01f, who == &anna ? keys : PlayerControls{});
            for (const auto& o : others) o->update(0.01f, who == o.get() ? keys : PlayerControls{});
            keys.order = 0, keys.returnAboard = false;
        }
    };
    const auto join = [&](const char* name) -> GameClient& {
        others.push_back(std::make_unique<GameClient>(c.jobs));
        others.back()->connect({0x7f000001, server.port()}, name, {});
        run(1.5);
        return *others.back();
    };
    const auto order = [](Order what, int which, int extra) { PlayerControls k; k.order = orderFor(what, static_cast<uint8_t>(which)), k.extra = static_cast<uint16_t>(extra); return k; };
    const auto as = [](const GameClient& of, const GameClient& seen) { const auto it = std::ranges::find(of.others(), seen.id(), &PlayerSnapshot::id); return it != of.others().end() ? &*it : nullptr; };
    const auto ships = [&] { return std::ranges::count_if(server.boatsAt(server.time()), [](const BoatState& b) { return !b.spec().tender && !isTrader(b.id); }); };
    run(0.5);
    check(!anna.asked() && anna.ownerOf(1) == "Tester" && anna.predicted().ship == 1, "whoever comes first has the first ship, and is not asked");

    GameClient& bo = join("Bo");
    check(bo.asked() && bo.ownerOf(1) == "Tester" && bo.nameOf(anna.id()) == "Tester", "the next one is asked, and sees whose ship is there");
    run(0.8, &bo, order(Order::SailWith, 0, 999));
    check(bo.asked(), "there is no such ship");
    run(0.8, &bo, order(Order::SailWith, 0, 1));
    check(!bo.asked() && bo.predicted().ship == 1 && bo.predicted().boat == 1, "they join the first one's crew");
    check(as(anna, bo) && anna.shipmate(*as(anna, bo)) && as(bo, anna) && bo.shipmate(*as(bo, anna)), "and both know that they are shipmates");

    GameClient& cy = join("Cy");
    const uint16_t type = shipType("barge");
    run(2.5, &cy, order(Order::SailOwn, type, 0));
    const uint16_t hers = cy.predicted().ship;
    const BoatState* own = findBoat(cy.boats(), hers);
    check(!cy.asked() && hers > 1 && cy.predicted().boat == hers && own && own->type == type && cy.ownerOf(hers) == "Cy" && anna.ownerOf(hers) == "Cy", "another comes with a ship of their own, which everybody knows to be theirs");
    check(as(anna, cy) && !anna.shipmate(*as(anna, cy)) && ships() == 2, "and is not one of the first crew");
    run(1.0, &cy, order(Order::SailOwn, type, 0));
    check(ships() == 2 && cy.predicted().ship == hers, "she is not built twice");

    // --- Back to one's own ship, not to the first one
    server.movePlayer(cy.id(), server.boatsAt(server.time()).front().position + glm::vec3(30.0f, 0.0f, 30.0f), uint16_t{0});
    run(0.8);
    PlayerControls home;
    home.returnAboard = true;
    run(0.8, &cy, home);
    check(cy.predicted().boat == hers, "the way back leads to one's own ship");
    check(server.join(cy.id(), anna.id()) == GameServer::Moved::Yes, "whoever runs the server takes them to somebody else");
    run(0.8);
    check(cy.predicted().boat == 1 && cy.predicted().ship == hers, "they are still in their own crew");
    check(server.board(cy.id()) == GameServer::Moved::Yes, "and back");
    run(0.8);
    check(cy.predicted().boat == hers, "aboard their own ship");
    run(1.5, &bo, order(Order::SailWith, 0, hers));
    check(bo.predicted().ship == hers && bo.predicted().boat == hers && cy.shipmate(*as(cy, bo)) && !anna.shipmate(*as(anna, bo)), "one can change to another crew");
    check(std::ranges::any_of(server.adventure().events, [&](const AdventureEvent& e) { return e.kind == EventKind::CrewJoined && e.player == bo.id() && e.value == hers; }), "and everybody hears of it");

    // --- Names
    const GameClient& twin = join("Cy");
    check(twin.name() == "Cy 2" && anna.nameOf(twin.id()) == "Cy 2" && twin.ownerOf(hers) != twin.name(), "a second one of that name gets another, and not the ship");
    others.pop_back();
    run(0.3);

    // --- Gone and back, and after a restart
    std::unique_ptr<GameClient> crashed = std::move(others[1]); // Cy is not heard of any more
    others.erase(others.begin() + 1);
    run(3.5);
    GameClient& again = join("Cy");
    check(again.name() == "Cy" && again.predicted().ship == hers && again.predicted().boat == hers && !again.asked(), "cut off for a moment, one goes on where one was");
    others.pop_back(); // and now they leave
    run(0.5);
    const GameClient& returned = join("Cy");
    check(returned.predicted().ship == hers && returned.predicted().boat == hers && returned.asked(), "whoever has left and comes back is asked, but their ship is still theirs");
    const auto bytes = encodeWorldSave(server.save());
    WorldSave w, old;
    check(decodeWorldSave(bytes, w) == LoadResult::Loaded && encodeWorldSave(w) == bytes && w.boats.front().owner == "Tester" && w.crews.size() == 3, "owners and crews are saved");
    GameServer next(c.config);
    next.resume(w);
    if (!next.start(0)) return check(false, "the server starts again");
    GameClient late(c.jobs);
    late.connect({0x7f000001, next.port()}, "Bo", {});
    for (int i = 0; i < 250; ++i) nextStep(), late.update(0.01f, {});
    const auto theirs = late.predicted().ship;
    check(late.playing() && late.asked() && theirs != 1 && late.ownerOf(theirs) == "Cy" && late.predicted().boat == theirs, "the crews are as they were, and they may still think better of it");

    check(decodeWorldSave(encodeWorldSave(w, 24), old) == LoadResult::Loaded && old.boats.front().owner.empty() && old.crews.empty(), "older worlds can be read");
    { // --- With a fleet at anchor, those that are nobody's can be taken
        SessionConfig many = c.config;
        many.fleet = true;
        GameServer fleet(many);
        if (!fleet.start(0)) return check(false, "the server starts");
        GameClient one(c.jobs), two(c.jobs);
        const auto both = [&](double seconds, PlayerControls k = {}) { for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) nextStep(), one.update(0.01f, {}), two.update(0.01f, k), k.order = 0; };
        one.connect({0x7f000001, fleet.port()}, "One", {});
        both(1.0);
        two.connect({0x7f000001, fleet.port()}, "Two", {});
        both(1.5);
        const size_t had = fleet.save().boats.size();
        both(1.5, order(Order::SailOwn, type, 0));
        const uint16_t taken = two.predicted().ship;
        check(taken > 1 && two.ownerOf(taken) == "Two" && two.predicted().boat == taken && fleet.save().boats.size() == had, "one of the fleet becomes theirs, and no other is built");
        GameServer after(many);
        after.resume(fleet.save());
        if (!after.start(0)) return check(false, "the server starts again");
        const WorldSave there = after.save();
        check(there.boats.size() == had && std::ranges::count(there.boats, std::string("Two"), &BoatState::owner) == 1, "and after a restart there are as many as before");
    }
    GameServer older(c.config);
    older.resume(old);
    if (!older.start(0)) return check(false, "the server starts again");
    GameClient first(c.jobs);
    first.connect({0x7f000001, older.port()}, "Dee", {});
    for (int i = 0; i < 250; ++i) nextStep(), first.update(0.01f, {});
    check(!first.asked() && first.ownerOf(1) == "Dee", "and there the first ship is theirs who comes first");
}

// A town that one of them founds, and others make their home.
void sharedTown() {
    Company c(shipType("sloop"));
    GameServer& server = *c.server;
    GameClient& anna = c.client;
    GameClient bo(c.jobs);
    bo.connect({0x7f000001, server.port()}, "Bo", {});
    const auto run = [&](double seconds, GameClient* who = nullptr, PlayerControls keys = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 100.0); ++i) {
            nextStep();
            anna.update(0.01f, who == &anna ? keys : PlayerControls{}), bo.update(0.01f, who == &bo ? keys : PlayerControls{});
            keys.order = 0;
        }
    };
    const auto say = [&](GameClient& who, Order what, int which = 0, int extra = 0, double wait = 0.6) { PlayerControls k; k.order = orderFor(what, static_cast<uint8_t>(which)), k.extra = static_cast<uint16_t>(extra); run(wait, &who, k); };
    Island island;
    Landing landing;
    float ground = 0.0f;
    server.modifyLand([&](Homesteads&, SimulationWorld& sim) {
        std::tie(island, landing) = *nearestLanding(*sim.world, {0.0f, 0.0f});
        const glm::vec2 near = landing.office + landing.sea * 9.0f;
        sim.colliders->prefetch(near, true), ground = sim.world->height(near);
    });
    const glm::vec2 near = landing.office + landing.sea * 9.0f;
    server.movePlayer(anna.id(), {near.x, ground + 0.2f, near.y}, uint16_t{0});
    server.modifyAdventure([](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.earn(3000); });
    run(1.0);
    PlayerControls claim;
    claim.order = orderFor(Order::ClaimIsland, 0), claim.mark = landing.office, claim.angle = landing.yaw;
    run(1.2, &anna, claim);
    if (server.homesteads().size() != 1) return check(false, "it is claimed");
    const auto land = [&] { return server.homesteads().front(); };
    check(land().founder == "Tester" && land().open("Tester") && land().resident("Tester")->home && land().resident("Tester")->given == claimPrice(island), "whoever claims an island has founded a town, and lives there");
    check(!land().open("Bo"), "nobody else does yet");

    const auto office = land().pieces.front();
    const glm::vec3 plans = office.position + glm::vec3(0.0f, 0.3f, 0.0f);
    const uint8_t timber = itemType("timber");
    for (GameClient* who : {&anna, &bo}) server.movePlayer(who->id(), plans, uint16_t{0});
    server.modifyLand([&](Homesteads& lands, SimulationWorld&) { lands.stock(island.cellX, island.cellZ, "timber", 60); });
    run(1.5);
    check(bo.homestead() && bo.homestead()->founder == "Tester" && mayBuild(land(), bo.predicted().position), "the other stands at the plans, and sees whose town it is");

    // --- Something small to build, wherever there is room
    const uint16_t bench = buildableIndex("field");
    std::optional<glm::vec2> spot;
    const auto build = [&](GameClient& who) {
        server.modifyLand([&](Homesteads& lands, SimulationWorld& sim) {
            const Homestead h = lands.lands().front();
            spot.reset();
            for (float r = 14.0f; r < 90.0f && !spot; r += 4.0f)
                for (float a = 0.0f; a < 6.28f && !spot; a += 0.4f) {
                    const glm::vec2 p = landing.office + r * glm::vec2(std::cos(a), std::sin(a));
                    sim.colliders->prefetch(p, true);
                    const Site s = settled(h, *sim.world, buildables()[bench], {{p.x, 0.0f, p.y}, 0.0f}, 0.0f);
                    if (roomFor(h, *sim.world, island, buildables()[bench], s) == Obstacle::None) spot = p;
                }
        });
        if (!spot) return check(false, "there is room to build");
        PlayerControls k;
        k.order = orderFor(Order::Build, 0), k.extra = bench, k.mark = *spot;
        run(0.8, &who, k);
    };
    const size_t before = land().pieces.size();
    build(bo);
    check(land().pieces.size() == before && server.adventure().events.back().kind == EventKind::NotYourTown, "who does not live there does not build there");

    // --- But everybody may help
    const Built yard = land().pieces[1];
    server.movePlayer(bo.id(), yard.position + glm::vec3(0.0f, 0.4f, 0.0f), uint16_t{0});
    server.modifyAdventure([&](Adventure& a, const std::vector<BoatState>&, SimulationWorld&) { a.hand(bo.id(), timber, 0); });
    run(0.8);
    const int had = land().stocked(timber);
    say(bo, Order::Deposit);
    const Resident* helper = nullptr;
    Homestead now = land();
    helper = now.resident("Bo");
    check(now.stocked(timber) == had + 1 && helper && !helper->member && helper->given == itemTypes()[timber].price, "what they bring is welcome, and is not forgotten");

    say(bo, Order::JoinTown, 0, 0, 1.2);
    now = land(), helper = now.resident("Bo");
    check(now.open("Bo") && helper->home && helper->given == itemTypes()[timber].price && now.founder == "Tester", "they make it their home");
    check(anna.homestead() && anna.homestead()->resident("Bo") && anna.homestead()->resident("Bo")->member, "which the founder hears of");
    server.movePlayer(bo.id(), plans, uint16_t{0});
    run(0.8);
    build(bo);
    now = land(), helper = now.resident("Bo");
    check(now.pieces.size() == before + 1 && helper->built == 1, "now they build there, too");

    // --- Saved; and one can start at home
    WorldSave w, old;
    const auto bytes = encodeWorldSave(server.save());
    check(decodeWorldSave(bytes, w) == LoadResult::Loaded && encodeWorldSave(w) == bytes && w.land.lands.front().residents.size() == 2, "the residents are saved");
    check(decodeWorldSave(encodeWorldSave(w, 24), old) == LoadResult::Loaded && old.land.lands.front().founder.empty(), "older worlds have none");
    say(anna, Order::LeaveTown);
    now = land();
    check(!now.open("Tester") && now.founder == "Bo" && now.resident("Tester")->given > 0, "when the founder moves out, the next one takes over");
    say(bo, Order::LeaveTown);
    check(land().founder.empty() && land().open("Tester"), "and a town that nobody lives in is open to all");
    {
        GameServer next(c.config);
        next.resume(w);
        if (!next.start(0)) return check(false, "the server starts again");
        GameClient back(c.jobs);
        back.connect({0x7f000001, next.port()}, "Bo", {});
        for (int i = 0; i < 250; ++i) nextStep(), back.update(0.01f, {});
        check(back.asked(), "they are asked where to start");
        PlayerControls k;
        k.order = orderFor(Order::StartAtHome, 0);
        for (int i = 0; i < 150; ++i) nextStep(), back.update(0.01f, k), k.order = 0;
        check(!back.asked() && !back.predicted().boat && glm::length(back.predicted().position - office.position) < 20.0f && back.predicted().position.y > office.position.y - 1.5f, "at home, in front of the main building");
        const glm::vec3 stood = back.predicted().position;
        k.order = orderFor(Order::StartAtHome, 0);
        next.movePlayer(back.id(), stood + glm::vec3(0.0f, 0.0f, 400.0f), uint16_t{0});
        for (int i = 0; i < 100; ++i) nextStep(), back.update(0.01f, k), k.order = 0;
        check(glm::length(back.predicted().position - stood) > 200.0f, "but only when they have just come");
    }
    {
        GameServer older(c.config);
        older.resume(old);
        if (!older.start(0)) return check(false, "the server starts again");
        GameClient dee(c.jobs);
        dee.connect({0x7f000001, older.port()}, "Dee", {});
        for (int i = 0; i < 200; ++i) nextStep(), dee.update(0.01f, {});
        check(older.homesteads().front().founder == "Dee", "an older town belongs to whoever has the first ship");
    }
}

int main(int argc, char** argv) {
    const std::pair<const char*, void (*)()> tests[] = {{"floating", floating}, {"sailing", sailing}, {"slamming", slamming}, {"weather", weather}, {"big_ship", bigShip}, {"barge", bargeAtSea}, {"junk", junkAtSea}, {"great_britain", greatBritainAtSea}, {"royal_clipper", royalClipperAtSea}, {"rooms", rooms}, {"rooms_barge", roomsOfBarge}, {"rooms_junk", roomsOfJunk}, {"rooms_great_britain", roomsOfGreatBritain}, {"rooms_royal_clipper", roomsOfRoyalClipper}, {"fleet", fleet}, {"rowboat", rowboat}, {"rowboat_aboard", rowboatAboard}, {"rowboat_tow", rowboatTow}, {"rowboat_davits", rowboatDavits}, {"rowboat_errands", rowboatErrands}, {"harbour_offices", harbourOffices}, {"harbour_trade", harbourTrade}, {"anchor", anchor}, {"piers", piers}, {"traders", traders}, {"shared_traders", sharedTraders}, {"houses", houses}, {"house_plans", housePlans}, {"dry_piers", dryPiers}, {"house_extension", houseExtension}, {"visits", visits}, {"items", looseItems}, {"treasure", treasure}, {"shared_items", sharedItems}, {"furnishing", furnishing}, {"furniture_shop", furnitureShop}, {"shared_furniture", sharedFurniture}, {"damage", damage}, {"shared_damage", sharedDamage}, {"trade", trade}, {"shared_trade", sharedTrade}, {"reputation", reputation}, {"festival", festival}, {"shared_festival", sharedFestival}, {"settlements", settlements}, {"villagers", villagers}, {"shared_talk", sharedTalk}, {"sounds", soundBank}, {"soundscape", soundscape}, {"mooring_sloop", mooringSloop}, {"mooring_galleon", mooringGalleon}, {"mooring_barge", mooringBarge}, {"mooring_junk", mooringJunk}, {"mooring_great_britain", mooringGreatBritain}, {"mooring_royal_clipper", mooringRoyalClipper}, {"grounding", grounding}, {"walking", walking},
                                                        {"rigging", rigging}, {"trim", trim}, {"bell", bell}, {"lookout", lookout}, {"shared_lookout", sharedLookout}, {"sea_chart", seaChart}, {"shared_chart", sharedChart}, {"boarding", boarding}, {"ashore", ashore}, {"restart", restart}, {"fresh_restart", freshRestart}, {"wide_world", wideWorld}, {"docked", docked}, {"config", config}, {"tie_up", tieUp},   {"session", session}, {"bad_network", badNetwork},
                                                        {"town", town}, {"town_works", townWorks}, {"paths_and_quays", pathsAndQuays}, {"full_town", fullTown}, {"pack", pack}, {"shipmates", shipmates}, {"shared_town", sharedTown}, {"shared_pack", sharedPack}, {"handshake", handshake}, {"hostile_input", hostileInput}, {"pause", pauseWhenEmpty}, {"host_tools", hostTools}, {"full_server", fullServer}, {"packet_sizes", packetSizes}, {"world_file", worldFile}, {"saved_world", savedWorld}, {"saved_tackle", savedTackle}, {"dedicated", dedicated}, {"saved_worlds", savedWorldsList}, {"any_world_1", [] { anyWorld(17); }}, {"any_world_2", [] { anyWorld(501'003); }}, {"preferences", preferences}, {"characters", characters}, {"looks", looks}, {"barber", barber}, {"gunnery", gunnery}, {"shared_guns", sharedGuns}, {"hand_weapons", handWeapons}, {"weapons_in_hand", weaponsInHand}, {"weapon_shop", weaponShop}, {"shared_weapons", sharedWeapons}, {"target_practice", targetPractice}, {"using", usingFurniture}, {"shared_use", sharedUse}, {"fishing", fishing}, {"fish_keeping", fishKeeping}, {"shared_fishing", sharedFishing}, {"finds_temperate", [] { findsGrow(1); }}, {"finds_tropical", [] { findsGrow(0); }}, {"finds_volcanic", [] { findsGrow(2); }}, {"finds_snowy", [] { findsGrow(3); }}, {"finds_cherry", [] { findsGrow(4); }}, {"far_islands", farIslands}, {"paper_village", paperVillage}, {"older_world", olderWorld}, {"gathering", gathering}, {"rock_pools", rockPools}, {"catching", catching}, {"shared_foraging", sharedForaging}, {"chosen_ship", chosenShip}, {"ship_designs", shipDesigns}, {"brought_ships", broughtShips}, {"designing", designing}, {"casting_off", castingOff}, {"big_harbours", bigHarbours}, {"harbour_fronts", harbourFronts}, {"quay_stairs", quayStairs}, {"pier_ladders", pierLadders}, {"sea_life", seaLife}, {"sunken_places", sunkenPlaces}, {"diving", diving}, {"salvage", salvage}, {"options", optionsInOnePlace}, {"crew_sloop", [] { crewSails("sloop", false); }}, {"crew_barge", [] { crewSails("barge", false); }}, {"crew_junk", [] { crewSails("junk", false); }}, {"crew_galleon", [] { crewSails("galleon", false); }}, {"crew_great_britain", [] { crewSails("great-britain", false); }}, {"crew_royal_clipper", [] { crewSails("royal-clipper", false); }}, {"crew_alone", [] { crewSails("sloop", true); }}, {"crew_stairs_barge", [] { crewStairs("barge", 600.0); }}, {"crew_stairs_junk", [] { crewStairs("junk"); }}, {"crew_stairs_galleon", [] { crewStairs("galleon"); }}, {"crew_stairs_great_britain", [] { crewStairs("great-britain"); }}, {"crew_stairs_royal_clipper", [] { crewStairs("royal-clipper"); }}, {"galleys", galleys}, {"crew_cabins", crewCabins}, {"ship_stores", shipStores}, {"stores_sloop", [] { crewStores("sloop"); }}, {"stores_barge", [] { crewStores("barge"); }}, {"stores_junk", [] { crewStores("junk"); }}, {"stores_galleon", [] { crewStores("galleon"); }}, {"stores_great_britain", [] { crewStores("great-britain"); }}, {"stores_royal_clipper", [] { crewStores("royal-clipper"); }}, {"sea_routes", seaRoutes}, {"ports_for_all", portsForAll}, {"crew_port_call", crewPortCall}, {"crew_port_sloop", [] { crewPort("sloop"); }}, {"crew_port_galleon", [] { crewPort("galleon"); }}, {"crew_port_barge", [] { crewPort("barge"); }}, {"crew_port_junk", [] { crewPort("junk"); }}, {"crew_port_great_britain", [] { crewPort("great-britain", true); }}, {"crew_port_royal_clipper", [] { crewPort("royal-clipper", true); }}, {"crew_dinner_great_britain", [] { crewDinner("great-britain", 5); }}, {"crew_dinner_royal_clipper", [] { crewDinner("royal-clipper", 5); }}, {"crew_dinner_galleon", [] { crewDinner("galleon", 4); }}, {"crew_dinner_barge", [] { crewDinner("barge", 3); }}, {"aboard_sloop", [] { crewAboard("sloop"); }}, {"aboard_barge", [] { crewAboard("barge"); }}, {"aboard_junk", [] { crewAboard("junk"); }}, {"aboard_galleon", [] { crewAboard("galleon"); }}, {"aboard_great_britain", [] { crewAboard("great-britain"); }}, {"aboard_royal_clipper", [] { crewAboard("royal-clipper"); }}, {"crew_galley", [] { crewGalley("galleon"); }}, {"crew_galley_barge", [] { crewGalley("barge"); }}, {"crew_galley_junk", [] { crewGalley("junk"); }}, {"crew_galley_great_britain", [] { crewGalley("great-britain"); }}, {"crew_galley_royal_clipper", [] { crewGalley("royal-clipper"); }}, {"crew_lookout", crewLookout}, {"crew_boards", crewBoards}, {"crew_carpenter", [] { crewCarpenter("galleon"); }}, {"crew_bailing", [] { crewCarpenter("sloop"); }}, {"crew_gunner", crewGunner}, {"crew_shore", crewShore}, {"crew_mate", crewMate}, {"crew_life", crewLife}, {"build_table", buildTable}, {"landscaping", landscaping}, {"homestead", homestead}, {"shared_homestead", sharedHomestead}, {"homestead_trade", homesteadTrade}, {"farming", farming}, {"wagon", wagon}, {"sail_orders", sailOrders}, {"pushing_off", [] { pushingOff("sloop"); }}, {"pushing_off_galleon", [] { pushingOff("galleon"); }}, {"crafting", crafting}, {"own_villagers", ownVillagers}, {"livestock", livestockOnTheIsland}, {"herd", herdOfOnesOwn}, {"pets", petsAtHeel}, {"music", music}, {"busking", busking}, {"gestures", gestures}, {"village_dance", villageDance}, {"village_houses", villageHouses}, {"main_building", mainBuilding}, {"harbour_plans", harbourPlansFit}, {"berth_sizes", berthSizes}};
    bool any = false;
    for (const auto& [name, test] : tests)
        if (argc < 2 || std::string(argv[1]) == name) {
            std::printf("%s\n", name);
            test();
            any = true;
        }
    check(any, "there is such a test");
    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
