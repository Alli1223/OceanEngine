#pragma once

#include "engine/items/Reputation.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec2.hpp>

#include <cstdint>
#include <span>
#include <vector>

// Buying cheap here and selling dear there, and parcels to take from one village to another.
// Prices and offers follow from the island, the time and what has been traded, so that
// client and server work them out alike. What the village thinks of the crew counts too (Reputation.hpp). Goods and parcels are rows of itemTypes().
namespace ocean {

inline constexpr double kMarketSeconds = 600.0; // how long prices and offers stand
inline constexpr float kTradeReach = 4000.0f;   // how far news of other villages travels, metres
inline constexpr size_t kMaxDeliveries = 4, kMaxGluts = 16, kMaxTaken = 12, kOffers = 3; // and one more for friends
inline constexpr float kLatePay = 0.4f;

// The market remembers what the crew has sold it lately (below 0) or bought (above).
struct Glut {
    int16_t cellX = 0, cellZ = 0;
    uint8_t type = 0;
    int8_t count = 0;
};
struct Quote {
    uint16_t buy = 0;  // what the crew pays; 0 = not for sale here
    uint16_t sell = 0; // what the crew gets
};
struct Offer {
    uint32_t key = 0; // this one, at this time
    uint8_t index = 0, type = 0;
    int16_t cellX = 0, cellZ = 0; // where to
    uint16_t reward = 0;
    float seconds = 0.0f;
};
// A parcel somebody has taken on. The item in question has the id as its worth.
struct Delivery {
    uint16_t id = 0;
    uint8_t type = 0;
    int16_t cellX = 0, cellZ = 0;
    uint16_t reward = 0;
    double due = 0.0;
    uint8_t condition = 100; // per cent
};

int marketPeriod(double time);
bool madeHere(const WorldGenerator& world, const Island& island, uint8_t type);
Quote quote(const WorldGenerator& world, const Island& island, uint8_t type, double time, std::span<const Glut> gluts, std::span<const Standing> standings = {});
std::vector<Island> villagesAround(const WorldGenerator& world, glm::vec2 p, float reach = kTradeReach); // nearest first
std::vector<Offer> offersAt(const WorldGenerator& world, const Island& island, double time, std::span<const uint32_t> taken, std::span<const Standing> standings = {});
uint16_t payment(const Delivery& delivery, double time);

} // namespace ocean
