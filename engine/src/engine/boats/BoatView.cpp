#include "engine/boats/BoatView.hpp"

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

void BoatView::update(std::span<const BoatState> boats, std::span<const VisibleSailor> sailors, double time, float dt, glm::vec2 wind, const SeaSurface* sea) {
    for (auto& list : m_instances) list.clear();
    m_lights.clear();
    m_hulls.clear();
    for (const BoatState& boat : boats) {
        const auto [bell, first] = m_bells.try_emplace(boat.id, Bell{.strokes = boat.bell});
        Bell& b = bell->second;
        if (b.strokes != boat.bell) b.strokes = boat.bell, b.speed = std::min(b.speed + 3.6f, 4.5f);
        for (int i = 0; i < 4; ++i) { // a pendulum
            b.speed += (-34.0f * std::sin(b.angle) - 1.1f * b.speed) * 0.25f * std::min(dt, 0.05f);
            b.angle += b.speed * 0.25f * std::min(dt, 0.05f);
        }
        addBoat(boat, wind);
        addDamage(boat, time, dt);
        if (boat.awash()) continue; // nothing keeps the sea out any more
        if (m_hulls.size() >= kMaxHulls) continue;
        addWater(boat, time);
        if (sea) disturb(boat, time, *sea, m_hulls.back());
    }
    m_ropes.update(boats, dt, wind, sea);
    addRopes(boats);
    for (const VisibleSailor& s : sailors) addSailor(s, boats, dt);
}

