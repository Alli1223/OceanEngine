#include "engine/items/ItemView.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/items/Fittings.hpp"

#include "engine/multiplayer/Protocol.hpp"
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
}

void ItemView::shine(const ItemType& type, glm::vec3 p, const glm::quat& q, bool indoors, float seed) {
    if (!type.furniture()) return;
    const Furniture kind = kPieces[static_cast<size_t>(type.piece)].kind;
    if (const auto l = furnitureLight(kind))
        m_lights.push_back({.position = p + q * (l->at - glm::vec3(0.0f, furnitureLift(kind), 0.0f)), .radius = l->radius, .color = l->color, .intensity = l->intensity, .flicker = l->flicker, .seed = seed, .dayFactor = indoors ? l->dayFactor : 0.4f, .indoor = indoors ? 1.0f : 0.0f});
}

void ItemView::furnish(std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye, const std::optional<Preview>& held) {
    struct Placed {
        PropKind kind;
        glm::vec3 position;
        glm::quat rotation;
        bool open;
    };
    std::vector<Placed> all;
    auto put = [&](const ItemType& type, const BoatState& boat, glm::vec3 at, float yaw, float seed) {
        const auto inRoom = [&](const Room& r) { return at.z > r.zMin && at.z < r.zMax && at.y > r.yMin - 0.1f && at.y < r.yMax; };
        const bool open = std::ranges::none_of(boat.spec().rooms, inRoom);
        const glm::vec3 p = boat.toWorld(at);
        const glm::quat q = boat.rotation * turn(yaw, kY);
        const bool cute = boat.spec().id.ends_with("80s");
        all.push_back({type.look(cute ? ShipStyle::Cute80s : ShipStyle::Wooden), p, q, open});
        shine(type, p, q, !open, seed);
    };
    for (const FittedBoat& ship : ships) {
        const BoatState* boat = findBoat(boats, ship.boat);
        if (!boat || glm::length(boat->position - eye.position) > 90.0f) continue;
        for (const Fitting& f : ship.fittings) put(f.spec(), *boat, f.position, f.yaw, static_cast<float>(f.id));
    }
    if (held)
        if (const BoatState* boat = findBoat(boats, held->boat)) put(*held->type, *boat, held->where.position, held->where.yaw, 0.5f);
    // Out in the open first: only that needs to be drawn into the shadow maps.
    std::ranges::stable_partition(all, &Placed::open);
    for (const Placed& p : all) {
        const auto k = static_cast<size_t>(p.kind);
        if (!p.open && m_casters[k] == ~size_t{0}) m_casters[k] = m_instances[k].size();
        add(p.kind, p.position, p.rotation);
    }
}

void ItemView::chart(const SeaChart& chart, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const WorldGenerator& world, const Eye& eye) {
    constexpr size_t kRound = 9;
    for (const PropKind k : {PropKind::ChartInk, PropKind::ChartLand, PropKind::ChartPaper, PropKind::ChartHouse, PropKind::ChartShip, PropKind::ChartPin, PropKind::ChartDot}) m_casters[static_cast<size_t>(k)] = 0;
    if (m_coastsOf != &world) m_coasts.clear(), m_coastsOf = &world;
    for (const FittedBoat& ship : ships) {
        const BoatState* boat = findBoat(boats, ship.boat);
        if (!boat || glm::length(boat->position - eye.position) > 40.0f) continue;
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
            for (const glm::vec2 mark : chart.course) {
                const glm::vec2 to = (mark - here) * scale, way = to - from;
                const float length = glm::length(way);
                for (float d = 0.022f; d < std::min(length, 6.0f) - 0.008f; d += 0.014f) lay(PropKind::ChartDot, from + way * (d / length), 0.0034f, 0.0f, 1.0f, 0.004f);
                lay(PropKind::ChartPin, to, 0.0026f, 0.0f, 1.0f, 0.005f);
                from = to;
            }
            lay(PropKind::ChartShip, {}, 0.0028f, boat->heading());
        }
    }
}

