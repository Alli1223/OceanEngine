#pragma once

#include "engine/homestead/Homestead.hpp"

#include <optional>
#include <string_view>
#include <vector>

// The main building of an island of one's own. It begins as a small land office and can be made larger, or be
// given another style, from the book on the table in it (game/src/OfficePanel). To add one: write its HouseType
// (world/houses/Offices.cpp; it needs a ChartTable for the plans) and a row in offices().
namespace ocean {

struct Office {
    std::string_view house; // HouseType::id
    std::string_view style;
    int size = 0; // 0..2
    uint16_t kind = 0;      // of buildables()
};
inline constexpr std::array<const char*, 3> kOfficeSizes{"Small", "Medium", "Large"};
const std::vector<Office>& offices();
bool isOffice(std::string_view house);
const Office* officeOf(uint16_t buildable);

struct Price {
    std::vector<Material> materials;
    uint32_t gold = 0;
};
Obstacle affordable(const Homestead& h, uint32_t gold, const Price& price);

glm::vec3 planTable(const Built& office); // on the floor, in the world
glm::vec3 beforeTable(const Built& office); // where one stands to read them

// Another building in the place of this one. Its front, and the side towards the yard, stay where they are.
struct Rebuilding {
    Site site;
    Price price;
    bool moves = false;              // the walls stand elsewhere: furniture goes back to the yard
    std::vector<uint16_t> away;      // pieces that make room by themselves: furniture, paths and what stood on them
    uint16_t blocked = 0;            // the piece that is in the way
    Obstacle obstacle = Obstacle::None; // but for the price
};
Rebuilding rebuilding(const Homestead& h, const WorldGenerator& world, const Island& island, const Office& to);

} // namespace ocean
