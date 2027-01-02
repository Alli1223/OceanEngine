#include "engine/items/Pet.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/items/ItemView.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/characters/Outfits.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/items/Fittings.hpp"
#include "engine/items/Lantern.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Uses.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/ProceduralMeshes.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
Outfit outfitOf(TownRole role) {
    switch (role) {
    case TownRole::FurnitureSeller: return Outfit::Joiner;
    case TownRole::Merchant: return Outfit::Merchant;
    case TownRole::Barber: return Outfit::Barber;
    case TownRole::Weaponsmith: return Outfit::Smith;
    case TownRole::HarbourMaster: return Outfit::Harbour;
    case TownRole::TreasureTrader: break;
    }
    return Outfit::Trader;
}
// 0 = raised, 1 = in the ground: a slow lift and a quick thrust
float thrust(float phase) { return phase < 0.45f ? glm::smoothstep(0.15f, 0.42f, phase) : 1.0f - glm::smoothstep(0.58f, 1.0f, phase); }
} // namespace

void ItemView::add(PropKind kind, glm::vec3 position, const glm::quat& q, glm::vec4 params, float scale) {
    m_instances[static_cast<size_t>(kind)].push_back({glm::vec4(position, scale), {q.x, q.y, q.z, q.w}, params});
}

void ItemView::clear() {
    for (auto& list : m_instances) list.clear();
    m_casters.fill(~size_t{0});
    m_lights.clear();
    m_animals.clear();
    m_swinging.clear();
    m_people.end();
    m_people.begin();
    m_ownArms.rest();
}

// struggle: 0 = lies still
void ItemView::addFish(const ItemType& type, uint16_t worth, glm::vec3 p, const glm::quat& q, float struggle, double time) {
    const Doneness done = fishDone(worth);
    const float length = fishLength(type.fishKind(), fishWeight(worth));
    const auto seed = static_cast<double>(worth % 13u);
    const float fit = done == Doneness::Raw && std::fmod(time + seed, 3.1) < 1.3 ? struggle : 0.12f * struggle; // it has its moments
    add(fishMesh(type.fishKind(), done), p, q, {0.5f, 1.7f * fit, 1.0f, static_cast<float>(std::fmod((time + seed) * 23.0, glm::two_pi<double>()))}, length);
}

void ItemView::shine(const ItemType& type, glm::vec3 p, const glm::quat& q, bool indoors, float seed) {
    if (!type.furniture()) return;
    const Furniture kind = kPieces[static_cast<size_t>(type.piece)].kind;
    if (const auto l = furnitureLight(kind))
        m_lights.push_back({.position = p + q * (l->at - glm::vec3(0.0f, furnitureLift(kind), 0.0f)), .radius = l->radius, .color = l->color, .intensity = l->intensity, .flicker = l->flicker, .seed = seed, .dayFactor = indoors ? l->dayFactor : 0.4f, .indoor = indoors ? 1.0f : 0.0f});
}

void ItemView::furnish(std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye, const std::optional<Preview>& held, const std::array<uint8_t, kRodCount>& rack, const Stores& stores) {
    struct Placed {
        PropKind kind;
        glm::vec3 position;
        glm::quat rotation;
        bool open;
        float scale = 1.0f;
    };
    std::vector<Placed> all;
    std::vector<RodKind> rods; // still to be stood in a rack
    auto put = [&](const ItemType& type, const BoatState& boat, glm::vec3 at, float yaw, float seed, uint16_t worth) {
        const auto inRoom = [&](const Room& r) { return at.z > r.zMin && at.z < r.zMax && at.y > r.yMin - 0.1f && at.y < r.yMax; };
        const bool open = std::ranges::none_of(boat.spec().rooms, inRoom);
        glm::vec3 p = boat.toWorld(at);
        glm::quat q = boat.rotation * turn(yaw, kY);
        if (type.furniture() && kPieces[static_cast<size_t>(type.piece)].kind == Furniture::Hammock)
            for (const Swinging& s : m_swinging)
                if (s.boat == boat.id && glm::length(s.pivot - glm::vec3(0.0f, 2.2f, 0.0f) - at) < 0.2f) {
                    const glm::quat roll = turn(yaw, kY) * turn(s.angle, {0, 0, 1}) * turn(-yaw, kY);
                    p = boat.toWorld(s.pivot + roll * (at - s.pivot)), q = boat.rotation * roll * turn(yaw, kY);
                }
        if (type.isFish()) { // laid on its side
            const float length = fishLength(type.fishKind(), fishWeight(worth));
            all.push_back({fishMesh(type.fishKind(), fishDone(worth)), p + q * glm::vec3(0.0f, 0.07f * length, 0.0f), q * turn(fishLies(type.fishKind()), {0, 0, 1}), open, length});
            return;
        }
        const Furniture piece = type.furniture() ? kPieces[static_cast<size_t>(type.piece)].kind : Furniture::Rug;
        if (piece == Furniture::RodRack)
            for (int i = 0; i < kRackSlots && !rods.empty(); ++i, rods.pop_back()) // the butt on the shelf, leaning back a little
                all.push_back({rodMesh(rods.back()), p + q * (rackSlot(i) + glm::vec3(0.0f, 0.32f, -0.02f)), q * turn(-1.52f, kX), open});
        for (const Provision what : {Provision::Food, Provision::Wood}) {
            const auto places = shelved(piece, what);
            const size_t full = places.empty() ? 0 : seenOf(places.size(), stores.share(what, boats.front().spec()));
            for (const Shelved& s : places.first(full)) all.push_back({s.mesh, p + q * s.at, q * turn(s.yaw, kY), open, s.scale});
        }
        const bool cute = boat.spec().id.ends_with("80s");
        all.push_back({type.look(cute ? ShipStyle::Cute80s : ShipStyle::Wooden), p, q, open});
        shine(type, p, q, !open, seed);
    };
    for (const FittedBoat& ship : ships) {
        const BoatState* boat = findBoat(boats, ship.boat);
        if (!boat || glm::length(boat->position - eye.position) > boatModel(boat->type).halfLength + 74.0f) continue;
        rods.clear();
        for (size_t i = kRodCount; i-- > 0;) rods.insert(rods.end(), rack[i], static_cast<RodKind>(i));
        const bool great = boatModel(boat->type).halfLength > 30.0f; // with furniture by the hundred on several decks
        const glm::vec3 local = boat->toLocal(eye.position);
        for (const Fitting& f : ship.fittings) {
            if (great) { // what is on another deck, or seen through a porthole, is only seen from near by
                const bool below = std::ranges::any_of(boat->spec().rooms, [&](const Room& r) { return f.position.y > r.yMin - 0.1f && f.position.y < r.yMax; });
                const float up = local.y - f.position.y, reach = !below ? 90.0f : up > -0.2f && up < 2.4f && !overTheSide(boat->spec(), local, 0.0f) ? 45.0f : 14.0f;
                if (glm::length(glm::vec2(local.x - f.position.x, local.z - f.position.z)) > reach) continue;
            }
            put(f.spec(), *boat, f.position, f.yaw, static_cast<float>(f.id), f.worth);
        }
    }
    rods.clear();
    if (held)
        if (const BoatState* boat = findBoat(boats, held->boat)) put(*held->type, *boat, held->where.position, held->where.yaw, 0.5f, held->worth);
    // Out in the open first: only that needs to be drawn into the shadow maps.
    std::ranges::stable_partition(all, &Placed::open);
    for (const Placed& p : all) {
        const auto k = static_cast<size_t>(p.kind);
        if (!p.open && m_casters[k] == ~size_t{0}) m_casters[k] = m_instances[k].size();
        add(p.kind, p.position, p.rotation, {0.5f, 0.0f, 1.0f, 0.0f}, p.scale);
    }
}