void ItemView::show(uint8_t type, const Eye& eye, double time) {
    const ItemType& t = itemTypes()[type];
    const glm::vec3 size = t.extent();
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

void ItemView::update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    clear();
    const auto lean = [&](glm::vec2 p) { return glm::rotation(kY, sim.world->normal(p)); };
    for (const ItemState& item : adventure.items) {
        if (item.holder && std::ranges::any_of(people, [&](const Person& p) { return p.id == item.holder; })) continue; // drawn with them
        const BoatState* boat = item.boat ? findBoat(boats, item.boat) : nullptr;
        const glm::vec3 p = worldPosition(item, boats);
        const glm::vec2 xz{p.x, p.z};
        const glm::quat base = boat ? boat->rotation : std::abs(p.y - sim.world->height(xz)) < 0.05f ? lean(xz) : glm::quat(1, 0, 0, 0);
        add(item.spec().look(ShipStyle::Wooden), p + glm::vec3(0.0f, item.spec().mount() == Mount::Wall ? 0.5f * item.spec().extent().y : item.spec().mount() == Mount::Ceiling ? item.spec().extent().y : 0.0f, 0.0f), base * turn(item.yaw, kY));
        shine(item.spec(), p, base, false, static_cast<float>(item.id));
    }
    for (const Hole& h : adventure.holes) add(PropKind::DugHole, h.position, lean({h.position.x, h.position.z}), {0.5f, 0.0f, 1.0f, 0.0f}, 0.4f + 0.6f * std::min(static_cast<float>(h.depth) / kDigStrokes, 1.0f));
    for (const Person& person : people) {
        const auto held = std::ranges::find(adventure.items, person.id, &ItemState::holder);
        inHands(person, held != adventure.items.end() ? &*held : nullptr, boats, eye, time, dt);
    }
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
    const auto village = island && island->village ? sim.colliders->layoutIfReady(*island) : nullptr;
    if (!village) return;
    for (const Townsperson& t : village->people) {
        float wanted = t.yaw, nearest = 6.0f;
        for (const Person& person : people) { // they look at whoever comes up to them
            const glm::vec3 d = worldPose(person.state, boats).position - t.position;
            if (glm::length(d) < nearest) nearest = glm::length(d), wanted = std::atan2(d.x, d.z);
        }
        float& yaw = m_turned.try_emplace(t.seed, t.yaw).first->second;
        yaw += std::remainder(wanted - yaw, glm::two_pi<float>()) * (1.0f - std::exp(-5.0f * dt));
        const auto phase = static_cast<float>(std::fmod(time * 2.0, 6.283185307179586));
        using K = PropKind;
        constexpr std::array kLooks{K::SailorBeard, K::SailorStraw, K::SailorBeard, K::SailorBandana, K::SailorBeard, K::SailorStraw, K::SailorBandana, K::SailorStraw}; // to go with townspersonName
        add(kLooks[t.seed % kLooks.size()], t.position + glm::vec3(0.0f, 0.006f * std::sin(phase), 0.0f), turn(yaw, kY), {0.5f, 0.0f, 1.0f + static_cast<float>(t.seed % 7u) / 7.0f + 0.05f, phase});
    }
}

