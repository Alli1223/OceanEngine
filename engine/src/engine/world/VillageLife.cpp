#include "engine/world/VillageLife.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace ocean {

namespace {

using K = PropKind;
using D = Doing;
using O = Outfit;
constexpr float kTau = glm::two_pi<float>(), kHalfTurn = glm::pi<float>();
constexpr float kHip = 0.55f; // of somebody sitting: from their feet, were they standing

float wrap(float a) { return std::remainder(a, kTau); }
float hourOf(double hours) { return static_cast<float>(hours - 24.0 * std::floor(hours / 24.0)); }
float since(float from, float hour) { const float h = hour - from; return h < 0.0f ? h + 24.0f : h; }

std::vector<float> measure(const std::vector<glm::vec3>& way) {
    std::vector<float> along(way.size(), 0.0f);
    for (size_t i = 1; i < way.size(); ++i) along[i] = along[i - 1] + glm::length(glm::vec2(way[i].x - way[i - 1].x, way[i].z - way[i - 1].z));
    return along;
}
glm::vec3 pointAt(const std::vector<glm::vec3>& way, const std::vector<float>& along, float s) {
    s = std::clamp(s, 0.0f, along.back());
    const auto next = static_cast<size_t>(std::upper_bound(along.begin(), along.end(), s) - along.begin());
    if (next >= way.size()) return way.back();
    const float piece = along[next] - along[next - 1];
    return glm::mix(way[next - 1], way[next], piece > 1e-4f ? (s - along[next - 1]) / piece : 1.0f);
}
std::optional<float> headingAt(const std::vector<glm::vec3>& way, const std::vector<float>& along, float s) {
    const glm::vec3 d = pointAt(way, along, s + 0.4f) - pointAt(way, along, s - 0.25f);
    return d.x * d.x + d.z * d.z > 1e-5f ? std::optional(std::atan2(d.x, d.z)) : std::nullopt;
}

constexpr std::array kNames{"Alba", "Anselm", "Aubrey", "Bramble", "Briony", "Caspian", "Clove", "Corin", "Dell", "Dorrit", "Ellery", "Emrys", "Fenn", "Fern", "Garnet", "Gwill", "Hazel", "Hollis", "Imber", "Ivo", "Jessamy", "Juniper", "Kit", "Larkin", "Linnet", "Lowen", "Marin", "Merrow", "Nesta", "Oriel", "Orrin", "Pascoe", "Perran", "Quill", "Robin", "Rowan", "Sable", "Sorrel", "Tamsin", "Teal", "Thorne", "Ula", "Wenna", "Wren", "Yarrow", "Zennor", "Alder", "Bryn", "Cedar", "Elowen", "Flint", "Gale", "Isolde", "Jago", "Kerensa", "Lark", "Morwen", "Nye", "Ondine", "Petra", "Rook", "Senara", "Tobin", "Vesper", "Winnow", "Zephyr"};
constexpr std::array kPetNames{"Pip", "Minnow", "Button", "Sprat", "Bean", "Tuppence", "Nettle", "Squeak", "Dab", "Conker", "Acorn", "Biscuit", "Wick", "Teasel", "Periwinkle", "Noggin"};

struct House {
    const HouseType* type;
    glm::vec3 origin;
    float yaw;
    glm::vec3 world(glm::vec3 p) const {
        const float c = std::cos(yaw), s = std::sin(yaw);
        return origin + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z);
    }
};

// Whose trade is carried on there: a merchant keeps shop like any shopkeeper
K tradeOf(K kind) {
    switch (kind) {
    case K::Ryokan: return K::Tavern;
    case K::MerchantHouse: return K::GeneralStore;
    case K::ScrollShop: return K::Bookshop;
    case K::SilkHouse: return K::WeaversHouse;
    case K::WoodenStall: return K::MarketStall;
    case K::WoodenFishStall: return K::FishStall;
    case K::RoofedWell: return K::Well;
    default: return kind;
    }
}

struct Settling {
    const Island& island;
    const IslandLayout& layout;
    const WalkMap& map;
    VillageLife& life;
    Rng rng;
    std::vector<House> houses{};
    int groups = 0;

    // foot: where they come to; at: where they end up, if that is somewhere else
    bool add(Doing doing, glm::vec3 foot, float yaw, float reach = 0.6f, std::optional<glm::vec3> at = {}, int house = -1, int group = -1, PropKind by = K::Count) {
        const auto free = map.nearest(foot, reach);
        if (!free) return false;
        life.spots.push_back({doing, *free, at.value_or(*free), wrap(yaw), house, group, by});
        return true;
    }