void ItemView::chart(const SeaChart& chart, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const WorldGenerator& world, const Eye& eye) {
    constexpr size_t kRound = 9;
    for (const PropKind k : {PropKind::ChartInk, PropKind::ChartLand, PropKind::ChartPaper, PropKind::ChartHouse, PropKind::ChartShip, PropKind::ChartPin, PropKind::ChartDot}) m_casters[static_cast<size_t>(k)] = 0;
    if (m_coastsOf != &world) m_coasts.clear(), m_coastsOf = &world;
    for (const FittedBoat& ship : ships) {
        const BoatState* boat = findBoat(boats, ship.boat);
        if (!boat || glm::length(boat->position - eye.position) > boatModel(boat->type).halfLength + 25.0f) continue;
        for (const Fitting& f : ship.fittings) {
            const auto sheet = f.spec().furniture() ? chartSheet(kPieces[static_cast<size_t>(f.spec().piece)].kind) : std::nullopt;
            if (!sheet) continue;
            const glm::quat q = boat->rotation * turn(f.yaw, kY) * turn(sheet->tilt, kX);
            const glm::vec3 middle = boat->toWorld(f.position) + boat->rotation * turn(f.yaw, kY) * sheet->middle;
            if (glm::length(middle - eye.position) > 13.0f) continue;
            const glm::vec2 here{boat->position.x, boat->position.z};
            const float scale = sheet->half.x / sheet->reach;
            auto lay = [&](PropKind kind, glm::vec2 at, float lift, float angle = 0.0f, float size = 1.0f, float room = 0.0f) { // at: on the paper, from its middle
                if (std::abs(at.x) + room > sheet->half.x || std::abs(at.y) + room > sheet->half.y) return;
                add(kind, middle + q * glm::vec3(at.x, lift, at.y), q * turn(angle, kY), {0.5f, 0.0f, 1.0f, 0.0f}, size);
            };
            for (const ChartedIsland& c : chart.islands) {
                const auto island = world.islandInCell(c.cellX, c.cellZ);
                if (!island) continue;
                const glm::vec2 at = (island->center - here) * scale;
                if (std::abs(at.x) > sheet->half.x + 0.15f || std::abs(at.y) > sheet->half.y + 0.15f) continue;
                if (c.known == Known::Heard) { // a ring: somewhere about here
                    const float r = std::max(island->radius * scale, 0.012f);
                    lay(PropKind::ChartInk, at, 0.0005f, 0.0f, r, r);
                    lay(PropKind::ChartPaper, at, 0.0012f, 0.0f, r - 0.0022f, r);
                    continue;
                }
                auto& coast = m_coasts[island->id()];
                if (coast.empty()) coast = coastline(world, *island, kRound);
                for (size_t k = 0; k <= kRound; ++k) { // overlapping rounds, one to each stretch of coast
                    const float a = glm::two_pi<float>() * static_cast<float>(k) / kRound, out = k < kRound ? coast[k] * scale : 0.0f;
                    const float r = k < kRound ? 0.42f * out : 0.60f * *std::ranges::min_element(coast) * scale;
                    const glm::vec2 p = at + (out - r) * (k < kRound ? 1.0f : 0.0f) * glm::vec2(std::cos(a), std::sin(a));
                    lay(PropKind::ChartInk, p, 0.0018f, 0.0f, r + 0.0018f, r);
                    lay(PropKind::ChartLand, p, 0.0026f, 0.0f, r, r);
                }
                if (island->village && c.known == Known::Visited) lay(PropKind::ChartHouse, (island->square - here) * scale, 0.0026f, 0.0f, 1.0f, 0.012f);
            }
            glm::vec2 from{0.0f};
            for (const CourseMark& mark : chart.course) {
                const glm::vec2 to = (mark.at - here) * scale, way = to - from;
                const float length = glm::length(way);
                for (float d = 0.022f; d < std::min(length, 6.0f) - 0.008f; d += 0.014f) lay(PropKind::ChartDot, from + way * (d / length), 0.0034f, 0.0f, 1.0f, 0.004f);
                lay(PropKind::ChartPin, to, 0.0026f, 0.0f, 1.0f, 0.005f);
                from = to;
            }
            lay(PropKind::ChartShip, {}, 0.0028f, boat->heading());
        }
    }
}

// How a tool lies on the ground, or hangs in a shop window: meshes are made to fit a hand
const ItemView::Lie& ItemView::lie(const ItemType& type) {
    const auto [it, fresh] = m_lies.try_emplace(type.mesh);
    Lie& l = it->second;
    if (!fresh) return l;
    glm::vec3 lo{1e9f}, hi{-1e9f};
    for (const auto& v : buildPropMesh(type.mesh, 0).vertices) lo = glm::min(lo, v.position), hi = glm::max(hi, v.position);
    l.size = hi - lo;
    l.middle = 0.5f * (lo + hi);
    const bool stands = type.gear == Tool::Lantern || type.gear == Tool::Bucket || type.gear == Tool::WateringCan || type.gear == Tool::Instrument;
    if (!stands && l.size.y > l.size.z && l.size.y > l.size.x) l.rotation = turn(glm::half_pi<float>(), kX);
    l.half = std::abs((l.rotation * l.size).y) * 0.5f;
    return l;
}

void ItemView::lantern(const Person& person, const Actor& body, glm::vec3 at, const Eye& eye, double time) {
    const PlayerState& p = person.state;
    const LanternType& type = lanterns()[p.held];
    const bool own = person.throughTheirEyes, up = p.acting, swims = p.mode == PlayerMode::Swim;
    const auto clock = static_cast<float>(std::fmod(time, 600.0));
    const float pace = std::min(glm::length(glm::vec2(p.velocity.x, p.velocity.z)) / 4.0f, 1.0f), sway = (0.03f + 0.10f * pace) * std::sin((2.2f + 4.5f * pace) * clock);
    const glm::vec3 forward = own ? eye.forward : body.rotation() * glm::vec3(0, 0, 1);
    const glm::quat upright = turn(std::atan2(forward.x, forward.z), kY);
    const glm::vec3 ring = own ? at + glm::quat_cast(glm::mat3(-glm::normalize(glm::cross(eye.forward, eye.up)), glm::cross(glm::normalize(glm::cross(eye.forward, eye.up)), eye.forward), eye.forward)) * glm::vec3(-0.27f, up ? 0.10f : -0.10f, type.hangs > 0.4f ? 0.72f : 0.62f)
                               : body.grip(BodySide::Right).position;
    const glm::quat q = upright * turn(sway, {0, 0, 1}) * turn(0.5f * sway, kX);
    const float size = own ? 0.8f : body.scale();
    m_casters[static_cast<size_t>(type.mesh)] = 0; // its own flame is inside it
    add(type.mesh, ring, q, {0.5f, 0.0f, 1.0f, 0.0f}, size);
    const float more = up && !swims ? 1.25f : 1.0f; // held high, it reaches further
    const glm::vec3 flame = ring + q * glm::vec3(0.0f, -0.6f * type.hangs * size, 0.0f);
    PointLight light{.position = flame + 0.25f * forward, .radius = more * type.radius, .color = type.color, .intensity = type.intensity, .flicker = type.flicker, .seed = static_cast<float>(person.id)};
    if (type.throws > 0.0f) {
        light.radius = 5.0f, light.intensity = 0.35f * type.intensity;
        const glm::vec3 look = own ? eye.forward : body.rotation() * glm::vec3(0.0f, std::sin(p.pitch), std::cos(p.pitch));
        PointLight beam = light;
        beam.position = flame + more * type.throws * look, beam.radius = type.radius, beam.intensity = type.intensity;
        beam.position.y = std::max(beam.position.y, flame.y - 0.7f); // not into the ground
        m_lights.push_back(beam);
    }
    m_lights.push_back(light);
}

