#pragma once

#include "engine/items/Trade.hpp"
#include "engine/world/VillageLife.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

// Talking with villagers: what they say, what they would like to have, and how somebody who was
// stopped for a chat gets back to their day.
namespace ocean {

struct SimulationWorld;

inline constexpr size_t kMaxChats = 10;
inline constexpr double kSpeakSeconds = 7.0;
inline constexpr double kCatchUp = 2.2; // how much quicker than usual they go about it afterwards

// A villager who has been held up.
struct Chat {
    int16_t cellX = 0, cellZ = 0;
    uint8_t villager = 0;
    uint8_t line = 0;   // the so manieth thing they say; 0 = somebody only stands in their way
    double held = 0.0;  // where they are in their day, as sea time
    double until = 0.0; // they go on then
};
// The moment of their day a villager is at. Without interruptions simply `time`.
double villagerTime(std::span<const Chat> chats, const Island& island, size_t villager, double time);
const Chat* chatWith(std::span<const Chat> chats, const Island& island, size_t villager);

// Somebody asks for goods that are not made on their island, and pays more than the merchant.
struct Wish {
    uint32_t key = 0;
    uint8_t villager = 0, type = 0;
    uint16_t pays = 0;
};
std::vector<Wish> wishesAt(const WorldGenerator& world, const Island& island, const VillageLife& life, double time, std::span<const uint32_t> taken, std::span<const Standing> standings = {});

// What a villager says, and which island they tell of, if any: it goes on the chart.
struct Talk {
    std::string text;
    std::optional<Island> about;
};
Talk gossip(const SimulationWorld& sim, const Island& island, const VillageLife& life, size_t villager, uint8_t line, double time, std::span<const Glut> gluts, std::span<const uint32_t> taken, std::span<const Standing> standings = {});

} // namespace ocean