    void furnishings(int index) {
        const House& h = houses[static_cast<size_t>(index)];
        const K kind = tradeOf(h.type->outside);
        const HouseUse use = h.type->use;
        const bool inn = use == HouseUse::Inn, shop = use == HouseUse::Shop, business = inn || shop || use == HouseUse::Workshop;
        const int table = groups++;
        for (const Furnishing& f : h.type->furniture) {
            const float yaw = h.yaw + f.yaw;
            auto by = [&](glm::vec3 offset) { // beside it, in its own space
                const float c = std::cos(f.yaw), s = std::sin(f.yaw);
                return h.world(f.at + glm::vec3(c * offset.x + s * offset.z, offset.y, -s * offset.x + c * offset.z));
            };
            const glm::vec3 size = furnitureSize(f.kind);
            auto seat = [&](glm::vec3 place, float height, float facing) {
                add(inn ? D::Drink : D::Rest, by(place), facing, 1.0f, by(place + glm::vec3(0.0f, height - kHip, 0.0f)), index, table);
            };
            switch (f.kind) {
            case Furniture::Bed:
                for (const float s : {-1.0f, 1.0f}) // out on their own side, or over the other when that is against the wall
                    if (!add(D::Sleep, by({s * (size.x + 0.35f), 0.0f, 0.2f}), yaw, 0.7f, by({s * 0.34f, 0.57f, 0.78f}), index)) add(D::Sleep, by({-s * (size.x + 0.35f), 0.0f, 0.2f}), yaw, 1.5f, by({s * 0.34f, 0.57f, 0.78f}), index);
                break;
            case Furniture::Futon:
                for (const float s : {-1.0f, 1.0f})
                    if (!add(D::Sleep, by({s * (size.x + 0.35f), 0.0f, 0.2f}), yaw, 0.7f, by({s * 0.40f, 0.17f, 0.78f}), index)) add(D::Sleep, by({-s * (size.x + 0.35f), 0.0f, 0.2f}), yaw, 1.5f, by({s * 0.40f, 0.17f, 0.78f}), index);
                break;
            case Furniture::Hammock: add(D::Sleep, by({size.x + 0.35f, 0.0f, 0.0f}), yaw, 1.4f, by({0.0f, 0.78f, 0.72f}), index); break;
            case Furniture::ArmChair: seat({0.0f, 0.0f, 0.10f}, 0.47f, yaw); break;
            case Furniture::Chair: seat({0.0f, 0.0f, 0.0f}, 0.46f, yaw); break;
            case Furniture::BarberChair: add(D::Rest, by({0.75f, 0.0f, 0.1f}), yaw, 1.0f, by({0.0f, 0.54f - kHip, 0.04f}), index, table); break;
            case Furniture::Stool: { // towards the nearest table
                float nearest = 1.6f, facing = yaw;
                for (const Furnishing& t : h.type->furniture) {
                    if (t.kind != Furniture::TeaTable && t.kind != Furniture::MessTable && t.kind != Furniture::BarCounter && t.kind != Furniture::Counter) continue;
                    glm::vec3 d = t.at - f.at;
                    if (t.kind == Furniture::BarCounter) d.x = 0.0f; // straight up to the bar
                    if (glm::length(d) < nearest) nearest = glm::length(d), facing = h.yaw + std::atan2(d.x, d.z);
                }
                seat({0.0f, 0.0f, 0.0f}, 0.45f, facing);
                break;
            }
            case Furniture::Bench:
                for (const float x : {-0.55f, 0.55f}) seat({x, 0.0f, 0.0f}, 0.47f, yaw);
                break;
            case Furniture::BarCounter: add(D::Keep, by({0.35f, 0.0f, -0.75f}), yaw, 0.6f, {}, index, table, kind); // and its customers
                if (shop)
                    for (const float x : {-0.8f, 0.5f}) add(D::Browse, by({x, 0.0f, 0.85f}), yaw + kHalfTurn, 0.6f, {}, index, table, kind);
                break;
            case Furniture::Stove:
            case Furniture::Range:
            case Furniture::Counter:
                if (!business) add(use == HouseUse::Bakery && f.kind == Furniture::Stove ? D::Keep : D::Cook, by({0.0f, 0.0f, size.z + 0.42f}), yaw + kHalfTurn, 0.6f, {}, index, -1, kind);
                else if (use == HouseUse::Workshop && f.kind == Furniture::Counter) add(D::Tend, by({0.0f, 0.0f, size.z + 0.42f}), yaw + kHalfTurn, 0.6f, {}, index);
                break;
            case Furniture::Anvil:
            case Furniture::Loom:
            case Furniture::Millstone: add(D::Keep, by({0.0f, 0.0f, size.z + 0.42f}), yaw + kHalfTurn, 0.7f, {}, index, -1, kind); break;
            case Furniture::Bookshelf:
                if (shop) add(D::Browse, by({0.0f, 0.0f, size.z + 0.45f}), yaw + kHalfTurn, 0.6f, {}, index, -1, kind);
                break;
            default: break;
            }
        }
        const HouseOpening& door = h.type->mainDoor();
        const float out = h.type->half.y + h.type->porch + 1.3f * h.type->floor + 1.0f;
        add(D::Sweep, h.world({door.at + 0.5f, 0.0f, out}), h.yaw + 0.4f, 1.0f, {}, index);
    }

