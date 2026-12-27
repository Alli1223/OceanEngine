#pragma once

#include <cstddef>
#include <cstdint>

// Rods and bobbers. To add one: name it, give it a row in Tackle.cpp (same order) and draw it in
// world/meshes/Tackle.cpp. It stands in the rack and in the merchant's shop by itself.
namespace ocean {

enum class RodKind : uint8_t { Stick, Bamboo, Ash, Mop, Sea, Coral, Clockwork, Whalebone, Admiral, Count };
inline constexpr size_t kRodCount = static_cast<size_t>(RodKind::Count);

struct RodType {
    const char* id;
    const char* name; // with its article
    float strength;   // newtons the line takes
    float reel;       // m/s
    float cast;       // metres, at full power
    float line;       // metres on the reel
    float lure;       // how soon fish take an interest, 1 = usual
    float length;     // metres from the hand to the tip
    uint16_t price;   // gold
    uint8_t start;    // how many the crew begins with
    const char* remark;
};
const RodType& rodType(RodKind kind);

enum class BobberKind : uint8_t { Cork, Red, Quill, Glass, Lantern, Duck, Boat, Skull, Count };
inline constexpr size_t kBobberCount = static_cast<size_t>(BobberKind::Count);
enum class Favours : uint8_t { All, Deep, Night, Silly, Trolling, Big };

struct BobberType {
    const char* id;
    const char* name;
    float window;    // seconds one has to strike when a fish pulls it under
    float lure;
    Favours favours; // these find it hard to resist
    float grip;      // how much the water holds it back: high = stays put, low = skips over the waves
    uint16_t price;
    bool start;
    const char* remark;
};
const BobberType& bobberType(BobberKind kind);

} // namespace ocean