void ItemView::inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const Eye& eye, double time, float dt) {
    const PlayerState& p = person.state;
    float& phase = m_dig[person.id];
    const BoatState* ship = p.boat ? findBoat(boats, p.boat) : nullptr;
    const bool nailing = p.acting && p.tool == Tool::Hammer && ship && leakInReach(p, *ship) >= 0;
    phase = p.acting && p.tool == Tool::Shovel ? std::fmod(phase + dt / kDigSeconds, 1.0f) : nailing ? std::fmod(phase + dt / kNailSeconds, 1.0f) : 0.0f;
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
    if (held && held->spec().furniture()) {
        const ItemType& type = held->spec();
        if (person.placing) return; // shown where it would go
        const glm::vec3 size = type.extent();
        const float scale = std::min(1.0f, 0.42f / std::max({size.x, size.z, 0.5f * size.y})); // nobody could see past a piano
        const float middle = type.mount() == Mount::Floor ? 0.5f * size.y : type.mount() == Mount::Ceiling ? -0.5f * size.y : 0.0f;
        const glm::vec3 hands = at + q * (own ? glm::vec3(0.0f, -0.78f - scale * middle, 0.95f) : glm::vec3(0.0f, 1.05f - scale * middle, 0.30f + scale * size.z));
        add(type.look(ShipStyle::Wooden), hands, q * turn(glm::pi<float>(), kY), {0.5f, 0.0f, 1.0f, 0.0f}, scale);
        shine(type, hands, q, false, 0.5f);
    } else if (held) {
        if (person.placing) return;
        const float half = 0.5f * held->spec().height;
        add(held->spec().mesh, at + q * (own ? glm::vec3(0.0f, -0.56f - half, 0.74f) : glm::vec3(0.0f, 0.93f - half, 0.24f + held->spec().radius)), q * turn(glm::pi<float>(), kY));
    } else if (p.tool == Tool::Shovel && p.station < 0 && p.mode == PlayerMode::Walk) {
        if (own) add(PropKind::Shovel, at + q * glm::vec3(-0.24f, -0.36f - 0.10f * push, 0.18f + 0.22f * push), q * turn(0.18f, {0, 0, 1}) * turn(1.02f + 0.95f * push, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.8f);
        else add(PropKind::Shovel, at + q * glm::vec3(0.0f, 1.18f - 0.16f * push, 0.20f), q * turn(2.05f + 0.55f * push, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.95f);
    } else if (p.tool == Tool::Hammer && p.station < 0 && p.mode == PlayerMode::Walk) {
        const float blow = nailing ? (phase < 0.7f ? -0.75f * glm::smoothstep(0.0f, 0.7f, phase) : glm::mix(-0.75f, 0.55f, glm::smoothstep(0.7f, 0.98f, phase))) : 0.0f; // back, then down on the nail
        if (own) add(PropKind::Hammer, at + q * glm::vec3(-0.25f, -0.30f, 0.46f + 0.10f * blow), q * turn(0.15f, {0, 0, 1}) * turn(0.45f + 1.1f * blow, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.85f);
        else add(PropKind::Hammer, at + q * glm::vec3(-0.17f, nailing ? 1.05f : 0.72f, nailing ? 0.42f : 0.06f), q * turn(nailing ? 0.6f + 0.9f * blow : 2.2f, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 1.2f);
    } else if (p.tool == Tool::Bucket && p.station < 0 && p.mode == PlayerMode::Walk) {
        const float s = swing < 0.45f ? std::sin(swing / 0.45f * glm::pi<float>()) : 0.0f, tip = p.bucketFull ? 0.55f * s : 1.25f * s; // dip, or fling
        const glm::vec3 in = p.bucketFull ? glm::vec3(0.0f, -0.22f * s, 0.12f * s) : glm::vec3(0.0f, 0.12f * s, 0.20f * s);
        add(p.bucketFull ? PropKind::BucketFull : PropKind::Bucket, at + q * (in + (own ? glm::vec3(-0.17f, -0.55f, 0.55f) : glm::vec3(0.0f, 0.80f, 0.40f))), q * turn(tip + (own ? 0.12f : 0.0f), kX), {0.5f, 0.0f, 1.0f, 0.0f}, own ? 0.9f : 1.0f);
    } else if (p.tool == Tool::Spyglass && p.station < 0 && p.mode == PlayerMode::Walk) {
        const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
        if (own) {
            if (!p.acting) add(PropKind::Spyglass, at + q * glm::vec3(-0.20f, -0.27f, 0.30f), q * turn(0.35f, kY) * turn(-0.45f, kX), plain, 0.8f); // at the eye it is drawn on the screen
        } else if (p.acting) add(PropKind::Spyglass, at + q * (glm::vec3(0.0f, 1.40f, 0.26f)), q * turn(-p.pitch, kX), plain, 1.1f);
        else add(PropKind::Spyglass, at + q * glm::vec3(-0.10f, 0.98f, 0.30f), q * turn(0.7f, kY) * turn(-0.5f, kX), plain, 1.1f);
    } else if (p.tool == Tool::Map && p.station < 0 && p.mode == PlayerMode::Walk && !own) { // one's own is drawn large on the screen
        add(PropKind::MapScroll, at + q * glm::vec3(0.0f, 1.02f, 0.46f), q * turn(-0.5f, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 1.15f);
    }
}

} // namespace ocean
