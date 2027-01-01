#include "engine/homestead/Livestock.hpp"

#include "engine/core/Hash.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/world/VillageLife.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

const std::vector<PenType>& penTypes() {
    using K = PropKind;
    // Fences: along the back and the sides, and at the front on either side of the gate
    const auto fence = [](glm::vec2 half, float height, float from, float to) {
        const float y = 0.5f * height, x = half.x - 0.1f, z = half.y - 0.1f;
        return std::vector<Solid>{{{0.0f, y, -z}, {x, y, 0.07f}},
                                  {{-x, y, 0.0f}, {0.07f, y, z}},
                                  {{x, y, 0.0f}, {0.07f, y, z}},
                                  {{0.5f * (from - x), y, z}, {0.5f * (from + x), y, 0.07f}},
                                  {{0.5f * (to + x), y, z}, {0.5f * (x - to), y, 0.07f}}};
    };
    const auto with = [](std::vector<Solid> all, std::initializer_list<Solid> more) { return all.insert(all.end(), more), all; };
    static const std::vector<PenType> all{
        {.id = "hen-run", .mesh = K::HenRun, .half = {2.8f, 2.6f}, .holds = 5, .lo = {-2.2f, -0.35f}, .hi = {2.2f, 1.45f}, .bed = {-0.55f, 0.52f, -1.55f}, .apart = 0.0f, .indoors = true, .trough = {-1.3f, 0.0f, 2.05f}, .inside = {1.55f, 0.0f, 1.55f}, .nests = {1.05f, 0.62f, -1.25f},
         .eats = {"wheat-sheaf", "sunflower-pail", "carrot-crate"},
         .walls = with(fence({2.8f, 2.6f}, 1.0f, 0.95f, 2.15f), {{{-0.2f, 0.95f, -1.62f}, {1.05f, 0.95f, 0.72f}}, {{1.12f, 0.45f, -1.35f}, {0.32f, 0.45f, 0.42f}}, {{-1.3f, 0.14f, 2.12f}, {0.62f, 0.14f, 0.16f}}})},
        {.id = "paddock", .mesh = K::Paddock, .half = {4.4f, 3.8f}, .holds = 4, .lo = {-3.3f, -0.6f}, .hi = {3.3f, 1.9f}, .bed = {-2.1f, 0.0f, -2.35f}, .apart = 1.4f, .trough = {-1.6f, 0.0f, 3.2f}, .inside = {1.9f, 0.0f, 2.6f},
         .eats = {"wheat-sheaf", "carrot-crate", "cabbage-crate"},
         .walls = with(fence({4.4f, 3.8f}, 1.2f, 1.2f, 2.6f), {{{-1.6f, 0.30f, 3.25f}, {1.25f, 0.30f, 0.28f}}, {{-3.05f, 1.0f, -1.45f}, {0.10f, 1.1f, 0.10f}}, {{3.05f, 1.0f, -1.45f}, {0.10f, 1.1f, 0.10f}}})},
    };
    return all;
}
const PenType* penType(std::string_view buildable) {
    const auto it = std::ranges::find(penTypes(), buildable, &PenType::id);
    return it == penTypes().end() ? nullptr : &*it;
}
const PenType* penType(PropKind mesh) {
    const auto it = std::ranges::find(penTypes(), mesh, &PenType::mesh);
    return it == penTypes().end() ? nullptr : &*it;
}

const std::vector<LivestockType>& livestock() {
    using K = PropKind;
    static const std::vector<LivestockType> all{
        {.id = "hen", .name = "hen", .about = "Lays an egg, and tells everybody about it.", .pen = "hen-run", .item = "egg-basket", .seconds = 420.0f, .price = 25, .verb = "gather the eggs", .together = true, .body = K::Hen, .bare = K::Hen, .size = 1.1f, .pace = 0.55f, .leg = 0.16f},
        {.id = "goat", .name = "goat", .about = "Gives milk, and has opinions.", .pen = "paddock", .item = "milk-churn", .seconds = 480.0f, .price = 60, .verb = "milk", .body = K::Goat, .bare = K::Goat, .head = K::GoatHead, .neck = {0.0f, 0.60f, 0.26f}, .grazes = 1.12f, .pace = 0.62f, .voice = AnimalVoice::Goat},
        {.id = "sheep", .name = "sheep", .about = "A bale of wool, as soon as it has grown.", .pen = "paddock", .item = "wool-bale", .seconds = 780.0f, .price = 70, .verb = "shear", .body = K::SheepWoolly, .bare = K::SheepShorn, .head = K::SheepHead, .neck = {0.0f, 0.60f, 0.30f}, .grazes = 1.12f, .pace = 0.45f, .voice = AnimalVoice::Sheep},
        {.id = "cow", .name = "cow", .about = "Two churns of milk at a time, from the calmest eyes on the island.", .pen = "paddock", .item = "milk-churn", .yield = 2, .seconds = 540.0f, .price = 160, .verb = "milk", .body = K::Cow, .bare = K::Cow, .head = K::CowHead, .neck = {0.0f, 0.98f, 0.52f}, .grazes = 1.15f, .pace = 0.42f, .leg = 0.66f, .voice = AnimalVoice::Cow},
    };
    return all;
}
uint8_t livestockIndex(std::string_view id) {
    const auto it = std::ranges::find(livestock(), id, &LivestockType::id);
    return it == livestock().end() ? kNoLivestock : static_cast<uint8_t>(it - livestock().begin());
}

