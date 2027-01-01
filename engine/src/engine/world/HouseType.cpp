#include "engine/world/HouseType.hpp"

#include "engine/world/HousePlan.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kHalfPi = 1.5707963f;

float facingIn(Side side) { return side == Side::Back ? 0.0f : side == Side::Front ? 2.0f * kHalfPi : side == Side::Left ? kHalfPi : -kHalfPi; }

// The floor of a storey as boxes, leaving out the hole for the stairs.
void addSlab(std::vector<Solid>& out, glm::vec4 area, glm::vec4 hole, float bottom, float top) {
    auto box = [&](float x0, float z0, float x1, float z1) {
        if (x1 - x0 > 0.02f && z1 - z0 > 0.02f) out.push_back({{(x0 + x1) * 0.5f, (bottom + top) * 0.5f, (z0 + z1) * 0.5f}, {(x1 - x0) * 0.5f, (top - bottom) * 0.5f, (z1 - z0) * 0.5f}});
    };
    box(area.x, area.y, area.z, hole.y);
    box(area.x, hole.w, area.z, area.w);
    box(area.x, hole.y, hole.x, hole.w);
    box(hole.z, hole.y, area.z, hole.w);
}

float stairsInner(const HouseType& h) { // z of the long side of the stairs that is open to the room
    const glm::vec4 hole = h.stairwell();
    return h.stairs->z < 0.0f ? hole.w : hole.y;
}

} // namespace

void HouseType::put(Furniture kind, float x, float z, float yaw, int variant, int storeyIndex) {
    furniture.push_back({kind, {x, level(storeyIndex), z}, yaw, variant});
}

void HouseType::against(Side side, float along, Furniture kind, int variant, int storeyIndex) {
    const float back = furnitureSize(kind).z + (furnitureSize(kind).z > 0.0f ? 0.03f : 0.01f);
    const bool ends = side == Side::Front || side == Side::Back;
    const float at = (ends ? half.y : half.x) - kWall - back, towards = side == Side::Front || side == Side::Right ? 1.0f : -1.0f;
    put(kind, ends ? along : towards * at, ends ? towards * at : along, facingIn(side), variant, storeyIndex);
}

void HouseType::addRooms(Side end, float wide, Furniture bed, int variant) {
    const glm::vec2 in = half - kWall;
    const float side = end == Side::Left ? -1.0f : 1.0f, x = side * (in.x - wide), split = in.y - 1.85f, mid = side * (in.x - 0.5f * wide);
    const int lamp = paint == HousePaint::Japan ? 1 : 0;
    addWall(false, x, -in.y, in.y, {split - 0.65f, split + 0.95f});
    addWall(true, split, std::min(x, side * in.x), std::max(x, side * in.x));
    if (bed == Furniture::Bunk) against(end, -in.y + furnitureSize(bed).x + 0.03f, bed, variant);
    else against(Side::Back, side * (in.x - furnitureSize(bed).x - 0.03f), bed, variant);
    against(end, in.y - 0.47f, Furniture::Toilet);
    against(end, split + 0.45f, Furniture::WashStand, lamp);
    put(Furniture::Rug, mid - side * 0.25f, in.y - 0.85f, 0.0f, 1);
    put(Furniture::HangingLamp, mid, 0.5f * (split - in.y), 0.0f, lamp);
    put(Furniture::HangingLamp, mid, in.y - 0.9f, 0.0f, lamp);
}

