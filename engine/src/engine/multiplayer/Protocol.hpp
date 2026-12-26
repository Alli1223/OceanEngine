#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/net/ByteStream.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

// Multiplayer protocol, over UDP.
//
//   client -> server  Hello      (repeated until the configuration has arrived)
//   server -> client  Challenge  a token to put into the next Hello (AddressToken.hpp)
//   server -> client  Config     world, sea and clock, in parts
//   client -> server  Input      60 / s, with every input not yet acknowledged
//   server -> client  Snapshot   30 / s, complete state
//   both              Bye
//
// Nothing needs a reliable channel: lost packets are covered by the next one.
// The world and the sea are pure functions of the configuration and the time, so
// only boats and people are sent.
namespace ocean {

inline constexpr uint32_t kProtocolMagic = 0x4e43'4f05; // changes with the message layout
inline constexpr uint16_t kDefaultPort = 27500;
inline constexpr size_t kMaxPlayers = 16;
inline constexpr size_t kMaxBoats = 4;
inline constexpr size_t kMaxNameLength = 15;
inline constexpr size_t kConfigPartSize = 1000;
inline constexpr size_t kInputsPerPacket = 36;
inline constexpr double kServerStep = 1.0 / 60.0;
inline constexpr int kStepsPerSnapshot = 2;

enum class MessageType : uint8_t { Hello, Config, Input, Snapshot, Bye, Full, Challenge };

struct MessageHeader {
    uint32_t magic = kProtocolMagic;
    MessageType type = MessageType::Hello;
    uint64_t session = 0; // chosen by the client
};

// Everything that defines the simulated world.
struct SessionConfig {
    WorldParams world;
    SeaSettings sea;
    uint16_t ship = 0;  // the boat type everybody spawns on
    bool fleet = false; // one of every other type at anchor nearby
    // Time of day is a function of the sea clock.
    double clockBase = 0.0; // sea time at which it was hoursAtBase
    double hoursAtBase = 9.5;
    float dayLengthMinutes = 24.0f;
    bool clockPaused = false;
    double startTime = 0.0; // of the server's clock; not sent

    double hoursAt(double time) const { // total, not wrapped at midnight
        return clockPaused || dayLengthMinutes <= 0.0f ? hoursAtBase : hoursAtBase + (time - clockBase) * 24.0 / (static_cast<double>(dayLengthMinutes) * 60.0);
    }
    void setHours(double time, double hours) {
        clockBase = time;
        hoursAtBase = hours;
    }
};
std::vector<uint8_t> encodeConfig(const SessionConfig& config);
bool decodeConfig(std::span<const uint8_t> data, SessionConfig& out);
bool sameWorld(const SessionConfig& a, const SessionConfig& b);

struct PlayerSnapshot {
    uint8_t id = 0;
    std::string name;
    PlayerState state;
};
struct Snapshot {
    double time = 0.0;
    uint32_t configRevision = 0;
    uint32_t acknowledged = 0; // last input processed
    uint8_t you = 0;
    std::vector<BoatState> boats;
    std::vector<PlayerSnapshot> players;
};

template <class S> void serialize(S& s, MessageHeader& m) {
    s.value(m.magic);
    s.value(m.type);
    s.value(m.session);
}

template <class S> void serialize(S& s, PlayerInput& m) {
    s.value(m.sequence);
    s.value(m.viewTime);
    s.value(m.frame);
    s.value(m.yaw);
    s.value(m.pitch);
    s.value(m.moveX);
    s.value(m.moveY);
    s.value(m.buttons);
}

template <class S> void serialize(S& s, BoatState& m) {
    s.value(m.id);
    s.value(m.type);
    if (m.type >= boatTypes().size()) {
        m.type = 0;
        if constexpr (S::kReading) s.fail();
    }
    s.vec(m.position);
    s.quat(m.rotation);
    s.halfVec(m.velocity);
    s.halfVec(m.spin);
    s.value(m.wheel);
    for (size_t i = 0; i < std::min(kMaxSails, m.spec().sails.size()); ++i) {
        s.value(m.sails[i].lowered);
        s.value(m.sails[i].angle);
    }
    s.value(m.cable);
    s.value(m.dropping);
    s.value(m.holding);
    if (m.holding) s.vec(m.anchor);
    for (size_t i = 0; i < std::min(kMaxLines, m.spec().cleats.size()); ++i) {
        s.value(m.lines[i].tied);
        if (!m.lines[i].tied) continue;
        s.vec(m.lines[i].post);
        s.value(m.lines[i].length);
    }
}

template <class S> void serialize(S& s, PlayerSnapshot& m) {
    s.value(m.id);
    s.text(m.name, kMaxNameLength);
    PlayerState& p = m.state;
    s.value(p.boat);
    s.vec(p.position);
    s.vec(p.velocity);
    s.value(p.yaw);
    s.value(p.pitch);
    s.value(p.mode);
    if (p.mode > PlayerMode::Climb) p.mode = PlayerMode::Walk;
    s.value(p.grounded);
    s.value(p.station);
    s.value(p.ladder);
}

template <class S, class T> void serializeList(S& s, std::vector<T>& list, size_t limit) {
    auto count = static_cast<uint8_t>(std::min(list.size(), limit));
    s.value(count);
    if constexpr (S::kReading) {
        if (count > limit) return s.fail();
        list.resize(count);
    }
    for (size_t i = 0; i < count; ++i) serialize(s, list[i]);
}

template <class S> void serialize(S& s, Snapshot& m) {
    s.value(m.time);
    s.value(m.configRevision);
    s.value(m.acknowledged);
    s.value(m.you);
    serializeList(s, m.boats, kMaxBoats);
    serializeList(s, m.players, kMaxPlayers);
}

// The world as both sides simulate it.
class JobSystem;
class WorldColliders;
struct SimulationWorld {
    SimulationWorld(const SessionConfig& config, JobSystem& jobs);
    ~SimulationWorld();
    // Loads what is needed around p in the background, or right now.
    void prefetch(glm::vec3 p, bool wait = false);

    std::shared_ptr<const WorldGenerator> world;
    std::unique_ptr<SeaSurface> sea;
    std::unique_ptr<WorldColliders> colliders;
};

// Recent past of the boats, to see them as they were at any moment in between.
class BoatHistory {
public:
    void push(double time, std::vector<BoatState> boats);
    // Smoothly interpolated; slightly extrapolated past the newest entry.
    std::vector<BoatState> at(double time) const;
    bool empty() const { return m_frames.empty(); }
    double newest() const { return m_frames.empty() ? 0.0 : m_frames.back().time; }
    void clear() { m_frames.clear(); }

private:
    struct Frame {
        double time;
        std::vector<BoatState> boats;
    };
    std::deque<Frame> m_frames;
};
inline constexpr double kHistorySeconds = 2.0;

} // namespace ocean