void ItemView::show(uint8_t type, const Eye& eye, double time) {
    const ItemType& t = itemTypes()[type];
    const glm::vec3 size = t.extent();
    if (t.packed()) return showGear(t, eye, time);
    const float reach = std::max({std::hypot(size.x, size.z), 0.5f * size.y, 0.12f});
    const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
    const float scale = 0.42f / reach; // everything fills the same space, close enough that nothing gets in the way
    const glm::vec3 middle = eye.position + 1.35f * eye.forward + 0.50f * right;
    const float lift = t.mount() == Mount::Floor ? -0.5f : t.mount() == Mount::Ceiling ? 0.5f : 0.0f;
    const float angle = (t.mount() == Mount::Wall ? 0.5f : 0.95f) * static_cast<float>(std::sin(time * 0.8)); // there is nothing to see at the back
    const glm::quat q = glm::quat_cast(glm::mat3(-right, up, eye.forward)) * turn(-0.22f, kX) * turn(glm::pi<float>() + angle, kY);
    const PropKind kind = t.look(ShipStyle::Wooden);
    m_casters[static_cast<size_t>(kind)] = 0;
    add(kind, middle + up * (lift * size.y * scale), q, {0.5f, 0.0f, 1.0f, 0.0f}, scale);
    m_lights.push_back({.position = eye.position + 0.3f * up + 0.1f * right, .radius = 3.2f, .color = {1.0f, 0.86f, 0.70f}, .intensity = 0.22f, .seed = 1.0f, .dayFactor = 6.0f, .indoor = 1.0f});
}

void ItemView::showGear(const ItemType& type, const Eye& eye, double time) { // turning, upright as they are made
    const Lie& l = lie(type);
    const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
    const float scale = 0.52f / std::max({l.size.x, l.size.y, l.size.z, 0.05f});
    const glm::quat tilt = l.size.z > l.size.y ? turn(-0.9f, kX) : turn(0.35f, {0, 0, 1}); // long things lean
    const glm::quat q = glm::quat_cast(glm::mat3(-right, up, eye.forward)) * turn(-0.15f, kX) * turn(glm::pi<float>() + 0.8f * static_cast<float>(std::sin(time * 0.8)), kY) * (type.gear == Tool::Lantern ? glm::quat(1, 0, 0, 0) : tilt);
    m_casters[static_cast<size_t>(type.mesh)] = 0;
    add(type.mesh, eye.position + 1.35f * eye.forward + 0.50f * right - q * (scale * l.middle), q, {0.5f, 0.0f, 1.0f, 0.0f}, scale);
    m_lights.push_back({.position = eye.position + 0.3f * up + 0.1f * right, .radius = 3.2f, .color = {1.0f, 0.86f, 0.70f}, .intensity = 0.22f, .seed = 1.0f, .dayFactor = 6.0f, .indoor = 1.0f});
}

void ItemView::display(PropKind kind, float reach, const Eye& eye, double time, float roll) {
    const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
    const glm::quat q = glm::quat_cast(glm::mat3(-right, up, eye.forward)) * turn(-0.15f, kX) * turn(glm::half_pi<float>() + 0.7f * static_cast<float>(std::sin(time * 0.7)), kY) * turn(roll, kX);
    m_casters[static_cast<size_t>(kind)] = 0;
    add(kind, eye.position + 1.35f * eye.forward + 0.50f * right, q, {0.5f, 0.35f, 1.0f, static_cast<float>(std::fmod(time * 5.0, glm::two_pi<double>()))}, 0.42f / reach);
    m_lights.push_back({.position = eye.position + 0.3f * up + 0.1f * right, .radius = 3.2f, .color = {1.0f, 0.90f, 0.78f}, .intensity = 0.22f, .seed = 1.0f, .dayFactor = 6.0f, .indoor = 1.0f});
}

