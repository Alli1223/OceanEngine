#pragma once

#include "engine/items/Fittings.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// A ship as somebody has furnished her: which one she is, and every piece in its place. Players keep
// theirs in files, and bring them along to the games of others (GameServer::bring).
//
// The same bytes in a file and over the network. Kinds of ships and furniture go by their names, so
// both sides, and later versions, may number them differently. They come from strangers: whatever
// decodeDesign() returns is safe to use.
namespace ocean {

inline constexpr size_t kMaxDesignName = 28;
inline constexpr size_t kMaxDesignBytes = 12'000; // a full ship takes some 9000

struct ShipDesign {
    uint64_t id = 0;  // the same for as long as somebody works on her
    std::string name;
    uint16_t type = 0; // index into shipTypes()
    std::vector<Fitting> pieces; // furniture only, without ids or anything in it
};

std::vector<uint8_t> encodeDesign(const ShipDesign& design);
std::optional<ShipDesign> decodeDesign(std::span<const uint8_t> data);
// What there is aboard now, as a design.
ShipDesign designOf(uint16_t type, std::span<const Fitting> fittings);
std::string cleanName(std::string name); // printable, and not too long

bool writeDesign(const std::filesystem::path& path, const ShipDesign& design); // the old file stays until the new one is safe
std::optional<ShipDesign> readDesign(const std::filesystem::path& path);

} // namespace ocean
