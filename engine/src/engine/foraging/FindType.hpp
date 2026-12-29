#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

// What can be gathered ashore. To add something:
//   1. name it here,
//   2. describe it in FindType.cpp, in the same order: where it grows, what it is worth,
//   3. give it a mesh (world/meshes/Finds.cpp) and a little picture for the book (game/src/BookPanel.cpp).
// Where each one lies follows from that and the world (Foraging.hpp).
namespace ocean {

enum class Habitat : uint8_t;

enum class FindKind : uint8_t {
    // Temperate islands
    Honeycomb, Mushroom, Chanterelle, Blackberries, Apple, Hazelnuts, Lavender, Clover, Amber,
    // Tropical islands
    Coconut, Mango, Pineapple, Bananas, Hibiscus, Orchid, Conch, Pearl,
    // Every beach
    Scallop,
    // Volcanic islands. (Append only: where things lie follows from the numbers.)
    Obsidian, Pumice, Sulphur, FireOpal, AshLily, DragonFruit,
    // Snowy islands
    Cloudberries, Lingonberries, Snowdrops, PineCone, IceCrystal, Mitten,
    // Cherry blossom islands
    Blossom, TeaLeaves, Plum, BambooShoot, Persimmon, Jade,
    Count
};
inline constexpr size_t kFindKindCount = static_cast<size_t>(FindKind::Count);

struct FindType {
    std::string id;     // stable: in saved worlds
    std::string name;   // with its article
    std::string island; // IslandType::id; empty = all of them
    Habitat habitat;
    float spacing, density; // as for FloraLayer. Density 0: it comes from somewhere else, as honey does
    float low, high;    // metres above the sea
    uint16_t price;     // where it grows
    float meal = 0.0f;  // seconds one is well fed; 0 = not to be eaten
    float size = 0.2f;  // metres, about its middle
    std::string where, remark; // before and after it has been found
};
const FindType& findType(FindKind kind);

// The pages of the book: one for each type of island that has things of its own.
struct BookPage {
    const char* island; // IslandType::id
    const char* title;
    uint16_t reward;    // gold, once everything on it has been found
};
std::span<const BookPage> bookPages();
bool onPage(FindKind kind, const BookPage& page);

} // namespace ocean