void ItemView::update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    clear();
    m_fishing.begin();
    const FishingView::Add draw = [&](PropKind kind, glm::vec3 at, const glm::quat& q, glm::vec4 params, float scale) { add(kind, at, q, params, scale); };
    const auto lean = [&](glm::vec2 p) { return glm::rotation(kY, sim.world->normal(p)); };
    love(adventure, time);
    for (const ItemState& item : adventure.items) {
        if (item.holder && std::ranges::any_of(people, [&](const Person& p) { return p.id == item.holder; })) continue; // drawn with them
        const BoatState* boat = item.boat ? findBoat(boats, item.boat) : nullptr;
        const glm::vec3 p = worldPosition(item, boats);
        const glm::vec2 xz{p.x, p.z};
        const glm::quat base = boat ? boat->rotation : std::abs(p.y - sim.world->height(xz)) < 0.05f ? lean(xz) : glm::quat(1, 0, 0, 0);
        if (item.spec().isFish()) {
            const float length = fishLength(item.spec().fishKind(), fishWeight(item.worth));
            addFish(item.spec(), item.worth, p + glm::vec3(0.0f, 0.07f * length, 0.0f), base * turn(item.yaw, kY) * turn(fishLies(item.spec().fishKind()), {0, 0, 1}), 1.0f, time);
            continue;
        }
        if (item.spec().pet) {
            pet(item, {p, boat ? base : glm::quat(1, 0, 0, 0)}, adventure.hunts, eye.position, time, dt);
            continue;
        }
        if (item.spec().wagon) {
            wagon(item, {p, base * turn(item.yaw, kY)});
            continue;
        }
        if (item.spec().packed()) {
            const Lie& l = lie(item.spec());
            const glm::quat q = base * turn(item.yaw, kY) * l.rotation;
            add(item.spec().mesh, p + base * glm::vec3(0.0f, l.half + 0.01f, 0.0f) - q * l.middle, q);
            if (const LanternType* lamp = item.spec().lantern) m_lights.push_back({.position = p + base * glm::vec3(0.0f, 0.5f * lamp->hangs + 0.12f, 0.0f), .radius = 0.9f * lamp->radius, .color = lamp->color, .intensity = lamp->intensity, .flicker = lamp->flicker, .seed = static_cast<float>(item.id)});
            continue;
        }
        add(item.spec().look(ShipStyle::Wooden), p + glm::vec3(0.0f, item.spec().mount() == Mount::Wall ? 0.5f * item.spec().extent().y : item.spec().mount() == Mount::Ceiling ? item.spec().extent().y : 0.0f, 0.0f), base * turn(item.yaw, kY));
        shine(item.spec(), p, base, false, static_cast<float>(item.id));
    }
    for (const Hole& h : adventure.holes) add(PropKind::DugHole, h.position, lean({h.position.x, h.position.z}), {0.5f, 0.0f, 1.0f, 0.0f}, 0.4f + 0.6f * std::min(static_cast<float>(h.depth) / kDigStrokes, 1.0f));
    m_ease = 1.0f - std::exp(-13.0f * dt);
    m_helmets = adventure.yard.has(Refit::Helmets);
    m_arrows = adventure.arsenal.left(Ammo::Arrow) > 0;
    for (const Person& person : people) {
        const auto held = std::ranges::find(adventure.items, person.id, &ItemState::holder);
        inHands(person, held != adventure.items.end() ? &*held : nullptr, boats, sim, eye, time, dt);
    }
    for (const Person& person : people) {
        const PlayerState& p = person.state;
        if (!p.rod) continue;
        const auto kind = static_cast<RodKind>(p.rod - 1);
        const auto* body = m_people.find(PeopleView::kPlayers + person.id);
        const bool own = person.throughTheirEyes, inHand = p.tool == Tool::Rod && !p.carrying && !p.use && p.station < 0 && p.mode == PlayerMode::Walk;
        if (inHand && body) {
            const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
            const auto line = std::ranges::find(adventure.lines, person.id, &FishingLine::player);
            const glm::quat facing = own ? glm::quat_cast(glm::mat3(-right, up, eye.forward)) * turn(0.10f, kY) : body->actor.rotation();
            m_fishing.rod({person.id, kind, static_cast<BobberKind>(p.bobber), own ? eye.position + facing * glm::vec3(-0.27f, -0.43f, 0.62f) : body->actor.grip(BodySide::Right).position, facing, own ? 1.0f : body->actor.scale(), p.charge, p.acting,
                           line != adventure.lines.end() ? &*line : nullptr}, sim, eye.position, dt, draw);
        } else if (body && !own && !p.use && p.mode != PlayerMode::Swim) // slung on the back
            add(rodMesh(kind), body->actor.world({-0.10f, 0.95f, -0.17f}), body->actor.rotation() * turn(-0.22f, {0, 0, 1}) * turn(-1.62f, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.9f * body->actor.scale());
    }
    m_fishing.water(adventure.lines, adventure.strays, sim, eye.position, time, dt, draw);
    m_fishing.end();
    for (const FishingView::Glow& g : m_fishing.glows()) m_lights.push_back({.position = g.at, .radius = 4.0f, .color = {1.0f, 0.66f, 0.30f}, .intensity = 0.9f, .flicker = 0.1f, .seed = 3.0f, .dayFactor = 0.0f, .indoor = 0.0f});
    std::erase_if(m_splashes, [&](const Splash& s) { return time < s.when || time > s.when + 0.9; });
    for (const Splash& s : m_splashes)
        for (int i = 0; i < 26; ++i) {
            const auto r = [&](float k) { return glm::fract(std::sin(static_cast<float>(i + 1) * k) * 4375.85f); };
            const auto age = static_cast<float>(time - s.when) - 0.12f * r(3.3f);
            if (age < 0.0f) continue;
            const glm::vec3 v0 = s.velocity * (0.7f + 0.6f * r(12.9f)) + 1.3f * glm::vec3(r(78.2f) - 0.5f, r(37.7f) - 0.4f, r(93.1f) - 0.5f), v = v0 - glm::vec3(0.0f, 9.0f * age, 0.0f);
            add(PropKind::WaterDrop, s.from + v0 * age - glm::vec3(0.0f, 4.5f * age * age, 0.0f), glm::rotation(glm::vec3(0, 0, 1), glm::normalize(v)), {0.4f, 0.0f, 1.0f, 0.0f}, 0.04f + 0.06f * r(51.3f));
        }

    const auto island = sim.world->nearestIsland({eye.position.x, eye.position.z}, 250.0f);
    const auto village = island && (island->village || homesteadAt(sim.homesteads, island->cellX, island->cellZ)) ? sim.colliders->layoutIfReady(*island) : nullptr;
    if (!village) return;
    for (const Townsperson& t : village->people) {
        if (glm::length(t.position - eye.position) > 220.0f) continue;
        Act act;
        act.position = t.position, act.heading = t.yaw, act.seed = t.seed;
        float nearest = 6.0f;
        for (const Person& person : people) { // they look at whoever comes up to them
            const glm::vec3 d = worldPose(person.state, boats).position - t.position;
            if (glm::length(d) < nearest) nearest = glm::length(d), act.heading = std::atan2(d.x, d.z), act.lookAt = t.position + d + glm::vec3(0.0f, 1.45f, 0.0f);
        }
        act.hands = t.role == TownRole::Barber ? Motion::Barber : nearest < 3.0f ? Motion::Talk : Motion::None;
        act.talking = nearest < 3.0f && std::fmod(time + t.seed % 13u, 9.0) < 2.5; // a word or two
        if (t.role == TownRole::Barber && nearest < 6.0f) act.hands = Motion::None;
        m_people.play(PeopleView::kTown + t.seed % 0x0fff'ffffu, dress(outfitOf(t.role), t.seed), act, dt);
    }
}

void ItemView::wagon(const ItemState& item, const Held& at) {
    const WagonType& type = *item.spec().wagon;
    const auto [it, fresh] = m_wagons.try_emplace(item.id);
    Rolling& r = it->second;
    const glm::vec3 local = item.boat ? item.position : at.position; // a deck that moves turns no wheels
    const glm::vec3 way = local - r.last;
    if (!fresh && glm::length(way) < 2.0f) r.angle = std::remainder(r.angle + glm::dot(way, item.boat ? glm::vec3(std::sin(item.yaw), 0.0f, std::cos(item.yaw)) : at.rotation * glm::vec3(0, 0, 1)) / type.wheel, glm::two_pi<float>());
    r.last = local;
    const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
    add(item.spec().mesh, at.position, at.rotation, plain);
    const auto wheel = static_cast<PropKind>(static_cast<size_t>(item.spec().mesh) + 1);
    for (int axle = 0; axle < (type.four ? 2 : 1); ++axle)
        for (const float s : {-1.0f, 1.0f}) add(wheel, at.position + at.rotation * (type.axle(axle == 1) * glm::vec3(s, 1.0f, 1.0f)), at.rotation * turn(r.angle, kX), plain);
    for (const glm::vec3& lamp : type.lamps) m_lights.push_back({.position = at.position + at.rotation * lamp, .radius = 9.0f, .color = {1.0f, 0.62f, 0.30f}, .intensity = type.lamps.size() > 2 ? 0.55f : 0.9f, .flicker = 0.12f, .seed = static_cast<float>(item.id) + lamp.x + lamp.z});
    // Logs along it at the bottom, three side by side, everything else on top of them in twos
    const float kSize = type.pack;
    const auto fit = [](float room, float each) { return std::max(static_cast<int>(room / each), 1); };
    const int across = fit(2.0f * type.half.x, 0.505f * kSize), rows = fit(2.0f * type.half.y, 2.0f * kSize);
    std::vector<const Loaded*> logs, rest;
    for (const Loaded& l : item.load) (l.spec().mesh == PropKind::TimberBundle ? logs : rest).push_back(&l);
    float y = type.floor;
    const auto lay = [&](const std::vector<const Loaded*>& things, int across, int along, glm::vec2 apart, float turned) {
        const auto layer = static_cast<size_t>(across * along);
        for (size_t from = 0; from < things.size(); from += layer) {
            float high = 0.0f;
            const size_t here = std::min(layer, things.size() - from);
            for (size_t i = 0; i < here; ++i) {
                const ItemType& type = things[from + i]->spec();
                const glm::vec2 cell{static_cast<float>(static_cast<int>(i) % across) - 0.5f * static_cast<float>(across - 1), static_cast<float>(static_cast<int>(i) / across) - 0.5f * static_cast<float>(along - 1)};
                add(type.mesh, at.position + at.rotation * glm::vec3(cell.x * apart.x, y, cell.y * apart.y), at.rotation * turn(turned + 0.06f * std::sin(static_cast<float>(from + i) * 2.4f), kY), plain, kSize);
                high = std::max(high, kSize * type.height);
            }
            y += high;
        }
    };
    lay(logs, across, rows, {0.508f * kSize, 2.05f * kSize}, glm::half_pi<float>());
    lay(rest, fit(2.0f * type.half.x, 0.75f * kSize), fit(2.0f * type.half.y, 0.66f * kSize), {0.758f * kSize, 0.661f * kSize}, 0.0f);
}

void ItemView::inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    const PlayerState& p = person.state;
    float& phase = m_dig[person.id];
    const BoatState* ship = p.boat ? findBoat(boats, p.boat) : nullptr;
    const bool nailing = p.acting && p.tool == Tool::Hammer && ship && leakInReach(p, *ship) >= 0;
    const bool chopping = p.acting && chops(p.tool) && !p.carrying;
    phase = chopping ? std::fmod(phase + dt / kChopSeconds, 1.0f) : p.acting && p.tool == Tool::Shovel ? std::fmod(phase + dt / kDigSeconds, 1.0f) : nailing ? std::fmod(phase + dt / kNailSeconds, 1.0f) : 0.0f;
    const bool pouring = p.acting && p.tool == Tool::WateringCan && !p.carrying && !p.boat;
    const float push = p.acting ? thrust(phase) : 0.0f;

    // Where the hands are: in front of the camera, or of the body
    glm::quat q;
    glm::vec3 at;
    if (person.throughTheirEyes) {
        const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
        q = glm::quat_cast(glm::mat3(-right, up, eye.forward));
        at = eye.position;
    } else {
        const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
        q = (boat ? boat->rotation : glm::quat(1, 0, 0, 0)) * turn(p.yaw, kY);
        at = worldPose(p, boats).position;
    }
    const bool own = person.throughTheirEyes;
    float& swing = m_swing.try_emplace(person.id, 1.0f).first->second;
    swing += dt;
    if (bool& full = m_buckets[person.id]; full != p.bucketFull) {
        full = p.bucketFull;
        swing = 0.0f;
        if (!full && p.tool == Tool::Bucket) {
            const glm::vec3 out = q * glm::vec3(0, 0, 1);
            m_splashes.push_back({at + q * glm::vec3(0.0f, own ? -0.4f : 1.1f, 0.7f), 3.4f * glm::normalize(glm::vec3(out.x, 0.0f, out.z) + glm::vec3(0.0f, 0.45f, 0.0f)), time});
        }
    }
    const bool digs = p.acting && p.tool == Tool::Shovel;
    auto& [netDown, netTime] = m_nets.try_emplace(person.id, false, 9.0f).first->second;
    netTime += dt;
    if (const bool down = p.acting && p.tool == Tool::Net; std::exchange(netDown, down) != down && down && netTime >= kNetSeconds) netTime = 0.0f;
    const Actor& body = m_people.sailor(person.id, p, person.look, {.busy = digs || nailing || chopping || pouring, .stroke = phase, .swing = swing, .held = person.performs != Motion::None ? nullptr : held, .placing = person.placing, .talking = person.talking, .time = time, .sinceCast = m_fishing.sinceCast(person.id), .eating = person.eating, .net = netTime, .pose = person.pose, .performs = person.performs, .since = person.since, .still = person.still}, boats, sim, own, dt).actor;
    if (p.under && !own && m_helmets) {
        const Bone& head = body.bones()[Joint::Head];
        add(PropKind::DivingHelmet, body.world(head.position + head.rotation * glm::vec3(0.0f, 0.15f, 0.0f)), body.rotation() * head.rotation, {0.5f, 0.0f, 1.0f, 0.0f}, 1.36f * body.scale()); // over their hair
    }
    constexpr BodySide kRight = BodySide::Right;
    const float size = body.scale();
    if (person.performs != Motion::None) {
        if (person.instrument >= 0) play(person, body);
        return;
    }
    if (p.use && held && held->spec().isFish()) { // on the fire
        const FurnitureUse& u = uses()[p.use - 1u];
        const bool stove = u.hands == Motion::Cook;
        const uint16_t worth = p.charge > 1.65f ? packFish(fishWeight(held->worth), Doneness::Burnt) : p.charge > 0.92f ? packFish(fishWeight(held->worth), Doneness::Cooked) : held->worth;
        const glm::quat there = (ship ? ship->rotation : glm::quat(1, 0, 0, 0)) * turn(p.useYaw, kY);
        const glm::vec3 pan = worldPose(p, boats).position + there * (stove ? glm::vec3(0.0f, 0.94f, 0.49f) : glm::vec3(0.0f, 0.62f, 0.62f)); // on a stove before the pots
        addFish(held->spec(), worth, pan + glm::vec3(0.0f, 0.004f * static_cast<float>(std::sin(time * 31.0)), 0.0f), there * turn(glm::half_pi<float>(), kY) * turn(fishLies(held->spec().fishKind()), {0, 0, 1}), 0.0f, time);
        return;
    }
    if (p.use) return atUse(p, body, boats, own, time);
    const bool free = p.station < 0 && p.mode == PlayerMode::Walk;
    if (held && held->spec().furniture()) {
        const ItemType& type = held->spec();
        if (person.placing) return; // shown where it would go
        const glm::vec3 extent = type.extent();
        const float scale = std::min(1.0f, 0.42f / std::max({extent.x, extent.z, 0.5f * extent.y})); // nobody could see past a piano
        const float middle = type.mount() == Mount::Floor ? 0.5f * extent.y : type.mount() == Mount::Ceiling ? -0.5f * extent.y : 0.0f;
        const glm::vec3 hands = at + q * (own ? glm::vec3(0.0f, -0.78f - scale * middle, 0.95f) : glm::vec3(0.0f, 0.98f - scale * middle, 0.22f + scale * extent.z));
        add(type.look(ShipStyle::Wooden), hands, q * turn(glm::pi<float>(), kY), {0.5f, 0.0f, 1.0f, 0.0f}, scale);
        shine(type, hands, q, false, 0.5f);
    } else if (held && held->spec().isFish()) { // across the arms, and it doesn't care for that
        if (person.placing) return;
        const float length = fishLength(held->spec().fishKind(), fishWeight(held->worth));
        addFish(held->spec(), held->worth, at + q * (own ? glm::vec3(0.0f, -0.34f - 0.05f * length, 0.62f + 0.12f * length) : glm::vec3(0.0f, 1.02f * size, 0.30f * size + 0.07f * length)), q * turn(glm::half_pi<float>(), kY) * turn(own ? 0.35f : 0.12f, {0, 0, 1}), 0.6f, time);
    } else if (held && held->spec().wagon) {
        wagon(*held, wagonPose(p, boats, sim));
    } else if (held && held->spec().pet) { // looking out over their arm
        const PetType& type = *held->spec().pet;
        const glm::quat r = q * turn(own ? 0.75f : 0.35f, kY);
        const glm::vec3 lap = at + q * (own ? glm::vec3(-0.05f, type.dog ? -0.86f : -0.66f, 0.62f) : glm::vec3(0.0f, (type.dog ? 0.80f : 0.92f) * size, 0.27f * size));
        const float wag = (type.dog ? 0.5f : 0.25f) * static_cast<float>(std::sin(std::fmod(time, 600.0) * (type.dog ? 11.0 : 1.8)));
        add(type.sits, lap, r), add(type.tail, lap + r * type.tailSitting, r * turn(wag, kY) * turn(-1.6f, kX));
    } else if (held) {
        if (person.placing) return;
        const float half = 0.5f * held->spec().height;
        add(held->spec().mesh, at + q * (own ? glm::vec3(0.0f, -0.56f - half, 0.74f) : glm::vec3(0.0f, 0.93f - half, 0.18f + held->spec().radius)), q * turn(glm::pi<float>(), kY));
    } else if (p.tool == Tool::Lantern && p.held < lanterns().size() && !p.use && p.station < 0 && (p.mode == PlayerMode::Walk || (p.mode == PlayerMode::Swim && lanterns()[p.held].wet))) {
        lantern(person, body, at, eye, time);
    } else if (p.tool == Tool::Instrument && free && p.held < instruments().size()) { // ready to play
        const Lie& l = lie(itemTypes()[gearItem(Tool::Instrument, p.held)]);
        add(instruments()[p.held].mesh, at + q * (own ? glm::vec3(0.0f, -0.50f - 0.5f * l.size.y, 0.74f) : glm::vec3(0.0f, 0.95f * size, 0.34f * size)) - q * turn(glm::pi<float>(), kY) * l.middle, q * turn(glm::pi<float>(), kY));
    } else if (p.tool == Tool::Shovel && free) {
        if (own) add(PropKind::Shovel, at + q * glm::vec3(-0.24f, -0.36f - 0.10f * push, 0.18f + 0.22f * push), q * turn(0.18f, {0, 0, 1}) * turn(1.02f + 0.95f * push, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.8f);
        else if (digs) add(PropKind::Shovel, between(body, kRight, 0.0f, false), 0.95f * size);
        else add(PropKind::Shovel, Held{body.grip(kRight).position - body.grip(kRight).rotation * glm::vec3(0.0f, 0.42f, 0.0f), body.grip(kRight).rotation}, 0.95f * size); // at the trail
    } else if (p.tool == Tool::Net && free) {
        if (own) { // back over the shoulder, then down in front
            const float t = netTime / kNetSeconds, back = glm::smoothstep(0.0f, 0.22f, t) * (1.0f - glm::smoothstep(0.24f, 0.46f, t)), down = glm::smoothstep(0.24f, 0.46f, t) * (1.0f - glm::smoothstep(0.62f, 1.0f, t));
            add(PropKind::BugNet, at + q * glm::vec3(-0.30f + 0.16f * down, -0.42f + 0.05f * back, 0.50f + 0.18f * down), q * turn(-0.16f * (1.0f - down), {0, 0, 1}) * turn(0.50f - 0.62f * back + 1.05f * down, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.92f);
        } else add(PropKind::BugNet, inFist(body, kRight), 1.05f * size);
    } else if (chops(p.tool) && free) {
        const PropKind look = p.tool == Tool::Axe ? PropKind::Axe : PropKind::Pickaxe;
        if (own) { // back over the shoulder, down, and out of the wood again
            constexpr float kLands = kChopLands / kChopSeconds;
            const float back = chopping ? glm::smoothstep(0.0f, 0.62f * kLands, phase) * (1.0f - glm::smoothstep(0.66f * kLands, kLands, phase)) : 0.0f;
            const float down = chopping ? glm::smoothstep(0.66f * kLands, kLands, phase) * (1.0f - glm::smoothstep(kLands + 0.10f, 1.0f, phase)) : 0.0f;
            add(look, at + q * glm::vec3(-0.27f + 0.17f * down, -0.40f + 0.16f * back + 0.06f * down, 0.46f + 0.20f * down), q * turn(-0.14f * (1.0f - down), {0, 0, 1}) * turn(0.42f - 0.95f * back + 0.95f * down, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.85f);
        } else {
            Held h = inFist(body, kRight);
            if (chopping) h.rotation = between(body, BodySide::Left, 0.0f, false).rotation;
            add(look, h, 1.15f * size);
        }
    } else if (p.tool == Tool::Hammer && free) {
        const float blow = nailing ? (phase < 0.7f ? -0.75f * glm::smoothstep(0.0f, 0.7f, phase) : glm::mix(-0.75f, 0.55f, glm::smoothstep(0.7f, 0.98f, phase))) : 0.0f; // back, then down on the nail
        if (own) add(PropKind::Hammer, at + q * glm::vec3(-0.25f, -0.30f, 0.46f + 0.10f * blow), q * turn(0.15f, {0, 0, 1}) * turn(0.45f + 1.1f * blow, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.85f);
        else add(PropKind::Hammer, inFist(body, kRight), 1.1f * size);
    } else if (p.tool == Tool::Bucket && free) {
        const PropKind look = p.bucketFull ? PropKind::BucketFull : PropKind::Bucket;
        if (own) {
            const float s = swing < 0.45f ? std::sin(swing / 0.45f * glm::pi<float>()) : 0.0f, tip = p.bucketFull ? 0.55f * s : 1.25f * s; // dip, or fling
            const glm::vec3 in = p.bucketFull ? glm::vec3(0.0f, -0.22f * s, 0.12f * s) : glm::vec3(0.0f, 0.12f * s, 0.20f * s);
            add(look, at + q * (in + glm::vec3(-0.17f, -0.55f, 0.55f)), q * turn(tip + 0.12f, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.9f);
        } else { // hangs from the hand by its handle; in a swing the other hand tips it
            const float length = clip(Motion::Bucket).length, tip = swing < length ? (p.bucketFull ? 0.5f : 1.25f) * std::sin(swing / length * glm::pi<float>()) : 0.0f;
            const glm::quat r = body.rotation() * turn(tip, kX);
            add(look, body.grip(kRight).position - r * glm::vec3(0.0f, 0.40f * size, 0.0f), r, {0.5f, 0.0f, 1.0f, 0.0f}, size);
        }
    } else if (p.tool == Tool::WateringCan && free) {
        float& tipped = m_tipped[person.id];
        tipped += ((pouring ? 1.0f : 0.0f) - tipped) * std::min(9.0f * dt, 1.0f);
        const auto clock = static_cast<float>(std::fmod(time, 600.0));
        const float sweep = tipped * std::sin(2.6f * clock);
        Held can = own ? Held{at + q * glm::vec3(-0.23f + 0.05f * sweep, -0.24f + 0.13f * tipped, 0.52f + 0.12f * tipped), q * turn(0.10f * sweep, kY) * turn(0.12f + 0.42f * tipped, kX)}
                       : Held{body.grip(kRight).position, body.rotation() * turn((0.40f + 0.10f * sweep) * tipped, kX)};
        const float scale = own ? 0.95f : size;
        add(PropKind::WateringCan, can, scale);
        if (tipped > 0.6f && p.canful)
            for (int k = 0; k < 30; ++k) {
                const float age = glm::fract(clock * 1.7f + 0.618f * static_cast<float>(k)) * 0.55f, side = 0.9f * std::sin(2.4f * static_cast<float>(k)), fast = 0.75f + 0.3f * std::cos(5.1f * static_cast<float>(k));
                const glm::vec3 from = can.position + can.rotation * (scale * glm::vec3(0.022f * side, -0.055f, 0.30f)), way = (own ? q : body.rotation()) * glm::vec3(0.35f * side, 0.0f, fast);
                const glm::vec3 drop = from + age * glm::vec3(way.x, 0.25f, way.z) - glm::vec3(0.0f, 4.9f * age * age, 0.0f);
                if (drop.y > p.position.y) add(PropKind::WaterDrop, drop, glm::rotation(glm::vec3(0, 0, 1), glm::normalize(glm::vec3(way.x, 0.24f - 9.8f * age, way.z))), {0.4f, 0.0f, 1.0f, 0.0f}, 0.013f + 0.022f * age);
            }
    } else if (p.tool == Tool::Spyglass && free) {
        const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
        if (own) {
            if (!p.acting) add(PropKind::Spyglass, at + q * glm::vec3(-0.20f, -0.27f, 0.30f), q * turn(0.35f, kY) * turn(-0.45f, kX), plain, 0.8f); // at the eye it is drawn on the screen
        } else if (p.acting) add(PropKind::Spyglass, between(body, kRight, -0.06f, true), 1.1f * size);
        else {
            const Held h = inFist(body, kRight);
            add(PropKind::Spyglass, Held{h.position - h.rotation * glm::vec3(0.0f, 0.10f, 0.0f), h.rotation * turn(-glm::half_pi<float>(), kX)}, 1.1f * size);
        }
    } else if (p.tool == Tool::Weapon && free) {
        weapon(person, body, at, q, own, time);
    } else if (p.tool == Tool::Map && free && !own) { // one's own is drawn large on the screen
        const float width = glm::length(body.grip(BodySide::Left).position - body.grip(kRight).position);
        add(PropKind::MapScroll, spread(body), 0.5f * width / 0.222f);
    }
}

namespace {
// One's own hands, seen from inside: where the weapon is before the camera (x to the left), and how it is turned.
struct View {
    float at;
    glm::vec3 position; // metres
    glm::vec3 turned;   // degrees: x tips the top forward, y turns it to the left, z tips it to the right
};
std::pair<glm::vec3, glm::quat> between(std::span<const View> keys, float t) {
    size_t i = 0;
    while (i + 2 < keys.size() && t > keys[i + 1].at) ++i;
    const View &a = keys[i], &b = keys[i + 1];
    const float s = glm::smoothstep(a.at, b.at, t);
    const auto rotation = [](glm::vec3 d) { return turn(glm::radians(d.y), kY) * turn(glm::radians(d.x), kX) * turn(glm::radians(-d.z), {0, 0, 1}); };
    return {glm::mix(a.position, b.position, s), glm::slerp(rotation(a.turned), rotation(b.turned), s)};
}
using Path = std::array<View, 5>;
const std::array<Path, 3> kSwordSwings{{
    // From high on the right down to the left, back again, and straight down
    {{{0.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}, {0.20f, {-0.42f, -0.06f, 0.36f}, {-14, -20, 38}}, {0.40f, {-0.05f, -0.14f, 0.60f}, {78, 14, -40}}, {0.56f, {0.26f, -0.36f, 0.46f}, {98, 62, -62}}, {1.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}}},
    {{{0.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}, {0.20f, {0.16f, -0.16f, 0.40f}, {10, 46, -52}}, {0.40f, {-0.10f, -0.18f, 0.62f}, {82, 0, 24}}, {0.56f, {-0.46f, -0.26f, 0.42f}, {88, -62, 40}}, {1.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}}},
    {{{0.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}, {0.22f, {-0.16f, 0.10f, 0.36f}, {-34, 0, 6}}, {0.40f, {-0.10f, -0.12f, 0.60f}, {74, 4, 0}}, {0.56f, {-0.10f, -0.46f, 0.50f}, {116, 6, 0}}, {1.0f, {-0.25f, -0.26f, 0.50f}, {24, 6, -8}}}},
}};
const Path kThrust{{{0.0f, {-0.22f, -0.24f, 0.48f}, {52, 8, 0}}, {0.18f, {-0.28f, -0.20f, 0.28f}, {80, 6, 0}}, {0.38f, {-0.10f, -0.13f, 0.86f}, {87, 4, 0}}, {0.52f, {-0.10f, -0.14f, 0.82f}, {87, 4, 0}}, {1.0f, {-0.22f, -0.24f, 0.48f}, {52, 8, 0}}}};

glm::vec3 bowTip(bool tall, float side) { return {0.0f, side * (tall ? 0.88f : 0.58f), tall ? -0.17f : -0.14f}; } // meshBow
constexpr float kArrowLength = 0.755f, kArrowRest = 0.024f;
} // namespace

void ItemView::weapon(const Person& person, const Actor& body, glm::vec3 at, const glm::quat& view, bool own, double time) {
    const PlayerState& p = person.state;
    const WeaponType& type = weapons()[p.weapon];
    const float size = own ? 1.0f : body.scale(), ready = p.ready;
    const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
    const float raised = p.handling == Handling::Raising ? glm::smoothstep(0.0f, 1.0f, ready) : 1.0f;
    const auto sway = [&](float slower) { return static_cast<float>(std::sin(time * 1.7 / static_cast<double>(slower))); };
    const float pace = std::min(glm::length(glm::vec2(p.velocity.x, p.velocity.z)) / 5.0f, 1.0f);
    const glm::vec3 carried = glm::vec3(0.012f * static_cast<float>(std::sin(time * 8.0)), 0.012f * static_cast<float>(std::cos(time * 16.0)), 0.0f) * pace + glm::vec3(0.0f, 0.004f * sway(1.0f) - 0.35f * (1.0f - raised), 0.0f);
    float& aimed = m_aimed[person.id]; // 0..1, eased
    aimed += ((p.aiming ? 1.0f : 0.0f) - aimed) * m_ease;
    Held h;
    // One's own hands on it: a point and two directions of the weapon, brought into the view
    const auto on = [&](glm::vec3 point, glm::vec3 thumb, glm::vec3 knuckles, float natural) {
        const glm::quat back = glm::conjugate(view);
        return OwnArms::Hand{back * (h.position - at + h.rotation * point), back * (h.rotation * thumb), back * (h.rotation * knuckles), natural};
    };
    const auto grasp = [&](const OwnArms::Hand& left, const OwnArms::Hand& right) { m_ownArms.pose(at, view, buildOf(person.look), left, right), m_ownRight = right.at; };
    const OwnArms::Hand idle{{0.30f, -0.62f, 0.10f}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, 0.5f, 0.35f}; // below the view
    const auto blend = [](OwnArms::Hand a, const OwnArms::Hand& b, float t) {
        a.at = glm::mix(a.at, b.at, t), a.thumb = glm::mix(a.thumb, b.thumb, t), a.knuckles = glm::mix(a.knuckles, b.knuckles, t), a.natural = glm::mix(a.natural, b.natural, t), a.grip = glm::mix(a.grip, b.grip, t), a.elbow = glm::mix(a.elbow, b.elbow, t);
        return a;
    };

    if (type.kind == WeaponKind::Blade) {
        const bool great = type.hold == WeaponHold::Greatsword;
        if (own) {
            glm::vec3 where;
            glm::quat q;
            const size_t round = static_cast<size_t>(p.salvo + 255 - (ready >= kSwingMeets ? 1 : 0)) % 255 % 3;
            if (p.handling == Handling::Swinging) std::tie(where, q) = between(type.hold == WeaponHold::Rapier && round != 1 ? kThrust : kSwordSwings[great ? (round == 1 ? 2 : 0) : round], ready);
            else std::tie(where, q) = between(type.hold == WeaponHold::Rapier ? kThrust : kSwordSwings[0], 0.0f);
            where = glm::mix(where, glm::vec3(-0.20f, -0.20f, 0.50f), aimed), q = glm::slerp(q, turn(0.35f, kX) * turn(-1.05f, {0, 0, 1}), aimed); // up as a guard: across the view
            if (great) where += glm::vec3(0.0f, 0.09f, 0.05f); // both hands are to be seen
            h = {at + view * (where + carried), view * q};
            const OwnArms::Hand right = on({}, kY, {0, 0, 1}, 0.8f);
            grasp(great ? on({0.0f, -0.20f, 0.0f}, kY, {0, 0, 1}, 0.8f) : idle, right);
        } else if (great) h = {body.grip(BodySide::Right).position, ocean::between(body, BodySide::Left, 0.0f, false).rotation};
        else {
            h = inFist(body, BodySide::Right);
            if (p.handling != Handling::Swinging) h.rotation = glm::slerp(h.rotation, view * turn(-p.pitch, kX) * turn(0.30f, kX) * turn(-0.95f, {0, 0, 1}), aimed); // on guard: up and across, whatever the wrist does
        }
        add(type.mesh, h, size);
        // The air it cuts through
        auto& swishes = m_swishes[person.id];
        const glm::vec3 up = h.rotation * kY;
        if (p.handling == Handling::Swinging && ready > 0.14f && ready < 0.62f) swishes.push_back({time, h.position + up * (0.35f * type.length * size), h.position + up * (type.length * size)});
        std::erase_if(swishes, [&](const Swish& s) { return time - s.when > 0.11 || time < s.when; });
        for (size_t i = 1; i < swishes.size(); ++i)
            for (const float k : {0.45f, 0.75f, 1.0f}) {
                const glm::vec3 a = glm::mix(swishes[i - 1].guard, swishes[i - 1].tip, k), b = glm::mix(swishes[i].guard, swishes[i].tip, k), d = b - a;
                if (const float l = glm::length(d); l > 0.01f && l < 1.5f) add(PropKind::ShotTrail, b, glm::rotation(glm::vec3(0, 0, 1), d / l), plain, 1.35f * l);
            }
        return;
    }
    if (type.kind == WeaponKind::Firearm) {
        const bool pistol = type.hold == WeaponHold::Pistol, loading = p.handling == Handling::Loading;
        const float kick = p.handling == Handling::Recoil ? std::exp(-7.0f * ready) * glm::smoothstep(0.0f, 0.06f, ready) : 0.0f;
        if (own) {
            const float busy = loading ? glm::smoothstep(0.0f, 0.12f, ready) * (1.0f - glm::smoothstep(0.90f, 1.0f, ready)) : 0.0f, ram = loading && ready > 0.35f && ready < 0.80f ? std::sin((ready - 0.35f) * 42.0f) : 0.0f;
            const glm::vec3 low = pistol ? glm::vec3(-0.19f, -0.19f, 0.46f) : glm::vec3(-0.17f, -0.20f, 0.30f), sights = pistol ? glm::vec3(0.0f, -0.075f, 0.52f) : glm::vec3(0.0f, -0.078f, 0.34f), upright = pistol ? glm::vec3(-0.08f, -0.34f, 0.44f) : glm::vec3(-0.07f, -0.01f - 0.98f * type.length, 0.50f); // the muzzle before their eyes
            const glm::vec3 where = glm::mix(glm::mix(low, sights, aimed), upright, busy) + glm::vec3(0.0f, 0.03f * kick + 0.012f * ram, -0.10f * kick) + carried * (1.0f - 0.8f * aimed);
            h = {at + view * where, view * turn((1.0f - aimed) * 0.05f, kY) * turn(-(pistol ? 0.55f : 0.16f) * kick - (pistol ? 0.95f : 1.40f) * busy, kX)};
            const float muzzle = type.length;
            if (pistol) { // the left hand comes up with the powder and the ball
                const OwnArms::Hand loads = on({0.0f, 0.07f, muzzle + 0.04f + 0.05f * ram}, {0, 0, -1}, {-1, 0, 0}, 0.3f);
                grasp(blend(idle, loads, busy), on({0.0f, -0.028f, -0.016f}, {0.0f, 0.88f, 0.48f}, {0, 0, 1}, 0.6f));
            } else { // the right one lets go of the stock to do that
                OwnArms::Hand stock = on({0.0f, -0.012f, -0.015f}, {0.0f, 0.62f, 0.78f}, {0, -1, 0.4f}, 0.8f);
                const OwnArms::Hand loads = on({0.0f, 0.03f, muzzle + 0.03f + 0.06f * ram}, {0, 0, -1}, {1, 0, 0}, 0.3f);
                stock.elbow = -95.0f * aimed;
                grasp(on({0.0f, 0.006f, glm::mix(0.36f, std::max(0.36f, muzzle - 0.24f), busy)}, {0, 0, 1}, {-1, 0.25f, 0}, 0.25f), blend(stock, loads, busy));
            }
        } else if (pistol) h = inFist(body, BodySide::Right);
        else if (loading && ready > 0.08f && ready < 0.92f) { // stands before them, held by the fore-end
            const glm::quat q = body.rotation() * turn(-1.36f, kX);
            h = {body.grip(BodySide::Left).position - q * glm::vec3(0.0f, 0.0f, 0.36f * size), q};
        } else h = ocean::between(body, BodySide::Right, 0.0f, true);
        if (!own && pistol) h.position += h.rotation * glm::vec3(0.0f, 0.02f * size, 0.0f);
        if (!own && pistol && (p.aiming || p.handling == Handling::Recoil)) h.rotation = view * turn(-p.pitch - 0.7f * kick, kX); // along their eyes, not as the wrist happens to be
        add(type.mesh, h, size);
        return;
    }
    // --- A bow: its string goes from tip to tip by way of the fingers
    const bool tall = type.id == "longbow", drawing = p.handling == Handling::Drawing, has = m_arrows;
    float pull = drawing ? glm::smoothstep(0.0f, 1.0f, ready) : 0.0f;
    if (own) {
        const float up = std::max(pull, 0.6f * aimed);
        const glm::vec3 where = glm::mix(glm::vec3(-0.16f, -0.24f, 0.56f), glm::vec3(-0.035f, -0.10f, 0.58f), up) + carried;
        h = {at + view * where, view * turn(glm::mix(-0.55f, -0.16f, up), {0, 0, 1}) * turn(glm::mix(0.10f, 0.0f, up), kY)};
    } else {
        h = inFist(body, BodySide::Left);
        if (drawing || p.handling == Handling::Recoil) { // the arrow points from hand to hand
            const glm::vec3 z = drawing ? glm::normalize(h.position - body.grip(BodySide::Right).position) : view * turn(-p.pitch, kX) * glm::vec3(0, 0, 1), side = glm::normalize(glm::cross(body.rotation() * turn(0.25f, {0, 0, 1}) * kY, z));
            const glm::quat along = glm::quat_cast(glm::mat3(side, glm::cross(z, side), z));
            h.rotation = drawing ? glm::slerp(h.rotation, along, glm::smoothstep(0.0f, 0.25f, ready)) : along;
        }
    }
    add(type.mesh, h, size);
    const float rest = bowTip(tall, 1.0f).z, back = rest - pull * (tall ? 0.52f : 0.40f);
    const float hum = p.handling == Handling::Recoil ? 0.05f * std::exp(-9.0f * ready) * std::sin(90.0f * ready) : 0.0f;
    glm::vec3 nock = h.position + h.rotation * (size * glm::vec3(0.0f, 0.0f, back + hum));
    if (!own && drawing) nock = glm::mix(nock, body.grip(BodySide::Right).position, glm::smoothstep(0.1f, 0.5f, ready));
    if (own) {
        OwnArms::Hand fingers = on({0.0f, 0.0f, back}, kY, {0, 0, 1}, 0.8f);
        const bool nocked = drawing || (has && p.handling == Handling::Ready);
        if (!nocked) fingers.at = p.handling == Handling::Recoil && ready < 0.4f ? fingers.at + glm::vec3(-0.10f, -0.03f, -0.34f) : glm::vec3(-0.30f, -0.55f, 0.10f); // flies open past the cheek, then down to the quiver
        if (!drawing) fingers.at = glm::mix(m_ownRight, fingers.at, m_ease);
        grasp(on({}, kY, {0, 0, 1}, 0.8f), fingers);
    }
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec3 tip = h.position + h.rotation * (size * bowTip(tall, side)), d = nock - tip;
        add(PropKind::BowString, tip, glm::rotation(glm::vec3(0, 0, 1), glm::normalize(d)), plain, glm::length(d));
    }
    if (drawing || (own && has && p.handling == Handling::Ready)) {
        const glm::vec3 lies = h.position + h.rotation * (size * glm::vec3(kArrowRest, 0.0f, 0.0f)), way = glm::normalize(lies - nock);
        add(PropKind::Arrow, nock + way * (kArrowLength * size), glm::rotation(glm::vec3(0, 0, 1), way), plain, size);
    } else if (!own && has && p.handling == Handling::Ready) { // the next one, in the other hand
        const Held r = inFist(body, BodySide::Right);
        add(PropKind::Arrow, r.position - r.rotation * glm::vec3(0.0f, 0.3f * size, 0.0f), r.rotation * turn(glm::half_pi<float>(), kX), plain, size);
    }
}

void ItemView::atUse(const PlayerState& p, const Actor& body, std::span<const BoatState> boats, bool own, double time) {
    const FurnitureUse& u = uses()[p.use - 1u];
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    const glm::quat deck = boat ? boat->rotation : glm::quat(1, 0, 0, 0), q = deck * turn(p.useYaw, kY);
    const glm::vec3 at = worldPose(p, boats).position;
    const float size = body.scale();
    const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
    if (u.stance == Stance::Lie) {
        if (boat && u.kind == Furniture::Hammock) {
            const Swing s = hammockSwing(p.position, p.useYaw, time);
            m_swinging.push_back({p.boat, s.pivot, s.angle});
        }
        add(PropKind::Blanket, body.position() - 0.05f * (body.rotation() * glm::vec3(0, 0, 1)), body.rotation() * turn(glm::half_pi<float>(), kX), plain, size);
    }
    if (u.stool) {
        static const uint8_t kStool = itemType("stool");
        add(itemTypes()[kStool].look(ShipStyle::Wooden), at + deck * glm::vec3(0.0f, kSeat - 0.46f, 0.0f), q);
    }
    if (u.held == PropKind::Count || own) return;
    const Held fist = inFist(body, BodySide::Right);
    switch (u.held) {
    case PropKind::Mug: add(u.held, Held{fist.position + fist.rotation * glm::vec3(0.080f * size, 0.0f, 0.0f), fist.rotation * turn(-glm::half_pi<float>(), kY)}, size); break;
    case PropKind::OpenBook: { // lies on the hand and faces the eyes
        const glm::vec3 there = 0.5f * (body.grip(BodySide::Left).position + fist.position);
        add(u.held, there + body.rotation() * glm::vec3(0.0f, 0.045f, 0.02f) * size, body.rotation() * turn(-0.65f, kX), plain, size);
        break;
    }
    case PropKind::Apple: add(u.held, fist.position + fist.rotation * glm::vec3(0.0f, 0.02f, 0.02f) * size, fist.rotation, plain, size); break;
    default: add(u.held, fist, size); break;
    }
}

} // namespace ocean
