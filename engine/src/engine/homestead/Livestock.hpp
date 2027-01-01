#pragma once

#include "engine/items/AnimalVoice.hpp"
#include "engine/physics/Solids.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The animals of an island of one's own, and the pens they live in. As with the fields (Crop.hpp), how
// an animal is follows from the time alone, and so does where in its pen it walks about: nothing has to
// be sent until somebody feeds, strokes, milks, buys or sells one.
//
// A new animal: a row in livestock(), its meshes (world/meshes/Livestock.cpp) and an ItemType for what
// it gives. A new pen: a row in penTypes(), with a mesh, and one in Buildable.cpp.
namespace ocean {

struct Built;
struct Homestead;
struct DayClock;

// Everything in the space of the pen, whose gate is at the front (+Z)
struct PenType {
    std::string id;           // Buildable::id
    PropKind mesh;
    glm::vec2 half{2.0f};
    size_t holds = 4;
    glm::vec2 lo{-1.0f}, hi{1.0f}; // where they walk about
    glm::vec3 bed{0.0f};      // of the first of them, by night...
    float apart = 1.0f;       // ...and from there to the next, along X
    bool indoors = false;     // they can't be seen in there
    glm::vec3 trough{0.0f};
    glm::vec3 inside{0.0f};   // where somebody stands who sees to them, past the gate
    glm::vec3 nests{0.0f};    // what they lay is there
    std::vector<std::string_view> eats{}; // items, what they like best first. One is enough for all of them
    std::vector<Solid> walls{};
};
const std::vector<PenType>& penTypes();
const PenType* penType(std::string_view buildable); // null: that is no pen
const PenType* penType(PropKind mesh);

struct LivestockType {
    std::string id;    // saves know it by this
    std::string name;  // "goat"
    std::string about; // one line
    std::string pen;   // PenType::id
    std::string item;  // what it gives, and how many of them
    int yield = 1;
    float seconds = 400.0f; // until it gives that again. Only while it has been fed
    uint16_t price = 40;
    std::string verb;  // "milk": what one does to get it
    bool together = false; // from all of them in the pen at once: eggs out of the nests
    PropKind body, bare;   // when there is something to be had, and just after
    std::optional<PropKind> head{}; // on a neck of its own, which bends down to the grass
    glm::vec3 neck{0.0f};  // where that begins
    float grazes = 1.2f;   // how far it bends, radians
    float size = 1.0f, pace = 0.5f;
    float leg = 0.42f; // how long they are, for their steps
    AnimalVoice voice = AnimalVoice::Hen;
};
const std::vector<LivestockType>& livestock();
inline constexpr uint8_t kNoLivestock = 0xff;
uint8_t livestockIndex(std::string_view id); // kNoLivestock if there is none

inline constexpr float kFedSeconds = 1200.0f; // that they are full for
inline constexpr float kGrowsUp = 900.0f;     // seconds, when they are born there
inline constexpr size_t kMostBeasts = 64;     // on one island
inline constexpr float kBeastReach = 2.6f;
inline constexpr float kPenReach = 9.0f;      // from the middle of the pen: to buy and sell

struct Beast {
    uint16_t id = 0;
    uint16_t pen = 0;    // Built::id
    uint8_t kind = 0;    // index into livestock()
    uint8_t slot = 0;    // its place in there: no other has the same
    uint8_t love = 20;   // 0..100
    uint32_t seed = 0;
    float grown = 0.0f;  // seconds behind it...
    float fed = 0.0f;    // ...and of food left...
    double since = 0.0;  // ...at this sea time
    double born = -1e9;
    // Somebody is with it: it stands still, and looks at them
    double calm = -1e9;  // until then
    glm::vec2 stood{0.0f}; // in the space of the pen
    float faced = 0.0f;

    const LivestockType& spec() const { return livestock()[kind]; }
    std::string name() const;
    float quickness() const { return 1.0f + 0.005f * static_cast<float>(love); } // the ones that are loved give more
    float fedAt(double now) const;   // seconds left
    float grownAt(double now) const; // 0..1
    bool ripeAt(double now) const { return grownAt(now) >= 1.0f; }
    float sizeAt(double now) const;  // the young ones are small
    bool young(double now) const { return now - born < static_cast<double>(kGrowsUp); }
    void settle(double now);         // the same, told from now on
};

struct BeastPose {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float stride = 0.0f; // 0 = stands
    float graze = 0.0f;  // 0..1: how far the head is down
    bool away = false;   // indoors, where nobody sees it
};
BeastPose beastPose(const Beast& beast, const Built& pen, double time, const DayClock& clock);
glm::vec3 inPen(const Built& pen, glm::vec3 local);

const PenType* penOf(const Built& piece); // null: that is no pen
std::vector<const Beast*> beastsIn(const Homestead& h, uint16_t pen);
uint8_t freeSlot(const Homestead& h, const Built& pen); // 0xff: it is full
// What there is in the yard for them to eat: an ItemType, the first in the list
std::optional<uint8_t> feedFor(const Homestead& h, const PenType& pen);
uint32_t worthOf(const Beast& beast, double now); // what one gets for it
// What somebody can reach there: an animal to stroke, one that gives something (or the nests), and the trough
struct BeastInReach {
    enum class What : uint8_t { Stroke, Gather, Trough } what;
    uint16_t id = 0; // Beast::id, or Built::id
    glm::vec3 at{0.0f};
};
std::vector<BeastInReach> beastsInReach(const Homestead& h, glm::vec3 feet, double now, const DayClock& clock);
bool hungry(const Homestead& h, uint16_t pen, double now, float below = 0.75f); // whether any has less than this part of what it can eat // would they take something?

} // namespace ocean
