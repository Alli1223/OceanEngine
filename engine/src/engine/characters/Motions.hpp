#pragma once

#include "engine/characters/Rig.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// How people move. Walking and running are worked out (gait), so feet never slide whatever the
// speed and direction. Everything else is a Clip: key poses of the control rig on a time line.
// To add a motion:
//   1. name it in Motion (below),
//   2. write its key poses in Motions.cpp,
//   3. have somebody do it: Act::hands or Act::stance (Actor.hpp).
namespace ocean {

enum class Motion : uint8_t {
    None,
    // The whole body
    Stand, Tread, Breaststroke, Crawl, Ladder, Rise, Fall, Sit, Dangle, Lie, Soak,
    // With the hands, whatever the legs do
    Carry, Hug, Helm, Ropes, Capstan, Pump, Dig, HammerRest, Hammer, BucketRest, Bucket, SpyglassRest, Spyglass, ReadMap,
    Lantern, Broom, WateringCan, Fishing, Cast, Reel, Drink, Basket, Talk, Listen, Wave, Stir, Forge, Weave, Serve, Barber, LapHands,
    // With a weapon (holdStyle() in combat/Weapons.cpp). The swings, the loading, the draw and the recoil follow the work: a second long, whatever that takes
    SwordRest, SwordGuard, SwordCut, SwordBackCut, SwordChop, RapierRest, RapierThrust, GreatswordRest, GreatswordGuard, GreatswordSweep, GreatswordChop,
    PistolRest, PistolAim, PistolFire, PistolLoad, MusketRest, MusketAim, MusketFire, MusketLoad, BowRest, BowDraw, BowLoose,
    // At a piece of furniture (items/Uses.hpp)
    Privy, Cook, PlayPiano, Chess, Dance, Read, Eat, WashFace, WarmHands, Pet, Peer, Rummage, Concertina,
    // To pass the time
    LookAround, HandsOnHips, ArmsFolded, ScratchHead, Stretch, Ponder, Admire,
    Push, // a wagon before them
    // Music and gestures (items/Music.hpp)
    PlayFiddle, PlayWhistle, PlayDrum, Clap, Sway, Hornpipe, Point, Cheer, Bow, Laugh, SitDown,
    Count
};

struct Clip {
    struct Key {
        float at; // seconds
        Controls pose;
    };
    const char* name = "";
    float length = 1.0f; // of a round, or of the whole thing
    bool loops = true;
    Share share;         // what it takes over from the motion below it
    float fade = 0.22f;  // seconds to get into it
    std::vector<Key> keys; // in order; a looping clip needs none at its end
};
const Clip& clip(Motion motion);
Controls sample(const Clip& clip, float time); // smooth through the keys

// --- Getting about on foot. Lengths and speeds in the walker's own size: divide by their scale.
float stepsPerSecond(float speed); // also for the sound of them
struct Gait {
    float phase = 0.0f;           // 0..1: the left foot lands at 0, the right one at a half
    float speed = 0.0f;           // m/s
    glm::vec2 way{0.0f, 1.0f};    // in the character's space, x to the left, unit length
    float swagger = 1.0f;         // how much everything swings
    float tired = 0.0f;           // 0..1: old, or carrying much. Short steps, bent back
};
Controls walk(const Gait& gait);

} // namespace ocean
