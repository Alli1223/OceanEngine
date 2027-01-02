#pragma once

#include "engine/world/Quay.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/world/IslandFeatures.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What people can put on an island of their own. A row of the table in Buildable.cpp is all a new
// one takes: what it is called, what it costs, what ground it wants, and a function that puts it
// down with the same LayoutContext villages are built with, so that everything that works in a
// village (doors, chairs, bollards, lamps, ladders) works there as well. Creator mode, the server,
// saving and drawing follow from the row. Houses (HouseType.hpp) and furniture (kPieces) get theirs
// by themselves.
namespace ocean {

struct HarbourPlan;
struct PenType;

enum class BuildGroup : uint8_t { Harbour, Homes, Workshops, Farm, Paths, Garden, Lights, Furniture, Count };
const char* buildGroupName(BuildGroup group);

enum class Footing : uint8_t {
    Level, // the ground is made level for it
    Ground, // stands on it as it is, and follows when it is dug away
    Deck,  // of a pier, all at one height: from the top of the beach out over the water
    Floor, // on whatever there is: floors, piers, the ground
};

// How large a town on an island of one's own has become (Town.hpp)
enum class TownStage : uint8_t { Camp, Hamlet, Village, Harbour, Port, Count };

struct Site {
    glm::vec3 position{0.0f};
    float yaw = 0.0f; // its front faces (sin yaw, cos yaw)
    int step = 99;    // of a great work: how many are done
};

struct Material { // of an ItemType
    std::string_view item;
    int count = 0;
    uint8_t type() const { return itemType(std::string(item)); }
};

struct Produce { // comes into the yard by itself
    std::string_view item;
    float seconds = 300.0f; // for one
};

// A great work: put down for nothing, and then finished step by step with what anybody brings (Town.hpp)
using WorkSteps = std::vector<std::vector<Material>>;

struct Buildable {
    std::string id;    // saves know it by this
    std::string name;  // "stone path"
    std::string about; // one line
    BuildGroup group = BuildGroup::Garden;
    Footing footing = Footing::Ground;
    glm::vec2 half{0.5f}; // of the ground it takes up
    float ahead = 0.0f;   // how far in front of the site the middle of that is
    float height = 2.0f;  // to see it by
    TownStage stage = TownStage::Camp; // not in the plans before: only for what is of use
    std::vector<Material> cost{};
    uint32_t gold = 0;
    std::function<void(LayoutContext& ctx, const Site& at)> build{};
    float step = 0.0f;    // metres along its own Z: many are put down in a row
    std::optional<Produce> produce{};
    bool field = false;   // things are sown in it (Crop.hpp)
    bool path = false;    // its ends join on to those of others
    bool quay = false;    // a block of one: fills the water, cuts off the beach, and joins on to piers on all four sides
    bool joins = false;   // edge to edge with others of its kind, at the same height
    bool water = false;   // a watering can is filled there
    bool fixed = false;   // comes with the island, and stays
    int piece = -1;       // furniture: the row in kPieces
    const HouseType* house = nullptr;
    const HarbourPlan* plan = nullptr; // many pieces at once; never stands there itself (HarbourPlan.hpp)
    const PenType* pen = nullptr;      // animals live in it (Livestock.hpp)
    WorkSteps work{};                  // what each of its steps takes
    int rare = -1;                     // its plan has to be found: which bit of Homestead::plans

    bool furniture() const { return piece >= 0; }
};

const std::vector<Buildable>& buildables();
inline constexpr uint16_t kNoBuildable = 0xffff;
// A house that has been added to: its row, as it is now. The row itself if that is not possible
const Buildable& buildableAs(uint16_t kind, uint8_t plan);
Buildable houseRow(const HouseType& house); // for any house; it has to outlive the row
uint16_t buildableIndex(std::string_view id); // kNoBuildable if there is none

inline constexpr float kPierSection = 4.0f, kPierHalf = 1.25f;
// In the space of the first land office; Office.hpp knows where it is in the others
inline constexpr glm::vec3 kPlanTable{0.75f, 0.42f, -0.35f};
// In the space of the stockyard: its floor, and the board beside it
inline constexpr glm::vec3 kYardHalf{3.5f, 0.16f, 2.5f};

} // namespace ocean