void HouseType::addRoomsUpstairs(float x, Furniture bed, int variant) {
    const glm::vec2 in = half - kWall;
    const float split = in.y - 1.9f;
    const int lamp = paint == HousePaint::Japan ? 1 : 0;
    addWall(false, x, -in.y, in.y, {-0.4f}, 1);
    addWall(true, split, -in.x, x, {x - 1.0f}, 1);
    against(Side::Back, in.x - furnitureSize(bed).x - 0.03f, bed, variant, 1);
    against(Side::Left, in.y - 0.47f, Furniture::Toilet, 0, 1);
    against(Side::Left, split + 0.45f, Furniture::WashStand, lamp, 1);
    put(Furniture::Bathtub, x - 0.95f, in.y - 0.49f, -1.5707963f, 0, 1);
    put(Furniture::Rug, 0.5f * (x - in.x) - 0.4f, in.y - 0.95f, 0.0f, 1, 1);
    put(Furniture::HangingLamp, 0.5f * (x + in.x), 0.0f, 0.0f, lamp, 1);
    put(Furniture::HangingLamp, 0.5f * (x - in.x), in.y - 0.95f, 0.0f, lamp, 1);
    put(Furniture::HangingLamp, -in.x + 1.6f, -0.4f, 0.0f, lamp, 1);
}

float HouseType::footprint() const {
    const float steps = floor + 0.7f;
    return glm::length(glm::vec2(half.x + 0.4f, half.y + std::max(porch + 0.6f * steps, 0.4f) * 0.7f));
}

glm::vec4 HouseType::stairwell() const {
    if (!stairs) return {0.0f, 0.0f, 0.0f, 0.0f};
    const float end = stairs->foot + stairs->direction * stairs->run * static_cast<float>(stairs->risers);
    return {std::min(stairs->foot, end), stairs->z - 0.5f * stairs->width - 0.02f, std::max(stairs->foot, end), stairs->z + 0.5f * stairs->width + 0.02f};
}

const HouseOpening& HouseType::mainDoor() const {
    return *std::ranges::find_if(openings, [](const HouseOpening& o) { return o.door && o.side == Side::Front; });
}

float HouseType::hinge() const {
    const HouseOpening& main = mainDoor();
    auto room = [&](float s) { // to the next window or the corner
        float free = half.x - s * main.at;
        for (const HouseOpening& o : openings)
            if (o.side == Side::Front && o.storey == 0 && !o.door && s * (o.at - main.at) > 0.0f) free = std::min(free, std::abs(o.at - main.at) - 0.5f * o.width);
        return free;
    };
    return room(1.0f) > room(-1.0f) + 0.01f ? 1.0f : -1.0f;
}

const std::vector<HouseType>& houseTypes() {
    static const std::vector<HouseType> types{fishermansHut(), stiltHouse(), beachBar(), boatShed(), cottage(), bakery(), townHouse(), tavern(), generalStore(),
                                              logCabin(), farmhouse(), captainsHouse(), longhouse(), whitewashedHouse(), beachHouse(), tallHut(), bookshop(), smithy(), windmill(), weaversHouse(), netLoft(), tradingPost(), barberShop(), barberHut(), harbourOffice(), basaltHouse(), teaHouse(), minka(),
                                              paperHouse(), machiya(), ryokan(), silkHouse(), scrollShop(), merchantHouse(), hairHouse(), warehouse(), landOffice(), settlersCabin(), settlersHouse(),
                                              stoneOffice(), whiteOffice(), paperOffice(), timberLodge(), stoneHall(), whiteVilla(), tiledHouse(), greatLodge(), stoneManor(), grandVilla(), tiledHall(), schoolhouse(), museum()};
    return types;
}

const HouseType* houseType(PropKind outside) {
    static const std::array<const HouseType*, kWorldKindCount> byKind = [] {
        std::array<const HouseType*, kWorldKindCount> a{};
        for (const HouseType& h : houseTypes()) a[static_cast<size_t>(h.outside)] = &h;
        return a;
    }();
    return isPlanned(outside) ? plannedHouse(outside) : byKind[static_cast<size_t>(outside)];
}

float roofHeight(const HouseType& h, float x, float z) {
    const float u = std::abs(x) / h.half.x, v = std::abs(z) / h.half.y;
    const float t = h.roof.shape == RoofShape::GableX ? v : h.roof.shape == RoofShape::GableZ ? u : std::max(u, v);
    return h.eaves() + h.roof.rise * (1.0f - t);
}

