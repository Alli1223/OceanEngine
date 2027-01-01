#include "engine/multiplayer/Protocol.hpp"

#include "engine/world/WorldColliders.hpp"

#include <algorithm>

namespace ocean {

namespace {

template <class S> void range(S& s, Range& r) {
    s.value(r.min);
    s.value(r.max);
}
template <class S> void range(S& s, IntRange& r) {
    s.value(r.min);
    s.value(r.max);
}

// Every parameter that can be changed while the game runs (WorldSettings.cpp).
// Island types themselves are part of the program; only their numbers travel.
template <class S> void serializeWorld(S& s, WorldParams& w) {
    s.value(w.seed);
    for (float* v : {&w.cellSize, &w.islandChance, &w.oceanDepth, &w.shelfDepth, &w.shelfWidth, &w.slopeWidth, &w.villageChance, &w.featureChance,
                     &w.treeDensity, &w.plantDensity, &w.rockDensity, &w.marineDensity, &w.coastDetail, &w.homeRadius, &w.giantChance})
        s.value(*v);
    range(s, w.radius);
    range(s, w.giantRadius);
    range(s, w.villageHouses);
    for (float& v : w.coverWeights) s.value(v);
    s.value(w.homeType);
    s.value(w.homeCover);
    s.value(w.homeVillage);
    s.value(w.homeHouses);
    auto types = static_cast<uint8_t>(w.types.size());
    s.value(types);
    if constexpr (S::kReading) {
        if (types == 0 || types > w.types.size() || w.homeType < 0 || w.homeType >= static_cast<int>(types) || w.homeCover >= IslandCover::Count) return s.fail();
    }
    // A world from before the last types were thought of goes on without them: every island stays what it was.
    for (size_t i = types; i < w.types.size(); ++i) w.types[i].weight = 0.0f;
    for (size_t i = 0; i < types; ++i) {
        IslandType& t = w.types[i];
        s.value(t.weight);
        TerrainShape& g = t.terrain;
        range(s, g.peak);
        range(s, g.beachWidth);
        for (float* v : {&g.ridges, &g.roughness, &g.coastWarp, &g.cliffs}) s.value(*v);
        range(s, g.cliffHeight);
        range(s, g.bays);
        range(s, g.coves);
        range(s, g.peninsulas);
        range(s, g.islets);
        if (i >= 2) s.value(g.crater), s.value(g.terraces); // the first two types are older than these
        for (FloraLayer& l : t.flora) s.value(l.density);
        for (WildlifeSpec& l : t.wildlife) range(s, l.groups);
        for (IslandFeature& f : t.features) s.value(f.chance);
        GroundPalette& p = t.ground;
        for (glm::vec3* c : {&p.sand, &p.grassDark, &p.grassLight, &p.forestFloor, &p.bare, &p.rock, &p.seabed}) s.vec(*c);
    }
}

template <class S> void serializeConfig(S& s, SessionConfig& c) {
    serializeWorld(s, c.world);
    WaveSpectrumSettings& w = c.sea.waves;
    for (float* v : {&w.windSpeed, &w.windDirectionDeg, &w.spread, &w.choppiness, &w.amplitudeScale, &w.minWavelength, &w.maxWavelength, &w.swellHeight,
                     &w.swellWavelength, &w.stormHeight, &c.sea.weather.storms, &c.sea.weather.fog, &c.sea.weather.stormWind, &c.sea.surfScale, &c.sea.surfPeriod, &c.dayLengthMinutes})
        s.value(*v);
    s.value(c.sea.weather.mode);
    s.value(c.sea.weather.previous);
    s.value(c.sea.weather.changedAt);
    s.value(w.componentCount);
    s.value(c.ship);
    s.value(c.fleet);
    s.value(c.damage);
    s.value(c.clockBase);
    s.value(c.hoursAtBase);
    s.value(c.clockPaused);
    s.value(c.designing);
}

} // namespace

std::vector<uint8_t> encodeConfig(const SessionConfig& config) {
    ByteWriter w;
    SessionConfig copy = config;
    serializeConfig(w, copy);
    return {w.data().begin(), w.data().end()};
}

bool decodeConfig(std::span<const uint8_t> data, SessionConfig& out) {
    ByteReader r(data);
    SessionConfig c;
    serializeConfig(r, c);
    c.sea.waves.componentCount = std::clamp(c.sea.waves.componentCount, 4, 100);
    if (c.ship >= boatTypes().size() || !r.ok() || !r.rest().empty() || c.sea.weather.mode >= WeatherMode::Count || c.sea.weather.previous >= WeatherMode::Count) return false;
    out = std::move(c);
    return true;
}

std::vector<uint8_t> encodeWorld(const WorldParams& world) {
    ByteWriter w;
    WorldParams copy = world;
    serializeWorld(w, copy);
    return {w.data().begin(), w.data().end()};
}

bool decodeWorld(std::span<const uint8_t> data, WorldParams& out) {
    ByteReader r(data);
    WorldParams world;
    serializeWorld(r, world);
    if (!r.ok() || !r.rest().empty()) return false;
    out = std::move(world);
    return true;
}

bool sameWorld(const SessionConfig& a, const SessionConfig& b) { return encodeWorld(a.world) == encodeWorld(b.world); }

SimulationWorld::SimulationWorld(const SessionConfig& config, JobSystem& background)
    : jobs(background), world(std::make_shared<const WorldGenerator>(config.world)),
      sea(std::make_unique<SeaSurface>(world, jobs, config.world.seed, config.sea)), clock(config.clock()),
      colliders(std::make_unique<WorldColliders>(world, jobs)), forage(std::make_unique<ForageMap>()) {}
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::configure(const SessionConfig& config) {
    sea->configure(config.sea);
    clock = config.clock();
}

const Festival* SimulationWorld::festivalAt(const Island& island) const {
    const auto it = std::ranges::find_if(festivals, [&](const Festival& f) { return f.cellX == island.cellX && f.cellZ == island.cellZ; });
    return it != festivals.end() ? &*it : nullptr;
}
bool SimulationWorld::celebrating(const Island& island, double time) const {
    const Festival* f = festivalAt(island);
    return f && f->on(clock.hoursAt(time));
}
VillagerPose SimulationWorld::pose(const Island& island, const VillageLife& life, size_t who, double time) const {
    const Festival* f = festivalAt(island);
    return life.pose(who, time, clock, f ? std::optional(f->day) : std::nullopt);
}

void SimulationWorld::prefetch(glm::vec3 p, bool wait) {
    sea->prefetch({p.x, p.z}, wait);
    colliders->prefetch({p.x, p.z}, wait);
}

void BoatHistory::push(double time, std::vector<BoatState> boats) {
    if (!m_frames.empty() && time <= m_frames.back().time) return;
    m_frames.push_back({time, std::move(boats)});
    while (m_frames.size() > 2 && m_frames.front().time < time - kHistorySeconds) m_frames.pop_front();
}

std::vector<BoatState> BoatHistory::at(double time) const {
    if (m_frames.empty()) return {};
    const Frame& last = m_frames.back();
    if (time >= last.time) {
        std::vector<BoatState> out = last.boats;
        const auto dt = static_cast<float>(std::min(time - last.time, 0.25));
        for (BoatState& b : out) b = extrapolateBoat(b, dt);
        return out;
    }
    if (time <= m_frames.front().time) return m_frames.front().boats;
    const auto next = std::ranges::upper_bound(m_frames, time, {}, &Frame::time);
    const Frame &a = *std::prev(next), &b = *next;
    const auto dt = static_cast<float>(b.time - a.time), t = static_cast<float>((time - a.time) / (b.time - a.time));
    std::vector<BoatState> out;
    out.reserve(b.boats.size());
    for (const BoatState& boat : b.boats) {
        const BoatState* before = findBoat(a.boats, boat.id);
        const bool jumped = !before || glm::length(boat.position - before->position) > 5.0f + 40.0f * dt;
        out.push_back(jumped ? boat : interpolateBoats(*before, boat, t, dt));
    }
    return out;
}

} // namespace ocean
