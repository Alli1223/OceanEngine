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
    // Small creatures on land. The quick ones have to be caught with a net
    Ladybird, PeacockButterfly, Dragonfly, Grasshopper, StagBeetle, Firefly, BlueMorpho, JewelBeetle, EmberMoth, FrostMoth, Cicada, SilkMoth,
    // In rock pools
    Starfish, HermitCrab, SeaUrchin, Shrimp, Blenny, SeaSlug, Seahorse, Octopus, MoonJelly, SeaGlass,
    Count
};
inline constexpr size_t kFindKindCount = static_cast<size_t>(FindKind::Count);

// How something behaves; findNow() in Foraging.cpp moves it.
enum class Habit : uint8_t { Still, Crawl, Hop, Flutter, Dart, Drift, Swim, Scuttle, Bob };
enum class UpAt : uint8_t { Any, Day, Night };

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
    std::string page;          // BookPage::island, if it is not on that of its island
    Habit habit = Habit::Still;
    UpAt hours = UpAt::Any;
    bool net = false;          // too quick for bare hands: and people who run scare it off
    float lives = 0.0f;        // how common it is in rock pools; 0 = not there
    bool wild() const { return habit != Habit::Still; }
};
const FindType& findType(FindKind kind);

// The pages of the book: one for each type of island that has things of its own, then some for creatures.
struct BookPage {
    const char* island; // IslandType::id, or FindType::page
    const char* title;
    uint16_t reward;    // gold, once everything on it has been found
};
std::span<const BookPage> bookPages();
bool onPage(FindKind kind, const BookPage& page);

} // namespace ocean
