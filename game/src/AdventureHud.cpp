#include "AdventureHud.hpp"

#include "HudText.hpp"
#include "LookoutHud.hpp"
#include "Wayfinding.hpp"

#include <engine/core/Hash.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/Scatter.hpp>
#include <engine/world/WorldGenerator.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

// Maps have north at the top: north is -Z, and the sun rises in the east, +X.
namespace game {

using namespace ocean;

namespace {

// Colours as they should look: the interface is blended in linear light, which would bleach them.
ImU32 shade(int r, int g, int b, int a) {
    auto linear = [](int c) { return static_cast<int>(std::lround(255.0f * std::pow(static_cast<float>(c) / 255.0f, 2.2f))); };
    return IM_COL32(linear(r), linear(g), linear(b), a);
}

constexpr int kRows = 210, kColumns = 105;
constexpr std::array<float, 5> kLevels{0.0f, 2.0f, 9.0f, 17.0f, 26.0f};
const ImU32 kInk = shade(64, 38, 18, 255), kRed = shade(168, 32, 20, 255);
constexpr std::array<const char*, 3> kTierNames{"A castaway's chest", "A seafarer's chest", "A captain's chest"};

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
ImU32 fade(ImU32 c, float a) { return (c & 0x00FFFFFFu) | (static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT); }


// Old paper with an uneven edge
void paper(ImDrawList& draw, ImVec2 lo, ImVec2 hi, uint32_t seed) {
    std::vector<ImVec2> edge;
    Rng rng(seed);
    const float w = hi.x - lo.x, h = hi.y - lo.y, rough = 0.008f * std::max(w, h);
    constexpr int kSteps = 22;
    const std::array<ImVec2, 5> corner{ImVec2{lo.x, lo.y}, {hi.x, lo.y}, {hi.x, hi.y}, {lo.x, hi.y}, {lo.x, lo.y}};
    for (size_t side = 0; side < 4; ++side)
        for (int i = 0; i < kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps, d = rng.range(0.0f, rough) * (rng.chance(0.08f) ? 2.6f : 1.0f);
            ImVec2 p{glm::mix(corner[side].x, corner[side + 1].x, t), glm::mix(corner[side].y, corner[side + 1].y, t)};
            (side % 2 ? p.x : p.y) += side == 0 || side == 3 ? d : -d;
            edge.push_back(p);
        }
    std::vector<ImVec2> shadow = edge;
    for (ImVec2& p : shadow) p.x += 5.0f, p.y += 7.0f;
    const auto n = static_cast<int>(edge.size());
    draw.AddConcavePolyFilled(shadow.data(), n, shade(0, 0, 0, 90));
    draw.AddConcavePolyFilled(edge.data(), n, shade(222, 194, 142, 250));
    for (int i = 0; i < 7; ++i) { // darker towards the edges
        const float in = rough * 2.2f + static_cast<float>(i) * 0.010f * w;
        draw.AddRect({lo.x + in, lo.y + in}, {hi.x - in, hi.y - in}, shade(120, 76, 32, 26 - 3 * i), 6.0f, 0.012f * w);
    }
    for (int i = 0; i < 9; ++i) draw.AddCircleFilled({glm::mix(lo.x, hi.x, rng.range(0.08f, 0.92f)), glm::mix(lo.y, hi.y, rng.range(0.08f, 0.92f))}, w * rng.range(0.01f, 0.06f), shade(150, 100, 48, 12));
    draw.AddPolyline(edge.data(), n, shade(110, 70, 32, 220), 1.6f, ImDrawFlags_Closed);
}

void cross(ImDrawList& draw, ImVec2 p, float r, float thick) {
    draw.AddLine({p.x - r, p.y - 0.85f * r}, {p.x + r, p.y + 0.9f * r}, kRed, thick);
    draw.AddLine({p.x + 0.95f * r, p.y - r}, {p.x - 0.9f * r, p.y + 0.95f * r}, kRed, thick);
}

void mark(ImDrawList& draw, MapPicture::Mark::Kind kind, ImVec2 p, float s) {
    using M = MapPicture::Mark;
    const ImU32 soft = fade(kInk, 0.72f), fill = shade(214, 182, 126, 255);
    switch (kind) {
    case M::Tree:
        draw.AddTriangleFilled({p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}, shade(104, 108, 60, 150));
        draw.AddTriangle({p.x - 0.5f * s, p.y}, {p.x + 0.5f * s, p.y}, {p.x, p.y - 1.25f * s}, soft, 1.0f);
        break;
    case M::Palm:
        draw.AddLine({p.x, p.y}, {p.x + 0.2f * s, p.y - s}, soft, 1.4f);
        for (const float a : {-2.7f, -2.0f, -1.2f, -0.5f, 0.1f}) draw.AddLine({p.x + 0.2f * s, p.y - s}, {p.x + (0.2f + 0.6f * std::cos(a)) * s, p.y - s + 0.55f * s * std::sin(a)}, shade(92, 96, 50, 210), 1.5f);
        break;
    case M::House: {
        const std::array<ImVec2, 5> wall{ImVec2{p.x - 0.6f * s, p.y}, {p.x - 0.6f * s, p.y - 0.6f * s}, {p.x, p.y - 1.2f * s}, {p.x + 0.6f * s, p.y - 0.6f * s}, {p.x + 0.6f * s, p.y}};
        draw.AddConvexPolyFilled(wall.data(), 5, fill);
        draw.AddPolyline(wall.data(), 5, kInk, 1.4f, ImDrawFlags_Closed);
        break;
    }
    case M::Lighthouse:
        draw.AddQuadFilled({p.x - 0.35f * s, p.y}, {p.x + 0.35f * s, p.y}, {p.x + 0.2f * s, p.y - 1.7f * s}, {p.x - 0.2f * s, p.y - 1.7f * s}, fill);
        draw.AddQuad({p.x - 0.35f * s, p.y}, {p.x + 0.35f * s, p.y}, {p.x + 0.2f * s, p.y - 1.7f * s}, {p.x - 0.2f * s, p.y - 1.7f * s}, kInk, 1.4f);
        draw.AddCircleFilled({p.x, p.y - 2.0f * s}, 0.28f * s, kInk);
        for (const float side : {-1.0f, 1.0f}) draw.AddLine({p.x + side * 0.5f * s, p.y - 2.0f * s}, {p.x + side * 1.2f * s, p.y - 2.25f * s}, soft, 1.2f);
        break;
    case M::Stones:
        for (const float x : {-0.8f, 0.0f, 0.8f}) draw.AddRectFilled({p.x + (x - 0.2f) * s, p.y - (x == 0.0f ? 1.2f : 0.85f) * s}, {p.x + (x + 0.2f) * s, p.y}, kInk, 2.0f);
        break;
    case M::Statue:
        draw.AddRectFilled({p.x - 0.35f * s, p.y - 1.4f * s}, {p.x + 0.35f * s, p.y}, kInk, 5.0f);
        draw.AddCircleFilled({p.x - 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        draw.AddCircleFilled({p.x + 0.13f * s, p.y - 1.0f * s}, 0.08f * s, fill);
        break;
    case M::Camp: draw.AddTriangle({p.x - 0.7f * s, p.y}, {p.x + 0.7f * s, p.y}, {p.x, p.y - s}, kInk, 1.6f); break;
    }
}

} // namespace

const MapPicture& AdventureHud::picture(const GameClient& client, const Hunt& hunt) {
    const std::shared_ptr<const WorldGenerator> shared = client.world();
    const WorldGenerator& world = *shared;
    const uint32_t seed = client.config().world.seed;
    if (const auto it = std::ranges::find_if(m_pictures, [&](const MapPicture& p) { return p.hunt == hunt.id && p.seed == seed; }); it != m_pictures.end()) return *it;
    if (m_pictures.size() > 8) m_pictures.erase(m_pictures.begin());
    MapPicture m;
    m.hunt = hunt.id;
    m.seed = seed;
    m.island = world.islandInCell(hunt.cellX, hunt.cellZ).value_or(Island{});
    m.name = islandName(world, m.island);

    // How far out there is land: that fills the sheet.
    m.reach = 0.5f * m.island.radius;
    for (int i = 0; i < 48; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 48.0f;
        for (float r = 1.7f * m.island.radius; r > m.reach; r -= 5.0f)
            if (world.height(m.island, m.island.center + r * glm::vec2(std::cos(a), std::sin(a))) > 0.0f) m.reach = r;
    }
    m.reach *= 1.1f;
    std::array<float, kColumns + 1> h{};
    for (int row = 0; row < kRows; ++row) {
        const float y = 2.0f * (static_cast<float>(row) + 0.5f) / kRows - 1.0f;
        auto x = [](int c) { return 2.0f * static_cast<float>(c) / kColumns - 1.0f; };
        for (int c = 0; c <= kColumns; ++c) h[static_cast<size_t>(c)] = world.height(m.island, m.island.center + m.reach * glm::vec2(x(c), y));
        for (int layer = 0; layer < static_cast<int>(kLevels.size()); ++layer) {
            const float level = kLevels[static_cast<size_t>(layer)];
            float from = h[0] > level ? -1.0f : 2.0f;
            for (int c = 0; c < kColumns; ++c) {
                const float a = h[static_cast<size_t>(c)] - level, b = h[static_cast<size_t>(c) + 1] - level;
                if ((a > 0.0f) == (b > 0.0f)) continue;
                const float at = glm::mix(x(c), x(c + 1), a / (a - b));
                if (b > 0.0f) from = at;
                else m.spans.push_back({from, at, row, layer}), from = 2.0f;
            }
            if (from < 1.5f) m.spans.push_back({from, 1.0f, row, layer});
        }
    }
    std::ranges::stable_sort(m.spans, {}, &MapPicture::Span::layer);

    // Landmarks to find one's way by
    auto local = [&](glm::vec2 p) { return (p - m.island.center) / m.reach; };
    auto free = [&](glm::vec2 p, float room) { return std::ranges::none_of(m.marks, [&](const MapPicture::Mark& o) { return glm::length(o.at - p) < room; }); };
    const glm::vec2 target = local(hunt.spot);
    using M = MapPicture::Mark;
    for (const PlacedProp& prop : layoutIsland(world, m.island).props) {
        std::optional<M::Kind> kind;
        if (houseType(prop.kind)) kind = M::House;
        else if (prop.kind == PropKind::Lighthouse) kind = M::Lighthouse;
        else if (prop.kind == PropKind::StandingStone) kind = M::Stones;
        else if (prop.kind == PropKind::Statue) kind = M::Statue;
        else if (prop.kind == PropKind::Tent) kind = M::Camp;
        const glm::vec2 p = local({prop.instance.positionScale.x, prop.instance.positionScale.z});
        if (kind && free(p, *kind == M::House ? 0.06f : 0.10f)) m.marks.push_back({*kind, p});
    }
    Rng rng(hashCombine(m.island.seed, 5));
    const bool palms = world.type(m.island).id == "tropical";
    for (int i = 0; i < 900 && m.marks.size() < 150; ++i) {
        const glm::vec2 p{rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f)}, at = m.island.center + m.reach * p;
        if (world.height(m.island, at) > 2.2f && world.forest(m.island, at) > 0.5f && free(p, 0.055f) && glm::length(p - target) > 0.08f) m.marks.push_back({palms ? M::Palm : M::Tree, p});
    }
    std::ranges::stable_sort(m.marks, {}, [](const M& k) { return k.at.y; });
    m_pictures.push_back(std::move(m));
    return m_pictures.back();
}

std::vector<AdventureEvent> AdventureHud::follow(const GameClient& client) {
    std::vector<AdventureEvent> fresh;
    if (!client.playing()) {
        m_started = false;
        return fresh;
    }
    const AdventureState& a = client.adventure();
    if (a.time <= 0.0) return fresh;
    for (const AdventureEvent& e : a.events)
        if (m_started && static_cast<int16_t>(e.sequence - m_seen) > 0) fresh.push_back(e);
    if (!a.events.empty()) m_seen = a.events.back().sequence;
    m_started = true;
    for (const AdventureEvent& e : fresh) {
        const bool me = e.player == client.id();
        const auto mate = std::ranges::find(client.others(), e.player, &PlayerSnapshot::id);
        const std::string who = me ? "You" : mate != client.others().end() ? mate->name : "A shipmate";
        std::string text;
        switch (e.kind) {
        case EventKind::MapInBottle: text = who + (me ? " find" : " finds") + " a treasure map in the bottle!  (3 to read it)"; break;
        case EventKind::MapFromTrader: text = who + (me ? " are" : " is") + " given an old treasure map  (3 to read it)"; break;
        case EventKind::TreasureFound: text = who + (me ? " dig up " : " digs up ") + itemTypes()[std::min<size_t>(e.value, 2)].name + "!"; break;
        case EventKind::NothingHere: text = me ? "Nothing here but worms" : ""; break;
        case EventKind::Sold: text = who + std::format(" {} the treasure for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::TooManyMaps: text = me ? "Follow one of your maps first: you have enough" : ""; break;
        case EventKind::NoMapsLeft: text = me ? "Nobody has hidden anything around here" : ""; break;
        case EventKind::Bought: text = who + (me ? " buy " : " buys ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name + ": it is in the ship's store"; break;
        case EventKind::SoldBack: text = who + (me ? " sell " : " sells ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name + std::format(" for {} gold", furnitureReturn(static_cast<uint8_t>(e.value))); break;
        case EventKind::CannotAfford: text = me ? "There is not enough gold for that" : ""; break;
        case EventKind::StoreFull: text = me ? "There is no room for another in the store" : ""; break;
        case EventKind::ShipFull: text = me ? "There is no room left on this ship" : ""; break;
        case EventKind::Holed: text = "The hull is holed! All hands!"; break;
        case EventKind::Foundering: text = "She is full of water and going down!"; break;
        case EventKind::ShipLost: text = "The ship is lost. Another lies at anchor: press H"; break;
        case EventKind::BoughtGoods: text = who + (me ? " buy " : " buys ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name; break;
        case EventKind::SoldGoods: text = who + std::format(" {} it for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::JobTaken:
            if (const auto job = std::ranges::find(a.deliveries, e.value, &Delivery::id); job != a.deliveries.end())
                text = who + (me ? " take on " : " takes on ") + itemTypes()[job->type].name + " for " + islandName(*client.world(), client.world()->islandInCell(job->cellX, job->cellZ).value_or(Island{})) + "  (3 for the way)";
            break;
        case EventKind::Delivered: text = std::format("Delivered! {} gold", e.value); break;
        case EventKind::DeliveredLate: text = std::format("Delivered late: {} gold", e.value); break;
        case EventKind::JobLost: text = "Lost on the way: " + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name; break;
        case EventKind::TooManyJobs: text = me ? "The crew has enough to deliver already" : ""; break;
        case EventKind::PierFull: text = me ? "There is no more room here: take something aboard first" : ""; break;
        case EventKind::Knocked: text = std::format("Careful, the glass! {} % is still whole", e.value); break;
        case EventKind::WishGranted: text = std::format("\"Oh, thank you!\"  {} gold", e.value); break;
        case EventKind::Called:
            if (const auto s = std::ranges::find(a.sightings, e.value, &Sighting::id); s != a.sightings.end()) text = sightMessage(client, *s, who);
            break;
        case EventKind::Count: break;
        }
        if (!text.empty()) m_messages.push_back({text, 0.0f});
    }
    return fresh;
}

void AdventureHud::drawCompass(const GameClient& client, const FlyCamera& camera, std::optional<glm::vec2> target) {
    (void)client;
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const float cx = ImGui::GetIO().DisplaySize.x * 0.5f, y = 66.0f, half = 230.0f;
    const float facing = bearing(flat(camera.forward()));
    draw.AddRectFilled({cx - half, y - 16}, {cx + half, y + 18}, shade(30, 20, 12, 120), 8.0f);
    auto place = [&](float angle) -> std::optional<float> {
        const float off = std::remainder(angle - facing, glm::two_pi<float>()) / glm::radians(75.0f);
        return std::abs(off) < 1.0f ? std::optional(cx + off * half) : std::nullopt;
    };
    constexpr std::array kNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int i = 0; i < 24; ++i)
        if (const auto x = place(glm::radians(15.0f * static_cast<float>(i)))) {
            const float a = std::min(1.0f, 3.0f * (1.0f - std::abs(*x - cx) / half));
            if (i % 3 == 0) hudText(draw, {*x, y - 2.0f}, fade(i == 0 ? shade(240, 120, 90, 255) : shade(255, 245, 220, 235), a), kNames[static_cast<size_t>(i / 3)], i % 6 ? 0.8f : 1.05f);
            else draw.AddLine({*x, y - 5}, {*x, y + 3}, fade(shade(255, 245, 220, 150), a), 1.5f);
        }
    draw.AddTriangleFilled({cx - 6, y + 20}, {cx + 6, y + 20}, {cx, y + 11}, shade(255, 235, 190, 240));
    if (target)
        if (const auto x = place(bearing(*target - flat(camera.position())))) cross(draw, {*x, y + 11.0f}, 5.0f, 2.5f);
}

void AdventureHud::drawChart(const GameClient& client, const Island& goal, glm::vec2 corner, float size) {
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const WorldGenerator& world = *client.world();
    const glm::vec2 here = flat(worldPose(client.self(), client.boats()).position);
    const glm::vec2 middle = 0.5f * (here + goal.center);
    const float reach = std::max(0.5f * std::max(std::abs(here.x - goal.center.x), std::abs(here.y - goal.center.y)) + 420.0f, 800.0f);
    paper(draw, {corner.x, corner.y}, {corner.x + size, corner.y + size}, 77);
    const float inner = 0.06f * size, scale = (0.5f * size - inner) / reach;
    const ImVec2 centre{corner.x + 0.5f * size, corner.y + 0.5f * size};
    auto at = [&](glm::vec2 p) { return ImVec2{centre.x + (p.x - middle.x) * scale, centre.y + (p.y - middle.y) * scale}; };
    draw.PushClipRect({corner.x + inner, corner.y + inner}, {corner.x + size - inner, corner.y + size - inner}, true);
    std::vector<Island> islands;
    world.islandsInBox(middle - reach * 1.2f, middle + reach * 1.2f, islands);
    for (const Island& i : islands) {
        std::array<ImVec2, 26> shape{};
        for (size_t k = 0; k < shape.size(); ++k) {
            const float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(shape.size());
            const glm::vec2 out{std::cos(a), std::sin(a)};
            float r = 1.6f * i.radius;
            while (r > 0.25f * i.radius && world.height(i, i.center + out * r) < 0.0f) r -= 0.08f * i.radius;
            shape[k] = at(i.center + out * r);
        }
        draw.AddConcavePolyFilled(shape.data(), static_cast<int>(shape.size()), shade(188, 150, 88, 255));
        draw.AddPolyline(shape.data(), static_cast<int>(shape.size()), kInk, 1.4f, ImDrawFlags_Closed);
        const ImVec2 below = at(i.center + glm::vec2(0.0f, 1.45f * i.radius));
        if (i.village) mark(draw, MapPicture::Mark::House, at(i.square), 7.0f);
        hudText(draw, {below.x, below.y + 7.0f}, fade(kInk, 0.9f), islandName(world, i), 0.55f, 0.5f, false);
    }
    // A dotted line to follow
    const glm::vec2 way = goal.center - here;
    const int dots = static_cast<int>(glm::length(way) * scale / 9.0f);
    for (int i = 1; i < dots; ++i) draw.AddCircleFilled(at(here + way * (static_cast<float>(i) / static_cast<float>(dots))), 1.6f, fade(kRed, 0.75f));
    cross(draw, at(goal.center), 7.0f, 3.0f);
    // The ship
    const BoatState* ship = client.self().boat ? findBoat(client.boats(), client.self().boat) : client.boats().empty() ? nullptr : &client.boats().front();
    if (ship) {
        const float a = bearing({std::sin(ship->heading()), std::cos(ship->heading())});
        const ImVec2 p = at(flat(ship->position));
        const glm::vec2 f{std::sin(a), -std::cos(a)}, r{-f.y, f.x};
        auto q = [&](float fwd, float side) { return ImVec2{p.x + f.x * fwd + r.x * side, p.y + f.y * fwd + r.y * side}; };
        const std::array<ImVec2, 5> hull{q(11, 0), q(3, 4.5f), q(-8, 3.5f), q(-8, -3.5f), q(3, -4.5f)};
        draw.AddConvexPolyFilled(hull.data(), 5, shade(54, 84, 104, 255));
        draw.AddPolyline(hull.data(), 5, kInk, 1.4f, ImDrawFlags_Closed);
    }
    draw.PopClipRect();
    hudText(draw, {corner.x + size - 0.10f * size, corner.y + 0.10f * size}, kInk, "N", 0.8f, 0.5f, false);
    draw.AddTriangleFilled({corner.x + 0.90f * size - 4, corner.y + 0.075f * size}, {corner.x + 0.90f * size + 4, corner.y + 0.075f * size}, {corner.x + 0.90f * size, corner.y + 0.045f * size}, kInk);
}

void AdventureHud::drawMap(const GameClient& client, const Hunt& hunt, size_t page, size_t pages) {
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const MapPicture& m = picture(client, hunt);
    const float size = std::min(0.64f * screen.y, 0.44f * screen.x), head = 0.12f * size;
    const glm::vec2 here = flat(worldPose(client.self(), client.boats()).position);
    const float away = glm::length(here - m.island.center);
    const bool there = away < 1.25f * m.reach;
    const float chart = there ? 0.0f : 0.62f * size, gap = there ? 0.0f : 0.03f * size;
    const glm::vec2 lo{0.5f * (screen.x - size - chart - gap) + chart + gap, 0.5f * (screen.y - size - head) + 18.0f};
    paper(draw, {lo.x, lo.y}, {lo.x + size, lo.y + size + head}, 1000u + hunt.id);

    const float inner = 0.055f * size, half = 0.5f * size - inner;
    const ImVec2 centre{lo.x + 0.5f * size, lo.y + head + half + 0.2f * inner};
    auto at = [&](glm::vec2 p) { return ImVec2{centre.x + p.x * half, centre.y + p.y * half}; };
    const float rowHeight = 2.0f * half / kRows;
    const std::array<ImU32, 5> kFills{shade(226, 200, 142, 255), shade(200, 178, 112, 255), shade(182, 156, 92, 255), shade(162, 132, 76, 255), shade(142, 112, 66, 255)};
    draw.PushClipRect({lo.x + 0.4f * inner, lo.y + 0.4f * inner}, {lo.x + size - 0.4f * inner, lo.y + size + head - 0.4f * inner}, true);
    auto rows = [&](int layer, ImU32 color, float grow) {
        for (const MapPicture::Span& s : m.spans) {
            if (s.layer != layer) continue;
            const float y = centre.y - half + rowHeight * static_cast<float>(s.row);
            draw.AddRectFilled({centre.x + s.x0 * half - grow, y - grow}, {centre.x + s.x1 * half + grow, y + rowHeight + grow}, color);
        }
    };
    rows(0, shade(176, 160, 122, 255), 9.0f); // shallows
    rows(0, shade(204, 180, 134, 255), 6.5f);
    rows(0, kInk, 1.8f);
    for (int layer = 0; layer < static_cast<int>(kFills.size()); ++layer) rows(layer, kFills[static_cast<size_t>(layer)], 0.0f);
    const float s = 0.022f * size;
    for (const MapPicture::Mark& k : m.marks) mark(draw, k.kind, at(k.at), k.kind == MapPicture::Mark::Tree || k.kind == MapPicture::Mark::Palm ? 0.8f * s : 1.15f * s);
    const glm::vec2 x = (hunt.spot - m.island.center) / m.reach;
    cross(draw, at(x), 0.028f * size, 0.010f * size);
    if (showSelf && there) {
        const PlayerPose pose = worldPose(client.self(), client.boats());
        const float a = bearing({std::sin(pose.yaw), std::cos(pose.yaw)});
        const ImVec2 p = at((here - m.island.center) / m.reach);
        const glm::vec2 f{std::sin(a), -std::cos(a)}, r{-f.y, f.x};
        auto q = [&](float fwd, float side) { return ImVec2{p.x + (f.x * fwd + r.x * side) * s, p.y + (f.y * fwd + r.y * side) * s}; };
        draw.AddTriangleFilled(q(0.95f, 0), q(-0.6f, 0.62f), q(-0.6f, -0.62f), shade(48, 82, 110, 255));
        draw.AddTriangle(q(0.95f, 0), q(-0.6f, 0.62f), q(-0.6f, -0.62f), shade(245, 230, 195, 255), 1.5f);
    }
    draw.PopClipRect();

    // Compass rose and scale
    const ImVec2 rose{lo.x + size - 1.9f * inner, lo.y + size + head - 2.2f * inner};
    for (int i = 0; i < 8; ++i) {
        const float a = glm::quarter_pi<float>() * static_cast<float>(i), r = (i % 2 ? 0.55f : 1.0f) * 0.9f * inner;
        const ImVec2 tip{rose.x + r * std::sin(a), rose.y - r * std::cos(a)}, side{0.16f * inner * std::cos(a), 0.16f * inner * std::sin(a)};
        draw.AddTriangleFilled(tip, {rose.x + side.x, rose.y + side.y}, {rose.x - side.x, rose.y - side.y}, i == 0 ? kRed : kInk);
    }
    hudText(draw, {rose.x, rose.y - 1.28f * inner}, kInk, "N", 0.75f, 0.5f, false);
    const float step = m.reach > 260.0f ? 100.0f : 50.0f, bar = step / m.reach * half;
    const ImVec2 rule{lo.x + 1.4f * inner, lo.y + size + head - 1.3f * inner};
    draw.AddLine(rule, {rule.x + bar, rule.y}, kInk, 2.0f);
    for (const float e : {0.0f, bar}) draw.AddLine({rule.x + e, rule.y - 4}, {rule.x + e, rule.y + 4}, kInk, 2.0f);
    hudText(draw, {rule.x + 0.5f * bar, rule.y - 11.0f}, kInk, std::format("{:.0f} m", static_cast<double>(step)), 0.62f, 0.5f, false);

    // Words
    hudText(draw, {lo.x + 0.5f * size, lo.y + 0.42f * head}, kInk, m.name, 1.35f, 0.5f, false);
    const std::string where = there ? "You are at this island: dig at the X" : std::format("{} to the {}", distanceText(away), compassPoint(bearing(m.island.center - here)));
    hudText(draw, {lo.x + 0.5f * size, lo.y + 0.80f * head}, fade(kInk, 0.85f), std::string(kTierNames[hunt.tier % kTierNames.size()]) + ".  " + where, 0.72f, 0.5f, false);
    if (pages > 1) hudText(draw, {lo.x + 0.5f * size, lo.y + size + head + 16.0f}, shade(255, 250, 235, 210), std::format("Map {} of {}     3  next map     1  put it away", page + 1, pages), 0.8f);
    else hudText(draw, {lo.x + 0.5f * size, lo.y + size + head + 16.0f}, shade(255, 250, 235, 210), "1  put it away", 0.8f);
    if (!there) drawChart(client, m.island, {lo.x - gap - chart, lo.y + head}, chart);
}

// Where a parcel has to go: the chart, with a label pinned under it.
void AdventureHud::drawDelivery(const GameClient& client, const Delivery& job, size_t page, size_t pages) {
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const Island goal = client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{});
    const glm::vec2 way = goal.square - flat(worldPose(client.self(), client.boats()).position);
    const float size = std::min(0.50f * screen.y, 0.44f * screen.x), label = 0.22f * size;
    const glm::vec2 lo{0.5f * (screen.x - size), 0.5f * (screen.y - size - label) + 14.0f};
    drawChart(client, goal, lo, size);
    paper(draw, {lo.x + 0.03f * size, lo.y + size + 4.0f}, {lo.x + 0.97f * size, lo.y + size + label}, 2000u + job.id);
    const float x = lo.x + 0.5f * size, y = lo.y + size + 4.0f;
    const std::string what = itemTypes()[job.type].name;
    hudText(draw, {x, y + 0.24f * label}, kInk, "Deliver " + what + " to " + islandName(*client.world(), goal), 0.82f, 0.5f, false);
    hudText(draw, {x, y + 0.50f * label}, fade(kInk, 0.85f), glm::length(way) < 120.0f ? "You are there: the merchant is at the pier" : std::format("{} to the {}", distanceText(glm::length(way)), compassPoint(bearing(way))), 0.8f, 0.5f, false);
    const double now = client.adventure().time;
    hudText(draw, {x, y + 0.74f * label}, now > job.due ? kRed : fade(kInk, 0.85f), jobText(job, now), 0.8f, 0.5f, false);
    hudText(draw, {x, y + label + 14.0f}, shade(255, 250, 235, 210), pages > 1 ? std::format("Map {} of {}     3  next map     1  put it away", page + 1, pages) : "1  put it away", 0.8f);
}

void AdventureHud::draw(const GameClient& client, const FlyCamera& camera, float dt) {
    if (!client.playing() || !client.simulation()) return;
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const AdventureState& a = client.adventure();
    const PlayerState& self = client.predicted();

    // Bottles glint where they can be seen
    const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
    for (const ItemState& item : a.items) {
        if (item.holder || item.spec().use != ItemUse::Read) continue;
        const glm::vec3 p = worldPosition(item, client.boats()) + glm::vec3(0.0f, 0.2f, 0.0f), d = p - camera.position();
        const float distance = glm::length(d);
        const glm::vec4 clip = viewProj * glm::vec4(p, 1.0f);
        if (clip.w < 0.3f || distance > 60.0f || distance < 1.6f) continue;
        bool hidden = false;
        for (float t = 0.1f; t < 0.95f; t += 0.1f) hidden |= client.world()->height(flat(camera.position() + d * t)) > camera.position().y + d.y * t + 0.05f;
        if (hidden) continue;
        const float twinkle = std::pow(std::max(std::sin(static_cast<float>(std::fmod(client.viewTime(), 1000.0)) * 2.6f + static_cast<float>(item.id)), 0.0f), 3.0f);
        const float r = 3.0f + 8.0f * twinkle;
        const ImVec2 at{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
        const ImU32 c = fade(IM_COL32(255, 250, 220, 255), 0.35f + 0.65f * twinkle);
        draw.AddLine({at.x - r, at.y}, {at.x + r, at.y}, c, 1.6f);
        draw.AddLine({at.x, at.y - r}, {at.x, at.y + r}, c, 1.6f);
        draw.AddCircleFilled(at, 1.8f, c);
    }

    // The outline of a piece of furniture: the one looked at, or the one in the hands where it would go
    const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    auto outline = [&](const ItemType& type, glm::vec3 position, float yaw, ImU32 color) {
        const Solid room = roomOf(type, position, yaw);
        std::array<std::optional<ImVec2>, 8> corner;
        for (size_t i = 0; i < 8; ++i) {
            const glm::vec2 side = room.directionToWorld({(i & 1 ? 1.0f : -1.0f) * room.half.x, (i & 4 ? 1.0f : -1.0f) * room.half.z});
            const glm::vec4 clip = viewProj * glm::vec4(boat->toWorld(room.center + glm::vec3(side.x, (i & 2 ? 1.0f : -1.0f) * room.half.y, side.y)), 1.0f);
            if (clip.w > 0.05f) corner[i] = ImVec2{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
        }
        for (size_t i = 0; i < 8; ++i)
            for (const size_t bit : {1u, 2u, 4u})
                if (!(i & bit) && corner[i] && corner[i | bit]) draw.AddLine(*corner[i], *corner[i | bit], color, 2.0f);
    };
    if (boat && self.station < 0) {
        if (const auto where = client.placement(); where && self.carrying) outline(itemTypes()[self.carrying - 1u], where->position, where->yaw, where->fits ? IM_COL32(150, 235, 130, 220) : IM_COL32(240, 80, 50, 220));
        else if (const auto what = client.interaction(); what && what->kind == Interaction::Kind::PickUp)
            if (const Fitting* f = client.fitting(what->target)) outline(f->spec(), f->position, f->yaw, IM_COL32(255, 225, 150, 200));
    }

    std::optional<glm::vec2> target;
    if (self.tool == Tool::Map && self.station < 0) {
        const size_t pages = a.hunts.size() + a.deliveries.size();
        if (pages == 0) hudText(draw, {0.5f * screen.x, 0.42f * screen.y}, IM_COL32(255, 250, 235, 235), "No maps yet. Look for bottles on the beach, or ask the trader in a village.", 1.05f);
        else {
            const size_t page = m_page % pages;
            if (page >= a.hunts.size()) {
                const Delivery& job = a.deliveries[page - a.hunts.size()];
                drawDelivery(client, job, page, pages);
                target = client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{}).square;
            } else {
            const Hunt& hunt = a.hunts[page];
            drawMap(client, hunt, page, pages);
            const Island goal = client.world()->islandInCell(hunt.cellX, hunt.cellZ).value_or(Island{});
            if (glm::length(goal.center - flat(camera.position())) > 1.25f * goal.radius) target = goal.center;
            }
        }
        if (!self.boat || compassAboard) drawCompass(client, camera, target);
    } else if (boat && compassAboard && self.station >= 0 && boat->spec().stations[static_cast<size_t>(self.station)].kind == StationKind::Helm) {
        drawCompass(client, camera, {});
    }

    // What there is to hold, and the crew's purse
    constexpr std::array kTools{"Hands", "Shovel", "Map", "Hammer", "Bucket", "Spyglass"};
    static_assert(kTools.size() == static_cast<size_t>(Tool::Count));
    const float y = screen.y - 34.0f;
    float left = 26.0f;
    for (size_t i = 0; i < kTools.size(); ++i) {
        const bool out = static_cast<size_t>(self.tool) == i;
        std::string text = std::format("{}  {}", i + 1, kTools[i]);
        if (const size_t maps = a.hunts.size() + a.deliveries.size(); i == 2 && maps > 0) text += std::format(" ({})", maps);
        hudText(draw, {left, y}, out ? IM_COL32(255, 222, 140, 245) : IM_COL32(255, 250, 235, 175), text, 0.85f, 0.0f);
        left += 30.0f + ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize() * kTextScale * 0.85f, 1e6f, 0.0f, text.c_str()).x;
    }
    const std::string gold = std::format("{} gold", a.gold);
    const float width = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize() * kTextScale, 1e6f, 0.0f, gold.c_str()).x;
    hudText(draw, {screen.x - 26.0f, y}, IM_COL32(255, 222, 140, 240), gold, 1.0f, 1.0f);
    draw.AddCircleFilled({screen.x - 44.0f - width, y}, 10.0f, IM_COL32(150, 98, 20, 255));
    draw.AddCircleFilled({screen.x - 44.5f - width, y - 1.0f}, 8.0f, IM_COL32(240, 186, 66, 255));

    for (size_t i = 0; i < a.deliveries.size(); ++i) { // what is on its way, above the purse
        const Delivery& job = a.deliveries[i];
        const std::string to = islandName(*client.world(), client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{}));
        const double rest = job.due - a.time;
        hudText(draw, {screen.x - 26.0f, y - 32.0f - 27.0f * static_cast<float>(a.deliveries.size() - 1 - i)}, rest < 0.0 ? IM_COL32(255, 140, 110, 225) : rest < 60.0 ? IM_COL32(255, 205, 120, 235) : IM_COL32(255, 250, 235, 185),
                std::format("{} to {}   {}", itemTypes()[job.type].name, to, rest < 0.0 ? "late" : clockText(rest)), 0.85f, 1.0f);
    }

    for (Message& m : m_messages) m.age += dt;
    std::erase_if(m_messages, [](const Message& m) { return m.age > 6.0f; });
    if (self.tool == Tool::Map && a.hunts.size() + a.deliveries.size() > 0) return; // the map is in front of them
    float line = 0.17f * screen.y;
    for (const Message& m : m_messages) {
        const float alpha = std::min(m.age * 5.0f, 1.0f) * std::min((6.0f - m.age) * 1.2f, 1.0f);
        hudText(draw, {0.5f * screen.x, line}, fade(IM_COL32(255, 236, 180, 255), alpha), m.text, 1.3f);
        line += ImGui::GetFontSize() * kTextScale * 1.7f;
    }
}

} // namespace game