std::string Beast::name() const {
    static constexpr std::array kNames{"Daisy", "Clover", "Bramble", "Nettle", "Buttercup", "Pepper", "Hettie", "Marigold", "Biscuit", "Truffle", "Dumpling", "Bluebell", "Henrietta", "Moss", "Poppy", "Thistle", "Dolly", "Button", "Gertrude", "Barley",
                                       "Toffee", "Primrose", "Doris", "Widget", "Tansy", "Noodle", "Beatrix", "Crumpet", "Fern", "Mabel", "Pudding", "Sorrel"};
    return kNames[seed % kNames.size()];
}
float Beast::fedAt(double now) const { return std::clamp(fed - static_cast<float>(std::clamp(now - since, 0.0, 1e6)), 0.0f, kFedSeconds); }
float Beast::grownAt(double now) const {
    if (young(now)) return 0.0f;
    const float full = std::min(static_cast<float>(std::clamp(now - since, 0.0, 1e6)), fed);
    return std::clamp((grown + full * quickness()) / spec().seconds, 0.0f, 1.0f);
}
float Beast::sizeAt(double now) const { return spec().size * glm::mix(0.52f, 1.0f, static_cast<float>(std::clamp((now - born) / static_cast<double>(kGrowsUp), 0.0, 1.0))); }
void Beast::settle(double now) {
    grown = grownAt(now) * spec().seconds, fed = fedAt(now);
    since = now;
}

glm::vec3 inPen(const Built& pen, glm::vec3 p) {
    const float c = std::cos(pen.yaw), s = std::sin(pen.yaw);
    return pen.position + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z);
}

BeastPose beastPose(const Beast& b, const Built& pen, double time, const DayClock& clock) {
    const PenType* type = penOf(pen);
    if (!type) return {.position = pen.position, .yaw = pen.yaw, .away = true};
    // The time is cut into legs: in each one it walks to another corner of the pen, and stays there. The corners are
    // dealt out anew every time, so that no two go to the same one
    constexpr double kLeg = 17.0;
    const double t = time / kLeg + 0.11 * b.slot;
    const auto leg = static_cast<int64_t>(std::floor(t));
    const auto in = static_cast<float>((t - static_cast<double>(leg)) * kLeg);
    const auto holds = static_cast<uint32_t>(type->holds);
    const glm::vec3 bed = type->bed + glm::vec3(type->apart * static_cast<float>(b.slot), 0.0f, 0.0f);
    const auto night = [&](int64_t k) {
        const double hour = std::fmod(std::fmod(clock.hoursAt((static_cast<double>(k) - 0.11 * b.slot) * kLeg), 24.0) + 24.0, 24.0);
        return hour < 6.2 || hour > 20.6;
    };
    const auto goal = [&](int64_t k) {
        if (night(k)) return bed;
        const auto round = static_cast<uint32_t>(k);
        const uint32_t deal = hashCombine(pen.id, round / 2u), corner = (b.slot + deal + round) % holds, columns = (holds + 1) / 2;
        Rng rng(hashCombine(b.seed, round));
        const glm::vec2 cell{(type->hi.x - type->lo.x) / static_cast<float>(columns), 0.5f * (type->hi.y - type->lo.y)};
        const glm::vec2 at = type->lo + cell * glm::vec2(static_cast<float>(corner % columns) + rng.range(0.28f, 0.72f), static_cast<float>(corner / columns) + rng.range(0.2f, 0.8f));
        return glm::vec3(at.x, 0.0f, at.y);
    };
    const auto turnOf = [&](int64_t k) { return Rng(hashCombine(b.seed ^ 0x5bu, static_cast<uint32_t>(k))).range(-1.3f, 1.3f); };
    const glm::vec3 from = goal(leg - 1), to = goal(leg), way = to - from;
    const float far = glm::length(glm::vec2(way.x, way.z)), walk = std::min(far / b.spec().pace, static_cast<float>(kLeg) - 2.0f);
    BeastPose pose;
    glm::vec3 local = to;
    float yaw = far > 0.05f ? std::atan2(way.x, way.z) : 0.0f;
    if (in < walk) {
        const float u = in / walk;
        local = {glm::mix(from.x, to.x, u), 0.0f, glm::mix(from.z, to.z, u)};
        // Up the ramp at the end of the way, or down it at the beginning
        local.y = to.y > 0.0f ? to.y * glm::smoothstep(0.72f, 0.97f, u) : from.y * (1.0f - glm::smoothstep(0.03f, 0.28f, u));
        pose.stride = std::min({in / 0.5f, (walk - in) / 0.5f, 1.0f});
        const float before = night(leg - 1) && from == goal(leg - 1) ? 0.0f : turnOf(leg - 1);
        yaw += before * (1.0f - glm::smoothstep(0.0f, 1.2f, in)) * 0.5f;
    } else {
        yaw += turnOf(leg) * glm::smoothstep(0.0f, 1.6f, in - walk) * (night(leg) ? 0.4f : 1.0f);
        const float still = in - walk, left = static_cast<float>(kLeg) - in;
        if (!night(leg)) pose.graze = glm::smoothstep(0.6f, 1.5f, still) * glm::smoothstep(0.2f, 1.1f, left) * (std::sin(0.55f * in + static_cast<float>(b.seed % 7u)) > -0.45f ? 1.0f : 0.15f);
    }
    pose.away = type->indoors && ((night(leg) && in > 0.97f * walk) || (night(leg - 1) && in < 0.03f * walk));
    if (time < b.calm + 3.0 && time > b.calm - 240.0) { // somebody is with it: then it goes on where it would have been by now
        const float back = glm::smoothstep(0.0f, 3.0f, static_cast<float>(time - b.calm));
        const glm::vec3 stood{b.stood.x, 0.0f, b.stood.y};
        const float faced = std::remainder(yaw - b.faced, 6.2831853f);
        if (back > 0.0f && glm::length(local - stood) > 0.3f) pose.stride = 1.0f;
        else if (back <= 0.0f) pose.stride = 0.0f;
        pose.away = pose.away && back >= 1.0f;
        local = glm::mix(stood, local, back), yaw = b.faced + faced * back, pose.graze *= back;
    }
    pose.position = inPen(pen, local), pose.yaw = pen.yaw + yaw;
    return pose;
}

