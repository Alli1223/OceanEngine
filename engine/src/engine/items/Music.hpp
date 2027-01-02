#pragma once

#include "engine/characters/Motions.hpp"
#include "engine/physics/Solids.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// Music and gestures. The server says who does what since when (Performance); everybody works out from the
// sea clock where in the tune they are, so a band stays together wherever it is heard.
//   A new tune = a row in tunes() and its notes in audio/Scores.cpp.
//   A new instrument = a row in instruments(), a motion, a mesh, and how it sounds in audio/sounds/Shanties.cpp.
//   A new gesture = a row in emotes(), and a motion.
namespace ocean {

struct BoatState;
struct PlayerState;

inline constexpr double kTuneSeconds = 32.0; // every one of them, and then again
struct TuneType {
    std::string_view name, about;
    bool slow = false; // to sway to, not to dance
};
std::span<const TuneType> tunes();

struct InstrumentType {
    std::string_view id;   // of the item
    std::string_view name; // with its article
    std::string_view about;
    uint16_t price = 0;
    PropKind mesh{};
    Motion plays{};
};
std::span<const InstrumentType> instruments();
int instrumentOf(uint8_t carrying); // PlayerState::carrying -> index into instruments(), or -1
int instrumentOf(const PlayerState& player); // out of their pack, or in their arms; or -1

struct EmoteType {
    std::string_view name; // "Wave"
    Motion motion{};
    float seconds = 0.0f;  // 0 = until they do something else
    bool still = false;    // with the whole body: over as soon as they walk
};
std::span<const EmoteType> emotes();

struct Performance {
    static constexpr uint8_t kNone = 0xff;
    uint8_t player = 0;
    uint8_t emote = kNone, tune = kNone; // one of the two
    double since = 0.0;                  // sea time
    float yaw = 0.0f;                    // where they face, as PlayerState::yaw, while they look about
};
inline constexpr size_t kMaxPerformances = 16;
inline constexpr uint8_t kAnyTune = 0xff; // Order::Play: the one that is being played here, or else the last one

inline constexpr float kEarshot = 13.0f; // metres within which people join in, listen and dance
// Music, wherever it comes from: players, the crew, the villagers of one's own island
struct MusicAt {
    glm::vec3 at{0.0f};
    uint8_t tune = 0;
    double since = 0.0;
};
// Somebody waves: who sees it waves back
struct Gesture {
    glm::vec3 at{0.0f};
    Motion motion{};
    double since = 0.0;
    float seconds = 0.0f;
};
const Gesture* gestureNear(std::span<const Gesture> all, glm::vec3 at, double time);
const MusicAt* musicNear(std::span<const MusicAt> all, glm::vec3 at, float reach = kEarshot);
// What somebody does who hears it and has nothing else to do
Motion movedBy(const MusicAt& music, uint32_t seed);

// The bandstand: on an island of one's own, the villagers play and dance there in the evening
inline constexpr float kStageRadius = 2.2f, kStageFloor = 0.16f;
inline constexpr double kDanceFrom = 18.4, kDanceUntil = 21.8; // hours
std::vector<Solid> bandstandSolids();

// What is played when nobody chose: one after the other, the same for everybody
MusicAt programme(double time, glm::vec3 at);

} // namespace ocean