    void findPlaces() {
        for (const PlacedProp& p : layout.props)
            if (const HouseType* type = houseType(p.kind)) houses.push_back({type, glm::vec3(p.instance.positionScale), 2.0f * std::atan2(p.instance.rotation.y, p.instance.rotation.w)});
        for (size_t i = 0; i < houses.size(); ++i) furnishings(static_cast<int>(i));

        const glm::vec2 sea = island.villageDir, along{-sea.y, sea.x};
        for (const PlacedProp& p : layout.props) {
            const glm::vec3 at{p.instance.positionScale};
            const float yaw = 2.0f * std::atan2(p.instance.rotation.y, p.instance.rotation.w), c = std::cos(yaw), s = std::sin(yaw);
            auto local = [&](float x, float z) { return at + glm::vec3(c * x + s * z, 0.0f, -s * x + c * z); };
            const bool inTown = island.townDistance({at.x, at.z}) < 8.0f;
            const K kind = tradeOf(p.kind);
            switch (kind) {
            case K::MarketStall:
            case K::FishStall: {
                const int group = groups++;
                add(D::Keep, local(0.2f, -1.05f), yaw, 0.6f, {}, -1, group, kind);
                for (const float x : {-0.6f, 0.55f}) add(D::Browse, local(x, 1.25f), yaw + kHalfTurn, 0.6f, {}, -1, group, kind);
                break;
            }
            case K::TownBench: {
                const int group = groups++;
                for (const float x : {-0.42f, 0.42f}) add(D::Bench, local(x, 0.65f), yaw, 0.8f, local(x, 0.06f) + glm::vec3(0.0f, 0.475f - kHip, 0.0f), -1, group, p.kind);
                break;
            }
            case K::FlowerBed: if (inTown) add(D::Garden, local(0.2f, 0.85f), yaw + kHalfTurn, 0.8f, {}, -1, -1, p.kind); break;
            case K::Vegetables: if (inTown) add(D::Garden, local(0.0f, 1.55f), yaw + kHalfTurn, 1.0f, {}, -1, -1, p.kind); break;
            case K::Well: add(D::Tend, local(0.0f, 1.45f), yaw + kHalfTurn, 0.8f, {}, -1, -1, kind); break;
            case K::FishRack:
            case K::WoodPile:
            case K::Laundry:
            case K::Cart:
            case K::Rowboat: if (inTown || p.kind == K::Rowboat) add(D::Tend, local(0.0f, p.kind == K::Cart ? 1.5f : p.kind == K::Rowboat ? 0.0f : 0.85f) + (p.kind == K::Rowboat ? glm::vec3(c, 0.0f, -s) * 1.1f : glm::vec3(0.0f)), p.kind == K::Rowboat ? yaw - 0.5f * kHalfTurn : yaw + kHalfTurn, 0.9f, {}, -1, -1, p.kind); break;
            case K::QuayCrane: add(D::Tend, local(1.35f, -1.3f), yaw - 0.5f * kHalfTurn, 0.8f, {}, -1, -1, p.kind); break;
            case K::CargoStack: add(D::Tend, local(0.1f, 1.35f), yaw + kHalfTurn, 0.9f, {}, -1, -1, p.kind); break;
            case K::NetRack: add(D::Tend, local(0.4f, 0.75f), yaw + kHalfTurn, 0.9f, {}, -1, -1, p.kind); break;
            case K::HarbourBeacon: add(D::Look, local(0.0f, -2.2f), yaw + kHalfTurn, 1.0f); break;
            case K::SignPost: add(D::Look, local(0.5f, 0.8f), yaw, 0.8f); break;
            case K::Lighthouse: add(D::Look, local(0.6f, 3.4f), yaw, 1.0f); break;
            default: break;
            }
        }
        // The pier: ships lie on one side, people fish from the other, and at the end one looks out to sea
        for (size_t k = 0; k < layout.piers.size(); ++k) {
            const IslandLayout::Pier& pier = layout.piers[k];
            const bool arm = glm::dot(pier.way, sea) < 0.5f;
            const float outer = glm::dot(glm::vec2(pier.root.x, pier.root.z) - island.square, along) < -10.0f ? -1.0f : 1.0f; // where the ships lie
            const glm::vec3 out{pier.way.x, 0.0f, pier.way.y}, side = arm ? glm::vec3(-sea.x, 0.0f, -sea.y) : outer * glm::vec3(along.x, 0.0f, along.y); // from the arms, out to sea
            for (float s = arm ? 1.0f : 13.1f; s < pier.length - 3.0f; s += arm ? 8.0f : 12.0f) {
                const glm::vec3 edge = pier.root + out * s - side * (pier.half - 0.11f);
                add(D::Fish, edge + side * 0.55f, std::atan2(-side.x, -side.z), 0.6f, edge + glm::vec3(0.0f, -kHip, 0.0f));
            }
            add(D::Look, pier.root + out * (pier.length - 0.6f), std::atan2(out.x, out.z), 0.8f);
        }
        for (const float s : {-14.0f, -6.0f, 9.0f, 16.0f}) { // and from the top of the beach
            glm::vec2 p = island.square + along * s;
            for (int step = 0; step < 120 && ground(p) > 1.5f; ++step) p += sea * 0.5f;
            add(D::Look, {p.x, ground(p), p.y}, std::atan2(sea.x, sea.y), 1.0f);
        }
        // Groups talking on the square, and in the streets
        const float turn = rng.range(0.0f, kTau);
        for (uint32_t i = 0; i < island.streetCount; ++i) {
            const Street& s = island.streets[i];
            const glm::vec2 d = s.b - s.a, middle = s.square() ? s.a + glm::vec2(std::cos(turn), std::sin(turn)) * 3.4f : s.a + d * 0.5f;
            if (glm::length(middle - island.square) < 11.0f || (!s.square() && i % 2)) continue;
            const float a = s.square() ? turn : std::atan2(d.y, d.x);
            const int group = groups++;
            for (const float side : {-0.6f, 0.6f}) {
                const glm::vec2 p = middle + glm::vec2(std::cos(a), std::sin(a)) * side;
                add(D::Chat, {p.x, ground(p), p.y}, side > 0.0f ? std::atan2(-std::cos(a), -std::sin(a)) : std::atan2(std::cos(a), std::sin(a)), 0.5f, {}, -1, group);
            }
        }
        for (int i = 0; i < 4; ++i) {
            const float a = turn + kTau * static_cast<float>(i) / 4.0f;
            const glm::vec2 middle = island.square + glm::vec2(std::cos(a), std::sin(a)) * 4.9f;
            const int group = groups++, size = i % 2 ? 3 : 2;
            for (int k = 0; k < size; ++k) {
                const float b = a + 0.6f + kTau * static_cast<float>(k) / static_cast<float>(size);
                const glm::vec2 d{std::cos(b), std::sin(b)}, p = middle + d * 0.62f;
                add(D::Chat, {p.x, ground(p), p.y}, std::atan2(-d.x, -d.y), 0.35f, {}, -1, group);
            }
        }
        // The children's round: about the square, in and out
        std::vector<glm::vec3> corners;
        for (int i = 0; i < 7; ++i) {
            const float a = turn + 0.4f + kTau * static_cast<float>(i) / 7.0f;
            const glm::vec2 p = island.square + glm::vec2(std::cos(a), std::sin(a)) * rng.range(4.6f, 8.4f);
            if (const auto free = map.nearest({p.x, ground(p), p.y}, 1.5f)) corners.push_back(*free);
        }
        for (size_t i = 0; i < corners.size() && corners.size() > 3; ++i) {
            const std::vector<glm::vec3> leg = map.route(corners[i], corners[(i + 1) % corners.size()]);
            life.loop.insert(life.loop.end(), leg.begin() + (life.loop.empty() || leg.empty() ? 0 : 1), leg.end());
        }
        if (life.loop.size() > 10) {
            life.loopAlong = measure(life.loop);
            for (int i = 0; i < 4; ++i) life.spots.push_back({.doing = D::Play, .foot = life.loop.front(), .at = life.loop.front()});
        }
        // Hens by some of the houses
        for (size_t i = 0; i < houses.size() && life.hens.size() < 2 + houses.size() / 7; ++i) {
            const House& h = houses[i];
            if (houseType(h.type->outside)->floor > 0.8f || !rng.chance(0.5f)) continue;
            const float s = rng.chance(0.5f) ? 1.0f : -1.0f;
            if (const auto yard = map.nearest(h.world({s * (h.type->half.x + 2.4f), 0.0f, 0.6f}), 1.2f)) life.hens.push_back(*yard);
        }
    }
    std::function<float(glm::vec2)> ground{};

