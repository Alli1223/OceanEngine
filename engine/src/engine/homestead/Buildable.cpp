#include "engine/homestead/Buildable.hpp"

#include "engine/world/HousePlan.hpp"

#include "engine/homestead/HarbourPlan.hpp"
#include "engine/homestead/Livestock.hpp"
#include "engine/homestead/Office.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/Quay.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <mutex>

namespace ocean {

namespace {

using K = PropKind;

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 inWorld(const Site& s, glm::vec3 p) {
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    return s.position + glm::vec3(c * p.x + n * p.z, p.y, -n * p.x + c * p.z);
}

// Just this prop, where it was put
auto just(PropKind kind, float clear, float sink = 0.0f) {
    return [=](LayoutContext& ctx, const Site& s) {
        ctx.place(kind, s.position - glm::vec3(0.0f, sink, 0.0f), s.yaw);
        if (clear > 0.0f) ctx.clear(flat(s.position), clear);
    };
}
// A tree, a little different each time
auto tree(PropKind kind, float least, float most) {
    return [=](LayoutContext& ctx, const Site& s) {
        ctx.place(kind, s.position - glm::vec3(0.0f, 0.06f, 0.0f), s.yaw + ctx.rng.range(-3.0f, 3.0f), ctx.rng.range(least, most));
        ctx.clear(flat(s.position), 1.6f);
    };
}
// The same thing several times in a row along its Z, each on its own bit of ground
auto row(PropKind kind, int count, float apart, float turned, float clear, float sink = 0.0f) {
    return [=](LayoutContext& ctx, const Site& s) {
        for (int i = 0; i < count; ++i) {
            const glm::vec2 p = flat(inWorld(s, {0.0f, 0.0f, apart * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1))}));
            ctx.placeOnGround(kind, p, s.yaw + turned, 1.0f, sink);
            ctx.clear(p, clear);
        }
    };
}
// A path of pieces that lie as the ground does. `turn`: round, under both ends, so that there is no gap in a bend
constexpr float kPathTile = 1.2f;
auto path(PropKind kind, std::optional<PropKind> turn, float half, float clear) {
    return [=](LayoutContext& ctx, const Site& s) {
        const float lift = 0.008f * static_cast<float>(ctx.rng.rangeInt(0, 3)); // where two of them cross, one lies on top
        for (const float z : {-0.5f * kPathTile, 0.5f * kPathTile}) {
            const glm::vec2 p = flat(inWorld(s, {0.0f, 0.0f, z}));
            ctx.lay(kind, p, s.yaw + (ctx.rng.chance(0.5f) ? 3.1415927f : 0.0f), {half, 0.5f * kPathTile}, lift), ctx.clear(p, clear);
        }
        if (!turn) return;
        for (const float z : {-kPathTile, kPathTile}) ctx.lay(*turn, flat(inWorld(s, {0.0f, 0.0f, z})), s.yaw, {0.7f * half, 0.7f * half}, lift - 0.006f);
    };
}
// A block of a quay, down to the sea bed
auto quay(PropKind top, PropKind foot) {
    return [=](LayoutContext& ctx, const Site& s) {
        ctx.place(top, s.position, s.yaw), ctx.clear(flat(s.position), 3.2f);
        float bed = 0.0f;
        for (const float x : {-2.0f, 0.0f, 2.0f})
            for (const float z : {-2.0f, 0.0f, 2.0f}) bed = std::min(bed, ctx.height(flat(inWorld(s, {x, 0.0f, z}))));
        for (float y = s.position.y - kQuayBlock; y > bed; y -= kQuayBlock) ctx.place(foot, {s.position.x, y, s.position.z}, s.yaw);
    };
}
// A great work: first its foundations, then a kind for every step that is done. `light`: how high its lamp is
auto work(PropKind first, float clear, float light) {
    return [=](LayoutContext& ctx, const Site& s) {
        const int step = std::clamp(s.step, 0, 3);
        ctx.place(static_cast<PropKind>(static_cast<size_t>(first) + static_cast<size_t>(step)), s.position, s.yaw), ctx.clear(flat(s.position), clear);
        if (light > 0.0f && step == 3) ctx.light(s.position + glm::vec3(0.0f, light, 0.0f), {.color = {1.0f, 0.78f, 0.42f}, .radius = 70.0f, .intensity = 30.0f});
    };
}
const LightStyle kFlame{.color = {1.0f, 0.5f, 0.17f}, .radius = 10.0f, .intensity = 6.0f, .flicker = 1.0f};

