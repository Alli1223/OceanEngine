#include "engine/boats/Boat.hpp"

#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat3x3.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kWater = 1025.0f, kGravity = 9.81f;
constexpr int kColumnsX = 6;
// Fore and aft: no pier post may slip in between the points of a long hull.
int columnsAlong(const HullShape& hull) { return std::max(16, 2 * static_cast<int>(std::ceil((hull.zMax() - hull.zMin()) / 4.2f))); }

BoatModel buildModel(const BoatType& type) {
    BoatModel m;
    m.volume = 0.0f;
    const HullShape& hull = type.hull;
    const float length = hull.zMax() - hull.zMin(), dz = length / static_cast<float>(columnsAlong(hull));
    float volume = 0.0f, wet = 0.0f, moment = 0.0f, depth = 0.0f, height = 0.0f;
    for (int i = 0; i < columnsAlong(hull); ++i) {
        const float z = hull.zMin() + dz * (static_cast<float>(i) + 0.5f);
        const HullSection s = hull.at(z);
        const float dx = 2.0f * s.halfBeam / kColumnsX;
        for (int j = 0; j < kColumnsX; ++j) {
            const float x = -s.halfBeam + dx * (static_cast<float>(j) + 0.5f);
            const float bottom = s.keel + (s.rim - s.keel) * std::pow(std::abs(x) / s.halfBeam, 1.0f / hull.fullness);
            const BoatModel::Column c{{x, bottom, z}, s.rim - bottom, dx * dz};
            m.columns.push_back(c);
            const float v = std::max(-bottom, 0.0f) * c.area; // displaced at rest
            volume += v;
            m.volume += c.height * c.area;
            moment += v * z;
            if (v > 0.0f) m.waterplane += c.area, wet += std::min(-bottom, 1.0f) * c.area;
        }
        depth = std::min(depth, s.keel);
        height = std::max(height, s.rim);
        m.halfBeam = std::max(m.halfBeam, s.halfBeam);
        m.keelPoints.emplace_back(0.0f, s.keel, z);
        if (i % 2 == 0)
            for (const float side : {1.0f, -1.0f}) {
                m.keelPoints.emplace_back(side * hull.halfWidth(z, 0.6f * s.keel), 0.6f * s.keel, z);
                // As wide as her rail, as if fenders hung there; the lower ones stay below the top of a pier.
                if (type.tender) m.sidePoints.emplace_back(side * s.halfBeam, 0.2f, z);
                else if (s.rim > 0.6f)
                    for (const float y : {0.6f, -0.8f})
                        if (y > s.keel) m.sidePoints.emplace_back(side * s.halfBeam, y, z);
            }
    }
    m.sidePoints.emplace_back(0.0f, type.tender ? 0.2f : 1.0f, hull.zMax() - 0.1f);
    if (type.tender) m.sidePoints.emplace_back(0.0f, 0.2f, hull.zMin() + 0.05f);
    m.draught = wet / m.waterplane;
    m.halfLength = 0.5f * length;
    m.lowest = depth;
    m.mass = kWater * volume;
    m.centreOfMass = {0.0f, type.centreOfMass, moment / volume}; // under the centre of buoyancy: floats level
    const float L = length, B = 2.0f * m.halfBeam, H = height - depth;
    // Solid box, plus the water that has to move along when it turns.
    m.inertia = m.mass / 12.0f * glm::vec3(1.15f * (L * L + H * H), 1.35f * (L * L + B * B), 1.7f * (B * B + H * H));
    return m;
}

} // namespace

const BoatModel& boatModel(uint16_t type) {
    static const std::vector<BoatModel> models = [] {
        std::vector<BoatModel> v;
        for (const BoatType& t : boatTypes()) v.push_back(buildModel(t));
        return v;
    }();
    return models[type];
}

bool overTheSide(const BoatType& type, glm::vec3 local, float margin) {
    const HullShape& h = type.hull;
    const float along = std::max(h.zMin() - local.z, local.z - h.zMax());
    const float z = std::clamp(local.z, h.zMin(), h.zMax());
    return std::max(along, std::abs(local.x) - h.at(z).halfBeam) > margin;
}