    // --- People

    struct Busy {
        float from, to;
    };
    std::vector<std::vector<Busy>> busy{};
    static bool overlap(Busy a, Busy b) { // hours of the day, may run past midnight
        const float la = since(a.from, a.to), lb = since(b.from, b.to);
        return since(a.from, b.from) < la || since(b.from, a.from) < lb;
    }

    std::optional<size_t> choose(const Villager& v, Doing doing, Busy when, std::optional<glm::vec3> from) {
        std::optional<size_t> best;
        float least = 1e9f;
        const Calling& job = v.job();
        for (size_t i = 0; i < life.spots.size(); ++i) {
            const Spot& spot = life.spots[i];
            if (spot.doing != doing || std::ranges::any_of(busy[i], [&](const Busy& b) { return overlap(b, when); })) continue;
            const bool homely = doing == D::Sleep || doing == D::Rest || doing == D::Cook;
            if (homely && spot.house != v.home) continue;
            if (doing == D::Keep && spot.by != job.needs) continue;
            float score = rng.range(0.0f, 30.0f) + (from ? 0.35f * glm::length(spot.foot - *from) : 0.0f);
            if (!homely) { // in a big town they keep to their own part of it, and go no further than there is time for
                const float hours = since(when.from, when.to);
                if (from && doing != D::Keep && glm::length(spot.foot - *from) > 50.0f * hours) continue;
                score += 0.6f * glm::length(spot.foot - houses[static_cast<size_t>(v.home)].origin);
            }
            if (doing == D::Sweep && spot.house != v.home) score += 100.0f;
            if (spot.group >= 0 && doing != D::Rest) // where there is company
                for (size_t k = 0; k < life.spots.size(); ++k)
                    if (life.spots[k].group == spot.group && std::ranges::any_of(busy[k], [&](const Busy& b) { return overlap(b, when); })) { score -= 35.0f; break; }
            if (score < least) least = score, best = i;
        }
        return best;
    }

