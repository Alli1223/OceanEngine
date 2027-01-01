#include "engine/items/ShipDesign.hpp"

#include "engine/boats/BoatType.hpp"
#include "engine/multiplayer/WorldSave.hpp"
#include "engine/net/ByteStream.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <system_error>

namespace ocean {

namespace {
constexpr uint32_t kDesignMagic = 0x5048'5346; // "FSHP"
constexpr uint8_t kDesignVersion = 1;
constexpr size_t kIdLimit = 64;

// Somewhere aboard, or hanging over her side
bool aboard(const BoatType& ship, glm::vec3 p) {
    const HullShape& hull = ship.hull;
    if (p.z < hull.zMin() || p.z > hull.zMax()) return false;
    const HullSection s = hull.at(p.z);
    return std::abs(p.x) < s.halfBeam + 0.6f && p.y > s.keel - 0.1f && p.y < s.rim + 30.0f;
}
}

std::string cleanName(std::string name) {
    std::erase_if(name, [](char c) { return static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126; });
    while (!name.empty() && name.back() == ' ') name.pop_back();
    name.erase(0, std::min(name.find_first_not_of(' '), name.size()));
    return name.substr(0, kMaxDesignName);
}

std::vector<uint8_t> encodeDesign(const ShipDesign& design) {
    ByteWriter w;
    w.value(kDesignMagic);
    w.value(kDesignVersion);
    w.value(design.id);
    w.text(design.name, kMaxDesignName);
    w.text(boatTypes()[design.type].id, kIdLimit);
    std::vector<uint8_t> kinds;
    const size_t count = std::min(design.pieces.size(), kMaxFittings);
    for (const Fitting& f : std::span(design.pieces).first(count))
        if (!std::ranges::contains(kinds, f.type)) kinds.push_back(f.type);
    w.value(static_cast<uint8_t>(kinds.size()));
    for (const uint8_t kind : kinds) w.text(itemTypes()[kind].id, kIdLimit);
    w.value(static_cast<uint16_t>(count));
    for (const Fitting& f : std::span(design.pieces).first(count)) {
        const Fitting at = rounded(f);
        w.value(static_cast<uint8_t>(std::ranges::find(kinds, f.type) - kinds.begin()));
        w.value(static_cast<int16_t>(std::lround(at.position.x * 1000.0f)));
        w.value(static_cast<int16_t>(std::lround(at.position.y * 1000.0f)));
        w.value(static_cast<int32_t>(std::lround(at.position.z * 1000.0f)));
        w.value(static_cast<uint16_t>(std::lround(at.yaw / 6.28318531f * 65536.0f)));
    }
    return {w.data().begin(), w.data().end()};
}

std::optional<ShipDesign> decodeDesign(std::span<const uint8_t> data) {
    if (data.size() > kMaxDesignBytes) return std::nullopt;
    ByteReader r(data);
    uint32_t magic = 0;
    uint8_t version = 0, kindCount = 0;
    ShipDesign d;
    std::string ship;
    r.value(magic);
    r.value(version);
    if (!r.ok() || magic != kDesignMagic || version != kDesignVersion) return std::nullopt;
    r.value(d.id);
    r.text(d.name, kMaxDesignName);
    r.text(ship, kIdLimit);
    const auto type = std::ranges::find(shipTypes(), ship, &BoatType::id);
    if (!r.ok() || type == shipTypes().end()) return std::nullopt;
    d.type = static_cast<uint16_t>(type - shipTypes().begin());
    d.name = cleanName(std::move(d.name));
    if (d.name.empty()) d.name = type->name.substr(0, kMaxDesignName);
    r.value(kindCount);
    std::vector<std::optional<uint8_t>> kinds;
    for (int i = 0; i < kindCount && r.ok(); ++i) {
        std::string id;
        r.text(id, kIdLimit);
        const auto it = std::ranges::find(itemTypes(), id, &ItemType::id);
        const bool known = it != itemTypes().end() && it->furniture(); // from a newer version, or nothing one could furnish with
        kinds.push_back(known ? std::optional(static_cast<uint8_t>(it - itemTypes().begin())) : std::nullopt);
    }
    uint16_t count = 0;
    r.value(count);
    if (!r.ok() || count > kMaxFittings) return std::nullopt;
    for (int i = 0; i < count; ++i) {
        uint8_t kind = 0;
        int16_t x = 0, y = 0;
        int32_t z = 0;
        uint16_t turn = 0;
        r.value(kind), r.value(x), r.value(y), r.value(z), r.value(turn);
        if (!r.ok() || kind >= kinds.size()) return std::nullopt;
        const glm::vec3 at{static_cast<float>(x) / 1000.0f, static_cast<float>(y) / 1000.0f, static_cast<float>(z) / 1000.0f};
        if (!kinds[kind] || !aboard(*type, at)) continue;
        d.pieces.push_back(rounded({.type = *kinds[kind], .position = at, .yaw = static_cast<float>(turn) / 65536.0f * 6.28318531f}));
    }
    if (!r.rest().empty()) return std::nullopt;
    return d;
}

ShipDesign designOf(uint16_t type, std::span<const Fitting> fittings) {
    ShipDesign d{.type = type};
    for (const Fitting& f : fittings)
        if (f.spec().furniture()) d.pieces.push_back(rounded({.type = f.type, .position = f.position, .yaw = f.yaw}));
    return d;
}

bool writeDesign(const std::filesystem::path& path, const ShipDesign& design) {
    const std::vector<uint8_t> data = encodeDesign(design);
    return decodeDesign(data) && writeFile(path, data);
}

std::optional<ShipDesign> readDesign(const std::filesystem::path& path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > kMaxDesignBytes) return std::nullopt;
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (!file || (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size)))) return std::nullopt;
    return decodeDesign(data);
}

} // namespace ocean
