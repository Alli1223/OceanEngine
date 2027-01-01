#include "engine/homestead/Homestead.hpp"
#include "engine/homestead/Homesteads.hpp"
#include "engine/items/ItemView.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/core/Hash.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

// What there is to see of islands of one's own besides what stands there (that is planted like any
// village): furniture, the goods in the yard, plans of what is to be built; and trees that fall.
namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
constexpr glm::vec4 kPlain{0.5f, 0.0f, 1.0f, 0.0f};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr double kFalls = 1.5, kLies = 0.9; // seconds: coming down, and until it is gone
constexpr double kChipLife = 1.1;
} // namespace

std::vector<YardPile> yardPiles(const Homestead& h) {
    std::vector<YardPile> piles;
    if (h.pieces.size() < 2) return piles;
    constexpr float kBay = 1.60f, kDeep = 1.62f;
    constexpr int kAcross = 4, kRows = 2; // the front is left free, to walk about
    std::vector<StockLine> lines;
    for (const StockLine& l : h.stock)
        if (l.count > 0 && itemTypes()[l.type].goods()) lines.push_back(l);
    const uint8_t first[]{itemType("timber"), itemType("stone"), itemType("iron")};
    std::ranges::stable_sort(lines, {}, [&](const StockLine& l) { return std::ranges::find(first, l.type) - std::begin(first); });
    const Built& yard = h.pieces[1];
    const glm::quat q = turn(yard.yaw, kY);
    const bool crowded = lines.size() > kAcross * kRows; // then all but the materials share a bay by two
    float used = 0.0f;                                   // bays
    for (size_t i = 0; i < lines.size(); ++i) {
        const bool half = crowded && std::ranges::find(first, lines[i].type) == std::end(first);
        if (used + (half ? 0.5f : 1.0f) > kAcross * kRows) break;
        const int slot = static_cast<int>(used);
        const float beside = !half ? 0.0f : used > static_cast<float>(slot) ? 0.41f : -0.41f;
        used += half ? 0.5f : 1.0f;
        const ItemType& type = itemTypes()[lines[i].type];
        const bool logs = type.mesh == PropKind::TimberBundle; // long, and not deep
        const glm::vec2 one = logs ? glm::vec2(1.36f, 0.52f) : glm::vec2(2.0f * type.radius + 0.06f);
        const int nx = std::max(static_cast<int>((half ? 0.5f : 1.0f) * kBay / one.x), 1), nz = std::max(static_cast<int>(kDeep / one.y), 1), high = std::clamp(static_cast<int>(1.35f / type.height), 1, 4);
        const glm::vec2 bay{(static_cast<float>(slot % kAcross) - 1.5f) * 1.68f + beside, -1.52f + 1.70f * static_cast<float>(slot / kAcross)};
        YardPile pile{.type = lines[i].type, .places = {}};
        for (int k = 0; k < std::min<int>(lines[i].count, nx * nz * high); ++k) {
            const int layer = k / (nx * nz), at = k % (nx * nz);
            const glm::vec3 p{bay.x + (static_cast<float>(at % nx) - 0.5f * static_cast<float>(nx - 1)) * one.x, kYardHalf.y + static_cast<float>(layer) * (type.height + 0.005f),
                              bay.y + (static_cast<float>(at / nx) - 0.5f * static_cast<float>(nz - 1)) * one.y};
            pile.places.push_back(glm::vec4(yard.position + q * p, yard.yaw + 0.05f * std::sin(static_cast<float>(k * 7 + lines[i].type))));
        }
        piles.push_back(std::move(pile));
    }
    return piles;
}