    bool moveIn(uint8_t calling, int home) {
        const Calling& job = callings()[calling];
        Villager v;
        v.seed = rng.next();
        v.calling = calling;
        v.home = home;
        v.look = job.looks[v.seed % job.looks.size()];
        v.size = job.child ? rng.range(0.62f, 0.74f) : rng.range(0.94f, 1.05f);
        v.pace = job.pace * rng.range(0.92f, 1.08f);
        v.tint = rng.uniform();
        for (int attempt = 0; attempt < 30; ++attempt) {
            v.name = job.child ? kPetNames[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(kPetNames.size()) - 1))] : kNames[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(kNames.size()) - 1))];
            if (std::ranges::none_of(life.people, [&](const Villager& o) { return o.name == v.name; })) break;
        }
        std::vector<Calling::Hour> day = job.day;
        const float late = rng.range(-0.45f, 0.45f);
        for (auto& h : day) h.from = std::fmod(h.from + late + rng.range(-0.15f, 0.15f) + 24.0f, 24.0f);
        std::vector<std::pair<size_t, Busy>> plan;
        for (size_t i = 0; i < day.size(); ++i) {
            const Busy when{day[i].from, day[(i + 1) % day.size()].from};
            const auto from = plan.empty() ? std::nullopt : std::optional(life.spots[plan.back().first].foot);
            auto spot = choose(v, day[i].doing, when, from);
            const bool stayIn = day[i].doing == D::Rest || day[i].doing == D::Cook;
            for (const Doing instead : stayIn ? std::array{D::Rest, D::Drink, D::Bench, D::Chat} : std::array{D::Chat, D::Bench, D::Look, D::Rest}) // what one does with nothing to do
                if (!spot && day[i].doing != D::Sleep) spot = choose(v, instead, when, from);
            if (!spot) {
                if (day[i].doing == D::Sleep) return false; // no bed
                continue;
            }
            plan.emplace_back(*spot, when);
        }
        if (plan.size() < 3) return false;
        // The ways between them, all round the clock
        for (size_t i = 0; i < plan.size(); ++i) {
            const Spot &from = life.spots[plan[(i + plan.size() - 1) % plan.size()].first], &to = life.spots[plan[i].first];
            Villager::Stop stop{.from = plan[i].second.from, .spot = static_cast<uint16_t>(plan[i].first)};
            stop.way = glm::length(from.foot - to.foot) < 0.05f ? std::vector<glm::vec3>{to.foot, to.foot} : map.route(from.foot, to.foot);
            if (stop.way.size() < 2) return false;
            stop.along = measure(stop.way);
            v.day.push_back(std::move(stop));
        }
        for (const auto& [spot, when] : plan) busy[spot].push_back(when);
        life.people.push_back(std::move(v));
        return true;
    }

    void settle() {
        busy.resize(life.spots.size());
        std::vector<int> homes; // one entry per bed
        for (const Spot& s : life.spots)
            if (s.doing == D::Sleep) homes.push_back(s.house);
        for (size_t i = homes.size(); i > 1; --i) std::swap(homes[i - 1], homes[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(i) - 1))]);
        life.homes = static_cast<int>(uniqueOf(homes).size());
        const auto most = static_cast<size_t>(island.town().people);
        auto room = [&](uint8_t who) {
            while (!homes.empty() && life.people.size() < most) {
                size_t pick = homes.size() - 1; // children live with somebody
                if (callings()[who].child)
                    for (size_t i = 0; i < homes.size(); ++i)
                        if (std::ranges::any_of(life.people, [&](const Villager& v) { return v.home == homes[i]; })) pick = i;
                const int home = homes[pick];
                homes.erase(homes.begin() + static_cast<std::ptrdiff_t>(pick));
                if (moveIn(who, home)) return true;
            }
            return false;
        };
        // First whoever the village cannot do without, then all sorts
        for (size_t c = 0; c < callings().size(); ++c) {
            if (callings()[c].needs == K::Count) continue;
            const auto wanted = std::ranges::count_if(life.spots, [&](const Spot& s) { return s.doing == D::Keep && s.by == callings()[c].needs; });
            for (std::ptrdiff_t k = 0; k < std::min<std::ptrdiff_t>(wanted, 4); ++k) room(static_cast<uint8_t>(c));
        }
        std::vector<int> have(callings().size(), 0);
        const size_t full = homes.size() + life.people.size();
        while (!homes.empty() && life.people.size() < std::min(full, most)) {
            float best = -1.0f;
            size_t pick = 0;
            for (size_t c = 0; c < callings().size(); ++c) {
                if (callings()[c].needs != K::Count || (callings()[c].child && life.loop.empty())) continue;
                const float score = callings()[c].weight * rng.range(0.6f, 1.4f) / static_cast<float>(1 + have[c]);
                if (score > best) best = score, pick = c;
            }
            ++have[pick];
            room(static_cast<uint8_t>(pick));
        }
    }

    // --- A festival: once round the square, and home when it is over

    void celebrate() {
        const float sea = std::atan2(island.villageDir.y, island.villageDir.x);
        const glm::vec2 stand = island.square + glm::vec2(std::cos(sea), std::sin(sea)) * 3.3f; // where there is no bench
        life.music = {stand.x, ground(stand), stand.y};
        life.musicYaw = std::atan2(island.villageDir.x, island.villageDir.y);
        std::vector<glm::vec3> taken{life.music};
        for (const Townsperson& t : layout.people) taken.push_back(t.position);
        std::vector<Spot> places;
        for (const float radius : {5.0f, 6.1f, 4.1f, 7.4f, 8.6f}) {
            const int around = static_cast<int>(kTau * radius / 1.25f);
            std::vector<uint32_t> order(static_cast<size_t>(around)); // all round at first, then in between
            std::iota(order.begin(), order.end(), 0u);
            std::ranges::sort(order, {}, [&](uint32_t i) { return std::fmod(static_cast<float>(i) * 0.618034f, 1.0f); });
            for (const uint32_t i : order) {
                const float a = sea + kTau * (static_cast<float>(i) + 0.5f) / static_cast<float>(around);
                const glm::vec2 d{std::cos(a), std::sin(a)}, p = island.square + d * radius;
                const auto free = map.nearest({p.x, ground(p), p.y}, 0.3f);
                if (!free || std::ranges::any_of(taken, [&](const glm::vec3& o) { return glm::length(o - *free) < 1.05f; })) continue;
                taken.push_back(*free);
                places.push_back({.doing = D::Dance, .foot = *free, .at = *free, .yaw = std::atan2(-d.x, -d.y)});
            }
        }
        size_t next = 0;
        for (Villager& v : life.people) {
            if (next == places.size()) return;
            if (invite(v, places[next])) ++next;
        }
    }

    // They go at the hour at which they would have done something else, so that until then, and once
    // they are home, a day with a festival is like any other.
    bool invite(Villager& v, const Spot& place) {
        constexpr float kLatest = 21.0f, kSoon = 1.5f;
        const auto hoursIn = [](float hour) { return since(kFestivalFrom, hour); };
        std::vector<const Villager::Stop*> evening, rest; // in order, from the afternoon on
        for (const Villager::Stop& s : v.day) (hoursIn(s.from) < hoursIn(kFestivalUntil) + kSoon ? evening : rest).push_back(&s);
        const auto inOrder = [&](const Villager::Stop* s) { return hoursIn(s->from); };
        std::ranges::sort(evening, {}, inOrder);
        std::ranges::sort(rest, {}, inOrder);
        if (evening.empty() || rest.empty() || hoursIn(evening.front()->from) > hoursIn(kLatest)) return false; // somebody has to mind the inn
        const Villager::Stop& last = *evening.back();
        const auto spot = static_cast<uint16_t>(life.spots.size());
        Villager::Stop there{.from = evening.front()->from, .spot = spot, .way = map.route(life.spots[rest.back()->spot].foot, place.foot)};
        Villager::Stop back{.from = kFestivalUntil + 0.2f * v.tint, .spot = last.spot, .way = map.route(place.foot, life.spots[last.spot].foot)};
        if (there.way.size() < 2 || back.way.size() < 2) return false;
        there.along = measure(there.way);
        back.along = measure(back.way);
        life.spots.push_back(place);
        for (const Villager::Stop* s : rest) v.festive.push_back(*s);
        v.festive.push_back(std::move(there));
        v.festive.push_back(std::move(back));
        return true;
    }
    template <class T> static std::vector<T> uniqueOf(std::vector<T> v) {
        std::ranges::sort(v);
        v.erase(std::unique(v.begin(), v.end()), v.end());
        return v;
    }
};

} // namespace