std::vector<Buildable> handmade() {
    using G = BuildGroup;
    using F = Footing;
    constexpr float kQuarter = 1.5707963f;
    return {
        // --- What comes with the island (Homestead.cpp, settle())
        {.id = "stockyard", .name = "stockyard", .about = "Where materials and goods are kept.", .group = G::Workshops, .footing = F::Level, .half = {3.5f, 2.5f}, .height = 1.0f,
         .build = [](LayoutContext& ctx, const Site& s) { ctx.place(K::Stockyard, s.position, s.yaw), ctx.clear(flat(s.position), 4.6f); }, .fixed = true},
        {.id = "stock-board", .name = "stock board", .about = "What is in the yard, and what traders may have.", .group = G::Workshops, .footing = F::Level, .half = {0.9f, 0.3f}, .height = 2.0f,
         .build = just(K::StockBoard, 1.6f), .fixed = true},

        // --- Harbour
        {.id = "pier", .name = "pier section", .about = "Four metres. Four in a row over two metres of water make a berth for a sloop, six over five metres one for a galleon.", .group = G::Harbour, .footing = F::Deck, .half = {kPierHalf, 0.5f * kPierSection}, .height = 0.4f,
         .cost = {{"timber", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Dock, s.position, s.yaw), ctx.clear(flat(s.position), kPierHalf + 3.5f);
         }, .step = kPierSection},
        {.id = "stone-quay", .name = "stone quay", .about = "Four metres square, from the sea bed up. Side by side they make a harbour front; bollards and ladders come by themselves.", .group = G::Harbour, .footing = F::Deck, .half = {2.0f, 2.0f}, .height = 0.5f,
         .cost = {{"stone", 3}}, .build = quay(K::StoneQuay, K::StoneQuayFoot), .step = 4.0f, .quay = true},
        {.id = "stone-quay-steps", .name = "stone quay steps", .about = "Down to the water, or to the beach. Turn them with the wheel.", .group = G::Harbour, .footing = F::Deck, .half = {2.0f, 2.0f}, .height = 0.5f,
         .cost = {{"stone", 2}}, .build = quay(K::StoneQuaySteps, K::StoneQuayFoot), .quay = true},
        {.id = "wooden-quay", .name = "wooden quay", .about = "Piles, planking and a flat deck: four metres square. Joins on to stone ones and to piers.", .group = G::Harbour, .footing = F::Deck, .half = {2.0f, 2.0f}, .height = 0.5f,
         .cost = {{"timber", 3}}, .build = quay(K::WoodenQuay, K::WoodenQuayFoot), .step = 4.0f, .quay = true},
        {.id = "wooden-quay-steps", .name = "wooden quay steps", .about = "Down to the water, or to the beach. Turn them with the wheel.", .group = G::Harbour, .footing = F::Deck, .half = {2.0f, 2.0f}, .height = 0.5f,
         .cost = {{"timber", 2}}, .build = quay(K::WoodenQuaySteps, K::WoodenQuayFoot), .quay = true},
        {.id = "crane", .name = "harbour crane", .about = "Swings cargo from ship to shore.", .group = G::Harbour, .footing = F::Floor, .half = {0.65f, 0.75f}, .height = 4.4f, .cost = {{"timber", 3}, {"iron", 1}},
         .build = just(K::HarbourCrane, 1.6f)},
        {.id = "cargo", .name = "stack of cargo", .about = "Crates and barrels, for the look of the thing.", .group = G::Harbour, .footing = F::Floor, .half = {1.5f, 0.8f}, .height = 1.3f, .cost = {{"timber", 1}}, .build = just(K::CargoStack, 1.8f)},
        {.id = "net-rack", .name = "net rack", .about = "Nets hung up to dry.", .group = G::Harbour, .footing = F::Ground, .half = {1.95f, 0.6f}, .height = 2.0f, .cost = {{"timber", 1}}, .build = just(K::NetRack, 2.2f)},
        {.id = "fish-rack", .name = "fish rack", .about = "Fish drying in the wind.", .group = G::Harbour, .footing = F::Ground, .half = {1.4f, 0.6f}, .height = 1.8f, .cost = {{"timber", 1}}, .build = just(K::FishRack, 1.8f)},
        {.id = "anchors", .name = "old anchors", .about = "They have stories to tell.", .group = G::Harbour, .footing = F::Ground, .half = {1.0f, 0.7f}, .height = 0.9f, .cost = {{"iron", 1}}, .build = just(K::AnchorPile, 1.5f)},
        {.id = "beacon", .name = "harbour light", .about = "Shows ships the way in at night.", .group = G::Harbour, .footing = F::Floor, .half = {1.2f, 1.2f}, .height = 5.5f, .cost = {{"timber", 2}, {"stone", 4}, {"iron", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::HarbourBeacon, s.position, s.yaw), ctx.clear(flat(s.position), 1.8f);
             ctx.light(s.position + glm::vec3(0.0f, 4.6f, 0.0f), {.color = {1.0f, 0.72f, 0.36f}, .radius = 26.0f, .intensity = 12.0f, .flicker = 0.1f});
         }},
        {.id = "lighthouse", .name = "lighthouse", .about = "Seen from miles away: more trading ships will call.", .group = G::Harbour, .footing = F::Level, .half = {3.0f, 3.0f}, .height = 17.0f, .stage = TownStage::Harbour, .cost = {{"timber", 6}, {"stone", 18}, {"iron", 4}}, .gold = 200,
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Lighthouse, s.position, s.yaw), ctx.clear(flat(s.position), 4.2f);
             ctx.light(s.position + glm::vec3(0.0f, 15.0f, 0.0f), {.color = {1.0f, 0.72f, 0.36f}, .radius = 40.0f, .intensity = 16.0f});
         }},
        {.id = "great-lighthouse", .name = "great lighthouse", .about = "A great work, in three steps, with what you bring. Ships from everywhere will find you.", .group = G::Harbour, .footing = F::Level, .half = {5.2f, 5.2f}, .height = 34.0f, .stage = TownStage::Harbour, .gold = 100,
         .build = work(K::GreatLight0, 6.5f, 31.5f), .work = {{{"stone", 40}, {"timber", 20}}, {{"stone", 60}, {"planks", 10}, {"iron", 10}}, {{"obsidian-crate", 2}, {"iron", 15}, {"tool-crate", 3}}}},
        {.id = "slipway", .name = "ship on the slipway", .about = "She will be finished one day. Or the day after.", .group = G::Harbour, .footing = F::Level, .half = {3.0f, 7.6f}, .height = 5.0f, .cost = {{"timber", 14}, {"planks", 6}, {"iron", 2}},
         .build = just(K::Slipway, 7.5f), .rare = 0},

        // --- Work
        {.id = "market-stall", .name = "market stall", .about = "From a village on, visitors leave gold here every morning: more for more kinds of goods in the yard. Four are enough.", .group = G::Workshops, .footing = F::Floor, .half = {1.4f, 0.9f}, .height = 2.6f, .cost = {{"timber", 2}}, .build = just(K::MarketStall, 2.0f)},

        {.id = "saw-bench", .name = "saw bench", .about = "Makes planks out of timber, and furniture out of planks.", .group = G::Workshops, .footing = F::Level, .half = {1.1f, 0.9f}, .height = 1.1f, .cost = {{"timber", 2}, {"iron", 1}},
         .build = just(K::SawBench, 1.8f)},

        // --- Farm
        {.id = "field", .name = "field", .about = "Sow something, and water it. Hold the button for several: they join on.", .group = G::Farm, .footing = F::Level, .half = {2.0f, 1.5f}, .height = 0.5f, .cost = {{"timber", 1}}, .gold = 3,
         .build = just(K::Field, 2.6f), .step = 3.0f, .field = true, .joins = true},
        {.id = "rain-barrel", .name = "rain barrel", .about = "Never empty. Fill the watering can here.", .group = G::Farm, .footing = F::Ground, .half = {0.42f, 0.42f}, .height = 1.0f, .cost = {{"timber", 2}},
         .build = just(K::RainBarrel, 0.9f), .water = true},
        {.id = "hand-cart", .name = "hand cart", .about = "The harvest of all fields within 25 metres goes straight to the yard.", .group = G::Farm, .footing = F::Level, .half = {1.0f, 1.1f}, .height = 1.2f, .stage = TownStage::Hamlet, .cost = {{"timber", 4}, {"iron", 1}}, .gold = 25,
         .build = just(K::Cart, 1.8f)},
        {.id = "well", .name = "well", .about = "Cold, clear water: fill the watering can here.", .group = G::Farm, .footing = F::Level, .half = {1.3f, 1.1f}, .height = 2.9f, .cost = {{"timber", 1}, {"stone", 2}}, .build = just(K::Well, 2.0f), .water = true},
        {.id = "scarecrow", .name = "scarecrow", .about = "The gulls are not impressed.", .group = G::Farm, .footing = F::Ground, .half = {0.4f, 0.3f}, .height = 1.7f, .cost = {{"timber", 1}}, .build = just(K::Scarecrow, 0.8f)},
        {.id = "hen-run", .name = "hen run", .about = "A house on legs, with nests: room for five hens. Buy them at the trough.", .group = G::Farm, .footing = F::Level, .half = {2.8f, 2.6f}, .height = 1.95f, .cost = {{"timber", 6}}, .gold = 15,
         .build = just(K::HenRun, 4.0f), .pen = penType("hen-run")},
        {.id = "paddock", .name = "paddock", .about = "A fence and a shelter for four: goats, sheep and cows. Buy them at the trough.", .group = G::Farm, .footing = F::Level, .half = {4.4f, 3.8f}, .height = 2.5f, .stage = TownStage::Hamlet, .cost = {{"timber", 12}, {"stone", 2}}, .gold = 30,
         .build = just(K::Paddock, 6.0f), .pen = penType("paddock")},
        {.id = "vegetable-patch", .name = "fruit and vegetables", .about = "Looks after itself: a crate now and then.", .group = G::Farm, .footing = F::Level, .half = {1.6f, 1.2f}, .height = 1.6f, .stage = TownStage::Hamlet, .cost = {{"timber", 1}}, .gold = 15,
         .build = just(K::Vegetables, 2.2f), .produce = Produce{"fruit-crate", 900.0f}},
        {.id = "beehive", .name = "beehive", .about = "Bees make honey, whoever they work for.", .group = G::Farm, .footing = F::Ground, .half = {0.4f, 0.5f}, .height = 1.0f, .stage = TownStage::Hamlet, .cost = {{"timber", 1}}, .gold = 30,
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Beehive, s.position, s.yaw), ctx.clear(flat(s.position), 1.4f);
             ctx.layout.hives.emplace_back(s.position, s.yaw);
         }, .produce = Produce{"honey-crate", 1200.0f}},
        {.id = "nursery", .name = "tree nursery", .about = "Young trees, thinned out now and then: a little timber.", .group = G::Farm, .footing = F::Level, .half = {2.4f, 1.8f}, .height = 1.5f, .stage = TownStage::Hamlet, .cost = {{"timber", 4}}, .gold = 20,
         .build = just(K::SaplingBed, 3.2f), .produce = Produce{"timber", 260.0f}},

        // --- Paths and what stands beside them
        {.id = "stone-path", .name = "stone path", .about = "Hold the button and draw it where you like.", .group = G::Paths, .footing = F::Ground, .half = {0.55f, 1.55f}, .height = 0.1f, .cost = {{"stone", 1}},
         .build = row(K::PavingStones, 2, 1.55f, 0.0f, 0.9f, 0.07f), .step = 3.1f, .path = true},
        {.id = "stepping-stones", .name = "stepping stones", .about = "One flat stone to a stride, and grass between them.", .group = G::Paths, .footing = F::Ground, .half = {0.45f, kPathTile}, .height = 0.1f, .gold = 1,
         .build = path(K::SteppingStones, {}, 0.45f, 0.35f), .step = 2.0f * kPathTile, .path = true},
        {.id = "flagstones", .name = "paved path", .about = "Flagstones edge to edge: no grass comes through.", .group = G::Paths, .footing = F::Ground, .half = {1.0f, kPathTile}, .height = 0.1f, .cost = {{"stone", 1}},
         .build = path(K::Flagstones, K::FlagstoneTurn, 1.0f, 1.25f), .step = 2.0f * kPathTile, .path = true},
        {.id = "gravel-trail", .name = "gravel trail", .about = "A little gravel, trodden into the grass.", .group = G::Paths, .footing = F::Ground, .half = {0.6f, kPathTile}, .height = 0.1f, .gold = 1,
         .build = path(K::GravelTrail, {}, 0.6f, 0.45f), .step = 2.0f * kPathTile, .path = true},
        {.id = "gravel-path", .name = "gravel path", .about = "Raked even, between two rows of stones.", .group = G::Paths, .footing = F::Ground, .half = {1.0f, kPathTile}, .height = 0.1f, .gold = 2,
         .build = path(K::GravelPath, K::GravelTurn, 1.0f, 1.25f), .step = 2.0f * kPathTile, .path = true},
        {.id = "plank-trail", .name = "plank trail", .about = "A plank to every step.", .group = G::Paths, .footing = F::Ground, .half = {0.6f, kPathTile}, .height = 0.1f, .gold = 1,
         .build = path(K::PlankTrail, {}, 0.6f, 0.55f), .step = 2.0f * kPathTile, .path = true},
        {.id = "boardwalk", .name = "boardwalk", .about = "Planks close together, flat over the sand.", .group = G::Paths, .footing = F::Ground, .half = {1.0f, kPathTile}, .height = 0.1f, .cost = {{"timber", 1}},
         .build = path(K::Boardwalk, K::BoardwalkTurn, 1.0f, 1.25f), .step = 2.0f * kPathTile, .path = true},
        {.id = "fence", .name = "fence", .about = "Six metres of it.", .group = G::Paths, .footing = F::Ground, .half = {0.15f, 3.1f}, .height = 1.0f, .cost = {{"timber", 1}}, .build = row(K::Fence, 2, 3.1f, kQuarter, 0.7f), .step = 6.2f},
        {.id = "bridge", .name = "arched bridge", .about = "Over a ditch, or over nothing at all.", .group = G::Paths, .footing = F::Ground, .half = {0.9f, 4.1f}, .height = 2.2f, .cost = {{"timber", 3}},
         .build = just(K::ArchedBridge, 0.0f)},
        {.id = "sign-post", .name = "signpost", .about = "This way. Or that.", .group = G::Paths, .footing = F::Ground, .half = {0.4f, 0.4f}, .height = 2.4f, .cost = {{"timber", 1}}, .build = just(K::SignPost, 0.9f)},
        {.id = "torii", .name = "torii", .about = "A gate to somewhere quiet.", .group = G::Paths, .footing = F::Ground, .half = {2.6f, 0.3f}, .height = 4.1f, .cost = {{"timber", 3}}, .build = just(K::Torii, 2.0f)},

        // --- Garden
        {.id = "bench", .name = "bench", .about = "To sit and look at it all.", .group = G::Garden, .footing = F::Floor, .half = {0.8f, 0.3f}, .height = 0.9f, .cost = {{"timber", 1}}, .build = just(K::TownBench, 1.2f)},
        {.id = "flower-bed", .name = "flower bed", .about = "Mixed colours.", .group = G::Garden, .footing = F::Ground, .half = {1.1f, 0.45f}, .height = 0.9f, .gold = 6, .build = just(K::FlowerBed, 1.2f)},
        {.id = "oak", .name = "oak", .about = "Give it time.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 9.0f, .gold = 8, .build = tree(K::Oak, 0.55f, 0.8f)},
        {.id = "maple", .name = "maple", .about = "Red in the evening sun.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 7.0f, .gold = 12, .build = tree(K::RedMaple, 0.7f, 1.0f)},
        {.id = "cherry", .name = "cherry tree", .about = "Always in blossom.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 7.0f, .gold = 14, .build = tree(K::CherryTree, 0.7f, 1.0f)},
        {.id = "pine", .name = "pine", .about = "Good against the wind.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 10.0f, .gold = 8, .build = tree(K::Pine, 0.6f, 0.85f)},
        {.id = "palm", .name = "palm", .about = "For under a hammock.", .group = G::Garden, .footing = F::Ground, .half = {0.4f, 0.4f}, .height = 8.0f, .gold = 8, .build = tree(K::Palm0, 0.8f, 1.05f)},
        {.id = "hydrangea", .name = "hydrangea", .about = "Blue, mostly.", .group = G::Garden, .footing = F::Ground, .half = {0.7f, 0.7f}, .height = 1.2f, .gold = 5, .build = just(K::Hydrangea, 0.9f)},
        {.id = "koi-pond", .name = "koi pond", .about = "Fish that come when they are called.", .group = G::Garden, .footing = F::Level, .half = {3.6f, 3.5f}, .height = 0.4f, .cost = {{"stone", 5}}, .gold = 60,
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::KoiPond, s.position, s.yaw), ctx.clear(flat(s.position), 4.2f);
             ctx.layout.ponds.push_back(s.position + glm::vec3(0.0f, 0.12f, 0.0f));
         }, .water = true},
        {.id = "zen-garden", .name = "zen garden", .about = "Raked every morning.", .group = G::Garden, .footing = F::Level, .half = {1.6f, 1.1f}, .height = 0.7f, .cost = {{"stone", 2}}, .build = just(K::ZenGarden, 2.0f)},
        {.id = "statue", .name = "statue", .about = "Of somebody important.", .group = G::Garden, .footing = F::Level, .half = {0.95f, 0.9f}, .height = 3.0f, .cost = {{"stone", 6}}, .gold = 80, .build = just(K::Statue, 1.8f)},
        {.id = "wood-pile", .name = "wood pile", .about = "With an axe in the block.", .group = G::Garden, .footing = F::Ground, .half = {1.5f, 0.5f}, .height = 1.6f, .cost = {{"timber", 1}}, .build = just(K::WoodPile, 1.8f)},
        {.id = "laundry", .name = "washing line", .about = "Somebody has to.", .group = G::Garden, .footing = F::Ground, .half = {1.95f, 0.5f}, .height = 2.0f, .cost = {{"timber", 1}}, .build = just(K::Laundry, 2.0f)},
        {.id = "tent", .name = "tent", .about = "For guests.", .group = G::Garden, .footing = F::Ground, .half = {1.25f, 1.4f}, .height = 1.8f, .cost = {{"timber", 1}}, .gold = 10, .build = just(K::Tent, 2.2f)},

        // --- Lights
        {.id = "lamp-post", .name = "lamp post", .about = "On the ground or on a pier.", .group = G::Lights, .footing = F::Floor, .half = {0.12f, 0.12f}, .height = 2.4f, .cost = {{"timber", 1}},
         .build = [](LayoutContext& ctx, const Site& s) { ctx.lantern(s.position, s.yaw), ctx.clear(flat(s.position), 0.6f); }},
        {.id = "stone-lantern", .name = "stone lantern", .about = "A small light by a path.", .group = G::Lights, .footing = F::Floor, .half = {0.35f, 0.35f}, .height = 1.6f, .cost = {{"stone", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::StoneLantern, s.position, s.yaw), ctx.clear(flat(s.position), 0.8f);
             ctx.light(s.position + glm::vec3(0.0f, 1.05f, 0.0f), {.radius = 8.0f, .intensity = 2.6f});
         }},
        {.id = "torch", .name = "torch", .about = "Crackles.", .group = G::Lights, .footing = F::Ground, .half = {0.15f, 0.15f}, .height = 2.2f, .cost = {{"timber", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Torch, s.position, s.yaw), ctx.clear(flat(s.position), 0.6f);
             ctx.light(s.position + glm::vec3(0.0f, 2.05f, 0.0f), kFlame);
         }},
        {.id = "bandstand", .name = "bandstand", .about = "In the evening the villagers play here, and dance around it.", .group = G::Garden, .footing = F::Level, .half = {2.3f, 2.3f}, .height = 3.8f, .stage = TownStage::Village, .cost = {{"timber", 10}, {"stone", 4}}, .gold = 40,
         .build = just(K::Bandstand, 3.0f)},
        {.id = "cathedral", .name = "cathedral", .about = "A great work, in three steps, with what you bring. Everybody will be proud of it.", .group = G::Garden, .footing = F::Level, .half = {6.4f, 11.2f}, .height = 27.0f, .stage = TownStage::Port, .gold = 200,
         .build = work(K::Cathedral0, 11.5f, 0.0f), .work = {{{"stone", 80}, {"timber", 30}}, {{"stone", 110}, {"planks", 20}, {"iron", 10}}, {{"obsidian-crate", 4}, {"planks", 20}, {"tool-crate", 5}, {"sailcloth", 5}}}},

        // --- Plans that have to be found
        {.id = "pagoda", .name = "pagoda", .about = "Three roofs, one above the other.", .group = G::Garden, .footing = F::Level, .half = {3.1f, 3.5f}, .height = 13.0f, .cost = {{"timber", 16}, {"stone", 14}, {"iron", 2}}, .gold = 60,
         .build = just(K::Pagoda, 4.6f), .rare = 1},
        {.id = "standing-stones", .name = "ring of standing stones", .about = "Nobody knows who thought of it first.", .group = G::Garden, .footing = F::Ground, .half = {3.6f, 3.6f}, .height = 3.0f, .cost = {{"stone", 18}},
         .build = [](LayoutContext& ctx, const Site& s) {
             for (int i = 0; i < 7; ++i) {
                 const float a = 0.8975979f * static_cast<float>(i);
                 const glm::vec2 p = flat(inWorld(s, {3.0f * std::sin(a), 0.0f, 3.0f * std::cos(a)}));
                 ctx.placeOnGround(K::StandingStone, p, s.yaw + a + ctx.rng.range(-0.15f, 0.15f), ctx.rng.range(0.75f, 1.0f), 0.15f), ctx.clear(p, 1.0f);
             }
             ctx.clear(flat(s.position), 3.2f);
         }, .rare = 2},
        {.id = "snowman", .name = "snowman", .about = "Even here. Do not ask him how.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 1.7f, .cost = {{"ice-block", 1}}, .build = just(K::Snowman, 1.0f), .rare = 3},
        {.id = "roofed-well", .name = "roofed well", .about = "From the cherry blossom islands. Its water tastes of stone.", .group = G::Farm, .footing = F::Level, .half = {1.4f, 1.3f}, .height = 3.0f, .cost = {{"timber", 4}, {"stone", 5}},
         .build = just(K::RoofedWell, 2.2f), .water = true, .rare = 4},
        {.id = "weeping-cherry", .name = "weeping cherry", .about = "A cutting of a very old tree.", .group = G::Garden, .footing = F::Ground, .half = {0.5f, 0.5f}, .height = 8.0f, .gold = 30, .build = tree(K::WeepingCherry, 0.7f, 1.0f), .rare = 5},
        {.id = "string-lights", .name = "string of lights", .about = "Between two poles, for warm evenings.", .group = G::Lights, .footing = F::Ground, .half = {0.3f, 4.2f}, .height = 3.2f, .cost = {{"timber", 2}, {"iron", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             std::array<glm::vec3, 2> top{};
             for (const size_t i : {size_t{0}, size_t{1}}) {
                 const glm::vec2 p = flat(inWorld(s, {0.0f, 0.0f, i ? 4.0f : -4.0f}));
                 ctx.placeOnGround(K::FestoonPole, p, s.yaw, 1.0f, 0.0f), ctx.clear(p, 0.6f);
                 top[i] = {p.x, ctx.height(p) + 3.1f, p.y};
             }
             ctx.strung(K::StringLights, top[0], top[1]);
             ctx.light(0.5f * (top[0] + top[1]) - glm::vec3(0.0f, 0.5f, 0.0f), {.color = {1.0f, 0.60f, 0.27f}, .radius = 10.0f, .intensity = 4.0f, .flicker = 0.05f});
         }, .rare = 6},
        {.id = "campfire", .name = "campfire", .about = "To cook on, and to sit by.", .group = G::Lights, .footing = F::Ground, .half = {0.6f, 0.6f}, .height = 0.8f, .cost = {{"timber", 1}, {"stone", 1}},
         .build = [](LayoutContext& ctx, const Site& s) { ctx.campfire(flat(s.position)); }},
    };
}

// Homes can be built from the start, and workshops when there is somebody to work in them
bool basic(const HouseType& h) { return h.id.starts_with("settler"); } // what most people start with

TownStage stageOf(const HouseType& h) {
    using S = TownStage;
    static constexpr std::array<std::pair<std::string_view, TownStage>, 13> kLater{{{"bakery", S::Hamlet}, {"smithy", S::Hamlet}, {"windmill", S::Hamlet}, {"weaver's house", S::Village}, {"tavern", S::Village},
                                                                                    {"net loft", S::Village}, {"general store", S::Village}, {"barber's shop", S::Village}, {"warehouse", S::Harbour}, {"trading post", S::Harbour},
                                                                                    {"harbour master's office", S::Harbour}, {"schoolhouse", S::Harbour}, {"museum", S::Harbour}}};
    const auto it = std::ranges::find(kLater, h.id, &std::pair<std::string_view, TownStage>::first);
    return it == kLater.end() ? S::Camp : it->second;
}

} // namespace

// Every kind of house there is
Buildable houseRow(const HouseType& h) {
    const float area = 4.0f * h.half.x * h.half.y * static_cast<float>(h.storeys);
    const bool masonry = h.finish == WallFinish::Stone || h.finish == WallFinish::Plaster;
    Buildable b;
    b.id = "house:" + h.id, b.name = h.id;
    b.group = h.use == HouseUse::Home || h.use == HouseUse::Inn ? BuildGroup::Homes : BuildGroup::Workshops;
    b.about = basic(h) ? "A bedroom, a washroom, and a main room to furnish yourself." : h.storeys > 1 ? "Two floors, furnished." : "Furnished.";
    if (h.use == HouseUse::Home) b.about += " Add rooms and floors under House.";
    b.footing = Footing::Level;
    b.half = {h.half.x + 0.3f, h.half.y + 0.5f * h.porch + 0.3f};
    b.ahead = 0.5f * h.porch;
    b.height = h.eaves() + h.roof.rise;
    const auto share = [&](float per) { return std::max(static_cast<int>(std::lround(area / per)), 1); };
    b.cost = {{"timber", share(masonry ? 9.0f : 5.0f)}, {"stone", share(masonry ? 6.0f : 14.0f)}};
    if (area > 30.0f) b.cost.push_back({"iron", share(45.0f)});
    b.gold = b.group == BuildGroup::Workshops ? 60 : 0;
    b.house = &h;
    b.fixed = isOffice(h.id);
    b.stage = stageOf(h);
    b.build = [&h](LayoutContext& ctx, const Site& s) { ctx.house(h, s.position, s.yaw); };
    if (h.id == "tavern") { // who is looking for a ship puts it up beside the door
        b.about = "Hands for hire at its board, who know their trade. A round for everybody makes them talk of treasure.";
        b.half.y += 0.35f, b.ahead += 0.35f;
        b.build = [&h](LayoutContext& ctx, const Site& s) {
            ctx.house(h, s.position, s.yaw);
            const glm::vec2 p = flat(inWorld(s, {2.6f, 0.0f, h.half.y + h.porch + 0.45f}));
            ctx.place(K::JobBoard, {p.x, s.position.y, p.y}, s.yaw);
            ctx.layout.jobBoard = glm::vec4(p.x, s.position.y, p.y, s.yaw);
        };
    } else if (h.id == "harbour master's office") {
        b.name = "shipyard", b.about = "All that a harbour master sells, at home. Ships at your pier are mended.";
        b.build = [&h](LayoutContext& ctx, const Site& s) {
            ctx.house(h, s.position, s.yaw);
            ctx.layout.people.push_back({TownRole::HarbourMaster, inWorld(s, {0.0f, h.floor, -1.55f}), s.yaw, hashCombine(ctx.island.seed, 82)}); // behind the counter
        };
    } else if (h.id == "schoolhouse") b.about = "For large and small. Everybody works a little quicker.";
    else if (h.id == "museum") b.about = "Visitors pay to see what is in your collection book: the more, the more.";
    return b;
}

namespace {

Buildable planRow(const HarbourPlan& plan, const std::vector<Buildable>& pieces) {
    Buildable b;
    b.id = "plan:" + plan.id, b.name = plan.name, b.about = plan.about;
    b.group = BuildGroup::Harbour, b.footing = Footing::Deck;
    b.half = plan.half(), b.height = 3.0f;
    b.plan = &plan;
    for (const PlanPart& part : plan.parts) {
        const auto piece = std::ranges::find(pieces, part.what, &Buildable::id);
        if (piece == pieces.end()) continue;
        b.gold += piece->gold, b.stage = std::max(b.stage, piece->stage);
        for (const Material& m : piece->cost) {
            const auto it = std::ranges::find(b.cost, m.item, &Material::item);
            if (it == b.cost.end()) b.cost.push_back(m);
            else it->count += m.count;
        }
    }
    return b;
}

Buildable furnitureRow(size_t i) {
    const FurniturePiece& p = kPieces[i];
    Buildable b;
    const std::string name = p.name;
    b.id = std::string("piece:") + p.id;
    b.name = name.starts_with("a ") ? name.substr(2) : name.starts_with("an ") ? name.substr(3) : name.starts_with("the ") ? name.substr(4) : name;
    b.about = "From your yard if there is one, otherwise ordered for gold.";
    b.group = BuildGroup::Furniture, b.footing = Footing::Floor;
    const glm::vec3 size = furnitureExtent(p.kind, p.variant);
    b.half = {size.x, size.z}, b.height = std::max(size.y, 0.1f);
    b.gold = p.price;
    b.piece = static_cast<int>(i);
    return b; // Homestead.cpp puts it down
}

} // namespace

const char* buildGroupName(BuildGroup group) {
    constexpr std::array<const char*, static_cast<size_t>(BuildGroup::Count)> kNames{"Harbour", "Homes", "Work", "Farm", "Paths", "Garden", "Lights", "Furniture"};
    return kNames[std::min(static_cast<size_t>(group), kNames.size() - 1)];
}

const std::vector<Buildable>& buildables() {
    static const std::vector<Buildable> all = [] {
        std::vector<Buildable> list;
        const std::vector<Buildable> pieces = handmade();
        for (const HarbourPlan& p : harbourPlans()) list.push_back(planRow(p, pieces));
        list.insert(list.end(), pieces.begin(), pieces.end());
        // The empty ones first: that is what most people start with
        std::vector<const HouseType*> houses;
        for (const HouseType& h : houseTypes()) houses.push_back(&h);
        std::ranges::stable_sort(houses, {}, [](const HouseType* h) { return basic(*h) ? 0 : 1; });
        for (const HouseType* h : houses) list.push_back(houseRow(*h));
        for (size_t i = 0; i < kPieceCount; ++i)
            if (kPieces[i].price > 0 && furnitureMount(kPieces[i].kind) == Mount::Floor) list.push_back(furnitureRow(i));
        return list;
    }();
    return all;
}

const Buildable& buildableAs(uint16_t kind, uint8_t plan) {
    const Buildable& plain = buildables()[kind];
    if (!plan || !plain.house) return plain;
    struct Row {
        std::array<std::atomic<const Buildable*>, 256> byPlan{};
    };
    static std::vector<Row> known(buildables().size());
    static std::deque<Buildable> rows; // stay where they are
    static std::mutex mutex;
    std::atomic<const Buildable*>& slot = known[kind].byPlan[plan];
    if (const Buildable* b = slot.load(std::memory_order_acquire)) return *b;
    const HouseType* house = planned(*plain.house, {plan});
    if (!house) return plain;
    std::scoped_lock lock(mutex);
    if (const Buildable* b = slot.load(std::memory_order_acquire)) return *b;
    slot.store(&rows.emplace_back(houseRow(*house)), std::memory_order_release);
    return rows.back();
}

uint16_t buildableIndex(std::string_view id) {
    const auto it = std::ranges::find(buildables(), id, &Buildable::id);
    return it == buildables().end() ? kNoBuildable : static_cast<uint16_t>(it - buildables().begin());
}

} // namespace ocean