void ItemView::homesteads(const SimulationWorld& sim, const Eye& eye, double time) {
    for (const Homestead& h : sim.homesteads) {
        const auto island = sim.world->islandInCell(h.cellX, h.cellZ);
        const auto layout = island ? sim.world->edits().built(island->id()) : nullptr;
        if (!layout || glm::length(glm::vec2(eye.position.x, eye.position.z) - island->center) > 1.5f * island->radius + 220.0f) continue;
        for (const IslandLayout::Furnished& f : layout->furniture) {
            if (glm::length(f.piece.at - eye.position) > 140.0f) continue;
            const glm::quat q = turn(f.piece.yaw, kY);
            add(f.look, f.piece.at, q);
            if (const Built* b = h.find(f.id); b && b->spec().furniture())
                shine(itemTypes()[itemType(kPieces[static_cast<size_t>(b->spec().piece)].id)], f.piece.at, q, floorAt(h, *sim.world, {f.piece.at.x, f.piece.at.z}) > sim.world->height(glm::vec2(f.piece.at.x, f.piece.at.z)) + 0.2f, 0.01f * f.id);
        }
        static const uint16_t stage = buildableIndex("bandstand");
        const double hour = std::fmod(sim.clock.hoursAt(time), 24.0);
        for (const Built& b : h.pieces)
            if (b.kind == stage && (hour > 17.5 || hour < 6.5) && glm::length(b.position - eye.position) < 120.0f) m_lights.push_back({.position = b.position + glm::vec3(0.0f, 2.1f, 0.0f), .radius = 9.0f, .color = {1.0f, 0.62f, 0.30f}, .intensity = 3.2f, .flicker = 0.06f, .seed = 0.4f});
        for (const Plot& plot : h.plots) {
            const Built* field = h.find(plot.piece);
            if (!field || glm::length(field->position - eye.position) > 150.0f) continue;
            const glm::quat q = turn(field->yaw, kY);
            const float grown = plot.grownAt(time), wet = plot.wetAt(time) / kWetSeconds;
            if (wet > 0.0f) add(PropKind::FieldWet, field->position - glm::vec3(0.0f, 0.026f * (1.0f - glm::smoothstep(0.0f, 0.3f, wet)), 0.0f), q);
            const CropType& crop = plot.spec();
            Rng rng(hashCombine(plot.piece, plot.crop));
            for (int row = 0; row < kFieldRows; ++row)
                for (int i = 0; i < crop.inRow; ++i) {
                    const float apart = 3.7f / static_cast<float>(crop.inRow), shift = crop.inRow < 5 && row % 2 ? 0.25f : crop.inRow < 5 ? -0.25f : 0.0f;
                    const glm::vec3 at{apart * (static_cast<float>(i) - 0.5f * static_cast<float>(crop.inRow - 1) + shift + rng.range(-0.12f, 0.12f)), kFieldRidge - 0.02f, kFieldRowApart * (static_cast<float>(row) - 0.5f * (kFieldRows - 1)) + rng.range(-0.05f, 0.05f)};
                    const float yaw = rng.range(0.0f, glm::two_pi<float>()), size = rng.range(0.86f, 1.10f), t = std::clamp(grown * rng.range(1.0f, 1.14f), 0.0f, 1.0f), tint = rng.range(0.2f, 0.8f);
                    if (crop.inRow < 4 && row % 2) continue; // they need all the room
                    // Sunflowers all look the same way
                    const glm::quat facing = q * turn(crop.ripe == PropKind::SunflowersRipe ? 0.3f * std::sin(yaw) : yaw, kY);
                    if (t < 0.16f) add(PropKind::Sprout, field->position + q * at, facing, {tint, 0.0f, 1.0f, 0.0f}, size * glm::mix(0.35f, 1.35f, t / 0.16f));
                    else add(grown >= 1.0f ? crop.ripe : crop.grown, field->position + q * at, facing, {tint, 0.0f, 1.0f, 0.0f}, size * glm::mix(0.30f, 1.0f, std::sqrt((t - 0.16f) / 0.84f)));
                }
        }
        beasts(h, sim, eye, time);
        if (h.pieces.size() > 1 && glm::length(h.pieces[1].position - eye.position) < 260.0f)
            for (const YardPile& pile : yardPiles(h))
                for (const glm::vec4& p : pile.places) add(itemTypes()[pile.type].mesh, glm::vec3(p), turn(p.w, kY));
    }
}

void ItemView::plan(const Buildable& what, const Site& at, bool fits, const WorldGenerator& world, const Island& island, float scale) {
    const IslandLayout sketch = sketchOf(what, at, world, island);
    const float flag = fits ? kPlanned : kForbidden;
    for (const PlacedProp& p : sketch.props) {
        PropInstance one = p.instance;
        one.positionScale.w *= scale;
        one.params.x = flag + one.params.x - std::floor(one.params.x);
        m_instances[static_cast<size_t>(p.kind)].push_back(one);
    }
    for (const IslandLayout::Furnished& f : sketch.furniture) add(f.look, f.piece.at, turn(f.piece.yaw, kY), {flag + 0.5f, 0.0f, 1.0f, 0.0f}, scale);
}