const DoingInfo& doingInfo(Doing doing) {
    static const std::array<DoingInfo, static_cast<size_t>(D::Count)> info{{
        {"fast asleep", Posture::Asleep, {}},
        {"at home", Posture::Sit, {}},
        {"cooking", Posture::Carry, {}},
        {"sweeping the step", Posture::Broom, K::Broom},
        {"watering the plants", Posture::Rod, K::WateringCan},
        {"hard at work", Posture::Carry, {}},
        {"fishing", Posture::Rod, K::FishingRod},
        {"minding the shop", Posture::Gesture, {}},
        {"shopping", Posture::Stand, K::Basket},
        {"chatting", Posture::Gesture, {}},
        {"sitting in the sun", Posture::Sit, {}},
        {"having a drink", Posture::Sip, K::Mug},
        {"looking out to sea", Posture::Stand, {}},
        {"playing", Posture::Stand, {}},
        {"dancing", Posture::Stand, {}},
    }};
    return info[static_cast<size_t>(doing)];
}

const std::vector<Calling>& callings() {
    static const std::vector<Calling> list{
        {"the innkeeper", {{8.0f, D::Sweep}, {9.5f, D::Browse}, {11.0f, D::Keep}, {23.6f, D::Sleep}}, {O::Cook, O::Matron}, 1.1f, 1.0f, K::Tavern},
        {"the barkeeper", {{8.0f, D::Sweep}, {9.5f, D::Browse}, {11.0f, D::Keep}, {23.6f, D::Sleep}}, {O::Cook, O::Matron}, 1.1f, 1.0f, K::BeachBar},
        {"the shopkeeper", {{7.5f, D::Sweep}, {8.5f, D::Keep}, {18.0f, D::Drink}, {20.0f, D::Rest}, {22.0f, D::Sleep}}, {O::Elder, O::Weaver}, 1.05f, 1.0f, K::GeneralStore},
        {"the baker", {{4.5f, D::Keep}, {12.0f, D::Bench}, {14.0f, D::Keep}, {17.0f, D::Chat}, {18.5f, D::Drink}, {20.5f, D::Sleep}}, {O::Cook}, 1.1f, 1.0f, K::StoneCottage},
        {"the trader", {{7.5f, D::Sweep}, {8.5f, D::Keep}, {18.0f, D::Drink}, {20.0f, D::Rest}, {22.0f, D::Sleep}}, {O::Fisher, O::Weaver}, 1.05f, 1.0f, K::TradingPost},
        {"the bookseller", {{8.0f, D::Sweep}, {9.0f, D::Keep}, {17.0f, D::Chat}, {18.5f, D::Rest}, {23.0f, D::Sleep}}, {O::Granny, O::Elder}, 0.9f, 1.0f, K::Bookshop},
        {"the smith", {{7.0f, D::Keep}, {12.0f, D::Bench}, {13.0f, D::Keep}, {17.5f, D::Drink}, {21.5f, D::Sleep}}, {O::Smith}, 1.15f, 1.0f, K::Smithy},
        {"the miller", {{6.0f, D::Keep}, {11.5f, D::Browse}, {13.0f, D::Keep}, {17.0f, D::Chat}, {18.5f, D::Drink}, {21.0f, D::Sleep}}, {O::Cook, O::Farmer}, 1.1f, 1.0f, K::Windmill},
        {"the weaver", {{7.5f, D::Sweep}, {8.5f, D::Keep}, {12.0f, D::Rest}, {13.5f, D::Keep}, {17.0f, D::Browse}, {18.5f, D::Rest}, {22.0f, D::Sleep}}, {O::Weaver}, 1.05f, 1.0f, K::WeaversHouse},
        {"who has the stall", {{8.0f, D::Keep}, {17.5f, D::Chat}, {19.0f, D::Drink}, {22.0f, D::Sleep}}, {O::Matron, O::Farmer}, 1.1f, 1.0f, K::MarketStall},
        {"the fishmonger", {{6.0f, D::Look}, {7.5f, D::Keep}, {16.5f, D::Tend}, {18.5f, D::Drink}, {21.5f, D::Sleep}}, {O::Fisher}, 1.15f, 1.0f, K::FishStall},
        {"who fishes", {{5.5f, D::Fish}, {11.0f, D::Tend}, {12.5f, D::Rest}, {14.0f, D::Fish}, {18.5f, D::Drink}, {21.8f, D::Sleep}}, {O::Fisher}, 1.1f, 1.3f},
        {"the gardener", {{7.0f, D::Garden}, {10.0f, D::Browse}, {11.2f, D::Garden}, {12.8f, D::Rest}, {14.2f, D::Garden}, {16.8f, D::Bench}, {19.0f, D::Rest}, {21.5f, D::Sleep}}, {O::Farmer, O::Weaver}, 1.05f, 1.2f},
        {"who keeps house", {{7.0f, D::Sweep}, {8.6f, D::Browse}, {10.0f, D::Chat}, {11.5f, D::Cook}, {13.0f, D::Tend}, {15.0f, D::Chat}, {17.0f, D::Cook}, {18.5f, D::Rest}, {22.0f, D::Sleep}}, {O::Matron, O::Weaver, O::Farmer}, 1.1f, 1.2f},
        {"the carpenter", {{7.4f, D::Tend}, {10.2f, D::Chat}, {11.2f, D::Tend}, {13.0f, D::Bench}, {14.0f, D::Tend}, {17.6f, D::Drink}, {22.4f, D::Sleep}}, {O::Farmer, O::Fisher}, 1.15f, 1.0f},
        {"who has seen it all", {{8.4f, D::Bench}, {11.4f, D::Chat}, {12.6f, D::Rest}, {14.6f, D::Look}, {16.0f, D::Bench}, {18.4f, D::Drink}, {20.8f, D::Sleep}}, {O::Elder, O::Granny}, 0.8f, 1.1f},
        {"aged nearly nine", {{8.0f, D::Play}, {12.2f, D::Rest}, {13.6f, D::Play}, {17.0f, D::Look}, {18.4f, D::Rest}, {20.0f, D::Sleep}}, {O::Boy, O::Girl}, 1.5f, 1.8f, K::Count, true},
        {"the night watch", {{13.0f, D::Bench}, {15.0f, D::Browse}, {17.0f, D::Drink}, {19.6f, D::Look}, {21.6f, D::Look}, {23.4f, D::Look}, {1.4f, D::Look}, {3.4f, D::Look}, {5.4f, D::Sleep}}, {O::Watch}, 0.95f, 0.8f, K::Count, false, true},
    };
    return list;
}