void appendHullBoxes(const BoatState& boat, std::vector<Solid>& out) {
    const HullShape& hull = boat.spec().hull;
    const int boxes = std::max(7, static_cast<int>((hull.zMax() - hull.zMin()) / 5.0f));
    const float dz = (hull.zMax() - hull.zMin()) / static_cast<float>(boxes);
    for (int i = 0; i < boxes; ++i) {
        const float z = hull.zMin() + dz * (static_cast<float>(i) + 0.5f);
        const HullSection s = hull.at(z);
        out.push_back({boat.toWorld({0.0f, 0.5f * (s.keel + s.rim), z}), {0.93f * s.halfBeam, 0.5f * (s.rim - s.keel), 0.5f * dz}, boat.heading()});
    }
}

glm::vec3 BoatState::velocityAt(glm::vec3 world) const {
    return velocity + glm::cross(spin, world - toWorld(boatModel(type).centreOfMass));
}
float BoatState::heading() const {
    const glm::vec3 f = rotation * glm::vec3(0, 0, 1);
    return std::atan2(f.x, f.z);
}

float bestSailAngle(const BoatState& boat, size_t sail, glm::vec2 wind) {
    const float most = boat.spec().sails[sail].maxAngle;
    return std::clamp(std::remainder(std::atan2(wind.x, wind.y) - boat.heading(), glm::two_pi<float>()), -most, most);
}
SailTrim sailTrim(const BoatState& boat, size_t sail, glm::vec2 wind) {
    const float best = bestSailAngle(boat, sail, wind), angle = boat.sails[sail].angle, from = std::atan2(wind.x, wind.y) - boat.heading();
    SailTrim t{.fill = std::max(std::cos(from - angle), 0.0f), .reach = std::max(std::cos(from - best), 0.0f)};
    t.set = (1.0f - glm::smoothstep(0.10f, 0.45f, std::abs(angle - best))) * glm::smoothstep(0.05f, 0.30f, t.reach);
    return t;
}

