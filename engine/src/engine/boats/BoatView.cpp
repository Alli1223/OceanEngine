#include "engine/boats/BoatView.hpp"

#include "engine/boats/Gunnery.hpp"
#include "engine/boats/Tender.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kWakeSpacing = 4.0f; // metres between points
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
} // namespace

void BoatView::add(PropKind kind, glm::vec3 position, const glm::quat& q, glm::vec4 params, float scale) {
    m_instances[static_cast<size_t>(kind)].push_back({glm::vec4(position, scale), {q.x, q.y, q.z, q.w}, params});
}

void BoatView::update(std::span<const BoatState> boats, double time, float dt, glm::vec2 wind, const SeaSurface* sea, glm::vec3 eye) {
    for (auto& list : m_instances) list.clear();
    m_lights.clear();
    m_hulls.clear();
    const auto gone = [&](const auto& e) { return std::ranges::find(boats, e.first, &BoatState::id) == boats.end(); };
    std::erase_if(m_bells, gone), std::erase_if(m_wakes, gone), std::erase_if(m_contacts, gone), std::erase_if(m_pumps, gone);
    // There is only room for so many wakes and bow waves: those nearest to the eye get them
    float reach = 1e9f;
    const auto dry = [](const BoatState& b) { return b.hang.ship != 0 && b.position.y > 1.2f; }; // hangs above the water
    std::vector<float> away;
    for (const BoatState& boat : boats)
        if (!dry(boat)) away.push_back(glm::length(boat.position - eye));
    if (away.size() > kMaxHulls) {
        std::ranges::nth_element(away, away.begin() + kMaxHulls - 1);
        reach = away[kMaxHulls - 1];
    }
    addFalls(boats, dt);
    for (const BoatState& boat : boats) {
        const auto [bell, first] = m_bells.try_emplace(boat.id, Bell{.strokes = boat.bell});
        Bell& b = bell->second;
        if (b.strokes != boat.bell) b.strokes = boat.bell, b.speed = std::min(b.speed + 3.6f, 4.5f);
        for (int i = 0; i < 4; ++i) { // a pendulum
            b.speed += (-34.0f * std::sin(b.angle) - 1.1f * b.speed) * 0.25f * std::min(dt, 0.05f);
            b.angle += b.speed * 0.25f * std::min(dt, 0.05f);
        }
        swingBooms(boat, wind, dt);
        addBoat(boat, wind);
        addDamage(boat, time, dt);
        if (boat.awash()) continue; // nothing keeps the sea out any more
        if (dry(boat) || m_hulls.size() >= kMaxHulls || glm::length(boat.position - eye) > reach) continue;
        addWater(boat, time);
        if (sea) disturb(boat, time, *sea, m_hulls.back());
    }
    m_ropes.update(boats, dt, wind, sea);
    addRopes(boats);
}

// A boom lies across the way its sail faces, on the lee side. With the wind from astern it goes
// over to the other side, which takes a moment.
void BoatView::swingBooms(const BoatState& boat, glm::vec2 wind, float dt) {
    constexpr float kWidest = 1.15f, kSwing = 0.9f; // clear of the shrouds; radians per second
    const auto [it, fresh] = m_booms.try_emplace(boat.id);
    const float abeam = glm::dot(wind, glm::vec2(std::cos(boat.heading()), -std::sin(boat.heading()))); // blows to port
    for (size_t i = 0; i < boat.spec().sails.size(); ++i) {
        if (boat.spec().sails[i].boom <= 0.0f) continue;
        float& boom = it->second[i];
        const float faces = boat.sails[i].angle;
        const float side = std::abs(faces) > 0.08f ? faces : std::abs(abeam) > 0.12f || boom == 0.0f ? abeam : boom;
        const float out = std::clamp(glm::half_pi<float>() - std::abs(faces), 0.0f, kWidest) * glm::smoothstep(0.02f, 0.25f, boat.sails[i].lowered);
        const float target = side < 0.0f ? -out : out;
        boom = fresh ? target : boom + std::clamp(target - boom, -kSwing * dt, kSwing * dt);
    }
}