WalkMap::Site villageSite(const Island& island, const IslandLayout& layout) {
    WalkMap::Site site;
    site.min = island.square - 24.0f;
    site.max = island.square + 24.0f;
    auto cover = [&](glm::vec2 p, float margin) { site.min = glm::min(site.min, p - margin), site.max = glm::max(site.max, p + margin); };
    for (const PlacedProp& p : layout.props)
        if (houseType(p.kind)) cover({p.instance.positionScale.x, p.instance.positionScale.z}, 11.0f);
    for (const IslandLayout::Pier& p : layout.piers) cover({p.root.x, p.root.z}, 5.0f), cover(glm::vec2(p.root.x, p.root.z) + p.way * p.length, 5.0f);
    site.centre = {island.square.x + 5.0f * island.villageDir.x, 0.0f, island.square.y + 5.0f * island.villageDir.y};
    return site;
}

VillageLife settleVillage(const WorldGenerator& world, const Island& island, const IslandLayout& layout, std::span<const Solid> solids) {
    VillageLife life;
    WalkMap::Site site = villageSite(island, layout);
    std::vector<glm::vec3> paths, avoid;
    for (const PlacedProp& p : layout.props) {
        const glm::vec3 at{p.instance.positionScale};
        switch (p.kind) {
        case K::PavingStones: paths.emplace_back(at.x, at.z, 0.9f); break;
        case K::Campfire: avoid.emplace_back(at.x, at.z, 1.5f); break;
        case K::Torch: avoid.emplace_back(at.x, at.z, 0.45f); break;
        case K::Laundry: // hangs between two poles
        case K::FlowerBed: {
            const float yaw = 2.0f * std::atan2(p.instance.rotation.y, p.instance.rotation.w);
            for (const float x : {-0.8f, -0.3f, 0.3f, 0.8f}) avoid.emplace_back(at.x + std::cos(yaw) * x, at.z - std::sin(yaw) * x, 0.55f);
            break;
        }
        case K::Vegetables: avoid.emplace_back(at.x, at.z, 1.25f); break;
        default: break;
        }
    }
    for (uint32_t i = 0; i < island.streetCount; ++i)
        for (float t = 0.0f; t <= 1.0f; t += 1.0f / std::max(glm::length(island.streets[i].b - island.streets[i].a), 1.0f)) {
            const glm::vec2 p = glm::mix(island.streets[i].a, island.streets[i].b, t);
            paths.emplace_back(p.x, p.y, 0.45f * island.streets[i].width);
        }
    site.ground = [&](glm::vec2 p) { return world.height(island, p); };
    site.solids = solids;
    site.paths = paths;
    site.avoid = avoid;
    site.centre.y = site.ground({site.centre.x, site.centre.z});
    const WalkMap map(site);
    Settling s{island, layout, map, life, Rng(hashCombine(island.seed, 0x11feu))};
    s.ground = site.ground;
    s.findPlaces();
    s.settle();
    s.celebrate();
    return life;
}

