#include "engine/fishing/FishType.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string_view>

namespace ocean {

namespace {
using W = Waters;
using C = Climate;
using H = Hours;
constexpr bool yes = true, no = false;
// clang-format off
constexpr std::array<FishType, kFishKindCount> kFish{{
    // id               name                      least  most   length value common fight speed depth shoal  waters    climate  hours     trolls leaps silly
    {"sardine",         "a sardine",              0.1f,  0.3f,  0.26f,   3,  1.40f, 0.7f, 2.2f, 0.9f,  6, 10, W::Both,  C::Any,  H::Any,   no,  no,  no,  0x6f93ab, 0xdfe8ec, "In shoals, everywhere",              "Best enjoyed by the dozen."},
    {"clownfish",       "a clownfish",            0.1f,  0.4f,  0.24f,   8,  1.00f, 0.8f, 1.5f, 1.1f,  3,  5, W::Shore, C::Warm, H::Any,   no,  no,  no,  0xf07818, 0xffffff, "Off tropical beaches",               "It knows one joke, and it is about an anemone."},
    {"butterflyfish",   "a butterflyfish",        0.2f,  0.9f,  0.32f,  10,  0.80f, 0.8f, 1.5f, 1.2f,  2,  4, W::Shore, C::Warm, H::Day,   no,  no,  no,  0xf6cf2a, 0x20202a, "Off tropical beaches, by day",       "Flutters even when it is standing still."},
    {"mackerel",        "a mackerel",             0.4f,  2.5f,  0.55f,   8,  1.30f, 1.1f, 3.5f, 1.1f,  5,  9, W::Both,  C::Any,  H::Any,   yes, no,  no,  0x2f7f86, 0xd8e4e0, "In shoals. It chases a towed bobber", "Holy smoke. Smoked, preferably."},
    {"parrotfish",      "a parrotfish",           1.0f,  7.0f,  0.70f,  18,  0.80f, 1.0f, 2.0f, 1.5f,  1,  3, W::Shore, C::Warm, H::Day,   no,  no,  no,  0x23a89a, 0xf07fa4, "Off tropical beaches, by day",       "Repeats everything you say, but under water."},
    {"snapper",         "a red snapper",          1.0f,  9.0f,  0.80f,  20,  0.90f, 1.1f, 2.5f, 1.8f,  2,  4, W::Both,  C::Warm, H::Any,   no,  no,  no,  0xc8402e, 0xf2b8a0, "In warm waters",                     "Mind your fingers. The clue is in the name."},
    {"pufferfish",      "a pufferfish",           0.5f,  3.0f,  0.42f,  15,  0.60f, 0.6f, 1.0f, 1.2f,  1,  1, W::Shore, C::Any,  H::Any,   no,  no,  no,  0xe8c04a, 0xfbf2d8, "Near the shore, on its own",         "Takes everything personally."},
    {"flounder",        "a flounder",             0.5f,  5.0f,  0.60f,  14,  0.90f, 0.7f, 1.2f, 99.f,  1,  2, W::Shore, C::Cold, H::Any,   no,  no,  no,  0x8a7048, 0xe6d8b8, "On the sand, off temperate islands", "Both eyes on you. On the same side."},
    {"cod",             "a cod",                  2.0f,  16.f,  1.10f,  22,  1.10f, 0.9f, 1.8f, 2.2f,  2,  4, W::Both,  C::Cold, H::Any,   no,  no,  no,  0x8d8f5a, 0xe9e6cf, "In cooler waters",                   "Goes with chips, once somebody invents them."},
    {"salmon",          "a salmon",               3.0f,  15.f,  1.05f,  34,  0.80f, 1.3f, 3.5f, 1.3f,  2,  5, W::Both,  C::Cold, H::Any,   yes, yes, no,  0x7a8f9c, 0xf08a70, "In cooler waters. It chases what moves", "Was on its way somewhere important."},
    {"moonfish",        "a moonfish",             3.0f,  14.f,  0.80f,  45,  0.90f, 0.9f, 1.6f, 1.2f,  1,  3, W::Both,  C::Any,  H::Night, no,  no,  no,  0xb8d4ff, 0xf4f8ff, "At night. Look for a pale glow",      "Full, waxing or waning, depending on dinner."},
    {"squid",           "a squid",                1.0f,  12.f,  1.00f,  30,  0.90f, 0.8f, 2.2f, 1.6f,  1,  3, W::Deep,  C::Any,  H::Night, no,  no,  no,  0xd8687c, 0xf6c6c0, "In deep water, at night",            "Ten arms and still it couldn't let go of the bait."},
    {"barracuda",       "a barracuda",            4.0f,  25.f,  1.50f,  42,  0.80f, 1.3f, 5.0f, 1.3f,  1,  2, W::Both,  C::Warm, H::Any,   yes, no,  no,  0x7e929c, 0xe4ecee, "In warm waters. It chases what moves", "All teeth and no manners."},
    {"dolphinfish",     "a golden dorado",        5.0f,  22.f,  1.30f,  55,  0.80f, 1.3f, 5.0f, 1.1f,  1,  3, W::Deep,  C::Warm, H::Day,   yes, yes, no,  0x35a85e, 0xf2d13c, "Behind a ship under way, off tropical islands", "Dressed for a party nobody told you about."},
    {"anglerfish",      "an anglerfish",          4.0f,  24.f,  0.90f,  70,  0.60f, 1.0f, 1.5f, 2.2f,  1,  1, W::Deep,  C::Any,  H::Night, no,  no,  no,  0x4a3a4a, 0xffe27a, "A light in deep water, at night",     "It was fishing too. You were quicker."},
    {"eagle-ray",       "an eagle ray",           12.f,  90.f,  2.00f,  85,  0.50f, 0.9f, 2.4f, 1.6f,  1,  2, W::Both,  C::Any,  H::Any,   no,  no,  no,  0x34507a, 0xf0f0ea, "Gliding by, nearly anywhere",         "Flies better than most birds."},
    {"grouper",         "a giant grouper",        15.f,  140.f, 1.90f,  110, 0.50f, 0.9f, 1.8f, 2.4f,  1,  1, W::Both,  C::Warm, H::Any,   no,  no,  no,  0x7a5c44, 0xc8a884, "In warm waters. Bring a strong rod",  "Looks exactly like the harbour master."},
    {"tuna",            "a bluefin tuna",         25.f,  220.f, 2.30f,  190, 0.22f, 1.15f, 6.0f, 1.8f, 2,  4, W::Deep,  C::Any,  H::Any,   yes, no,  no,  0x24406e, 0xe2e8ee, "Behind a ship under way, in deep water", "Has never stopped swimming. Until now."},
    {"swordfish",       "a swordfish",            40.f,  280.f, 3.20f,  260, 0.35f, 1.2f, 6.5f, 1.6f,  1,  1, W::Deep,  C::Any,  H::Any,   yes, yes, no,  0x3c4a72, 0xc8d2de, "Behind a ship under way, in deep water", "En garde."},
    {"golden-sailfish", "the golden sailfish",    30.f,  90.f,  2.60f,  600, 0.06f, 1.35f, 7.0f, 1.0f, 1,  1, W::Deep,  C::Any,  H::Any,   yes, yes, no,  0xf0b428, 0xfff0b0, "They say there is one. They say a lot", "Songs will be sung. Get somebody else to sing them."},

    {"lost-sole",       "a lost sole",            0.4f,  2.0f,  0.45f,  12,  0.35f, 0.6f, 1.0f, 99.f,  1,  1, W::Shore, C::Any,  H::Any,   no,  no,  yes, 0x7a4a28, 0xd8b080, "On the bottom, looking for its other half", "Size nine. Somewhere there is a left one."},
    {"duckfish",        "a quackerel",            1.0f,  4.0f,  0.50f,  28,  0.30f, 1.0f, 2.0f, 0.7f,  1,  3, W::Both,  C::Any,  H::Any,   no,  yes, yes, 0xffd42a, 0xf08a1e, "Keeps company with rubber ducks",    "If it swims like a duck and quacks like a duck, check for gills."},
    {"gentlefish",      "a distinguished gentlefish", 2.0f, 9.0f, 0.70f, 60, 0.25f, 0.8f, 1.6f, 1.2f, 1,  1, W::Both,  C::Any,  H::Any,   no,  no,  yes, 0x5a6a84, 0x18181e, "Moves in better circles",            "\"I say. Would you mind awfully putting one back?\""},
    {"bananafish",      "a bananafish",           0.5f,  2.0f,  0.42f,  22,  0.30f, 0.9f, 2.0f, 1.0f,  3,  5, W::Shore, C::Warm, H::Any,   no,  no,  yes, 0xf8d838, 0x7a5a20, "In bunches, off tropical beaches",   "Do not leave it lying on deck. Somebody will slip."},
    {"discofish",       "a disco fish",           1.0f,  5.0f,  0.50f,  65,  0.25f, 1.1f, 2.5f, 1.1f,  1,  2, W::Both,  C::Any,  H::Night, no,  yes, yes, 0xe050c8, 0x40e0e0, "At night, when the music starts",    "Stayin' alive. Well."},
    {"breadfish",       "a loaf fish",            0.5f,  2.0f,  0.40f,  16,  0.30f, 0.6f, 1.2f, 0.6f,  1,  2, W::Both,  C::Any,  H::Any,   no,  no,  yes, 0xc88a48, 0xf0d8a8, "Near the surface: it floats",        "Comes with its own sandwich."},
    {"catfish",         "a catfish",              2.0f,  12.f,  0.90f,  40,  0.30f, 1.0f, 2.0f, 1.3f,  1,  2, W::Both,  C::Any,  H::Any,   no,  no,  yes, 0xe08a3a, 0xfff0dc, "Comes when it likes",                "Purrs. Will not look at you."},
}};
// clang-format on
constexpr float kKgPerUnit = 0.02f;
constexpr uint16_t kWeightBits = 0x3fff;
} // namespace

const FishType& fishType(FishKind kind) { return kFish[std::min(static_cast<size_t>(kind), kFishKindCount - 1)]; }

uint16_t packFish(float kg, Doneness done) {
    const auto units = static_cast<uint16_t>(std::clamp(std::lround(kg / kKgPerUnit), 1l, static_cast<long>(kWeightBits)));
    return static_cast<uint16_t>(units | static_cast<uint16_t>(static_cast<uint16_t>(done) << 14));
}
float fishWeight(uint16_t worth) { return kKgPerUnit * static_cast<float>(std::max<uint16_t>(worth & kWeightBits, 1)); }
Doneness fishDone(uint16_t worth) { return static_cast<Doneness>(std::min(worth >> 14, 2)); }

float middlingWeight(FishKind kind) { return std::sqrt(fishType(kind).least * fishType(kind).most); }
float fishLength(FishKind kind, float kg) { return fishType(kind).length * std::cbrt(kg / fishType(kind).most); }
float fishStrength(FishKind kind, float kg) { return 13.0f * std::pow(kg, 0.58f) * fishType(kind).fight; }
float cookingSeconds(float kg) { return std::clamp(3.5f + 1.6f * std::sqrt(kg), 4.0f, 14.0f); }

uint16_t fishPrice(FishKind kind, uint16_t worth) {
    const Doneness done = fishDone(worth);
    if (done == Doneness::Burnt) return 1;
    const float price = static_cast<float>(fishType(kind).value) * std::pow(fishWeight(worth) / middlingWeight(kind), 0.7f) * (done == Doneness::Cooked ? 1.3f : 1.0f);
    return static_cast<uint16_t>(std::max(std::lround(price), 1l));
}

std::string fishName(FishKind kind, uint16_t worth) {
    const std::string name = fishType(kind).name;
    const char* how = fishDone(worth) == Doneness::Cooked ? "grilled " : fishDone(worth) == Doneness::Burnt ? "burnt " : nullptr;
    if (!how) return name;
    const std::string rest = name.substr(name.find(' ') + 1);
    return (name.starts_with("the ") ? std::string("the ") : std::string("a ")) + how + rest;
}
std::string weightText(float kg) { return kg < 9.95f ? std::format("{:.1f} kg", static_cast<double>(kg)) : std::format("{:.0f} kg", static_cast<double>(kg)); }

float presence(FishKind kind, const FishWaters& at) {
    const FishType& f = fishType(kind);
    if (at.depth < 1.3f || (f.hours == Hours::Night && !at.night) || (f.hours == Hours::Day && at.night)) return 0.0f;
    const bool deep = at.depth > 9.0f;
    if (!(static_cast<int>(f.waters) & static_cast<int>(deep ? Waters::Deep : Waters::Shore))) return 0.0f;
    if (!deep && f.length > 0.6f * at.depth) return 0.0f; // it would run aground
    const float climate = f.climate == Climate::Warm ? at.warmth : f.climate == Climate::Cold ? 1.0f - at.warmth : 1.0f;
    return climate < 0.1f ? 0.0f : f.common * climate * (f.hours == Hours::Night ? 1.6f : 1.0f);
}

} // namespace ocean
