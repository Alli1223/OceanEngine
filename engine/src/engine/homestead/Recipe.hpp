#pragma once

#include "engine/homestead/Buildable.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What can be made on an island of one's own: flour, bread, planks, tools. A row of the table in
// Recipe.cpp is all something new takes, if the things in it are items (ItemType.cpp): the panel at
// the workshops, villagers who work there, saving and the yard follow from it. A new kind of
// workplace is a row of benches() and whatever stands there with a row in items/Uses.cpp.
namespace ocean {

struct FurnitureUse;
struct Homestead;
class WorldGenerator;

enum class Bench : uint8_t { Stove, Mill, Anvil, Loom, Saw, Count };
struct BenchInfo {
    const char* name;  // "stove"
    const char* doing; // "cooking"
    const char* where; // to have one
};
const BenchInfo& benchInfo(Bench bench);
std::optional<Bench> benchFor(const FurnitureUse& use); // what somebody standing there can make things at

struct Recipe {
    std::string id;    // saves know it by this
    std::string name;  // "bread"
    std::string about; // one line
    Bench bench = Bench::Stove;
    std::vector<Material> takes;
    std::string gives; // of an ItemType
    float seconds = 60.0f; // of somebody's work

    uint8_t product() const { return itemType(gives); }
};
const std::vector<Recipe>& recipes();
inline constexpr uint8_t kNoRecipe = 0xff;
uint8_t recipeIndex(std::string_view id);

// Something to be made at a workplace, over and over if need be. Those of one workplace are done one after the other.
// Like a field (Crop.hpp) it is told as of one moment: how far it is follows from the time.
struct Job {
    static constexpr uint16_t kAlways = 0xffff;
    uint16_t piece = 0;  // the house or bench: Built::id
    uint8_t recipe = 0;  // index into recipes()
    uint16_t left = 1;   // how many, this one included
    bool begun = false;  // what it takes has been fetched from the yard
    float done = 0.0f;   // seconds of work behind it...
    float rate = 0.0f;   // ...and so much more every second (0: nobody is at it)...
    double since = 0.0;  // ...since this sea time

    const Recipe& spec() const { return recipes()[recipe]; }
    float doneAt(double now) const; // 0..1
    void settle(double now);
};
inline constexpr size_t kMostJobs = 48, kJobsPerBench = 4;

struct Workplace {
    uint16_t piece = 0;
    Bench bench = Bench::Stove;
    uint8_t use = 0;          // index into uses()
    glm::vec3 stand{0.0f};    // of whoever works there
    float yaw = 0.0f;
    glm::vec3 origin{0.0f};   // of the furniture itself
};
// One of each kind in every house, and all that has been put up otherwise
std::vector<Workplace> workplaces(const Homestead& h, const WorldGenerator& world);
// Where somebody is who uses something there
const Workplace* workplaceOf(std::span<const Workplace> all, uint8_t use, glm::vec3 origin);
const Workplace* workplaceAt(const Homestead& h, const WorldGenerator& world, uint8_t use, glm::vec3 origin); // the same, for once; until it is asked again

bool canMake(const Homestead& h, const Recipe& recipe); // is everything in the yard?
// What is being worked on there, or is next: null if there is nothing.
const Job* jobAt(const Homestead& h, uint16_t piece, Bench bench);

} // namespace ocean