void stepBoat(BoatState& boat, const BoatEnvironment& env, float dt) {
    const BoatType& type = boat.spec();
    const BoatModel& model = boatModel(boat.type);
    const glm::mat3 R = glm::mat3_cast(boat.rotation);
    const glm::vec3 com = boat.toWorld(model.centreOfMass), up = R[1], port = R[0], bow = R[2];
    glm::vec3 force{0.0f, -model.mass * kGravity, 0.0f}, torque{0.0f};
    auto push = [&](glm::vec3 at, glm::vec3 f) {
        force += f;
        torque += glm::cross(at - com, f);
    };
    auto pointVelocity = [&](glm::vec3 at) { return boat.velocity + glm::cross(boat.spin, at - com); };

    // --- Water inside: she lies deeper, and past saving she loses her buoyancy, bow first
    const float flooded = std::min(boat.water, 1.0f), lost = glm::smoothstep(1.0f, 1.5f, boat.water);
    if (boat.water > 0.0f) {
        const Flood& f = type.flood;
        const glm::vec3 middle = boat.toWorld({0.0f, model.centreOfMass.y, 0.5f * (f.zMin + f.zMax) * (1.0f - lost) + 0.35f * lost * model.halfLength});
        push(middle, {0.0f, -kWater * kGravity * model.waterplane * f.settle * flooded, 0.0f});
    }
    const float lift = glm::mix(1.0f, (model.mass / kWater + model.waterplane * type.flood.settle) / model.volume, lost);

    // --- Water: sampled on a grid under the hull, applied column by column -----------------
    constexpr int kNx = 3, kNz = 8;
    std::array<SeaSample, kNx * kNz> water;
    const float zMin = type.hull.zMin(), zMax = type.hull.zMax();
    float shallowest = -1e9f;
    for (int i = 0; i < kNz; ++i)
        for (int j = 0; j < kNx; ++j) {
            const glm::vec3 p = boat.toWorld({model.halfBeam * static_cast<float>(j - 1), 0.0f,
                                              glm::mix(zMin, zMax, static_cast<float>(i) / (kNz - 1))});
            SeaSample& s = water[static_cast<size_t>(i * kNx + j)];
            s = env.sea.sample({p.x, p.z}, 1.5f * model.halfBeam);
            shallowest = std::max(shallowest, s.bed);
        }
    float submergedShare = 0.0f;
    for (const BoatModel::Column& c : model.columns) {
        const float gx = std::clamp(c.bottom.x / model.halfBeam + 1.0f, 0.0f, 1.999f), gz = std::clamp((c.bottom.z - zMin) / (zMax - zMin) * (kNz - 1), 0.0f, kNz - 1.001f);
        const int ix = static_cast<int>(gx), iz = static_cast<int>(gz);
        const float fx = gx - static_cast<float>(ix), fz = gz - static_cast<float>(iz);
        const auto at = [&](int x, int z) -> const SeaSample& { return water[static_cast<size_t>(z * kNx + x)]; };
        const float w00 = (1 - fx) * (1 - fz), w10 = fx * (1 - fz), w01 = (1 - fx) * fz, w11 = fx * fz;
        const float surface = at(ix, iz).height * w00 + at(ix + 1, iz).height * w10 + at(ix, iz + 1).height * w01 + at(ix + 1, iz + 1).height * w11;
        const glm::vec3 flow = at(ix, iz).velocity * w00 + at(ix + 1, iz).velocity * w10 + at(ix, iz + 1).velocity * w01 + at(ix + 1, iz + 1).velocity * w11;

        const glm::vec3 bottom = boat.toWorld(c.bottom);
        const float depth = std::clamp((surface - bottom.y) / std::max(up.y, 0.3f), 0.0f, c.height);
        if (depth <= 0.0f) continue;
        const glm::vec3 point = bottom + up * (0.5f * depth);
        push(point, {0.0f, lift * kWater * kGravity * c.area * depth, 0.0f});

        // Drag relative to the moving water: against heaving, rolling, pitching and drifting sideways.
        const float wet = std::min(depth, 1.0f);
        submergedShare += wet * c.area;
        // Deeper than she floats, she has to shove aside ever more water: the flare of the hull
        // lifts her, and the sea hits back when she drops into it.
        const float plunge = std::max(depth - std::max(-c.bottom.y, 0.0f) - 0.3f, 0.0f);
        const float sinking = flow.y - pointVelocity(point).y; // relative to the water
        const float closing = std::clamp(sinking, 0.0f, 4.0f);
        // Water pushed aside doesn't push back as hard on the way up, or waves would fling her into the air.
        const float flare = type.flare * glm::mix(0.5f, 1.0f, glm::smoothstep(-1.0f, 0.5f, sinking));
        push(point, {0.0f, (1.0f - lost) * kWater * c.area * (flare * kGravity * std::min(plunge, 2.2f) + type.slam * std::min(plunge, 1.0f) * closing * closing), 0.0f});
        const glm::vec3 slip = pointVelocity(point) - flow * glm::vec3(0.35f, 1.0f, 0.35f);
        const float sideways = glm::dot(slip, port);
        push(point, -kWater * c.area * wet * (2.3f * glm::dot(slip, up) * up + (0.9f * sideways + 0.55f * sideways * std::abs(sideways)) * port));
        // Hulls ride down the face of a wave.
        const glm::vec2 slope{(at(2, iz).height - at(0, iz).height) / (2.0f * model.halfBeam),
                              (at(ix, iz + 1).height - at(ix, iz).height) * (kNz - 1) / (zMax - zMin)};
        const glm::vec3 level{point.x, com.y, point.z}; // pushes, but doesn't heel
        push(level, -0.35f * kWater * kGravity * c.area * wet * (port * slope.x + bow * slope.y) * glm::vec3(1, 0, 1));
    }
    submergedShare = std::min(submergedShare / (model.waterplane * (type.tender ? model.draught : 1.0f)), 1.0f);

    // A heavy hull clings to the sea: she follows it down behind a crest instead of leaping off and crashing.
    float seaHeight = 0.0f, seaRise = 0.0f;
    for (const SeaSample& s : water) {
        seaHeight += s.height / static_cast<float>(water.size());
        seaRise += s.velocity.y / static_cast<float>(water.size());
    }
    const float near = 1.0f - glm::smoothstep(1.0f, 5.0f, std::abs(boat.position.y - seaHeight));
    force.y -= (1.0f - lost) * model.mass * type.heaveDamping * near * (boat.velocity.y - seaRise);

    // --- Sails and resistance ----------------------------------------------------------------
    const glm::vec3 ahead = glm::normalize(glm::vec3(bow.x, 0.0f, bow.z)), left{ahead.z, 0.0f, -ahead.x};
    const glm::vec3 wind{env.sea.windDirection().x, 0.0f, env.sea.windDirection().y};
    const float windPower = std::clamp(env.sea.windSpeed({boat.position.x, boat.position.z}) / 7.5f, 0.3f, 1.8f);
    force.y -= lost * model.mass * 1.5f * (boat.velocity.y + 1.8f); // down she goes, at her own pace
    const float maxDrive = model.mass * type.acceleration;
    const glm::vec2 blowing{wind.x, wind.z};
    const float sluggish = 1.0f - 0.35f * flooded;
    float drive = 0.0f;
    for (size_t i = 0; i < type.sails.size(); ++i) {
        const SailState& sail = boat.sails[i];
        const SailTrim trim = sailTrim(boat, i, blowing);
        const float filled = trim.fill;
        const float power = sluggish * maxDrive * type.sails[i].share * sail.lowered;
        const float forward = power * (type.drift + (1.0f - type.drift) * filled * windPower) * (1.0f + type.trimBonus * trim.set);
        drive += forward;
        push(com + ahead * 0.5f, ahead * forward);
        push(boat.toWorld(type.sails[i].mast * glm::vec3(1.0f, 0.55f, 1.0f)),
             left * (power * windPower * filled * type.heel * 4.0f * glm::dot(wind, left)));
    }
    const float speed = glm::dot(boat.velocity, ahead);
    const float topSpeed = type.topSpeed * (fitted(boat.refit, Refit::Copper) ? 1.18f : 1.0f);
    float resistance = 0.4f * speed / topSpeed + 0.6f * speed * std::abs(speed) / (topSpeed * topSpeed);
    if (type.tender && env.tow) resistance = std::clamp(resistance, -1.5f, 1.5f); // towed fast, she skims over the water
    push(com, -ahead * (maxDrive * submergedShare * resistance));

    // Oars: they push while the blades are in the water, and turn her on the spot
    bool rowing = false, seaward = false; // seaward: off the beach they push her along, but nobody rows up a hill
    if (type.tender && boat.aground > 0.0f) {
        const glm::vec3 n = env.world.normal(glm::vec2(com.x, com.z), 2.0f);
        const float way = boat.strokes[0].port + boat.strokes[0].starboard + boat.strokes[1].port + boat.strokes[1].starboard;
        seaward = (n.x * ahead.x + n.z * ahead.z) * way > 0.0f;
    }
    if (type.tender)
        for (Stroke& s : boat.strokes) {
            if ((s.idle += dt) > 0.05f) s.port *= std::exp(-6.0f * dt), s.starboard *= std::exp(-6.0f * dt), s.manned = s.manned && s.idle < 0.3f;
            const float hard = std::max(std::abs(s.port), std::abs(s.starboard));
            if (hard < 0.03f) continue;
            rowing = true;
            s.phase = std::remainder(s.phase + 4.4f * (0.4f + 0.6f * hard) * dt, glm::two_pi<float>());
            const float stroke = (0.45f + 1.10f * std::max(std::sin(s.phase), 0.0f) * 1.57f) * std::min(submergedShare * 2.0f + (seaward ? 1.0f : 0.0f), 1.0f);
            push({com.x, com.y, com.z}, ahead * (0.5f * (s.port + s.starboard) * maxDrive * stroke * (fitted(boat.refit, Refit::Oars) ? 1.3f : 1.0f) * (seaward ? 2.2f : 1.0f))); // off the beach they pole
            torque -= up * (model.inertia.y * (s.port - s.starboard) * type.turnRate * (fitted(boat.refit, Refit::Keel) ? 1.4f : 1.1f) * stroke);
            torque -= up * (model.inertia.y * 1.2f * glm::dot(boat.spin, up));
        }

    // Rudder: works with the flow past it, a little even at a crawl.
    const float bite = std::clamp(speed / (0.55f * type.topSpeed), -0.5f, 1.0f) + (drive > 0.0f && speed < 1.0f ? 0.15f : 0.0f);
    const float turning = glm::dot(boat.spin, up);
    // Bilge keels: water resists rolling and pitching more than the columns above can show.
    torque -= submergedShare * (port * (model.inertia.x * type.pitchDamping * glm::dot(boat.spin, port)) + bow * (model.inertia.z * type.rollDamping * (fitted(boat.refit, Refit::Keel) ? 1.8f : 1.0f) * glm::dot(boat.spin, bow)));
    torque += up * (model.inertia.y * submergedShare * ((-boat.wheel * type.turnRate * bite - turning) * 0.9f));

    // --- Anchor --------------------------------------------------------------------------------
    const glm::vec3 hawse = boat.toWorld(type.hawse);
    if (boat.cable > 0.0f || boat.dropping) {
        const float bed = env.world.height(glm::vec2(hawse.x, hawse.z));
        const float drop = std::max(hawse.y - bed, 0.0f);
        if (boat.dropping) {
            boat.cable += type.cableSpeed * dt;
            if (boat.cable >= drop) {
                boat.dropping = false;
                boat.holding = true;
                boat.anchor = {hawse.x, bed, hawse.z};
                boat.cable = type.hawse.y - bed + 1.5f; // measured in calm water, whatever wave she is on
            } else if (boat.cable >= type.maxCable) {
                boat.dropping = false; // too deep: it hangs there
            }
        }
        if (boat.holding) {
            if (boat.cable < type.hawse.y - boat.anchor.y - 0.5f) boat.holding = false; // hoisted off the bottom
            const glm::vec2 toAnchor{boat.anchor.x - hawse.x, boat.anchor.z - hawse.z};
            const float distance = glm::length(toAnchor), slack = 0.8f;
            const glm::vec3 v = pointVelocity(hawse);
            glm::vec3 pull = -model.mass * 0.7f * glm::vec3(v.x, 0.0f, v.z);
            if (distance > slack) {
                const glm::vec2 dir = toAnchor / distance;
                const float k = std::min(1.3f * (distance - slack), 5.0f);
                pull += model.mass * k * glm::vec3(dir.x, 0.0f, dir.y);
            }
            push({hawse.x, com.y, hawse.z}, pull);
            torque -= up * (model.inertia.y * 0.5f * turning);
            force -= model.mass * 0.35f * glm::vec3(boat.velocity.x, 0.0f, boat.velocity.z);
        }
    }

    // --- On a ship's rope ------------------------------------------------------------------------
    if (env.tow) {
        const glm::vec3 ring = boat.toWorld(type.ring), v = pointVelocity(ring);
        glm::vec3 pull{0.0f};
        if (env.tow->haul) { // walked along the ship's side
            const glm::vec3 to = *env.tow->haul - ring;
            const glm::vec2 way = glm::vec2(to.x, to.z) / std::max(glm::length(glm::vec2(to.x, to.z)), 1.0f);
            pull = 2.2f * (glm::vec3(2.2f * way.x, 0.0f, 2.2f * way.y) + (env.tow->velocity - v) * glm::vec3(1, 0, 1));
        } else {
            const glm::vec3 to = env.tow->post - ring;
            const float away = glm::length(to), stretch = away - env.tow->length;
            if (stretch > 0.0f && away > 1e-3f) pull = to / away * std::clamp(16.0f * stretch + 3.5f * glm::dot(env.tow->velocity - v, to / away), 0.0f, 35.0f);
        }
        push(ring, pull * model.mass);
        boat.strain += pull * (model.mass * dt);
        if (glm::length(pull) > 1.0f) boat.aground = 0.0f;
    }

    // --- Warped along ------------------------------------------------------------------------------
    if (env.warping) {
        const glm::vec2 to = env.warping->to - glm::vec2(boat.position.x, boat.position.z);
        const float far = glm::length(to);
        const glm::vec2 want = far > 1e-3f ? to / far * std::min(env.warping->speed, std::sqrt(0.2f * far) + 0.4f * std::min(far, 1.0f)) : glm::vec2(0.0f);
        glm::vec2 pull = 3.0f * (want - glm::vec2(boat.velocity.x, boat.velocity.z));
        if (const float hard = glm::length(pull); hard > 1.6f) pull *= 1.6f / hard;
        push(com, model.mass * glm::vec3(pull.x, 0.0f, pull.y));
        const float off = std::remainder(env.warping->heading - boat.heading(), glm::two_pi<float>());
        torque += up * (model.inertia.y * std::clamp(2.5f * (std::clamp(0.5f * off, -0.14f, 0.14f) - turning), -0.5f, 0.5f));
    }

    // --- Pushed off a beach ------------------------------------------------------------------------
    if (env.shove) {
        const glm::vec2 way = env.shove->way, v{boat.velocity.x, boat.velocity.z};
        const float pace = glm::dot(v, way), pull = std::clamp(3.0f * (env.shove->speed - pace), -7.0f, 2.2f); // held back with all they have where she would slide
        const glm::vec2 aside = v - way * pace, steady = way * pull - aside * std::min(3.0f, 4.0f / std::max(glm::length(aside), 1e-3f));
        push(com, model.mass * glm::vec3(steady.x, 0.0f, steady.y));
    }

    // --- Mooring lines ---------------------------------------------------------------------------
    for (size_t i = 0; i < type.cleats.size(); ++i) {
        MooringLine& line = boat.lines[i];
        if (!line.tied) continue;
        const glm::vec3 cleat = boat.toWorld(type.cleats[i]);
        const glm::vec2 across{line.post.x - cleat.x, line.post.z - cleat.z};
        const float flat = glm::length(across), drop = type.cleats[i].y - line.post.y; // in calm water: the lines give with the swell
        if (flat > 40.0f) { // she was taken elsewhere
            line = {};
            continue;
        }
        torque -= up * (model.inertia.y * 0.25f * turning);
        torque -= bow * (model.inertia.z * 1.5f * glm::dot(boat.spin, bow)); // lying against the pier steadies her
        const float stretch = std::sqrt(flat * flat + drop * drop) - line.length;
        // Hands on deck haul her in until she lies alongside, as long as they are strong enough.
        const float lead = std::clamp(glm::dot(across, glm::vec2(bow.x, bow.z)), -4.5f, 4.5f); // forward or aft
        const float snug = std::sqrt(drop * drop + 1.2f * 1.2f + lead * lead);
        if (line.length > snug && stretch < 0.12f) line.length = std::max(line.length - 0.7f * dt, snug);
        if (stretch <= 0.0f || flat < 1e-3f) continue;
        const glm::vec3 dir{across.x / flat, 0.0f, across.y / flat};
        const float leaving = -glm::dot(pointVelocity(cleat), dir);
        const float tension = std::min(3.0f * stretch + 0.8f * std::max(leaving, 0.0f), 4.0f);
        push({cleat.x, com.y, cleat.z}, dir * (model.mass * tension));
    }

    // --- Sea floor and docks: springs with friction ------------------------------------------------
    auto contact = [&](glm::vec3 at, glm::vec3 normal, float depth, float friction) {
        const glm::vec3 v = pointVelocity(at);
        const float vn = glm::dot(v, normal);
        const float press = std::max(model.mass * (12.0f * std::min(depth, 1.0f) - 1.6f * vn), 0.0f);
        const glm::vec3 slide = v - normal * vn;
        const float s = glm::length(slide);
        push(at, normal * press - (s > 1e-3f ? slide / s * std::min(friction * press, model.mass * 1.5f * s) : glm::vec3(0.0f)));
    };
    auto struck = [&](glm::vec3 local, float closing) {
        if (closing > boat.blow.speed) boat.blow = {local, closing};
    };
    bool grounded = false;
    const bool lifted = env.shove && glm::dot(glm::vec2(boat.velocity.x, boat.velocity.z), env.shove->way) < env.shove->speed; // they let her down again when she runs away from them
    if (shallowest > boat.position.y + model.keelPoints[0].y - 3.0f || shallowest > -4.0f)
        for (const glm::vec3& k : model.keelPoints) {
            const glm::vec3 p = boat.toWorld(k);
            const float bed = env.world.height(glm::vec2(p.x, p.z));
            if (p.y >= bed) continue;
            const glm::vec3 n = env.world.normal(glm::vec2(p.x, p.z), 1.0f);
            // What counts is how fast she runs up the slope, not that a swell sets her down on it.
            if (const float slope = glm::length(glm::vec2(n.x, n.z)); slope > 0.03f) struck(k, -glm::dot(pointVelocity(p), glm::vec3(n.x, 0.0f, n.z)) / slope);
            grounded = true;
            contact(p, n, bed - p.y, seaward || lifted ? 0.07f : 0.5f);
        }
    for (const Solid& solid : env.solids)
        for (const glm::vec3& k : model.sidePoints) {
            const glm::vec3 p = boat.toWorld(k);
            // What stands out of the water also holds off a ship that a swell lifts above it.
            if (p.y > solid.top() + (solid.top() > 0.5f ? 5.0f : 0.8f) || p.y < solid.bottom()) continue;
            const glm::vec2 q = solid.toLocal({p.x, p.z}), inside = glm::vec2(solid.half.x, solid.half.z) - glm::abs(q);
            if (inside.x <= 0.0f || inside.y <= 0.0f) continue;
            // Out towards the hull's centreline there, through that side of the box.
            const glm::vec3 middle = boat.toWorld({0.0f, k.y, 0.85f * k.z});
            const glm::vec2 centre = solid.toLocal({middle.x, middle.z});
            const bool alongX = std::abs(centre.x) - solid.half.x > std::abs(centre.y) - solid.half.z;
            const glm::vec2 n = solid.directionToWorld(alongX ? glm::vec2(centre.x < 0 ? -1 : 1, 0) : glm::vec2(0, centre.y < 0 ? -1 : 1));
            const float depth = alongX ? solid.half.x - (centre.x < 0 ? -q.x : q.x) : solid.half.z - (centre.y < 0 ? -q.y : q.y);
            struck(k, -glm::dot(pointVelocity(p), glm::vec3(n.x, 0.0f, n.y)));
            contact({p.x, glm::mix(com.y, p.y, 0.2f), p.z}, {n.x, 0.0f, n.y}, depth, 0.2f); // low down: shoves her, but hardly tips her over
        }

    if (type.tender) { // drawn up on the beach, she stays there until somebody takes the oars
        boat.aground = std::clamp(boat.aground + (grounded ? dt : -0.2f * dt), 0.0f, 1.0f);
        if (!rowing && boat.aground > 0.5f) {
            force -= model.mass * 8.0f * glm::vec3(boat.velocity.x, 0.0f, boat.velocity.z);
            torque -= up * (model.inertia.y * 8.0f * turning);
        }
    }

    // --- Integrate (semi-implicit Euler about the centre of mass) -----------------------------------
    boat.velocity += force / model.mass * dt;
    const glm::vec3 localTorque = glm::transpose(R) * torque;
    boat.spin += R * (localTorque / model.inertia) * dt;
    const float fastest = 25.0f, wildest = 3.0f;
    if (const float v = glm::length(boat.velocity); v > fastest) boat.velocity *= fastest / v;
    if (const float w = glm::length(boat.spin); w > wildest) boat.spin *= wildest / w;
    const glm::vec3 newCom = com + boat.velocity * dt;
    boat.rotation = glm::normalize(boat.rotation + glm::quat(0.0f, boat.spin.x, boat.spin.y, boat.spin.z) * boat.rotation * (0.5f * dt));
    boat.position = newCom - boat.rotation * model.centreOfMass;
}

