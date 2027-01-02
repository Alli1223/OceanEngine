#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/homestead/Homesteads.hpp"
#include "engine/items/Adventure.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// A server's world in a file, so that it outlives a restart. The world itself is made from its
// settings and the sea from the clock, so only what the crew has changed is kept.
//
// The file: "OCEANSAV", the version of the layout, the length and a checksum of the rest, then
// the rest (WorldSave.cpp). Kinds of things and ships go by their names, not their numbers, so
// more of them can be added without a new version. For any other change: raise
// kWorldSaveVersion, and keep reading the older ones.
namespace ocean {

inline constexpr uint32_t kWorldSaveVersion = 25; // 2: fishing, 3: the choice of a ship, 4: what the villages think of the crew, 5: hand weapons, 6: its name, and what has been gathered, 7: rowing boats, 8: what the harbour masters sell, 9: sunken chests, 10: the hired hands, 12: islands of one's own, 13: their fields, 14: wagons, 15: what is made there, and who lives there, 16: their animals, 17: fish chests in the galley, and how tired the hands are, 18: marks that are ports, 19: ships that players have designed, 20: food and wood, 21: towns that grow, 22: rooms and floors added to houses, 23: higher piers, 24: what everybody has with them

inline constexpr size_t kMaxKeptPacks = 64;

struct WorldSave {
    std::string name; // given by the player who hosts it; servers have none
    uint32_t seed = 0;
    std::vector<uint8_t> world; // encodeWorld(): ships, cargo and maps only make sense in the same one
    double time = 0.0;          // of the sea clock
    double hours = 0.0;         // SessionConfig::hoursAt() it
    std::vector<BoatState> boats;
    bool shipChosen = true; // the first of them, by a player
    AdventureSave adventure;
    CrewBook crew;
    std::vector<std::pair<std::string, Pack>> packs; // of every player, by name
    std::vector<std::pair<std::string, uint16_t>> crews; // whose crew everybody is in, by name: BoatState::id
    HomesteadSave land; // islands of their own, trees that are gone, and where somebody has dug
};

std::vector<uint8_t> encodeWorldSave(const WorldSave& save, uint32_t version = kWorldSaveVersion); // older versions: for tests

enum class LoadResult : uint8_t {
    Loaded,
    Missing,
    Damaged,
    OtherVersion, // from a newer server
    Unreadable,   // it is there, but the system won't let us read it
};
LoadResult decodeWorldSave(std::span<const uint8_t> data, WorldSave& out); // out changes only if Loaded
LoadResult readWorldSave(const std::filesystem::path& path, WorldSave& out);

// The old file stays until the new one is safely on the disk: a crash leaves one or the other.
// Refuses data that could not be read back.
bool writeFile(const std::filesystem::path& path, std::span<const uint8_t> data); // in the same way, whatever it is
bool writeWorldSave(const std::filesystem::path& path, std::span<const uint8_t> data);

// Gives the file a second name, beside it, that is not in use yet: path.why, path.why-2, ...
// Returns that name, or nothing if it did not work.
std::optional<std::filesystem::path> keepCopy(const std::filesystem::path& path, const std::string& why);

} // namespace ocean
