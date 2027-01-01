#include "engine/homestead/Recipe.hpp"

#include "engine/homestead/Homestead.hpp"
#include "engine/items/Uses.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

const BenchInfo& benchInfo(Bench bench) {
    static constexpr std::array<BenchInfo, static_cast<size_t>(Bench::Count)> all{{
        {"stove", "cooking", "Bakeries and many homes have a stove. A campfire will do as well."},
        {"millstone", "milling", "There is one in the windmill."},
        {"anvil", "at the anvil", "There is one in the smithy."},
        {"loom", "weaving", "There is one in the weaver's house."},
        {"saw bench", "sawing", "Among the workshops in the plans."},
    }};
    return all[std::min(static_cast<size_t>(bench), all.size() - 1)];
}

std::optional<Bench> benchFor(const FurnitureUse& u) {
    if (!u.kind) return u.prop == PropKind::SawBench ? std::optional(Bench::Saw) : u.prop == PropKind::Campfire ? std::optional(Bench::Stove) : std::nullopt;
    switch (*u.kind) {
    case Furniture::Stove:
    case Furniture::Range:
    case Furniture::Irori: return Bench::Stove;
    case Furniture::Millstone: return Bench::Mill;
    case Furniture::Anvil: return Bench::Anvil;
    case Furniture::Loom: return Bench::Loom;
    default: return std::nullopt;
    }
}

const std::vector<Recipe>& recipes() {
    using B = Bench;
    static const std::vector<Recipe> all{
        {.id = "flour", .name = "flour", .about = "Everything good begins with it.", .bench = B::Mill, .takes = {{"wheat-sheaf", 1}}, .gives = "flour-sack", .seconds = 30.0f},
        // Meals: for the villagers, to take along, or to sell
        {.id = "bread", .name = "bread", .about = "The whole village wakes up to the smell.", .bench = B::Stove, .takes = {{"flour-sack", 1}}, .gives = "bread-basket", .seconds = 45.0f},
        {.id = "stew", .name = "vegetable stew", .about = "Better on the second day, if it lasts that long.", .bench = B::Stove, .takes = {{"carrot-crate", 1}, {"cabbage-crate", 1}}, .gives = "stew-pot", .seconds = 55.0f},
        {.id = "tomato-stew", .name = "tomato stew", .about = "Red to the elbows.", .bench = B::Stove, .takes = {{"tomato-crate", 1}, {"carrot-crate", 1}}, .gives = "stew-pot", .seconds = 50.0f},
        {.id = "fruit-pies", .name = "fruit pies", .about = "Put them on the windowsill at your own risk.", .bench = B::Stove, .takes = {{"flour-sack", 1}, {"fruit-crate", 1}}, .gives = "pie-tray", .seconds = 70.0f},
        {.id = "pumpkin-pies", .name = "pumpkin pies", .about = "There is always a slice missing.", .bench = B::Stove, .takes = {{"flour-sack", 1}, {"pumpkin-crate", 1}}, .gives = "pie-tray", .seconds = 65.0f},
        {.id = "fire-stew", .name = "fire stew", .about = "Keeps you warm for a week.", .bench = B::Stove, .takes = {{"pepper-crate", 1}, {"fish-barrel", 1}}, .gives = "fire-stew", .seconds = 75.0f},
        {.id = "honey-cakes", .name = "honey cakes", .about = "Merchants come a long way for these.", .bench = B::Stove, .takes = {{"flour-sack", 1}, {"honey-crate", 1}}, .gives = "honey-cakes", .seconds = 80.0f},
        {.id = "omelette", .name = "an omelette", .about = "Six eggs, or seven. Nobody counts.", .bench = B::Stove, .takes = {{"egg-basket", 1}, {"tomato-crate", 1}}, .gives = "omelette", .seconds = 40.0f},
        {.id = "pancakes", .name = "pancakes", .about = "The first one never works. The others vanish.", .bench = B::Stove, .takes = {{"flour-sack", 1}, {"egg-basket", 1}, {"milk-churn", 1}}, .gives = "pancakes", .seconds = 60.0f},
        {.id = "cheese", .name = "cheese", .about = "Milk, salt and a great deal of patience.", .bench = B::Stove, .takes = {{"milk-churn", 1}}, .gives = "cheese-box", .seconds = 90.0f},
        // Out of wood
        {.id = "planks", .name = "planks", .about = "Straight ones, mostly.", .bench = B::Saw, .takes = {{"timber", 2}}, .gives = "planks", .seconds = 40.0f},
        {.id = "chair", .name = "a chair", .about = "Four legs, all of them the same length.", .bench = B::Saw, .takes = {{"planks", 1}}, .gives = "chair", .seconds = 45.0f},
        {.id = "sea-chest", .name = "a sea chest", .about = "With iron corners.", .bench = B::Saw, .takes = {{"planks", 1}, {"iron", 1}}, .gives = "sea-chest", .seconds = 70.0f},
        {.id = "country-bed", .name = "a country bed", .about = "Somebody new could sleep in it.", .bench = B::Saw, .takes = {{"planks", 2}, {"wool-bale", 1}}, .gives = "country-bed", .seconds = 110.0f},
        // Out of iron
        {.id = "tools", .name = "tools", .about = "Everybody needs a hammer.", .bench = B::Anvil, .takes = {{"iron", 1}, {"planks", 1}}, .gives = "tool-crate", .seconds = 60.0f},
        {.id = "floor-lamp", .name = "a standing lamp", .about = "For a dark corner.", .bench = B::Anvil, .takes = {{"iron", 1}}, .gives = "floor-lamp", .seconds = 70.0f},
        // Out of wool
        {.id = "sailcloth", .name = "sailcloth", .about = "Ships can't have enough of it.", .bench = B::Loom, .takes = {{"wool-bale", 1}}, .gives = "sailcloth", .seconds = 50.0f},
        {.id = "warm-clothes", .name = "warm clothes", .about = "With a collar of fur.", .bench = B::Loom, .takes = {{"wool-bale", 1}, {"fur-bale", 1}}, .gives = "clothes-crate", .seconds = 90.0f},
        {.id = "large-rug", .name = "a large rug", .about = "It ties the room together.", .bench = B::Loom, .takes = {{"wool-bale", 1}}, .gives = "large-rug", .seconds = 80.0f},
    };
    return all;
}
uint8_t recipeIndex(std::string_view id) {
    const auto it = std::ranges::find(recipes(), id, &Recipe::id);
    return it == recipes().end() ? kNoRecipe : static_cast<uint8_t>(it - recipes().begin());
}