void BoatView::addBoat(const BoatState& boat, glm::vec2 wind) {
    const BoatType& type = boat.spec();
    const glm::vec4 still{0.5f, 0.0f, 1.0f, 0.0f};
    for (const PartSpec& part : type.parts) {
        glm::vec3 position = boat.toWorld(part.pivot);
        glm::quat rotation = boat.rotation * turn(part.yaw, kY);
        glm::vec4 params = still;
        const SailState& sail = boat.sails[std::min<size_t>(part.index, kMaxSails - 1)];
        PropKind mesh = part.mesh;
        switch (part.motion) {
        case PartMotion::Fixed:
            if (part.mesh == PropKind::RowboatHull && !isTrader(boat.id)) params.y = boatCode(type.tender ? boat.refit : kCrewsOwn, m_yard);
            break;
        case PartMotion::Davit: {
            const float swing = m_davits[{boat.id, part.index}];
            rotation = rotation * turn(part.pivot.x > 0.0f ? glm::pi<float>() - swing : swing, kY);
            break;
        }
        case PartMotion::Oar: {
            const Stroke& stroke = boat.strokes[part.index / 2];
            const OarPose oar = oarPose(type, stroke, part.index / 2, part.index % 2, m_oars[{boat.id, part.index / 2}]);
            position = boat.toWorld(oar.lock);
            rotation = boat.rotation * glm::rotation(kX, oar.along);
            break;
        }
        case PartMotion::Wheel:
            rotation = rotation * turn(boat.wheel * 7.0f, kZ);
            if (!isTrader(boat.id) && part.mesh == PropKind::ShipWheel) mesh = std::array{PropKind::ShipWheel, PropKind::WheelBrass, PropKind::WheelIron, PropKind::WheelGilded}[m_yard.chosen(LookPart::Wheel)];
            break; // clockwise = starboard
        case PartMotion::Rudder: rotation = rotation * turn(boat.wheel * 0.6f, kY); break;
        case PartMotion::Pump: rotation = rotation * turn(0.38f * std::sin(boat.pump), kX); break;
        case PartMotion::Bell:
            if (const auto it = m_bells.find(boat.id); it != m_bells.end()) rotation = rotation * turn(it->second.angle, kX);
            break;
        case PartMotion::Compass: // the card swings in its bowl: it turns with the world, not with the ship
            rotation = boat.rotation * turn(-part.tilt, kX) * turn(-boat.heading(), kY);
            m_lights.push_back({.position = position + boat.rotation * glm::vec3(0.0f, 0.30f, -0.10f), .radius = 1.3f, .color = {1.0f, 0.72f, 0.40f}, .intensity = 0.22f, .flicker = 0.1f, .seed = part.pivot.z});
            break;
        case PartMotion::Course: { // rides on the card
            if (!m_course) continue;
            const glm::vec2 way = *m_course - glm::vec2(boat.position.x, boat.position.z);
            rotation = boat.rotation * turn(-part.tilt, kX) * turn(-boat.heading() - std::atan2(way.x, -way.y), kY);
            break;
        }
        case PartMotion::Gun:
        case PartMotion::GunCarriage: {
            const GunSpec& gun = type.guns[part.index];
            const GunState& state = boat.guns[part.index];
            position = boat.toWorld(part.pivot - glm::vec3(gun.side * gunRecoil(state.load), 0.0f, 0.0f));
            rotation = boat.rotation * turn(gun.side * (glm::half_pi<float>() - state.traverse), kY);
            if (part.motion == PartMotion::Gun) rotation = rotation * turn(-state.elevation, kX);
            break;
        }
        case PartMotion::Capstan: rotation = rotation * turn(boat.cable * 0.9f, kY); break;
        case PartMotion::Yard:
            rotation = rotation * turn(sail.angle, kY);
            if (!isTrader(boat.id)) params.y = -static_cast<float>(m_yard.chosen(LookPart::SailColour)); // the furled cloth on it
            break;
        case PartMotion::SailCloth: {
            rotation = rotation * turn(sail.angle, kY);
            const float yaw = boat.heading() + sail.angle;
            const float filled = std::max(glm::dot(wind, glm::vec2(std::sin(yaw), std::cos(yaw))), 0.0f);
            params = {0.5f, sail.lowered, 0.25f + 0.85f * filled, 1.0f - glm::smoothstep(0.1f, 0.6f, filled)}; // w: it flutters
            break;
        }
        case PartMotion::Boom:
        case PartMotion::BoomSail:
        case PartMotion::BoomFurled: {
            const float boom = m_booms[boat.id][part.index];
            rotation = rotation * turn(glm::half_pi<float>() - boom, kY);
            if (part.motion == PartMotion::BoomFurled) params = {0.5f, 1.0f - 0.92f * sail.lowered, 1.0f, 0.0f};
            if (part.motion != PartMotion::BoomSail) break;
            const float yaw = boat.heading() + sail.angle;
            const float filled = std::max(glm::dot(wind, glm::vec2(std::sin(yaw), std::cos(yaw))), 0.0f);
            params = {0.5f, sail.lowered, (0.25f + 0.85f * filled) * std::clamp(boom / 0.25f, -1.0f, 1.0f), 1.0f - glm::smoothstep(0.1f, 0.6f, filled)}; // it bellies to leeward
            break;
        }
        case PartMotion::Flag: rotation = turn(std::atan2(wind.x, wind.y), kY), params.w = 1.7f, params.y = isTrader(boat.id) ? 0.0f : m_yard.flagCode(); break;
        case PartMotion::Anchor: {
            if (boat.cable <= 0.0f) break; // stowed at the hawse
            glm::vec3 end = position - glm::vec3(0.0f, boat.cable, 0.0f);
            rotation = turn(boat.heading(), kY);
            if (boat.holding) {
                end = boat.anchor + glm::vec3(0.0f, 0.25f, 0.0f);
                rotation = rotation * turn(1.35f, kZ);
            }
            const glm::vec3 along = end - position;
            const float length = glm::length(along);
            if (length > 0.1f) {
                const glm::vec3 dir = along / length;
                const glm::quat q = glm::rotation(kZ, dir);
                for (int i = 0; i < std::min(static_cast<int>(std::ceil(length)), 90); ++i)
                    add(PropKind::AnchorCable, position + dir * std::min(static_cast<float>(i), std::max(length - 1.0f, 0.0f)), q, still);
            }
            position = end;
            break;
        }
        }
        // The flutter of a sail stays below 1: her colours are the whole number before it
        if (part.motion == PartMotion::SailCloth || part.motion == PartMotion::BoomSail) params.w = std::min(params.w, 0.99f) + (isTrader(boat.id) ? 0.0f : m_yard.sailCode());
        if (part.motion == PartMotion::BoomFurled && !isTrader(boat.id)) params.w += m_yard.sailCode();
        // Unfurled cloth only: the yard mesh carries the furled part.
        if ((part.motion != PartMotion::SailCloth && part.motion != PartMotion::BoomSail) || sail.lowered > 0.02f) add(mesh, position, rotation, params, part.scale);
    }
    for (size_t i = 0; i < type.sails.size(); ++i) { // the ropes that turn the yards
        const SailSpec& spec = type.sails[i];
        const auto rope = [&](glm::vec3 a, glm::vec3 b) {
            const glm::vec3 from = boat.toWorld(a), to = boat.toWorld(b);
            const float length = glm::length(to - from);
            const glm::vec3 dir = (to - from) / length;
            const glm::quat along = glm::rotation(kZ, dir);
            for (int k = 0; k < static_cast<int>(std::ceil(length)); ++k) add(PropKind::Brace, from + dir * std::min(static_cast<float>(k), length - 1.0f), along, still);
        };
        if (spec.boom > 0.0f) rope(spec.sheet, spec.mast + turn(glm::half_pi<float>() - m_booms[boat.id][i], kY) * glm::vec3(spec.boom, 0.0f, 0.0f));
        if (spec.yardHalf <= 0.0f) continue;
        const glm::quat swing = turn(boat.sails[i].angle, kY);
        for (const float side : {1.0f, -1.0f}) rope(spec.brace * glm::vec3(side, 1.0f, 1.0f), spec.mast + swing * glm::vec3(side * spec.yardHalf, 0.0f, 0.0f));
    }
    if (type.tender && fitted(boat.refit, Refit::Lantern)) {
        const glm::vec3 foot{0.0f, type.hull.at(2.30f).rim - 0.02f, 2.30f};
        add(PropKind::BoatLantern, boat.toWorld(foot), boat.rotation, {0.5f, 0.0f, 1.0f, 0.0f});
        m_lights.push_back({.position = boat.toWorld(foot + glm::vec3(0.0f, 0.72f, 0.0f)), .radius = 9.0f, .color = {1.0f, 0.66f, 0.34f}, .intensity = 1.7f, .flicker = 0.2f, .seed = static_cast<float>(boat.id)});
    }
    const glm::vec3 glow = isTrader(boat.id) ? choices(LookPart::Lanterns)[0].color : choices(LookPart::Lanterns)[m_yard.chosen(LookPart::Lanterns)].color;
    for (const glm::vec3& lantern : type.lanterns)
        m_lights.push_back({.position = boat.toWorld(lantern), .radius = 8.0f, .color = glow, .intensity = 1.5f, .flicker = 0.25f, .seed = lantern.z});
    for (const CabinLight& l : type.cabinLights) // brighter by day, when eyes are used to the sun
        m_lights.push_back({.position = boat.toWorld(l.position), .radius = l.radius, .color = {1.0f, 0.77f, 0.54f}, .intensity = 0.42f * l.intensity, .flicker = l.flicker, .seed = l.position.z, .dayFactor = 6.5f, .indoor = 1.0f});
}

