#include "engine/boats/Shipyard.hpp"

#include <algorithm>

namespace ocean {

namespace {

// Same order as kPaints in shaders/mesh.frag
constexpr std::array<LookChoice, 12> paints(const char* first, uint16_t price) {
    return {{{"built", first, 0, {0.70f, 0.64f, 0.51f}},
             {"white", "White", price, {0.80f, 0.79f, 0.75f}},
             {"crimson", "Crimson", price, {0.46f, 0.035f, 0.03f}},
             {"rust", "Rust red", price, {0.42f, 0.13f, 0.05f}},
             {"saffron", "Saffron", price, {0.74f, 0.40f, 0.05f}},
             {"forest", "Forest green", price, {0.05f, 0.19f, 0.07f}},
             {"teal", "Teal", price, {0.03f, 0.28f, 0.28f}},
             {"sky", "Sky blue", price, {0.20f, 0.45f, 0.68f}},
             {"navy", "Navy blue", price, {0.025f, 0.06f, 0.20f}},
             {"plum", "Plum", price, {0.21f, 0.05f, 0.24f}},
             {"rose", "Rose", price, {0.75f, 0.27f, 0.36f}},
             {"black", "Black", price, {0.025f, 0.025f, 0.03f}}}};
}
constexpr std::array<LookChoice, 4> kWheels{{{"built", "Oak, as she was built", 0, {0.27f, 0.15f, 0.07f}},
                                             {"brass", "Brass-bound mahogany", 120, {0.30f, 0.07f, 0.03f}},
                                             {"iron", "Black iron", 90, {0.05f, 0.05f, 0.06f}},
                                             {"gilded", "White and gold", 220, {0.74f, 0.70f, 0.60f}}}};
constexpr auto kSails = paints("As she was built", 60);
constexpr std::array<LookChoice, 6> kPatterns{{{"plain", "Plain", 0}, {"stripes", "Stripes", 50}, {"bands", "Bands", 50}, {"slant", "Slanting stripes", 70}, {"chequers", "Chequers", 80}, {"dots", "Dots", 80}}};
constexpr auto kSecond = paints("Linen", 30);
constexpr auto kFlags = paints("As she was built", 25);
constexpr std::array<LookChoice, 6> kLanterns{{{"built", "Amber", 0, {1.0f, 0.60f, 0.28f}},
                                               {"white", "White", 40, {1.0f, 0.88f, 0.70f}},
                                               {"red", "Red", 40, {1.0f, 0.16f, 0.08f}},
                                               {"green", "Green", 40, {0.25f, 1.0f, 0.38f}},
                                               {"blue", "Blue", 40, {0.28f, 0.55f, 1.0f}},
                                               {"violet", "Violet", 40, {0.72f, 0.32f, 1.0f}}}};
constexpr auto kBoatPaints = paints("White, as she was built", 20);

float code(uint8_t paint) { return paint ? -static_cast<float>(paint) : 0.0f; }

} // namespace

const char* partName(LookPart part) {
    constexpr std::array<const char*, kLookParts> kNames{"Steering wheel", "Sails", "Pattern", "Its colour", "Flags", "Lanterns", "Rowing boats"};
    return kNames[static_cast<size_t>(part)];
}

std::span<const LookChoice> choices(LookPart part) {
    switch (part) {
    case LookPart::Wheel: return kWheels;
    case LookPart::SailColour: return kSails;
    case LookPart::SailPattern: return kPatterns;
    case LookPart::PatternColour: return kSecond;
    case LookPart::Flag: return kFlags;
    case LookPart::Lanterns: return kLanterns;
    case LookPart::BoatPaint: return kBoatPaints;
    case LookPart::Count: break;
    }
    return {};
}

const RefitType& refitType(Refit refit) {
    static constexpr std::array<RefitType, kRefitCount> kTypes{{
        {"oars", "Spruce oars", "Long and light: a stronger stroke", 70},
        {"copper", "Coppered bottom", "Smooth and clean: she glides faster", 110},
        {"keel", "Deeper keel", "Rolls less in a sea, and turns quicker", 60},
        {"lantern", "Bow lantern", "Lights the way ashore at night", 35},
        {"helmets", "Diving helmets", "One for everybody: more than three times as long under water", 160},
    }};
    return kTypes[static_cast<size_t>(refit)];
}

bool Shipyard::sound() const {
    for (size_t i = 0; i < kLookParts; ++i)
        if (look[i] >= choices(static_cast<LookPart>(i)).size()) return false;
    return boats <= kMostExtraBoats && refits < 1u << kRefitCount;
}

float Shipyard::sailCode() const { return static_cast<float>(chosen(LookPart::SailColour) + 16 * chosen(LookPart::PatternColour) + 256 * chosen(LookPart::SailPattern)); }
float Shipyard::flagCode() const { return code(chosen(LookPart::Flag)); }

float boatCode(uint8_t refit, const Shipyard& yard) {
    if (!(refit & kCrewsOwn)) return 0.0f;
    return code(yard.chosen(LookPart::BoatPaint)) - (fitted(refit, Refit::Copper) ? 16.0f : 0.0f);
}

} // namespace ocean