std::vector<Solid> houseSolids(const HouseType& h) {
    std::vector<Solid> out;
    constexpr float kWall = HouseType::kWall, kDeep = 1.4f; // foundations reach into the slope
    const float top = h.eaves() + 1.6f; // nobody climbs from the furniture onto the walls and out through the roof
    out.push_back({{0.0f, 0.5f * (h.floor - kDeep), 0.0f}, {h.half.x, 0.5f * (h.floor + kDeep), h.half.y}});
    // Walls. Windows stop people as well as the wall does.
    for (const Side side : {Side::Front, Side::Back, Side::Left, Side::Right}) {
        const bool ends = side == Side::Front || side == Side::Back;
        const float sign = side == Side::Front || side == Side::Right ? 1.0f : -1.0f;
        const float reach = ends ? h.half.x : h.half.y, off = sign * ((ends ? h.half.y : h.half.x) - 0.5f * kWall);
        auto piece = [&](float from, float to, float y0, float y1) {
            if (to - from < 0.02f) return;
            const float mid = 0.5f * (from + to), len = 0.5f * (to - from);
            out.push_back({ends ? glm::vec3(mid, 0.5f * (y0 + y1), off) : glm::vec3(off, 0.5f * (y0 + y1), mid), ends ? glm::vec3(len, 0.5f * (y1 - y0), 0.5f * kWall) : glm::vec3(0.5f * kWall, 0.5f * (y1 - y0), len)});
        };
        std::vector<const HouseOpening*> doors;
        for (const HouseOpening& o : h.openings)
            if (o.door && o.side == side) doors.push_back(&o);
        std::ranges::sort(doors, {}, [](const HouseOpening* o) { return o->at; });
        float from = -reach;
        const float ground = h.storeys > 1 ? h.level(1) : top;
        for (const HouseOpening* o : doors) {
            piece(from, o->at - 0.5f * o->width, h.floor, ground);
            piece(o->at - 0.5f * o->width, o->at + 0.5f * o->width, h.floor + o->height, ground);
            from = o->at + 0.5f * o->width;
        }
        piece(from, reach, h.floor, ground);
        if (h.storeys > 1) piece(-reach, reach, ground, top);
    }
    // Veranda with its railing, and the steps up to the door
    const HouseOpening& door = h.mainDoor();
    const float edge = h.half.y + h.porch;
    if (h.porch > 0.0f) {
        out.push_back({{0.0f, h.floor - 0.1f, h.half.y + 0.5f * h.porch}, {h.half.x, 0.1f, 0.5f * h.porch}});
        const float gap = 0.5f * door.width + 0.2f;
        for (const float s : {-1.0f, 1.0f}) {
            if (h.engawa) break; // no railing
            const float from = door.at + s * gap, to = s * h.half.x;
            out.push_back({{0.5f * (from + to), h.floor + 0.45f, edge - 0.06f}, {0.5f * std::abs(to - from), 0.45f, 0.06f}});
            out.push_back({{s * (h.half.x - 0.06f), h.floor + 0.45f, h.half.y + 0.5f * h.porch}, {0.06f, 0.45f, 0.5f * h.porch}});
        }
    }
    for (int i = 1; h.floor - 0.24f * static_cast<float>(i) > -0.75f; ++i) {
        const float y = h.floor - 0.24f * static_cast<float>(i);
        out.push_back({{door.at, y - 0.4f, edge + 0.32f * (static_cast<float>(i) - 0.5f)}, {0.5f * door.width + 0.18f, 0.4f, 0.17f}});
    }
    for (const InnerWall& w : h.walls) {
        const float lo = h.level(w.storey), hi = w.storey + 1 < h.storeys ? h.level(w.storey + 1) : top;
        const auto piece = [&](float from, float to, float y0, float y1) {
            if (to - from < 0.02f) return;
            const float mid = 0.5f * (from + to), len = 0.5f * (to - from), y = 0.5f * (y0 + y1), up = 0.5f * (y1 - y0);
            out.push_back(w.alongX ? Solid{{mid, y, w.at}, {len, up, InnerWall::kHalf}} : Solid{{w.at, y, mid}, {InnerWall::kHalf, up, len}});
        };
        float from = w.from;
        for (const float door : w.doorways) { // in their order along it
            piece(from, door - 0.5f * InnerWall::kDoor, lo, hi);
            piece(door - 0.5f * InnerWall::kDoor, door + 0.5f * InnerWall::kDoor, lo + InnerWall::kHead, hi);
            from = door + 0.5f * InnerWall::kDoor;
        }
        piece(from, w.to, lo, hi);
    }
    // Upper floors, stairs and the rail around the stairwell
    const glm::vec4 hole = h.stairwell(), area{-h.half.x, -h.half.y, h.half.x, h.half.y};
    for (int s = 1; s < h.storeys; ++s) {
        const float y = h.level(s);
        if (h.stairs) addSlab(out, area, hole, y - 0.16f, y);
        else out.push_back({{0.0f, y - 0.08f, 0.0f}, {h.half.x, 0.08f, h.half.y}});
    }
    if (h.stairs) {
        const HouseStairs& st = *h.stairs;
        const float rise = h.storey / static_cast<float>(st.risers), inner = stairsInner(h);
        for (int s = 0; s + 1 < h.storeys; ++s) {
            for (int i = 1; i < st.risers; ++i) { // solid down to the floor; an upper flight only under its treads, for there is one below
                const float x = st.foot + st.direction * st.run * (static_cast<float>(i) - 0.5f), y = rise * static_cast<float>(i), thick = s ? 0.5f * std::min(y, 0.30f) : 0.5f * y;
                out.push_back({{x, h.level(s) + y - thick, st.z}, {0.5f * st.run, thick, 0.5f * st.width}});
            }
            const float y = h.level(s + 1);
            out.push_back({{0.5f * (hole.x + hole.z), y + 0.45f, inner}, {0.5f * (hole.z - hole.x), 0.45f, 0.04f}});
            if (s + 2 == h.storeys) out.push_back({{st.foot, y + 0.45f, st.z}, {0.04f, 0.45f, 0.5f * st.width}}); // where the next flight begins it is open
        }
    }
    for (const Furnishing& f : h.furniture) {
        const glm::vec3 size = furnitureSize(f.kind);
        if (size.y <= 0.0f) continue;
        const float turn = std::abs(std::sin(f.yaw));
        if (turn > 0.3f && turn < 0.95f) { // standing askew in the room
            out.push_back({f.at + glm::vec3(0.0f, 0.5f * size.y, 0.0f), {size.x, 0.5f * size.y, size.z}, f.yaw});
            continue;
        }
        // Up to the wall where nobody fits in between: whoever fell into the slot would be pushed out of the house.
        const glm::vec2 at{f.at.x, f.at.z}, span = turn > 0.5f ? glm::vec2(size.z, size.x) : glm::vec2(size.x, size.z), wall = h.half - 0.5f * kWall;
        glm::vec2 lo = at - span, hi = at + span, least = -wall, most = wall;
        for (const InnerWall& w : h.walls) { // the walls of its own room
            const int k = w.alongX ? 1 : 0;
            if (std::abs(h.level(w.storey) - f.at.y) > 0.5f || w.from > hi[1 - k] || w.to < lo[1 - k]) continue;
            if (std::ranges::any_of(w.doorways, [&](float door) { return door + 0.5f * InnerWall::kDoor > lo[1 - k] && door - 0.5f * InnerWall::kDoor < hi[1 - k]; })) continue;
            (w.at < at[k] ? least : most)[k] = w.at < at[k] ? std::max(least[k], w.at) : std::min(most[k], w.at);
        }
        for (int k = 0; k < 2; ++k) {
            if (lo[k] - least[k] < 0.75f) lo[k] = least[k];
            if (most[k] - hi[k] < 0.75f) hi[k] = most[k];
        }
        out.push_back({{0.5f * (lo.x + hi.x), f.at.y + 0.5f * size.y, 0.5f * (lo.y + hi.y)}, {0.5f * (hi.x - lo.x), 0.5f * size.y, 0.5f * (hi.y - lo.y)}});
    }
    return out;
}

