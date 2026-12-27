#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// The fish in the sea. To add one:
//   1. name it in FishKind,
//   2. give it a row in FishType.cpp, in the same order: where it lives, how big it gets, how it fights,
//   3. draw it in world/meshes/Fish.cpp.
// It then swims about (Shoals), can be caught, carried, cooked, stowed, sold, and has its page in the book.
namespace ocean {

enum class FishKind : uint8_t {
    Sardine, Clownfish, Butterflyfish, Mackerel, Parrotfish, Snapper, Pufferfish, Flounder, Cod, Salmon, Moonfish, Squid,
    Barracuda, Dolphinfish, Anglerfish, EagleRay, Grouper, Tuna, Swordfish, GoldenSailfish,
    // Not in any book but ours
    LostSole, Duckfish, Gentlefish, Bananafish, Discofish, Breadfish, Catfish,
    Count
};
inline constexpr size_t kFishKindCount = static_cast<size_t>(FishKind::Count);

enum class Waters : uint8_t { Shore = 1, Deep = 2, Both = 3 };
enum class Climate : uint8_t { Any, Warm, Cold };
enum class Hours : uint8_t { Any, Day, Night };

struct FishType {
    const char* id;
    const char* name;    // with its article
    float least, most;   // kg
    float length;        // metres, of the biggest
    uint16_t value;      // gold, for one of middling size
    float common;        // how often one meets it, 1 = usual
    float fight;         // strength for its weight, 1 = usual
    float speed;         // m/s when it bolts
    float depth;         // it swims about this far down; more than 50: on the bottom
    uint8_t shoalLeast, shoalMost;
    Waters waters;
    Climate climate;
    Hours hours;
    bool trolls;         // chases a bobber that is towed along
    bool leaps;          // out of the water, when hooked
    bool silly;
    uint32_t color, second; // 0xRRGGBB, for its picture in the book
    const char* where;   // a hint for those who haven't caught it
    const char* remark;  // for those who have
};
const FishType& fishType(FishKind kind);

enum class Doneness : uint8_t { Raw, Cooked, Burnt };
inline constexpr size_t kDonenessCount = 3;

// A caught fish is an item; ItemState::worth says how heavy it is and whether it has been cooked.
uint16_t packFish(float kg, Doneness done = Doneness::Raw);
float fishWeight(uint16_t worth);
Doneness fishDone(uint16_t worth);

float middlingWeight(FishKind kind);
constexpr float fishLies(FishKind k) { return k == FishKind::Flounder || k == FishKind::EagleRay || k == FishKind::LostSole ? 0.0f : 1.5707963f; } // how far it is turned over when it is out of the water
float fishLength(FishKind kind, float kg);   // metres
float fishStrength(FishKind kind, float kg); // newtons it can pull with at its best
uint16_t fishPrice(FishKind kind, uint16_t worth); // gold
float cookingSeconds(float kg);              // until it is done
std::string fishName(FishKind kind, uint16_t worth); // "a grilled cod"
std::string weightText(float kg);            // "3.2 kg"

struct FishWaters {
    float depth = 26.0f;  // of the water, metres
    float warmth = 0.5f;  // 0 = off a temperate island, 1 = off a tropical one
    bool night = false;
};
float presence(FishKind kind, const FishWaters& habitat); // 0 = never there

} // namespace ocean