void ItemView::felling(std::span<const Person> people, const SimulationWorld& sim, const Eye& eye, double time) {
    // --- Trees that have come down since the last frame
    const auto now = sim.world->edits().felled();
    if (m_felledSeen && now != m_felledSeen && m_felledOf == sim.world.get())
        for (const auto& [key, tree] : *now) {
            if (m_felledSeen->contains(key) || rawOf(tree.kind) != Raw::Timber || tree.kind == PropKind::Log || glm::length(tree.at - glm::vec2(eye.position.x, eye.position.z)) > 160.0f) continue;
            glm::vec2 away{std::sin(tree.yaw), std::cos(tree.yaw)};
            float nearest = 6.0f;
            for (const Person& p : people)
                if (const glm::vec2 to = tree.at - glm::vec2(p.state.position.x, p.state.position.z); !p.state.boat && glm::length(to) < nearest && glm::length(to) > 0.05f) nearest = glm::length(to), away = to / nearest;
            m_falling.push_back({tree, away, time});
        }
    m_felledSeen = now, m_felledOf = sim.world.get();
    std::erase_if(m_falling, [&](const Falling& f) { return time < f.since || time - f.since > kFalls + kLies; });
    for (const Falling& f : m_falling) {
        const auto t = static_cast<float>((time - f.since) / kFalls);
        const float over = std::min(t * t * (0.35f + 0.65f * t), 1.0f), bounce = t > 1.0f ? 0.05f * std::exp(-7.0f * (t - 1.0f)) * std::abs(std::sin(18.0f * (t - 1.0f))) : 0.0f;
        const float gone = glm::smoothstep(0.45f, 1.0f, static_cast<float>((time - f.since - kFalls) / kLies));
        const glm::quat q = glm::angleAxis((1.50f * over - bounce), glm::vec3(f.away.y, 0.0f, -f.away.x));
        const float y = sim.world->height(f.tree.at);
        add(f.tree.kind, {f.tree.at.x, y + 0.25f * over - 1.2f * gone, f.tree.at.y}, q * turn(f.tree.yaw, kY), kPlain, f.tree.scale);
    }

    // --- Chips fly where an axe or a pickaxe hits
    for (const Person& person : people) {
        float& before = m_chop[person.id];
        const float phase = chops(person.state.tool) && person.state.acting ? m_dig[person.id] : 0.0f, lands = kChopLands / kChopSeconds;
        if (before < lands && phase >= lands)
            if (const auto hit = workInReach(person.state, sim)) {
                const bool stone = rawOf(hit->kind) == Raw::Stone;
                const glm::vec2 to = hit->at - glm::vec2(person.state.position.x, person.state.position.z);
                const glm::vec2 back = -to / std::max(glm::length(to), 0.05f);
                const glm::vec2 at = hit->at + back * (stone ? 0.6f : 0.25f) * hit->scale;
                for (int i = 0; i < 7; ++i) {
                    const float a = 2.4f * static_cast<float>(i) + static_cast<float>(std::fmod(time, 6.0)), r = 0.5f + 0.5f * std::sin(5.1f * static_cast<float>(i));
                    m_chips.push_back({glm::vec3(at.x, person.state.position.y + (stone ? 0.55f : 0.85f), at.y), glm::vec3(back.x, 0.0f, back.y) * (1.0f + r) + glm::vec3(std::cos(a), 1.7f + r, std::sin(a)), time, a, stone});
                }
            }
        before = phase;
    }
    std::erase_if(m_chips, [&](const Chip& c) { return time < c.when || time - c.when > kChipLife; });
    for (const Chip& c : m_chips) {
        const auto t = static_cast<float>(time - c.when);
        glm::vec3 p = c.from + c.velocity * t - glm::vec3(0.0f, 4.9f * t * t, 0.0f);
        const float ground = sim.world->height(glm::vec2(p.x, p.z)) + 0.02f;
        const bool lies = p.y < ground;
        p.y = std::max(p.y, ground);
        add(PropKind::Chips, p, turn(c.turned, kY) * turn(lies ? 0.0f : 14.0f * t, kX), c.stone ? glm::vec4(0.0f, 0.0f, 1.0f, 0.0f) : glm::vec4(0.9f, 0.0f, 1.0f, 0.0f), (c.stone ? 1.25f : 1.0f) * (1.0f - glm::smoothstep(0.7f, 1.0f, t / static_cast<float>(kChipLife))));
    }
}

} // namespace ocean
