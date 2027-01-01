#pragma once

#include "engine/audio/Synth.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

// Every sound of the game. They are all synthesised: there are no recordings.
// To add one:
//   1. name it here,
//   2. write a function that makes it (sounds/),
//   3. describe it in the catalogue in Sounds.cpp, in the same order,
//   4. play it from one of the layers (layers/, SoundLayer.hpp).
namespace ocean {

enum class Sound : uint8_t {
    // Sea
    SeaCalm, SeaRough, ShoreWash, WaveBreak, WaveLap, Whitecap, Underwater, SplashSmall, SplashBig,
    // Weather
    WindBreeze, WindStrong, WindHowl, Leaves, RainLight, RainHeavy, RainRoof, ThunderNear, ThunderFar, FogHorn,
    // Ships
    HullWash, BowSlam, HullCreak, TimberGroan, RopeCreak, SailFlap, Halyard, WheelCreak, CapstanClank, ChainRun, AnchorThud, HullCrash, HullScrape, RopeTie, LeakGush, NailBlow, PumpStroke, ShipBell, BellStroke, CannonFire, CannonLoad,
    // People
    StepWood, StepSand, StepGrass, StepStone, StepWater, Land, Bump, Swim, Ladder, Dig, Paper, Cluck, Mumble, Coins, ChestThud, Discovery, Hail, Pluck,
    // Weapons
    MusketFire, BlunderbussFire, GunLoad, BowDraw, BowLoose, ArrowHit, BallHit, BladeSwing, BladeHit, BladeDrawn,
    // People at a piece of furniture
    Flush, Snore, Bite, Gulp, Clack, Piano, Gramophone, Concertina,
    // Fishing
    RodSwish, Plop, ReelClicks, LineSnap, CatchTune, Sizzle,
    // Wildlife
    Gull, Songbird, Parrot, Crickets, Cicadas, Frog, Owl, Sheep, Bees,
    // Villages
    Fire, CatPurr,
    // The far islands
    Rumble, LavaBubble, Penguin, Seal,
    // Whales and dolphins
    WhaleBlow, WhaleSong, DolphinCall,
    Gasp, Bubbles,
    // On a farm, and at one's heels
    Goat, Cow, Meow, Bark,
    // With the concertina: every one of them has a take for every tune (items/Music.hpp)
    Fiddle, Whistle, HandDrum, Howl,
    Count
};
inline constexpr size_t kSoundCount = static_cast<size_t>(Sound::Count);

// What the volume sliders act on.
enum class SoundGroup : uint8_t { Sea, Weather, Ships, People, Wildlife, Villages, Count };
inline constexpr size_t kSoundGroupCount = static_cast<size_t>(SoundGroup::Count);
inline constexpr std::array<const char*, kSoundGroupCount> kSoundGroupNames{"Sea", "Weather", "Ships", "People", "Wildlife", "Villages"};

struct SoundDef {
    Sound id;
    const char* name;
    SoundGroup group;
    float loudness;     // dB (about LUFS) at full gain and close by; the bank brings every variant to this level
    int variants;       // different takes, so that it doesn't sound like a machine
    bool loop;
    float near, far;    // metres: full volume up to `near`, silent from `far`
    float reverb;       // how much of it the surroundings throw back
    synth::Clip (*make)(Rng& rng, int variant);
};
const SoundDef& soundDef(Sound id);

namespace sounds {
using synth::Clip;
// sounds/SeaSounds.cpp
Clip seaCalm(Rng&, int), seaRough(Rng&, int), shoreWash(Rng&, int), waveBreak(Rng&, int), waveLap(Rng&, int), whitecap(Rng&, int), underwater(Rng&, int), splashSmall(Rng&, int), splashBig(Rng&, int);
// sounds/WeatherSounds.cpp
Clip windBreeze(Rng&, int), windStrong(Rng&, int), windHowl(Rng&, int), leaves(Rng&, int), rainLight(Rng&, int), rainHeavy(Rng&, int), rainRoof(Rng&, int), thunderNear(Rng&, int), thunderFar(Rng&, int), fogHorn(Rng&, int);
// sounds/ShipSounds.cpp
Clip hullWash(Rng&, int), bowSlam(Rng&, int), hullCreak(Rng&, int), timberGroan(Rng&, int), ropeCreak(Rng&, int), sailFlap(Rng&, int), halyard(Rng&, int), wheelCreak(Rng&, int), capstanClank(Rng&, int), chainRun(Rng&, int), anchorThud(Rng&, int), hullCrash(Rng&, int), hullScrape(Rng&, int), ropeTie(Rng&, int);
Clip leakGush(Rng&, int), nailBlow(Rng&, int), pumpStroke(Rng&, int), shipBell(Rng&, int), bellStroke(Rng&, int), cannonFire(Rng&, int), cannonLoad(Rng&, int);
// sounds/PeopleSounds.cpp
Clip stepWood(Rng&, int), stepSand(Rng&, int), stepGrass(Rng&, int), stepStone(Rng&, int), stepWater(Rng&, int), land(Rng&, int), bump(Rng&, int), swim(Rng&, int), ladder(Rng&, int);
Clip dig(Rng&, int), paper(Rng&, int), cluck(Rng&, int), mumble(Rng&, int), hail(Rng&, int), coins(Rng&, int), chestThud(Rng&, int), discovery(Rng&, int), pluck(Rng&, int);
// sounds/WeaponSounds.cpp
Clip musketFire(Rng&, int), blunderbussFire(Rng&, int), gunLoad(Rng&, int), bowDraw(Rng&, int), bowLoose(Rng&, int), arrowHit(Rng&, int), ballHit(Rng&, int), bladeSwing(Rng&, int), bladeHit(Rng&, int), bladeDrawn(Rng&, int);
// sounds/HouseSounds.cpp
Clip flush(Rng&, int), snore(Rng&, int), bite(Rng&, int), gulp(Rng&, int), clack(Rng&, int), piano(Rng&, int), gramophone(Rng&, int), concertina(Rng&, int);
// sounds/FishingSounds.cpp
Clip rodSwish(Rng&, int), plop(Rng&, int), reelClicks(Rng&, int), lineSnap(Rng&, int), catchTune(Rng&, int), sizzle(Rng&, int);
// sounds/NatureSounds.cpp
Clip gull(Rng&, int), songbird(Rng&, int), parrot(Rng&, int), crickets(Rng&, int), cicadas(Rng&, int), frog(Rng&, int), owl(Rng&, int), sheep(Rng&, int), bees(Rng&, int), fire(Rng&, int), catPurr(Rng&, int), goat(Rng&, int), cow(Rng&, int), meow(Rng&, int), bark(Rng&, int), fiddle(Rng&, int), whistle(Rng&, int), handDrum(Rng&, int), howl(Rng&, int);
// sounds/FarSounds.cpp
Clip rumble(Rng&, int), lavaBubble(Rng&, int), penguin(Rng&, int), seal(Rng&, int);
// sounds/WhaleSounds.cpp
Clip whaleBlow(Rng&, int), whaleSong(Rng&, int), dolphinCall(Rng&, int);
Clip gasp(Rng&, int), breathBubbles(Rng&, int);
} // namespace sounds

} // namespace ocean
