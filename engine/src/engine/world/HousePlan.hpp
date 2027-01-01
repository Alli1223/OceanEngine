#pragma once

#include "engine/world/HouseType.hpp"

#include <cstdint>

// What people add to a house of theirs: a room at either end and behind it, and more floors. The
// result is a HouseType of its own, worked out from the one it was, so that its walls, lamps,
// rooms and mesh follow like those of any other. Each gets two of the PropKinds from
// PropKind::PlannedHouse on, the first time anybody asks for it; the renderer makes its mesh when
// it first sees one. Houses are never forgotten again, so pointers to them stay good.
namespace ocean {

enum class Annex : uint8_t { None, Room, Bedroom, Washroom, Count };
enum class AnnexSide : uint8_t { Left, Right, Back, Count };
const char* annexName(Annex annex);
inline constexpr int kMostFloors = 3;     // in all
inline constexpr float kAnnexDepth = 2.9f; // metres

// Two bits for each side, and two for the floors on top: small enough to send and save as it is
struct HousePlan {
    uint8_t code = 0;

    Annex annex(AnnexSide side) const { return static_cast<Annex>(code >> 2 * static_cast<int>(side) & 3); }
    int floors() const { return code >> 6; }
    HousePlan with(AnnexSide side, Annex annex) const {
        const int shift = 2 * static_cast<int>(side);
        return {static_cast<uint8_t>((code & ~(3 << shift)) | static_cast<int>(annex) << shift)};
    }
    HousePlan withFloors(int floors) const { return {static_cast<uint8_t>((code & 0x3f) | (floors & 3) << 6)}; }
    bool operator==(const HousePlan&) const = default;
};
bool extendable(const HouseType& house);            // a home that has not been added to yet
bool possible(const HouseType& house, HousePlan plan); // not too many floors
glm::vec2 planShift(HousePlan plan);                // from the middle of the house as it was to the middle it has now, in its own space

HouseType extended(const HouseType& house, HousePlan plan); // works it out
// The same, kept for good. Null if there is no more room for houses of this kind: then it has to stay as it is.
const HouseType* planned(const HouseType& house, HousePlan plan);

constexpr bool isPlanned(PropKind kind) { return kind >= PropKind::PlannedHouse && kind <= PropKind::PlannedHouseLast; }
const HouseType* plannedHouse(PropKind outside); // null if nobody has asked for that one yet

// Does something of that size run into the walls, the stairs or the furniture of the house itself? at: in its space
bool runsInto(const HouseType& house, glm::vec3 at, float yaw, glm::vec3 half);

} // namespace ocean
