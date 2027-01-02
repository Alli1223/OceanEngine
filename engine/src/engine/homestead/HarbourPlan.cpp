#include "engine/homestead/HarbourPlan.hpp"

#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kQuarter = glm::half_pi<float>();
glm::vec2 inWorld(const Site& s, glm::vec2 p) {
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    return glm::vec2(s.position.x, s.position.z) + glm::vec2(c * p.x + n * p.y, -n * p.x + c * p.y);
}

constexpr float kOffJoint = 0.35f; // what stands on a pier stands on one section, not between two

struct Draft {
    HarbourPlan plan;
    // Sections out to sea from (x, y); the end of them
    float out(float x, float y, int sections) {
        for (int i = 0; i < sections; ++i) plan.parts.push_back({"pier", {x, y + kPierSection * (static_cast<float>(i) + 0.5f)}, 0.0f, true});
        return y + kPierSection * static_cast<float>(sections);
    }
    // Along the shore across the end of what comes from the land at y, from the middle outwards; its outer edge
    float across(float y, int left, int right) {
        const float middle = y + kPierHalf;
        for (int i = 0; i <= std::max(left, right); ++i)
            for (const int side : {1, -1})
                if (i <= (side > 0 ? right : left) && (i || side > 0)) plan.parts.push_back({"pier", {kPierSection * static_cast<float>(i * side), middle}, kQuarter, true});
        return middle + kPierHalf;
    }
    void add(std::string_view what, float x, float y, float yaw = 0.0f) { plan.parts.push_back({what, {x, y}, yaw}); }
    void lamps(float x, float from, float to, float every = 12.0f) {
        float side = 1.0f;
        for (float y = from; y <= to; y += every, side = -side) add("lamp-post", x + side * 1.05f, y - kOffJoint, side > 0 ? -kQuarter : kQuarter);
    }
    void beach() { // what lies about where fishermen are
        add("net-rack", -5.0f, -2.5f, 0.2f), add("fish-rack", 5.0f, -3.0f, -0.15f);
    }
};

HarbourPlan jetty() {
    Draft d{{.id = "jetty", .name = "fishing jetty", .about = "Ready made. A short pier for two sloops and the rowing boats, with racks for nets and fish.", .basins = {{{-8.0f, 9.0f}, {8.0f, 36.0f}, -2.8f}}, .berths = 2}};
    const float end = d.out(0.0f, 0.0f, 7);
    d.lamps(0.0f, 4.0f, end - 1.0f);
    d.beach();
    return d.plan;
}
HarbourPlan tradingPier() {
    Draft d{{.id = "pier", .name = "trading pier", .about = "Ready made. A long pier with a crane, dug deep enough for a ship on either side.", .basins = {{{-17.0f, 15.0f}, {17.0f, 66.0f}}}, .berths = 2}};
    const float end = d.out(0.0f, 0.0f, 11);
    d.lamps(0.0f, 8.0f, end);
    d.add("crane", 0.6f, 24.8f, kQuarter);
    d.add("beacon", 4.5f, -1.0f), d.beach();
    d.add("cargo", -5.5f, -6.0f, 0.3f);
    return d.plan;
}
HarbourPlan bentArm() {
    Draft d{{.id = "arm", .name = "sheltered harbour", .about = "Ready made. A pier that bends round, with calm water behind it.", .basins = {{{-17.0f, 15.0f}, {44.0f, 68.0f}}}, .berths = 3}};
    const float end = d.out(0.0f, 0.0f, 10), edge = d.across(end, 0, 8);
    d.lamps(0.0f, 8.0f, end - 2.0f);
    d.add("beacon", 32.5f, 0.5f * (end + edge));
    d.add("crane", 0.6f, 28.8f, kQuarter), d.add("lamp-post", 13.6f, edge - 0.2f), d.add("lamp-post", 25.6f, edge - 0.2f);
    d.add("cargo", 5.5f, -6.0f, -0.3f), d.beach();
    return d.plan;
}
HarbourPlan twinPiers() {
    Draft d{{.id = "twin", .name = "twin piers", .about = "Ready made. Two long arms with room for four ships between and beside them.", .basins = {{{-34.0f, 19.0f}, {34.0f, 72.0f}}}, .berths = 4}};
    const float end = d.out(0.0f, 0.0f, 4), edge = d.across(end, 4, 4);
    for (const float x : {-16.0f, 16.0f}) {
        const float tip = d.out(x, edge, 7);
        d.lamps(x, edge + 8.0f, tip);
        d.add("crane", x + (x > 0 ? 0.6f : -0.6f), edge + 16.8f, x > 0 ? kQuarter : -kQuarter);
    }
    d.lamps(0.0f, 8.0f, 8.0f), d.add("bench", 0.0f, edge - 0.45f);
    d.add("beacon", 4.5f, -1.0f), d.beach(), d.add("cargo", -6.0f, -6.0f, 0.3f);
    return d.plan;
}
HarbourPlan grandHarbour() {
    Draft d{{.id = "grand", .name = "grand harbour", .about = "Ready made. Three great piers behind a quay with a light at either end: room for six ships, two of them as long as the Great Britain.", .basins = {{{-46.0f, 23.0f}, {46.0f, 104.0f}}}, .berths = 6}};
    const float end = d.out(0.0f, 0.0f, 5), edge = d.across(end, 8, 8);
    for (const float x : {-28.0f, 0.0f, 28.0f}) {
        const float tip = d.out(x, edge, 12);
        d.lamps(x, edge + 8.0f, tip);
        d.add("crane", x + 0.6f, edge + 16.8f, kQuarter);
    }
    for (const float x : {-32.5f, 32.5f}) d.add("beacon", x, end + kPierHalf);
    d.lamps(0.0f, 8.0f, 16.0f, 8.0f), d.beach();
    for (const float x : {-9.0f, 9.0f}) d.add("cargo", x, -5.0f, 0.03f * x), d.add("lamp-post", 1.35f * x, end + 0.2f, glm::pi<float>());
    d.add("anchors", 5.5f, -7.0f, 0.5f);
    return d.plan;
}

} // namespace