VillagerPose VillageLife::pose(size_t who, double time, const DayClock& clock, std::optional<int32_t> festival) const {
    const Villager& v = people[who];
    const double hours = clock.hoursAt(time);
    const float hour = hourOf(hours);
    const double into = festival ? hours - 24.0 * *festival - static_cast<double>(kFestivalFrom) : -1.0;
    const std::vector<Villager::Stop>& day = into >= 0.0 && into < 24.0 && !v.festive.empty() ? v.festive : v.day;
    size_t now = 0;
    for (size_t i = 1; i < day.size(); ++i)
        if (since(day[i].from, hour) < since(day[now].from, hour)) now = i;
    const Villager::Stop& stop = day[now];
    const Spot &spot = spots[stop.spot], &last = spots[day[(now + day.size() - 1) % day.size()].spot];
    const auto perHour = static_cast<float>(clock.secondsPerHour());
    const float window = since(stop.from, day[(now + 1) % day.size()].from) * perHour, elapsed = since(stop.from, hour) * perHour;
    const float way = stop.along.back();
    VillagerPose out;
    out.doing = spot.doing;
    out.speed = std::max(v.pace, way / std::max(0.8f * window, 1.0f)); // when the days are short they hurry
    auto settling = [](const Spot& s) { return 0.7f + 1.1f * glm::length(s.at - s.foot); }; // seconds to sit down or lie down
    const float journey = std::max(way / out.speed, last.doing == D::Play ? 0.0f : settling(last));
    out.speed = way / journey;
    const DoingInfo& info = doingInfo(spot.doing);
    if (elapsed < journey) {
        out.walking = !clock.paused;
        out.position = pointAt(stop.way, stop.along, elapsed * out.speed);
        out.yaw = headingAt(stop.way, stop.along, elapsed * out.speed).value_or(spot.yaw);
        out.indoors = (last.house >= 0 && elapsed * out.speed < 3.0f) || (spot.house >= 0 && way - elapsed * out.speed < 3.0f);
        if (spot.doing == D::Browse || spot.doing == D::Fish || spot.doing == D::Garden || spot.doing == D::Sweep) {
            out.held = info.held; // they bring it along
            out.posture = Posture::Rod;
        }
        const float rise = 1.0f - glm::smoothstep(0.0f, settling(last), elapsed); // up from where they were
        if (last.doing == D::Play) return out;
        out.position = glm::mix(out.position, last.at, rise);
        out.yaw += wrap(last.yaw - out.yaw) * rise;
        return out;
    }
    const float there = elapsed - journey;
    out.indoors = spot.house >= 0;
    out.posture = info.posture;
    out.held = info.held;
    out.by = spot.by;
    out.speed = 0.0f;
    if (spot.doing == D::Play && !loop.empty()) { // runs and rests; back where they began when it is time to go
        constexpr float kRun = 13.0f, kPause = 4.0f, kFast = 2.5f;
        const float stay = std::max(window - journey, 1.0f), round = loopAlong.back();
        auto distance = [&](float t) { return kFast * (std::floor(t / (kRun + kPause)) * kRun + std::min(std::fmod(t, kRun + kPause), kRun)); };
        const float whole = std::max(std::round(distance(stay) / round), 1.0f) * round / std::max(distance(stay), 1.0f);
        const float t = clock.paused ? static_cast<float>(std::fmod(time + static_cast<double>(v.seed % 97u), 900.0)) : there;
        const float s = std::fmod(distance(t) * (clock.paused ? 1.0f : whole), round);
        out.walking = std::fmod(t, kRun + kPause) < kRun;
        out.speed = out.walking ? kFast : 0.0f;
        out.posture = out.walking ? Posture::Stand : Posture::Wave;
        out.position = pointAt(loop, loopAlong, s);
        out.yaw = headingAt(loop, loopAlong, s).value_or(0.0f);
        return out;
    }
    const float down = clock.paused ? 1.0f : glm::smoothstep(0.0f, settling(spot), there);
    const float arrived = headingAt(stop.way, stop.along, way).value_or(spot.yaw);
    out.position = glm::mix(spot.foot, spot.at, down);
    out.yaw = arrived + wrap(spot.yaw - arrived) * down;
    out.lying = spot.doing == D::Sleep && down > 0.6f;
    if (v.job().lantern && spot.doing == D::Look) // looks about
        out.yaw += 0.7f * std::sin(static_cast<float>(std::fmod(time, 3600.0)) * 0.35f + v.tint * 6.0f) * down;
    return out;
}

std::optional<VillageLife::Hen> VillageLife::hen(size_t yard, int which, double time, const DayClock& clock) const {
    const float hour = hourOf(clock.hoursAt(time));
    if (hour < 6.2f || hour > 19.6f) return std::nullopt;
    const uint32_t seed = hashCombine(static_cast<uint32_t>(yard * 16 + static_cast<size_t>(which)), static_cast<uint32_t>(std::abs(hens[yard].x) * 8.0f));
    auto place = [&](uint32_t n) { // where it goes next
        Rng r(hashCombine(seed, n));
        const float a = r.range(0.0f, kTau), d = 1.35f * std::sqrt(r.uniform());
        return glm::vec2(std::cos(a), std::sin(a)) * d;
    };
    const float leg = 4.2f + 0.7f * static_cast<float>(which), t = static_cast<float>(std::fmod(time, 3600.0)) + 1.9f * static_cast<float>(which);
    const auto n = static_cast<uint32_t>(t / leg);
    const float x = std::fmod(t, leg);
    const glm::vec2 a = place(n), b = place(n + 1), step = b - a;
    const float walk = std::min(glm::length(step) / 0.7f, 0.7f * leg), way = glm::clamp(x / std::max(walk, 0.01f), 0.0f, 1.0f);
    const glm::vec2 p = a + step * way;
    const bool pecks = way >= 1.0f && std::fmod(x - walk, 1.6f) < 0.9f;
    return Hen{hens[yard] + glm::vec3(p.x, 0.0f, p.y), std::atan2(step.x, step.y), pecks ? 0.5f + 0.5f * std::sin((x - walk) * 13.0f) : 0.0f, way < 1.0f ? 0.6f : 0.0f};
}

} // namespace ocean