// Davits, the ropes a boat hangs from, and her oars
void BoatView::addFalls(std::span<const BoatState> boats, float dt) {
    const glm::vec4 still{0.5f, 0.0f, 1.0f, 0.0f};
    const auto rope = [&](glm::vec3 from, glm::vec3 to) {
        const float length = glm::length(to - from);
        if (length < 0.05f) return;
        const glm::quat along = glm::rotation(kZ, (to - from) / length);
        for (float at = 0.0f; at < length; at += 0.2f) add(PropKind::Rope, from + (to - from) * (std::max(std::min(at, length - 0.2f), 0.0f) / length), along, still);
    };
    for (const BoatState& ship : boats) {
        for (size_t i = 0; i < kMaxRowers && ship.spec().tender; ++i) {
            float& out = m_oars[{ship.id, i}];
            out = std::clamp(out + (ship.strokes[i].manned ? 2.0f : -2.0f) * dt, 0.0f, 1.0f);
        }
        const auto& davits = ship.spec().davits;
        for (size_t i = 0; i < davits.size(); ++i) {
            const auto hung = std::ranges::find_if(boats, [&](const BoatState& b) { return b.hang.ship == ship.id && b.hang.davit == i; });
            const auto [it, fresh] = m_davits.try_emplace({ship.id, i}, glm::pi<float>());
            float& swing = it->second;
            swing = hung != boats.end() ? hangPose(davits[i], hung->hang.out).swing : std::min(swing + 0.8f * dt, glm::pi<float>()); // empty, they wait outboard
            const float side = davits[i].post > 0.0f ? 1.0f : -1.0f;
            for (const PartSpec& part : ship.spec().parts) {
                if (part.motion != PartMotion::Davit || part.index != i) continue;
                const glm::vec3 head = ship.toWorld(part.pivot + glm::vec3(-side * kDavitReach * std::cos(swing), kDavitHigh - 0.22f, -kDavitReach * std::sin(swing)));
                if (hung == boats.end()) {
                    rope(head, head - glm::vec3(0.0f, 1.6f, 0.0f));
                    continue;
                }
                const float end = (part.pivot.z > davits[i].stowed.z) == (std::abs(std::remainder(hung->heading() - ship.heading(), glm::two_pi<float>())) < glm::half_pi<float>()) ? 1.9f : -1.9f;
                rope(head, hung->toWorld({0.0f, 0.35f, end}));
            }
        }
    }
}

