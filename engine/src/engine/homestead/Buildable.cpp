#include "engine/homestead/Buildable.hpp"

#include "engine/homestead/HarbourPlan.hpp"
#include "engine/homestead/Livestock.hpp"
#include "engine/homestead/Office.hpp"
#include "engine/world/HouseType.hpp"

#include <algorithm>
#include <cmath>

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
        {.id = "pier", .name = "pier section", .about = "Four metres. Eight or more, the last six over deep water, make a berth for ships.", .group = G::Harbour, .footing = F::Deck, .half = {kPierHalf, 0.5f * kPierSection}, .height = 0.4f,
         .cost = {{"timber", 1}},
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Dock, s.position, s.yaw), ctx.clear(flat(s.position), kPierHalf + 3.5f);
         }, .step = kPierSection},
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
        {.id = "lighthouse", .name = "lighthouse", .about = "Seen from miles away.", .group = G::Harbour, .footing = F::Level, .half = {3.0f, 3.0f}, .height = 17.0f, .cost = {{"timber", 6}, {"stone", 18}, {"iron", 4}}, .gold = 200,
         .build = just(K::Lighthouse, 4.2f)},

        // --- Work
        {.id = "market-stall", .name = "market stall", .about = "Under an awning.", .group = G::Workshops, .footing = F::Floor, .half = {1.4f, 0.9f}, .height = 2.6f, .cost = {{"timber", 2}}, .build = just(K::MarketStall, 2.0f)},

        {.id = "saw-bench", .name = "saw bench", .about = "Makes planks out of timber, and furniture out of planks.", .group = G::Workshops, .footing = F::Level, .half = {1.1f, 0.9f}, .height = 1.1f, .cost = {{"timber", 2}, {"iron", 1}},
         .build = just(K::SawBench, 1.8f)},

        // --- Farm
        {.id = "field", .name = "field", .about = "Sow something, and water it. Hold the button for several: they join on.", .group = G::Farm, .footing = F::Level, .half = {2.0f, 1.5f}, .height = 0.5f, .cost = {{"timber", 1}}, .gold = 3,
         .build = just(K::Field, 2.6f), .step = 3.0f, .field = true, .joins = true},
        {.id = "rain-barrel", .name = "rain barrel", .about = "Never empty. Fill the watering can here.", .group = G::Farm, .footing = F::Ground, .half = {0.42f, 0.42f}, .height = 1.0f, .cost = {{"timber", 2}},
         .build = just(K::RainBarrel, 0.9f), .water = true},
        {.id = "hand-cart", .name = "hand cart", .about = "The harvest of all fields within 25 metres goes straight to the yard.", .group = G::Farm, .footing = F::Level, .half = {1.0f, 1.1f}, .height = 1.2f, .cost = {{"timber", 4}, {"iron", 1}}, .gold = 25,
         .build = just(K::Cart, 1.8f)},
        {.id = "well", .name = "well", .about = "Cold, clear water: fill the watering can here.", .group = G::Farm, .footing = F::Level, .half = {1.3f, 1.1f}, .height = 2.9f, .cost = {{"timber", 1}, {"stone", 2}}, .build = just(K::Well, 2.0f), .water = true},
        {.id = "scarecrow", .name = "scarecrow", .about = "The gulls are not impressed.", .group = G::Farm, .footing = F::Ground, .half = {0.4f, 0.3f}, .height = 1.7f, .cost = {{"timber", 1}}, .build = just(K::Scarecrow, 0.8f)},
        {.id = "hen-run", .name = "hen run", .about = "A house on legs, with nests: room for five hens. Buy them at the trough.", .group = G::Farm, .footing = F::Level, .half = {2.8f, 2.6f}, .height = 1.95f, .cost = {{"timber", 6}}, .gold = 15,
         .build = just(K::HenRun, 4.0f), .pen = penType("hen-run")},
        {.id = "paddock", .name = "paddock", .about = "A fence and a shelter for four: goats, sheep and cows. Buy them at the trough.", .group = G::Farm, .footing = F::Level, .half = {4.4f, 3.8f}, .height = 2.5f, .cost = {{"timber", 12}, {"stone", 2}}, .gold = 30,
         .build = just(K::Paddock, 6.0f), .pen = penType("paddock")},
        {.id = "vegetable-patch", .name = "fruit and vegetables", .about = "Looks after itself: a crate now and then.", .group = G::Farm, .footing = F::Level, .half = {1.6f, 1.2f}, .height = 1.6f, .cost = {{"timber", 1}}, .gold = 15,
         .build = just(K::Vegetables, 2.2f), .produce = Produce{"fruit-crate", 900.0f}},
        {.id = "beehive", .name = "beehive", .about = "Bees make honey, whoever they work for.", .group = G::Farm, .footing = F::Ground, .half = {0.4f, 0.5f}, .height = 1.0f, .cost = {{"timber", 1}}, .gold = 30,
         .build = [](LayoutContext& ctx, const Site& s) {
             ctx.place(K::Beehive, s.position, s.yaw), ctx.clear(flat(s.position), 1.4f);
             ctx.layout.hives.emplace_back(s.position, s.yaw);
         }, .produce = Produce{"honey-crate", 1200.0f}},
        {.id = "nursery", .name = "tree nursery", .about = "Young trees, thinned out now and then: a little timber.", .group = G::Farm, .footing = F::Level, .half = {2.4f, 1.8f}, .height = 1.5f, .cost = {{"timber", 4}}, .gold = 20,
         .build = just(K::SaplingBed, 3.2f), .produce = Produce{"timber", 260.0f}},

        // --- Paths and what stands beside them
        {.id = "stone-path", .name = "stone path", .about = "Hold the button and draw it where you like.", .group = G::Paths, .footing = F::Ground, .half = {0.55f, 1.55f}, .height = 0.1f, .cost = {{"stone", 1}},
         .build = row(K::PavingStones, 2, 1.55f, 0.0f, 0.9f, 0.07f), .step = 3.1f},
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
        {.id = "bandstand", .name = "bandstand", .about = "In the evening the villagers play here, and dance around it.", .group = G::Garden, .footing = F::Level, .half = {2.3f, 2.3f}, .height = 3.8f, .cost = {{"timber", 10}, {"stone", 4}}, .gold = 40,
         .build = just(K::Bandstand, 3.0f)},
        {.id = "campfire", .name = "campfire", .about = "To cook on, and to sit by.", .group = G::Lights, .footing = F::Ground, .half = {0.6f, 0.6f}, .height = 0.8f, .cost = {{"timber", 1}, {"stone", 1}},
         .build = [](LayoutContext& ctx, const Site& s) { ctx.campfire(flat(s.position)); }},
    };
}

