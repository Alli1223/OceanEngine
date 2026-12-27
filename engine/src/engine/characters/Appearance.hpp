#pragma once

#include "engine/characters/PartBuilder.hpp"
#include "engine/characters/Rig.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What somebody looks like: a choice for each Feature. Players make it in front of the mirror
// (LookEditor), villagers get theirs from their calling (Outfits.hpp); it is sent and stored as
// a handful of bits. To add a hair style, a hat and so on: name it in the table in
// Appearance.cpp, and model it in parts/. A new kind of thing to choose is a new Feature.
namespace ocean {

enum class Feature : uint8_t {
    Skin, Height, Weight, Shoulders, Figure,
    Eyes, EyeColour, Brows, Nose, Mouth, Marks, Eyewear, Earring,
    Hair, HairColour, Beard,
    Hat, HatDye, Neck, NeckDye,
    Top, TopDye, Over, OverDye, Bottom, BottomDye, Shoes, ShoeDye,
    Count
};
inline constexpr size_t kFeatureCount = static_cast<size_t>(Feature::Count);

enum class LookTab : uint8_t { Body, Face, Hair, Clothes, Count };
struct FeatureInfo {
    enum class Kind : uint8_t { Choice, Colour, Amount };
    const char* name;
    LookTab tab;
    Kind kind;
    std::vector<const char*> choices; // Choice
    std::vector<glm::vec3> colours;   // Colour, linear
    size_t count() const { return kind == Kind::Choice ? choices.size() : kind == Kind::Colour ? colours.size() : kSteps; }
    static constexpr size_t kSteps = 13; // of an Amount; the middle one is ordinary
};
const FeatureInfo& featureInfo(Feature f);

struct Appearance {
    std::array<uint8_t, kFeatureCount> chosen{};
    uint8_t& operator[](Feature f) { return chosen[static_cast<size_t>(f)]; }
    uint8_t operator[](Feature f) const { return chosen[static_cast<size_t>(f)]; }
    float amount(Feature f) const { return static_cast<float>((*this)[f]) / static_cast<float>(FeatureInfo::kSteps - 1) * 2.0f - 1.0f; } // -1..1
    bool operator==(const Appearance&) const = default;

    static Appearance ordinary();            // everything in the middle
    static Appearance random(uint32_t seed); // a sailor
};

// Whatever comes in from outside is made valid.
inline constexpr size_t kLookBytes = 14;
std::array<uint8_t, kLookBytes> packed(const Appearance& look);
Appearance unpacked(std::span<const uint8_t> bytes);
std::string toText(const Appearance& look); // hexadecimal, for files
std::optional<Appearance> fromText(std::string_view text);

// How it is put together
Build buildOf(const Appearance& look);
float heightOf(const Appearance& look); // the scale of the whole person
std::array<glm::vec4, static_cast<size_t>(Paint::Count)> paintsOf(const Appearance& look);
void partsOf(const Appearance& look, std::vector<uint16_t>& out); // indices into characterParts()

// Worked out once for a look
struct Dressed {
    Dressed() : Dressed(Appearance::ordinary()) {}
    explicit Dressed(const Appearance& a) : look(a), build(buildOf(a)), height(heightOf(a)), paints(paintsOf(a)) { partsOf(a, parts); }
    Appearance look;
    Build build;
    float height;
    std::array<glm::vec4, static_cast<size_t>(Paint::Count)> paints;
    std::vector<uint16_t> parts;
};

struct CharacterPart {
    std::string id;
    std::function<void(PartBuilder&)> build;
};
const std::vector<CharacterPart>& characterParts();
std::optional<uint16_t> partIndex(std::string_view id);
CharacterMesh buildPart(size_t part, int lod);
inline constexpr int kCharacterLods = 3;

// parts/
using PartList = std::vector<CharacterPart>;
void addBodies(PartList& list);
void addFaces(PartList& list);
void addHair(PartList& list);
void addHats(PartList& list);
void addClothes(PartList& list);

} // namespace ocean