void BoatView::addRopes(std::span<const BoatState> boats) {
    const glm::vec4 still{0.5f, 0.0f, 1.0f, 0.0f};
    for (const BoatState& boat : boats)
        for (const glm::vec3& cleat : boat.spec().cleats) add(PropKind::Cleat, boat.toWorld(cleat), boat.rotation, still);
    for (const auto& [key, rope] : m_ropes.ropes()) {
        // A smooth curve through the points, in pieces that reach a little into the next
        constexpr float kSpacing = 0.2f;
        add(PropKind::Rope, rope.cleat, glm::rotation(kZ, glm::normalize(rope.from - rope.cleat)), still);
        glm::vec3 last = rope.at.front();
        for (size_t k = 0; k + 1 < RopeView::kPoints; ++k) {
            const glm::vec3 b = rope.at[k], c = rope.at[k + 1], a = k > 0 ? rope.at[k - 1] : b, d = k + 2 < RopeView::kPoints ? rope.at[k + 2] : c;
            const int steps = std::clamp(static_cast<int>(std::ceil(glm::length(c - b) / 0.05f)), 1, 40);
            for (int i = 1; i <= steps; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(steps);
                const glm::vec3 p = 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * (t * t) + (3.0f * b - a - 3.0f * c + d) * (t * t * t));
                const float length = glm::length(p - last);
                if (length < kSpacing && (length < 0.01f || k + 2 < RopeView::kPoints || i < steps)) continue;
                add(PropKind::Rope, last, glm::rotation(kZ, (p - last) / length), still);
                last = p;
            }
        }
        if (rope.tied && rope.thrown >= 1.0f) add(PropKind::RopeLoop, rope.post, glm::quat(1, 0, 0, 0), still);
    }
}