void BoatView::addBoat(const BoatState& boat, glm::vec2 wind) {
    const BoatType& type = boat.spec();
    const glm::vec4 still{0.5f, 0.0f, 1.0f, 0.0f};
    for (const PartSpec& part : type.parts) {
        glm::vec3 position = boat.toWorld(part.pivot);
        glm::quat rotation = boat.rotation * turn(part.yaw, kY);
        glm::vec4 params = still;
        const SailState& sail = boat.sails[part.index];
        switch (part.motion) {
        case PartMotion::Fixed: break;
        case PartMotion::Wheel: rotation = rotation * turn(boat.wheel * 7.0f, kZ); break; // clockwise = starboard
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
        case PartMotion::Capstan: rotation = rotation * turn(boat.cable * 0.9f, kY); break;
        case PartMotion::Yard: rotation = rotation * turn(sail.angle, kY); break;
        case PartMotion::SailCloth: {
            rotation = rotation * turn(sail.angle, kY);
            const float yaw = boat.heading() + sail.angle;
            const float filled = std::max(glm::dot(wind, glm::vec2(std::sin(yaw), std::cos(yaw))), 0.0f);
            params = {0.5f, sail.lowered, 0.25f + 0.85f * filled, 1.0f - glm::smoothstep(0.1f, 0.6f, filled)}; // w: it flutters
            break;
        }
        case PartMotion::Flag: rotation = turn(std::atan2(wind.x, wind.y), kY); params.w = 1.7f; break;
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
        // Unfurled cloth only: the yard mesh carries the furled part.
        if (part.motion != PartMotion::SailCloth || sail.lowered > 0.02f) add(part.mesh, position, rotation, params, part.scale);
    }
    for (size_t i = 0; i < type.sails.size(); ++i) { // the ropes that turn the yards
        const SailSpec& spec = type.sails[i];
        if (spec.yardHalf <= 0.0f) continue;
        const glm::quat swing = turn(boat.sails[i].angle, kY);
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec3 from = boat.toWorld(spec.brace * glm::vec3(side, 1.0f, 1.0f)), to = boat.toWorld(spec.mast + swing * glm::vec3(side * spec.yardHalf, 0.0f, 0.0f));
            const float length = glm::length(to - from);
            const glm::vec3 dir = (to - from) / length;
            const glm::quat along = glm::rotation(kZ, dir);
            for (int k = 0; k < static_cast<int>(std::ceil(length)); ++k) add(PropKind::Brace, from + dir * std::min(static_cast<float>(k), length - 1.0f), along, still);
        }
    }
    for (const glm::vec3& lantern : type.lanterns)
        m_lights.push_back({.position = boat.toWorld(lantern), .radius = 8.0f, .color = {1.0f, 0.60f, 0.28f}, .intensity = 1.5f, .flicker = 0.25f, .seed = lantern.z});
    for (const CabinLight& l : type.cabinLights) // brighter by day, when eyes are used to the sun
        m_lights.push_back({.position = boat.toWorld(l.position), .radius = l.radius, .color = {1.0f, 0.77f, 0.54f}, .intensity = 0.42f * l.intensity, .flicker = l.flicker, .seed = l.position.z, .dayFactor = 6.5f, .indoor = 1.0f});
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
    const Wake::Point now{stern, time, glm::clamp((speed - 0.6f) / 6.0f, 0.0f, 1.0f)};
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
            if (i == Contact::kPlaces - 2 && !fresh && depth > 0.1f && closing > 1.5f && time - c.slams[(c.next + kHullSlams - 1) % kHullSlams].time > 0.8) {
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

void BoatView::addSailor(const VisibleSailor& sailor, std::span<const BoatState> boats, float dt) {
    const PlayerState& p = sailor.state;
    const PlayerPose pose = worldPose(p, boats);
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    glm::quat rotation = boat ? boat->rotation * turn(p.yaw, kY) : turn(p.yaw, kY);
    glm::vec3 position = pose.position;
    const float speed = glm::length(glm::vec2(p.velocity.x, p.velocity.z));
    float stride = std::min(0.16f * speed, 0.62f), rate = 2.2f + 1.5f * speed;
    if (p.mode == PlayerMode::Swim) { // lying in the water, kicking
        position.y += 1.0f;
        rotation = rotation * turn(1.05f, kX);
        position -= rotation * glm::vec3(0.0f, 0.5f, 0.0f);
        stride = 0.3f;
        rate = 5.0f + speed;
    } else if (p.mode == PlayerMode::Climb) {
        const LadderSpec& l = boat ? boat->spec().ladders[p.ladder % boat->spec().ladders.size()] : LadderSpec{};
        rotation = (boat ? boat->rotation : glm::quat(1, 0, 0, 0)) * turn(std::atan2(l.inward.x, l.inward.y), kY);
        stride = 0.45f;
        rate = l.rigging ? 3.0f * std::abs(p.velocity.y) : 7.0f;
        if (l.rigging) rotation = rotation * turn(std::atan(glm::length(l.lean)), kX);
    } else if (!p.grounded) {
        stride = 0.4f;
        rate = 0.0f;
    }
    float reach = 0.0f;
    if (p.mode == PlayerMode::Climb || p.carrying || ((p.tool == Tool::Shovel || p.tool == Tool::Map || p.tool == Tool::Bucket || p.tool == Tool::Spyglass || (p.tool == Tool::Hammer && p.acting)) && p.mode == PlayerMode::Walk)) reach = 1.0f;
    if (boat && p.station >= 0) { // faces the work, not where they look
        const StationSpec& s = boat->spec().stations[static_cast<size_t>(p.station) % boat->spec().stations.size()];
        rotation = boat->rotation * turn(s.facing, kY);
        stride = 0.0f;
        rate = 2.5f;
        reach = 1.0f;
    }
    float& phase = m_gait[sailor.id];
    phase = std::fmod(phase + rate * dt, glm::two_pi<float>());
    if (p.mode == PlayerMode::Walk && p.grounded) // a spring in the step, and breathing
        position += rotation * glm::vec3(0.0f, 0.09f * stride * std::abs(std::cos(phase)) + (stride < 0.05f ? 0.006f * std::sin(phase) : 0.0f), 0.0f);
    constexpr std::array kLooks{PropKind::Sailor, PropKind::SailorBandana, PropKind::SailorStraw, PropKind::SailorBeard};
    add(kLooks[sailor.id % kLooks.size()], position, rotation, {0.5f + reach, stride, std::fmod(0.05f + 0.381966f * sailor.id, 1.0f), phase});
}

} // namespace ocean