void operateStation(BoatState& boat, const StationSpec& station, glm::vec2 axes, float dt) {
    const BoatType& type = boat.spec();
    switch (station.kind) {
    case StationKind::Helm: boat.wheel = std::clamp(boat.wheel + axes.x * type.wheelSpeed * dt, -1.0f, 1.0f); break;
    case StationKind::Sail: {
        SailState& sail = boat.sails[station.index];
        const SailSpec& spec = type.sails[station.index];
        sail.lowered = std::clamp(sail.lowered - axes.y * spec.hoistSpeed * dt, 0.0f, 1.0f); // forward = up
        sail.angle = std::clamp(sail.angle - axes.x * spec.turnSpeed * dt, -spec.maxAngle, spec.maxAngle);
        break;
    }
    case StationKind::Oars: {
        Stroke& s = boat.strokes[station.index];
        const float ease = 1.0f - std::exp(-9.0f * dt);
        if (std::abs(axes.x) + std::abs(axes.y) < 0.1f && std::abs(s.port) + std::abs(s.starboard) < 0.1f) s.phase = 0.0f; // ready for the next
        s.port += (std::clamp(axes.y + axes.x, -1.0f, 1.0f) - s.port) * ease;
        s.starboard += (std::clamp(axes.y - axes.x, -1.0f, 1.0f) - s.starboard) * ease;
        s.manned = true, s.idle = 0.0f;
        break;
    }
    case StationKind::Pump:
        if (std::abs(axes.y) < 0.3f) break;
        boat.pump += 5.0f * dt;
        if (boat.water < 1.0f) boat.water = std::max(boat.water - dt / type.flood.pumpSeconds, 0.0f);
        break;
    case StationKind::Cannon: {
        GunState& gun = boat.guns[station.index];
        const GunSpec& spec = type.guns[station.index];
        gun.traverse = std::clamp(gun.traverse + axes.x * spec.side * 0.16f * dt, -spec.maxTraverse, spec.maxTraverse); // to their right
        gun.elevation = std::clamp(gun.elevation + axes.y * 0.12f * dt, spec.lowest, spec.highest);
        break;
    }
    case StationKind::Anchor:
        if (axes.y < -0.5f && boat.cable <= 0.0f) boat.dropping = true; // let go
        else if (!boat.dropping) boat.cable = std::max(boat.cable - std::max(axes.y, 0.0f) * type.raiseSpeed * dt, 0.0f);
        break;
    }
}

