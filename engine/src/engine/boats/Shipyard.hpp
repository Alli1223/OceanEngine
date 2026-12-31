#pragma once

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

// What a harbour master sells: more rowing boats and better ones, and another look for the ship.
// The crew shares it all, whichever ship they sail. What has been paid for once can be put back
// for nothing. To add a choice or a refit: a row in Shipyard.cpp, at the end of its table.
namespace ocean {

// The parts of a ship whose looks can be changed; the last one is for the rowing boats.
enum class LookPart : uint8_t { Wheel, SailColour, SailPattern, PatternColour, Flag, Lanterns, BoatPaint, Count };
inline constexpr size_t kLookParts = static_cast<size_t>(LookPart::Count);
inline constexpr size_t kMostChoices = 16; // of a part

struct LookChoice {
    const char *id, *name;
    uint16_t price;        // the first of each part is as the ship was built, and free
    glm::vec3 color{0.0f}; // linear. Those of sails, flags and boats are also in shaders/mesh.frag (kPaints), by number
};
const char* partName(LookPart part);
std::span<const LookChoice> choices(LookPart part);

enum class Refit : uint8_t { Oars, Copper, Keel, Lantern, Helmets, Count }; // of all the crew's rowing boats, and what lies ready in them
inline constexpr size_t kRefitCount = static_cast<size_t>(Refit::Count);
struct RefitType {
    const char *id, *name, *words;
    uint16_t price;
};
const RefitType& refitType(Refit refit);

inline constexpr uint8_t kMostExtraBoats = 3; // besides those she came with
inline constexpr uint16_t kBoatPrice = 90;

struct Shipyard {
    std::array<uint8_t, kLookParts> look{};
    std::array<uint16_t, kLookParts> owned{}; // bit by choice; the first needs none
    uint8_t refits = 0;                       // bit by Refit
    uint8_t boats = 0;                        // bought

    uint8_t chosen(LookPart part) const { return look[static_cast<size_t>(part)]; }
    bool has(LookPart part, size_t choice) const { return choice == 0 || (choice < kMostChoices && (owned[static_cast<size_t>(part)] >> choice & 1)); }
    bool has(Refit refit) const { return refits >> static_cast<int>(refit) & 1; }
    bool sound() const; // every number is one of the tables

    // For PropInstance::params, read by shaders/mesh.frag
    float sailCode() const; // a whole number, to be added to w: 0 = as made
    float flagCode() const; // y, negative; 0 = as made
};

// In one byte of an order (items/Adventure.hpp)
constexpr uint8_t lookOf(LookPart part, size_t choice) { return static_cast<uint8_t>(static_cast<size_t>(part) << 4 | (choice & 15)); }

// BoatState::refit of a rowing boat: her refits, and whether she is the crew's own
inline constexpr uint8_t kCrewsOwn = 0x80;
constexpr bool fitted(uint8_t refit, Refit what) { return refit >> static_cast<int>(what) & 1; }
float boatCode(uint8_t refit, const Shipyard& yard); // like flagCode(), for her hull

} // namespace ocean