std::vector<Chimney> houseChimneys(const HouseType& h) {
    std::vector<Chimney> out;
    for (const Furnishing& f : h.furniture) {
        const bool hearth = f.kind == Furniture::Hearth;
        if (!hearth && f.kind != Furniture::Stove) continue;
        const glm::vec2 back{-std::sin(f.yaw), -std::cos(f.yaw)};
        const glm::vec2 p = glm::vec2(f.at.x, f.at.z) + back * (hearth ? 0.04f : 0.25f);
        const float ridge = h.eaves() + h.roof.rise, top = std::max(roofHeight(h, p.x, p.y) + 1.1f, hearth ? ridge + 0.35f : 0.0f);
        const bool turned = std::abs(back.x) > 0.5f;
        const glm::vec2 half = hearth ? (turned ? glm::vec2(0.29f, 0.44f) : glm::vec2(0.44f, 0.29f)) : glm::vec2(0.085f);
        out.push_back({{p.x, top, p.y}, half, f.at.y + (hearth ? 1.26f : 1.0f), !hearth});
    }
    return out;
}

std::vector<PointLight> houseLights(const HouseType& h) {
    std::vector<PointLight> out;
    for (const Furnishing& f : h.furniture) {
        const auto light = furnitureLight(f.kind);
        if (!light) continue;
        const float c = std::cos(f.yaw), s = std::sin(f.yaw);
        const glm::vec3 p = light->at;
        out.push_back({.position = f.at + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z), .radius = light->radius, .color = light->color, .intensity = light->intensity, .flicker = light->flicker,
                       .seed = std::fmod(std::abs(f.at.x * 3.7f + f.at.z * 1.3f), 1.0f), .dayFactor = light->dayFactor, .indoor = 2.0f});
    }
    // The lantern by the front door
    const HouseOpening& door = h.mainDoor();
    out.push_back({.position = {door.at - h.hinge() * (0.5f * door.width + 0.38f), h.floor + 1.88f, h.half.y + 0.42f}, .radius = 8.0f, .color = {1.0f, 0.62f, 0.32f}, .intensity = 2.0f, .flicker = 0.2f, .seed = 0.3f});
    return out;
}

std::vector<HouseRoom> houseRooms(const HouseType& h, glm::vec3 position, float yaw) {
    std::vector<HouseRoom> out;
    for (int s = 0; s < h.storeys; ++s) {
        const bool topmost = s + 1 == h.storeys;
        HouseRoom r{};
        r.origin = glm::vec4(position, glm::length(h.half) + 0.5f);
        r.frame = {std::cos(yaw), std::sin(yaw), h.half.x - 0.5f * HouseType::kWall, h.half.y - 0.5f * HouseType::kWall};
        r.heights = {h.level(s) - 0.08f, h.level(s + 1) + (topmost ? 0.06f : -0.08f), topmost ? h.roof.rise : 0.0f, static_cast<float>(h.roof.shape)};
        size_t n = 0;
        for (const HouseOpening& o : h.openings) {
            if (o.storey != s || n == kRoomOpenings) continue;
            const float y = h.level(s) + o.sill;
            r.openings[n++] = {o.at, 0.5f * o.width + 10.0f * static_cast<float>(o.side), y, y + o.height};
        }
        r.count.x = static_cast<float>(n);
        out.push_back(r);
    }
    return out;
}

} // namespace ocean