const std::vector<HarbourPlan>& harbourPlans() {
    static const std::vector<HarbourPlan> all{jetty(), tradingPier(), bentArm(), twinPiers(), grandHarbour()};
    return all;
}
glm::vec2 HarbourPlan::half() const {
    glm::vec2 most{1.0f};
    for (const PlanPart& p : parts) most = glm::max(most, glm::abs(p.at) + 2.0f);
    return most;
}

float seaward(const WorldGenerator& world, glm::vec2 p) {
    glm::vec2 down{0.0f};
    for (int i = 0; i < 16; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 16.0f;
        const glm::vec2 way{std::sin(a), std::cos(a)};
        for (const float r : {8.0f, 18.0f, 30.0f}) down -= way * std::clamp(world.height(p + r * way), -8.0f, 8.0f);
    }
    return glm::length(down) > 1e-3f ? std::atan2(down.x, down.y) : 0.0f;
}

PlannedHarbour plannedHarbour(const Homestead& h, const WorldGenerator& world, const Island& island, const HarbourPlan& plan, Site s) {
    PlannedHarbour r{.site = s};
    // To the top of the beach
    bool beach = false;
    for (int i = 0; i <= 60 && !beach; ++i)
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec2 p = inWorld(s, {0.0f, side * 0.5f * static_cast<float>(i)});
            const float y = world.height(p);
            if (y < 0.65f || y > 1.2f || world.height(p + 4.0f * glm::vec2(std::sin(s.yaw), std::cos(s.yaw))) > y) continue;
            r.site.position = {p.x, 0.0f, p.y}, beach = true;
            break;
        }
    if (!beach) r.obstacle = Obstacle::NeedsShore;
    Homestead with = h; // each stands on, or joins, those before it
    const auto charge = [&](const Buildable& b) {
        for (const Material& m : b.cost) {
            const auto it = std::ranges::find(r.price.materials, m.item, &Material::item);
            if (it == r.price.materials.end()) r.price.materials.push_back(m);
            else it->count += m.count;
        }
        r.price.gold += b.gold;
    };
    for (const PlanPart& p : plan.parts) {
        const uint16_t kind = buildableIndex(p.what);
        const Buildable& b = buildables()[kind];
        const glm::vec2 at = inWorld(r.site, p.at);
        Site here{{at.x, kPierDeck, at.y}, r.site.yaw + p.yaw};
        if (b.footing != Footing::Deck) here = settled(with, world, b, here, floorAt(with, world, at));
        const Obstacle o = roomFor(with, world, island, b, here);
        if (o != Obstacle::None && r.obstacle == Obstacle::None && p.must) r.obstacle = o;
        if (o != Obstacle::None && !p.must) continue;
        const Built piece{static_cast<uint16_t>(0xf000u + r.parts.size()), kind, here.position, here.yaw};
        r.parts.push_back(piece), with.pieces.push_back(piece);
        charge(b);
    }
    return r;
}

float seabed(const HarbourPlan& plan, glm::vec2 local, float now) { // how deep it is to be there
    float next = now;
    for (const Basin& b : plan.basins) {
        const glm::vec2 out = glm::max(glm::max(b.lo - local, local - b.hi), 0.0f);
        const float t = std::clamp(1.0f - glm::length(out) / 6.0f, 0.0f, 1.0f), w = t * t * (3.0f - 2.0f * t);
        next = std::min(next, now + w * (std::min(b.height, now) - now));
    }
    return next;
}
float dugOut(const HarbourPlan& plan, const Site& s, glm::vec2 p, float now) {
    const glm::vec2 d = p - glm::vec2(s.position.x, s.position.z);
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    return seabed(plan, {c * d.x - n * d.y, n * d.x + c * d.y}, now);
}
std::vector<std::array<int, 3>> basinPoints(const Homestead& h, const WorldGenerator& world, const HarbourPlan& plan, const Site& s) {
    std::vector<std::array<int, 3>> points;
    const WorldGenerator& made = world.asMade();
    glm::vec2 lo{1e9f}, hi{-1e9f};
    for (const Basin& b : plan.basins)
        for (const float x : {b.lo.x - 6.0f, b.hi.x + 6.0f})
            for (const float y : {b.lo.y - 6.0f, b.hi.y + 6.0f}) lo = glm::min(lo, inWorld(s, {x, y})), hi = glm::max(hi, inWorld(s, {x, y}));
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    for (int z = static_cast<int>(std::floor(lo.y / WorldEdits::kSpacing)); z <= static_cast<int>(std::ceil(hi.y / WorldEdits::kSpacing)); ++z)
        for (int x = static_cast<int>(std::floor(lo.x / WorldEdits::kSpacing)); x <= static_cast<int>(std::ceil(hi.x / WorldEdits::kSpacing)); ++x) {
            const glm::vec2 p = glm::vec2(x, z) * WorldEdits::kSpacing, d = p - glm::vec2(s.position.x, s.position.z);
            const int before = world.edits().point(x, z);
            const float base = made.height(p), now = base + static_cast<float>(before) * WorldEdits::kStep;
            const float next = std::max(now + (seabed(plan, {c * d.x - n * d.y, n * d.x + c * d.y}, now) - now) * givesWay(h, p), base - kMostLift);
            if (const int u = static_cast<int>(std::lround((next - base) / WorldEdits::kStep)); u < before) points.push_back({x, z, u});
        }
    return points;
}

} // namespace ocean