void BoatView::addWater(const BoatState& boat, double time) {
    const HullShape& shape = boat.spec().hull;
    const glm::vec3 bow3 = boat.rotation * kZ;
    const glm::vec2 bow = glm::normalize(glm::vec2(bow3.x, bow3.z));
    const float speed = std::max(glm::dot(glm::vec2(boat.velocity.x, boat.velocity.z), bow), 0.0f);

    HullWater h;
    h.position = glm::vec4(boat.position, speed);
    h.rotation = {boat.rotation.x, boat.rotation.y, boat.rotation.z, boat.rotation.w};
    for (size_t i = 0; i < kHullSections; ++i) {
        const HullSection s = shape.at(glm::mix(shape.zMin(), shape.zMax(), static_cast<float>(i) / (kHullSections - 1)));
        h.sections[i] = {s.halfBeam, s.keel, s.rim, 0.0f};
    }

    Wake& wake = m_wakes[boat.id];
    const glm::vec3 stern3 = boat.toWorld({0.0f, 0.0f, shape.zMin() + 0.6f});
    const glm::vec2 stern{stern3.x, stern3.z};
    const Wake::Point now{stern, time, glm::clamp((speed - 0.6f) / 6.0f, 0.0f, 1.0f) * (boat.spec().tender ? 0.4f : 1.0f)};
    if (!wake.points.empty() && (glm::length(stern - wake.points.front().position) > 15.0f || time < wake.points.front().time)) wake.points.clear();
    if (wake.points.size() < 2) wake.points.push_front(now);
    else wake.points.front() = now; // the newest point is always at the stern
    if (wake.points.size() < 2 || glm::length(stern - wake.points[1].position) > kWakeSpacing) wake.points.push_front(now);
    while (wake.points.size() > kWakePoints || (wake.points.size() > 2 && time - wake.points.back().time > 25.0)) wake.points.pop_back();

    glm::vec2 lo = glm::vec2(boat.position.x, boat.position.z) - shape.zMax() - 2.0f, hi = lo + 2.0f * shape.zMax() + 4.0f;
    for (size_t i = 0; i < wake.points.size(); ++i) {
        const Wake::Point& p = wake.points[i];
        h.wake[i] = {p.position, static_cast<float>(time - p.time), p.strength};
        lo = glm::min(lo, p.position - 14.0f);
        hi = glm::max(hi, p.position + 14.0f);
    }
    const auto& rooms = boat.spec().rooms;
    for (size_t i = 0; i < std::min(rooms.size(), kHullRooms); ++i) h.rooms[i] = {rooms[i].zMin, rooms[i].zMax, rooms[i].yMin, rooms[i].yMax};
    h.extent = {shape.zMin(), shape.zMax(), shape.fullness, static_cast<float>(wake.points.size())};
    h.bounds = {lo, hi};
    m_hulls.push_back(h);
}