float Job::doneAt(double now) const { return std::clamp((done + rate * static_cast<float>(std::clamp(now - since, 0.0, 1e6))) / spec().seconds, 0.0f, 1.0f); }
void Job::settle(double now) { done = doneAt(now) * spec().seconds, since = now; }

std::vector<Workplace> workplaces(const Homestead& h, const WorldGenerator& world) {
    std::vector<Workplace> all;
    const auto turned = [](glm::vec3 v, float yaw) {
        const float c = std::cos(yaw), s = std::sin(yaw);
        return glm::vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
    };
    const auto add = [&](uint16_t piece, std::optional<Furniture> kind, PropKind prop, glm::vec3 at, float yaw) {
        for (size_t i = 0; i < uses().size(); ++i) {
            const FurnitureUse& u = uses()[i];
            if (kind ? u.kind != kind : u.kind || u.prop != prop) continue;
            const auto bench = benchFor(u);
            if (!bench) continue;
            if (std::ranges::none_of(all, [&](const Workplace& w) { return w.piece == piece && w.bench == *bench; })) all.push_back({piece, *bench, static_cast<uint8_t>(i), at + turned(u.at, yaw), yaw + u.yaw, at});
            return;
        }
    };
    static const uint16_t saw = buildableIndex("saw-bench"), fire = buildableIndex("campfire");
    for (const Built& p : h.pieces) {
        const Buildable& b = p.spec();
        if (b.house)
            for (const Furnishing& f : b.house->furniture) add(p.id, f.kind, PropKind::Count, p.position + turned(f.at, p.yaw), p.yaw + f.yaw);
        else if (b.furniture()) add(p.id, kPieces[static_cast<size_t>(b.piece)].kind, PropKind::Count, p.position, p.yaw);
        else if (p.kind == saw || p.kind == fire) add(p.id, std::nullopt, p.kind == saw ? PropKind::SawBench : PropKind::Campfire, b.footing == Footing::Ground ? glm::vec3(p.position.x, world.height({p.position.x, p.position.z}), p.position.z) : p.position, p.yaw);
    }
    return all;
}
const Workplace* workplaceOf(std::span<const Workplace> all, uint8_t use, glm::vec3 origin) {
    const auto it = std::ranges::find_if(all, [&](const Workplace& w) { return w.use == use && glm::length(w.origin - origin) < 0.6f; });
    return it == all.end() ? nullptr : &*it;
}
const Workplace* workplaceAt(const Homestead& h, const WorldGenerator& world, uint8_t use, glm::vec3 origin) {
    static thread_local std::vector<Workplace> all;
    all = workplaces(h, world);
    return workplaceOf(all, use, origin);
}

bool canMake(const Homestead& h, const Recipe& r) {
    return std::ranges::all_of(r.takes, [&](const Material& m) { return h.stocked(m.type()) >= m.count; });
}
const Job* jobAt(const Homestead& h, uint16_t piece, Bench bench) {
    const Job* first = nullptr;
    for (const Job& j : h.jobs) {
        if (j.piece != piece || j.spec().bench != bench) continue;
        if (j.begun || canMake(h, j.spec())) return &j; // what lacks something lets the others pass
        if (!first) first = &j;
    }
    return first;
}

} // namespace ocean
