#include "engine/audio/Sounds.hpp"

namespace ocean {

namespace {
using S = Sound;
using G = SoundGroup;
constexpr std::array<SoundDef, kSoundCount> kSounds{{
    //  id, name, group, loudness, variants, loop, near, far, reverb, make
    {S::SeaCalm, "calm sea", G::Sea, -36, 1, true, 0, 0, 0.0f, sounds::seaCalm},
    {S::SeaRough, "rough sea", G::Sea, -24, 1, true, 0, 0, 0.0f, sounds::seaRough},
    {S::ShoreWash, "wash on the shore", G::Sea, -34, 1, true, 0, 0, 0.0f, sounds::shoreWash},
    {S::WaveBreak, "breaking wave", G::Sea, -19, 6, false, 7, 230, 0.15f, sounds::waveBreak},
    {S::WaveLap, "lapping water", G::Sea, -28, 8, false, 2.5f, 40, 0.2f, sounds::waveLap},
    {S::Whitecap, "breaking crest", G::Sea, -23, 5, false, 10, 200, 0.05f, sounds::whitecap},
    {S::Underwater, "under water", G::Sea, -24, 1, true, 0, 0, 0.0f, sounds::underwater},
    {S::SplashSmall, "small splash", G::Sea, -23, 5, false, 3, 70, 0.2f, sounds::splashSmall},
    {S::SplashBig, "big splash", G::Sea, -17, 4, false, 6, 180, 0.2f, sounds::splashBig},

    {S::WindBreeze, "breeze", G::Weather, -38, 1, true, 0, 0, 0.0f, sounds::windBreeze},
    {S::WindStrong, "gale", G::Weather, -25, 1, true, 0, 0, 0.0f, sounds::windStrong},
    {S::WindHowl, "wind in the rigging", G::Weather, -29, 1, true, 0, 0, 0.0f, sounds::windHowl},
    {S::Leaves, "wind in the trees", G::Weather, -32, 1, true, 0, 0, 0.0f, sounds::leaves},
    {S::RainLight, "light rain", G::Weather, -32, 1, true, 0, 0, 0.0f, sounds::rainLight},
    {S::RainHeavy, "heavy rain", G::Weather, -26, 1, true, 0, 0, 0.0f, sounds::rainHeavy},
    {S::RainRoof, "rain on the roof", G::Weather, -31, 1, true, 0, 0, 0.05f, sounds::rainRoof},
    {S::ThunderNear, "thunderclap", G::Weather, -9, 4, false, 500, 2600, 0.5f, sounds::thunderNear},
    {S::ThunderFar, "distant thunder", G::Weather, -14, 5, false, 1100, 6000, 0.35f, sounds::thunderFar},
    {S::FogHorn, "fog horn", G::Weather, -22, 1, false, 60, 1600, 0.9f, sounds::fogHorn},

    {S::HullWash, "water along the hull", G::Ships, -24, 1, true, 5, 110, 0.0f, sounds::hullWash},
    {S::BowSlam, "bow into a wave", G::Ships, -14, 5, false, 8, 220, 0.1f, sounds::bowSlam},
    {S::HullCreak, "creaking planks", G::Ships, -25, 10, false, 3, 45, 0.35f, sounds::hullCreak},
    {S::TimberGroan, "groaning timbers", G::Ships, -22, 6, false, 4, 70, 0.4f, sounds::timberGroan},
    {S::RopeCreak, "creaking rope", G::Ships, -28, 7, false, 3, 40, 0.15f, sounds::ropeCreak},
    {S::SailFlap, "flapping sail", G::Ships, -21, 7, false, 6, 130, 0.1f, sounds::sailFlap},
    {S::Halyard, "halyards running", G::Ships, -25, 1, true, 4, 60, 0.1f, sounds::halyard},
    {S::WheelCreak, "steering wheel", G::Ships, -26, 6, false, 2, 25, 0.15f, sounds::wheelCreak},
    {S::CapstanClank, "capstan pawl", G::Ships, -22, 5, false, 4, 80, 0.3f, sounds::capstanClank},
    {S::ChainRun, "anchor chain running out", G::Ships, -17, 1, true, 5, 140, 0.25f, sounds::chainRun},
    {S::AnchorThud, "anchor on the bottom", G::Ships, -24, 2, false, 10, 120, 0.3f, sounds::anchorThud},
    {S::HullCrash, "hull striking something", G::Ships, -13, 5, false, 8, 240, 0.35f, sounds::hullCrash},
    {S::HullScrape, "hull scraping", G::Ships, -20, 1, true, 6, 120, 0.2f, sounds::hullScrape},
    {S::RopeTie, "mooring line", G::Ships, -24, 4, false, 3, 50, 0.15f, sounds::ropeTie},
    {S::LeakGush, "water spouting in", G::Ships, -23, 1, true, 1.5f, 26, 0.3f, sounds::leakGush},
    {S::NailBlow, "hammer on a nail", G::Ships, -20, 6, false, 2.5f, 60, 0.35f, sounds::nailBlow},
    {S::PumpStroke, "stroke of the pump", G::Ships, -23, 4, false, 3, 45, 0.2f, sounds::pumpStroke},
    {S::ShipBell, "ship's bell", G::Ships, -19, 1, false, 7, 160, 0.4f, sounds::shipBell},
    {S::BellStroke, "stroke of the ship's bell", G::Ships, -19, 3, false, 9, 250, 0.4f, sounds::bellStroke},
    {S::CannonFire, "cannon", G::Ships, -9, 4, false, 25, 1400, 0.45f, sounds::cannonFire},
    {S::CannonLoad, "ramming a cannon", G::Ships, -22, 5, false, 3, 50, 0.25f, sounds::cannonLoad},

    {S::StepWood, "step on wood", G::People, -26, 9, false, 2, 45, 0.35f, sounds::stepWood},
    {S::StepSand, "step on sand", G::People, -29, 9, false, 2, 30, 0.02f, sounds::stepSand},
    {S::StepGrass, "step on grass", G::People, -29, 9, false, 2, 30, 0.02f, sounds::stepGrass},
    {S::StepStone, "step on stone", G::People, -28, 9, false, 2, 40, 0.2f, sounds::stepStone},
    {S::StepWater, "wading", G::People, -25, 7, false, 2, 45, 0.05f, sounds::stepWater},
    {S::Land, "landing", G::People, -22, 4, false, 2, 45, 0.3f, sounds::land},
    {S::Bump, "bumping into something", G::People, -25, 4, false, 2, 30, 0.25f, sounds::bump},
    {S::Swim, "swimming", G::People, -27, 6, false, 2, 45, 0.05f, sounds::swim},
    {S::Ladder, "climbing", G::People, -26, 5, false, 2, 40, 0.2f, sounds::ladder},

    {S::Dig, "digging", G::People, -23, 6, false, 2.5f, 60, 0.05f, sounds::dig},
    {S::Paper, "unrolling a map", G::People, -30, 4, false, 1.5f, 20, 0.05f, sounds::paper},
    {S::Cluck, "hen", G::People, -27, 5, false, 2, 35, 0.08f, sounds::cluck},
    {S::Mumble, "somebody talking", G::People, -27, 9, false, 2, 32, 0.15f, sounds::mumble},
    {S::Coins, "coins", G::People, -25, 4, false, 2, 40, 0.15f, sounds::coins},
    {S::ChestThud, "chest set down", G::People, -20, 5, false, 3, 70, 0.3f, sounds::chestThud},
    {S::Discovery, "treasure found", G::People, -20, 1, false, 8, 120, 0.4f, sounds::discovery},
    {S::Hail, "shout from a lookout", G::People, -19, 5, false, 6, 170, 0.35f, sounds::hail},
    {S::Pluck, "picking a fruit", G::People, -26, 6, false, 1.5f, 20, 0.05f, sounds::pluck},

    {S::MusketFire, "musket", G::People, -13, 5, false, 12, 700, 0.45f, sounds::musketFire},
    {S::BlunderbussFire, "blunderbuss", G::People, -11, 4, false, 14, 800, 0.45f, sounds::blunderbussFire},
    {S::GunLoad, "loading a gun", G::People, -26, 6, false, 2, 30, 0.15f, sounds::gunLoad},
    {S::BowDraw, "drawing a bow", G::People, -29, 5, false, 2, 25, 0.10f, sounds::bowDraw},
    {S::BowLoose, "bowstring", G::People, -22, 6, false, 3, 80, 0.20f, sounds::bowLoose},
    {S::ArrowHit, "arrow striking home", G::People, -21, 6, false, 3, 90, 0.25f, sounds::arrowHit},
    {S::BallHit, "ball striking", G::People, -20, 6, false, 3, 100, 0.25f, sounds::ballHit},
    {S::BladeSwing, "blade through the air", G::People, -26, 6, false, 2, 30, 0.05f, sounds::bladeSwing},
    {S::BladeHit, "blade striking", G::People, -19, 6, false, 3, 70, 0.30f, sounds::bladeHit},
    {S::BladeDrawn, "drawing a blade", G::People, -27, 4, false, 2, 30, 0.20f, sounds::bladeDrawn},

    {S::Flush, "flushing", G::People, -22, 2, false, 2.5f, 45, 0.25f, sounds::flush},
    {S::Snore, "snoring", G::People, -27, 5, false, 1.5f, 16, 0.12f, sounds::snore},
    {S::Bite, "biting into an apple", G::People, -29, 4, false, 1.5f, 18, 0.1f, sounds::bite},
    {S::Gulp, "drinking", G::People, -31, 3, false, 1.5f, 14, 0.1f, sounds::gulp},
    {S::Clack, "wood on wood", G::People, -27, 5, false, 2, 28, 0.2f, sounds::clack},
    {S::Piano, "piano", G::People, -20, 1, true, 3, 75, 0.3f, sounds::piano},
    {S::Gramophone, "gramophone", G::People, -22, 1, true, 3, 60, 0.25f, sounds::gramophone},
    {S::Concertina, "concertina", G::People, -25, 4, true, 3, 80, 0.2f, sounds::concertina},

    {S::RodSwish, "casting a line", G::People, -26, 4, false, 2, 35, 0.05f, sounds::rodSwish},
    {S::Plop, "bobber", G::People, -25, 5, false, 5, 60, 0.1f, sounds::plop},
    {S::ReelClicks, "reel", G::People, -29, 1, true, 1.5f, 22, 0.05f, sounds::reelClicks},
    {S::LineSnap, "line breaking", G::People, -21, 3, false, 2.5f, 50, 0.2f, sounds::lineSnap},
    {S::CatchTune, "a catch", G::People, -23, 1, false, 5, 60, 0.3f, sounds::catchTune},
    {S::Sizzle, "frying", G::People, -28, 1, true, 1.5f, 18, 0.05f, sounds::sizzle},

    {S::Gull, "seagull", G::Wildlife, -19, 9, false, 12, 330, 0.35f, sounds::gull},
    {S::Songbird, "songbird", G::Wildlife, -24, 12, false, 8, 150, 0.35f, sounds::songbird},
    {S::Parrot, "parrot", G::Wildlife, -22, 6, false, 10, 220, 0.4f, sounds::parrot},
    {S::Crickets, "crickets", G::Wildlife, -38, 1, true, 0, 0, 0.0f, sounds::crickets},
    {S::Cicadas, "cicadas", G::Wildlife, -41, 1, true, 0, 0, 0.0f, sounds::cicadas},
    {S::Frog, "frog", G::Wildlife, -27, 6, false, 5, 90, 0.25f, sounds::frog},
    {S::Owl, "owl", G::Wildlife, -25, 3, false, 12, 260, 0.7f, sounds::owl},
    {S::Sheep, "sheep", G::Wildlife, -21, 6, false, 6, 150, 0.2f, sounds::sheep},
    {S::Bees, "bees", G::Wildlife, -30, 1, true, 1.0f, 16, 0.0f, sounds::bees},

    {S::Fire, "crackling fire", G::Villages, -25, 2, true, 1.6f, 32, 0.1f, sounds::fire},
    {S::CatPurr, "purring cat", G::Villages, -34, 1, true, 0.7f, 7, 0.0f, sounds::catPurr},

    {S::Rumble, "rumbling volcano", G::Wildlife, -14, 3, false, 180, 1500, 0.3f, sounds::rumble},
    {S::LavaBubble, "bubbling lava", G::Wildlife, -25, 2, true, 3, 60, 0.1f, sounds::lavaBubble},
    {S::Penguin, "penguin", G::Wildlife, -23, 6, false, 5, 130, 0.25f, sounds::penguin},
    {S::Seal, "seal", G::Wildlife, -21, 5, false, 7, 200, 0.35f, sounds::seal},
    {S::WhaleBlow, "whale breathing out", G::Wildlife, -17, 5, false, 22, 650, 0.25f, sounds::whaleBlow},
    {S::WhaleSong, "whale song", G::Wildlife, -22, 7, false, 90, 1400, 0.9f, sounds::whaleSong},
    {S::DolphinCall, "dolphin", G::Wildlife, -26, 9, false, 7, 170, 0.3f, sounds::dolphinCall},
    {S::Gasp, "coming up for air", G::People, -23, 4, false, 2, 45, 0.2f, sounds::gasp},
    {S::Bubbles, "bubbles", G::People, -29, 5, false, 2, 30, 0.1f, sounds::breathBubbles},
    {S::Goat, "goat", G::Wildlife, -22, 6, false, 5, 120, 0.2f, sounds::goat},
    {S::Cow, "cow", G::Wildlife, -20, 4, false, 7, 190, 0.25f, sounds::cow},
    {S::Meow, "cat", G::People, -25, 6, false, 3, 50, 0.1f, sounds::meow},
    {S::Bark, "dog", G::People, -21, 5, false, 5, 130, 0.2f, sounds::bark},
    {S::Fiddle, "fiddle", G::People, -25, 4, true, 3, 85, 0.25f, sounds::fiddle},
    {S::Whistle, "tin whistle", G::People, -28, 4, true, 3, 90, 0.3f, sounds::whistle},
    {S::HandDrum, "hand drum", G::People, -26, 4, true, 3, 85, 0.25f, sounds::handDrum},
    {S::Howl, "howling dog", G::People, -24, 3, false, 5, 120, 0.3f, sounds::howl},
}};
constexpr bool inOrder() {
    for (size_t i = 0; i < kSounds.size(); ++i)
        if (kSounds[i].id != static_cast<Sound>(i)) return false;
    return true;
}
static_assert(inOrder(), "kSounds must list the sounds in the order of the enum");
} // namespace

const SoundDef& soundDef(Sound id) { return kSounds[static_cast<size_t>(id)]; }

} // namespace ocean