uint32_t worthOf(const Beast& b, double now) { return static_cast<uint32_t>(std::lround(static_cast<float>(b.spec().price) * (b.young(now) ? 0.3f : 0.6f))); }
std::vector<BeastInReach> beastsInReach(const Homestead& h, glm::vec3 feet, double now, const DayClock& clock) {
    using What = BeastInReach::What;
    std::vector<BeastInReach> all;
    for (const Built& pen : h.pieces) {
        const PenType* type = penOf(pen);
        if (!type || std::abs(pen.position.y - feet.y) > 2.0f || glm::length(glm::vec2(pen.position.x - feet.x, pen.position.z - feet.z)) > glm::length(type->half) + kBeastReach) continue;
        const auto close = [&](glm::vec3 p) { return glm::length(glm::vec2(p.x - feet.x, p.z - feet.z)) < kBeastReach; };
        const glm::vec3 trough = inPen(pen, type->trough + glm::vec3(0.0f, 0.3f, 0.0f)), nests = inPen(pen, type->nests);
        if (close(trough)) all.push_back({What::Trough, pen.id, trough});
        bool laid = false;
        for (const Beast& b : h.beasts) {
            if (b.pen != pen.id) continue;
            const LivestockType& kind = b.spec();
            const BeastPose pose = beastPose(b, pen, now, clock);
            const glm::vec3 p = pose.position + glm::vec3(0.0f, 1.5f * kind.leg, 0.0f);
            const bool there = !pose.away && close(p);
            if (b.ripeAt(now) && (kind.together ? !laid && close(nests) : there)) all.push_back({What::Gather, b.id, kind.together ? nests : p}), laid = kind.together;
            if (there) all.push_back({What::Stroke, b.id, p});
        }
    }
    return all;
}

const PenType* penOf(const Built& piece) { return piece.spec().pen; }
std::vector<const Beast*> beastsIn(const Homestead& h, uint16_t pen) {
    std::vector<const Beast*> all;
    for (const Beast& b : h.beasts)
        if (b.pen == pen) all.push_back(&b);
    return all;
}
uint8_t freeSlot(const Homestead& h, const Built& pen) {
    const PenType* type = penOf(pen);
    const auto there = beastsIn(h, pen.id);
    for (uint8_t slot = 0; type && slot < type->holds; ++slot)
        if (std::ranges::none_of(there, [&](const Beast* b) { return b->slot == slot; })) return slot;
    return 0xff;
}
std::optional<uint8_t> feedFor(const Homestead& h, const PenType& pen) {
    for (const std::string_view item : pen.eats)
        if (const uint8_t type = itemType(std::string(item)); h.stocked(type) > 0) return type;
    return std::nullopt;
}
bool hungry(const Homestead& h, uint16_t pen, double now, float below) {
    return std::ranges::any_of(h.beasts, [&](const Beast& b) { return b.pen == pen && b.fedAt(now) < below * kFedSeconds; });
}

} // namespace ocean