// Water piles up where the hull pushes down into the sea or drives forward through
// it, and sinks back slowly. A bow that comes down hard throws up spray.
void BoatView::disturb(const BoatState& boat, double time, const SeaSurface& sea, HullWater& hull) {
    Contact& c = m_contacts[boat.id];
    const auto dt = static_cast<float>(time - c.time);
    const bool fresh = c.time < 0.0 || dt < 0.0f || dt > 0.5f;
    const HullShape& shape = boat.spec().hull;
    const float speed = hull.position.w;
    for (size_t i = 0; i < Contact::kPlaces; ++i) {
        const float t = static_cast<float>(i) / (Contact::kPlaces - 1);
        const glm::vec3 p = boat.toWorld({0.0f, 0.0f, glm::mix(shape.zMin() + 0.5f, shape.zMax() - 0.7f, t)});
        const float depth = sea.height({p.x, p.z}) - p.y; // of the waterline
        const float closing = fresh || dt < 1e-4f ? 0.0f : (depth - c.depth[i]) / dt;
        if (dt > 1e-4f || fresh) {
            const float forward = glm::smoothstep(0.45f, 1.0f, t) * 0.055f * speed;
            const float target = glm::clamp(0.4f * std::max(depth, 0.0f) + (depth > -0.2f ? 0.22f * std::max(closing, 0.0f) : 0.0f) + forward, 0.0f, 1.3f);
            c.piled[i] = fresh ? 0.0f : c.piled[i] + (target - c.piled[i]) * (1.0f - std::exp(-(target > c.piled[i] ? 9.0f : 1.8f) * dt));
            if (i == Contact::kPlaces - 2 && !boat.spec().tender && !fresh && depth > 0.1f && closing > 1.5f && time - c.slams[(c.next + kHullSlams - 1) % kHullSlams].time > 0.8) {
                const float yaw = boat.heading();
                const glm::vec3 bow = boat.toWorld({0.0f, 0.0f, shape.zMax() - 0.8f});
                c.slams[c.next] = {{bow.x, sea.height({bow.x, bow.z}), bow.z}, {std::sin(yaw), std::cos(yaw)}, glm::clamp((closing - 1.0f) / 3.0f, 0.15f, 1.0f), speed, time};
                c.next = (c.next + 1) % kHullSlams;
            }
            c.depth[i] = depth;
        }
    }
    c.time = time;
    for (size_t i = 0; i < kHullSections; ++i) {
        const float at = static_cast<float>(i) / (kHullSections - 1) * (Contact::kPlaces - 1);
        const size_t k = std::min(static_cast<size_t>(at), Contact::kPlaces - 2);
        hull.sections[i].w = glm::mix(c.piled[k], c.piled[k + 1], at - static_cast<float>(k));
    }
    for (size_t i = 0; i < kHullSlams; ++i) {
        const Contact::Slam& s = c.slams[i];
        const double age = time - s.time;
        hull.slams[i] = glm::vec4(s.position, age >= 0.0 && age < 4.0 ? static_cast<float>(age) : -1.0f);
        hull.slamMotion[i] = {s.heading.x, s.strength, s.heading.y, s.speed};
    }
}

} // namespace ocean