BoatState extrapolateBoat(const BoatState& a, float dt) {
    BoatState s = a;
    const glm::vec3 origin = a.velocityAt(a.position);
    s.rotation = glm::normalize(a.rotation + glm::quat(0.0f, a.spin.x, a.spin.y, a.spin.z) * a.rotation * (0.5f * dt));
    s.position += origin * dt;
    return s;
}

BoatState interpolateBoats(const BoatState& a, const BoatState& b, float t, float dt) {
    BoatState s = t < 0.5f ? a : b;
    // Hermite: passes through both states with their velocities, so motion has no kinks.
    const float t2 = t * t, t3 = t2 * t;
    s.position = a.position * (2 * t3 - 3 * t2 + 1) + a.velocityAt(a.position) * ((t3 - 2 * t2 + t) * dt) + b.position * (3 * t2 - 2 * t3) +
                 b.velocityAt(b.position) * ((t3 - t2) * dt);
    s.rotation = glm::slerp(a.rotation, b.rotation, t);
    s.velocity = glm::mix(a.velocity, b.velocity, t);
    s.spin = glm::mix(a.spin, b.spin, t);
    s.wheel = glm::mix(a.wheel, b.wheel, t);
    s.cable = glm::mix(a.cable, b.cable, t);
    s.water = glm::mix(a.water, b.water, t);
    s.pump = glm::mix(a.pump, b.pump, t);
    if (a.trading.task == b.trading.task) {
        s.trading.aboard = glm::mix(a.trading.aboard, b.trading.aboard, t);
        s.trading.ashore = glm::mix(a.trading.ashore, b.trading.ashore, t);
    }
    for (size_t i = 0; i < kMaxSails; ++i) {
        s.sails[i].lowered = glm::mix(a.sails[i].lowered, b.sails[i].lowered, t);
        s.sails[i].angle = glm::mix(a.sails[i].angle, b.sails[i].angle, t);
    }
    for (size_t i = 0; i < kMaxRowers; ++i) {
        s.strokes[i].port = glm::mix(a.strokes[i].port, b.strokes[i].port, t);
        s.strokes[i].starboard = glm::mix(a.strokes[i].starboard, b.strokes[i].starboard, t);
        s.strokes[i].phase = a.strokes[i].phase + t * std::remainder(b.strokes[i].phase - a.strokes[i].phase, glm::two_pi<float>());
    }
    if (a.hang.ship == b.hang.ship) s.hang.out = glm::mix(a.hang.out, b.hang.out, t);
    if (a.tow.ship == b.tow.ship && a.tow.point == b.tow.point) s.tow.length = glm::mix(a.tow.length, b.tow.length, t);
    for (size_t i = 0; i < kMaxGuns; ++i) {
        s.guns[i].load = glm::mix(a.guns[i].load, b.guns[i].load, t);
        s.guns[i].traverse = glm::mix(a.guns[i].traverse, b.guns[i].traverse, t);
        s.guns[i].elevation = glm::mix(a.guns[i].elevation, b.guns[i].elevation, t);
    }
    return s;
}

} // namespace ocean