// Every kind of house there is
Buildable houseRow(const HouseType& h) {
    const float area = 4.0f * h.half.x * h.half.y * static_cast<float>(h.storeys);
    const bool masonry = h.finish == WallFinish::Stone || h.finish == WallFinish::Plaster;
    Buildable b;
    b.id = "house:" + h.id, b.name = h.id;
    b.group = h.use == HouseUse::Home || h.use == HouseUse::Inn ? BuildGroup::Homes : BuildGroup::Workshops;
    b.about = h.furniture.size() < 5 ? "Nearly empty: furnish it yourself." : h.storeys > 1 ? "Two floors, furnished." : "Furnished.";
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
    b.build = [&h](LayoutContext& ctx, const Site& s) { ctx.house(h, s.position, s.yaw); };
    return b;
}

Buildable planRow(const HarbourPlan& plan, const std::vector<Buildable>& pieces) {
    Buildable b;
    b.id = "plan:" + plan.id, b.name = plan.name, b.about = plan.about;
    b.group = BuildGroup::Harbour, b.footing = Footing::Deck;
    b.half = plan.half(), b.height = 3.0f;
    b.plan = &plan;
    for (const PlanPart& part : plan.parts) {
        const auto piece = std::ranges::find(pieces, part.what, &Buildable::id);
        if (piece == pieces.end()) continue;
        b.gold += piece->gold;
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
        std::ranges::stable_sort(houses, {}, [](const HouseType* h) { return h->furniture.size() < 5 ? 0 : 1; });
        for (const HouseType* h : houses) list.push_back(houseRow(*h));
        for (size_t i = 0; i < kPieceCount; ++i)
            if (kPieces[i].price > 0 && furnitureMount(kPieces[i].kind) == Mount::Floor) list.push_back(furnitureRow(i));
        return list;
    }();
    return all;
}

uint16_t buildableIndex(std::string_view id) {
    const auto it = std::ranges::find(buildables(), id, &Buildable::id);
    return it == buildables().end() ? kNoBuildable : static_cast<uint16_t>(it - buildables().begin());
}

} // namespace ocean
