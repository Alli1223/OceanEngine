#pragma once

#include "engine/boats/Mooring.hpp"
#include "engine/homestead/Homestead.hpp"

#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// Where ships can lie at the piers somebody has built, how large they may be, and how many of them at the same
// time. It follows from the pier sections and the depth beside them: the same question for what stands there
// (layoutOf()) and for what is only planned (the game's BuildMode).
namespace ocean {

enum class BerthSize : uint8_t { Small, Medium, Large, Count };
struct BerthClass {
    std::string_view name, ships, example; // BoatType::id: what it is drawn as
    float longest = 0.0f;                  // metres
    float depth = 0.0f;                    // that is needed beside the pier: a height
    int sections = 0;                      // of pier, in a row
};
const BerthClass& berthClass(BerthSize size);
BerthSize sizeOf(const Berth& berth);
std::optional<BerthSize> berthFor(uint16_t type); // the smallest that will do; none for rowing boats, which go anywhere

using Depths = std::function<float(glm::vec2)>; // the height of the ground, or of the sea bed
struct PierRun { // sections in a row
    glm::vec2 root{0.0f}, way{0.0f, 1.0f}; // where it begins, and out to sea
    int count = 0;
};
std::vector<PierRun> pierRuns(const Homestead& h, const Depths& height);
bool builtOver(const Homestead& h, glm::vec2 p, float margin); // by a pier or a quay
std::vector<Berth> berthsAt(const Homestead& h, std::span<const PierRun> runs, const Depths& height); // those for ships of trade first

// One of those that can be used together. Two very long ships side by side may be in each other's way: then one
// of the places is for something smaller, as long as the other one is taken
struct Moorage {
    Berth berth;
    BerthSize size = BerthSize::Small; // with all the others taken as well
    BerthSize alone = BerthSize::Small;
    glm::vec2 middle{0.0f}; // of the ship
};
std::vector<Moorage> moorages(std::span<const Berth> berths);
std::array<int, static_cast<size_t>(BerthSize::Count)> countSizes(std::span<const Moorage> all);

} // namespace ocean
