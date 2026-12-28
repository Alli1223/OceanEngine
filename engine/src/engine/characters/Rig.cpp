#include "engine/characters/Rig.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::quat;
using glm::vec3;

namespace {

constexpr vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};

quat euler(vec3 degrees) {
    const vec3 r = glm::radians(degrees);
    return glm::angleAxis(r.y, kY) * glm::angleAxis(r.x, kX) * glm::angleAxis(r.z, kZ);
}
quat about(vec3 axis, float degrees) { return glm::angleAxis(glm::radians(degrees), axis); }

// Axes of a limb: along the bone, and towards where the joint bends
glm::mat3 frame(vec3 along, vec3 bend) {
    const vec3 y = glm::normalize(along);
    vec3 z = bend - y * glm::dot(bend, y);
    z = glm::dot(z, z) > 1e-8f ? glm::normalize(z) : glm::normalize(glm::cross(y, std::abs(y.x) < 0.9f ? kX : kZ));
    return {glm::cross(y, z), y, z};
}

struct Limb {
    vec3 middle, end;
    float beyond; // how far the target was out of reach
};
// Two bones from `root` to `target`, bending towards `pole`. Near full stretch it slows down, so nothing snaps straight.
Limb reachFor(vec3 root, vec3 target, float upper, float lower, vec3 pole) {
    vec3 d = target - root;
    const float wanted = std::max(glm::length(d), 1e-4f), most = upper + lower, soft = 0.03f * most, start = most - soft;
    const vec3 way = d / wanted;
    float length = wanted > start ? start + soft * (1.0f - std::exp(-(wanted - start) / soft)) : wanted;
    length = std::clamp(length, std::abs(upper - lower) + 0.02f, most * 0.9995f);
    const float along = (upper * upper - lower * lower + length * length) / (2.0f * length), out = std::sqrt(std::max(upper * upper - along * along, 0.0f));
    vec3 side = pole - way * glm::dot(pole, way);
    side = glm::dot(side, side) > 1e-8f ? glm::normalize(side) : glm::normalize(glm::cross(way, kX));
    return {root + way * along + side * out, root + way * length, std::max(wanted - most, 0.0f)};
}

} // namespace

Controls Controls::mirrored() const {
    Controls m = *this;
    std::swap(m.left, m.right);
    std::swap(m.leftLeg, m.rightLeg);
    m.hips.x = -m.hips.x;
    for (vec3* v : {&m.pelvis, &m.spine, &m.chest, &m.neck, &m.head}) v->y = -v->y, v->z = -v->z;
    m.face.gazeX = -m.face.gazeX;
    return m;
}

Controls blend(const Controls& from, const Controls& to, float t, const Share& share) {
    static const std::array<uint8_t, kControlCount> kPart = [] {
        std::array<uint8_t, kControlCount> part{};
        Controls c;
        const float* base = numbers(c).data();
        auto fill = [&](const float& first, size_t count, uint8_t who) { std::fill_n(part.begin() + (&first - base), count, who); };
        fill(c.hips.x, 12, 0), fill(c.neck.x, 6, 1);
        fill(c.left.hand.x, 9, 2), fill(c.right.hand.x, 9, 3), fill(c.leftLeg.foot.x, 14, 4), fill(c.face.brows, 6, 5);
        return part;
    }();
    const std::array<float, 6> weights{share.body, share.head, share.left, share.right, share.legs, share.face};
    Controls out = from;
    const auto a = numbers(out);
    const auto b = numbers(to);
    for (size_t i = 0; i < kControlCount; ++i) a[i] += (b[i] - a[i]) * t * weights[kPart[i]];
    return out;
}

Skeletal solve(const Controls& c, const Build& build, const Reach& reach, const Loose& loose) {
    using J = Joint;
    Skeletal out;
    auto hang = [&](J j, quat local) { // from its parent, turned by `local`
        const J parent = skeleton()[index(j)].parent;
        out[j] = {out.on(parent, bindOf(j)), out[parent].rotation * local};
    };
    out[J::Hips] = {bindOf(J::Hips) + c.hips, euler(c.pelvis)};
    hang(J::Spine, euler(c.spine));
    hang(J::Chest, euler(c.chest));
    hang(J::Neck, euler(c.neck));
    hang(J::Head, euler(c.head));
    const quat gaze = euler({-c.face.gazeY, c.face.gazeX, 0.0f});
    for (const BodySide s : kBothSides) {
        hang(sided(J::EyeL, s), gaze);
        out[sided(J::EyeL, s)].position += out[J::Head].rotation * (glm::smoothstep(0.7f, 1.0f, c.face.lids) * vec3(-0.012f * sign(s), 0.0f, -0.020f)); // shut: nothing shows past the corners of the lids
        hang(sided(J::LidL, s), about(kX, 62.0f * c.face.lids - 0.35f * c.face.gazeY));
        hang(sided(J::BrowL, s), about(kZ, sign(s) * (9.0f * c.face.brows - 16.0f * c.face.frown)));
        out[sided(J::BrowL, s)].position += out[J::Head].rotation * vec3(-0.004f * sign(s) * c.face.frown, 0.014f * c.face.brows - 0.009f * c.face.frown, 0.0f);
    }
    hang(J::Mouth, quat(1, 0, 0, 0)); // the lower lip and the chin go down, the corners stay
    out[J::Mouth].position += out[J::Head].rotation * vec3(0.0f, -0.040f * c.face.mouth, -0.006f * c.face.mouth);
    // Hair hangs down whatever the head does, as far as the head is not in the way
    const vec3 down = glm::conjugate(out[J::Head].rotation) * vec3(0, 1, 0);
    const float back = glm::degrees(std::atan2(down.z, std::max(down.y, 0.05f)));
    hang(J::HairA, euler(loose.hairA + vec3(std::clamp(0.65f * back, -10.0f, 60.0f), 0.0f, 0.0f)));
    hang(J::HairB, euler(loose.hairB + vec3(std::clamp(0.35f * back, -10.0f, 40.0f), 0.0f, 0.0f)));

    // --- Arms
    for (const BodySide s : kBothSides) {
        const float sg = sign(s);
        const vec3 mirror{sg, 1.0f, 1.0f};
        const Controls::Arm& arm = c.arm(s);
        vec3 target = out.on(J::Chest, arm.hand * mirror);
        const Hold& hold = reach.hands[static_cast<size_t>(s)];
        target = glm::mix(target, hold.at, hold.weight);

        // The collarbone goes up with the hand, and forward when it reaches out
        const J collar = sided(J::ClavicleL, s), upper = sided(J::UpperArmL, s), fore = sided(J::ForearmL, s), hand = sided(J::HandL, s);
        const quat chest = out[J::Chest].rotation;
        const vec3 local = glm::conjugate(chest) * (target - out.on(J::Chest, body::kShoulder * mirror));
        const float up = 26.0f * glm::smoothstep(-0.05f, 0.42f, local.y) + glm::degrees(arm.shrug / 0.13f), ahead = 16.0f * glm::smoothstep(0.15f, 0.45f, local.z) - 10.0f * glm::smoothstep(0.05f, 0.35f, -local.z);
        hang(collar, about(kY, -sg * ahead) * about(kZ, sg * up));
        hang(upper, quat(1, 0, 0, 0));
        out[upper].position += out[collar].rotation * vec3(sg * build.shoulders, 0.0f, 0.0f);
        const vec3 shoulder = out[upper].position;

        // The fist is wanted at the target, so the wrist comes to lie before it, in line with the forearm
        const vec3 toHand = target - shoulder;
        vec3 pole = glm::normalize(vec3(sg * 0.55f, -0.55f, -0.75f));
        const float raised = glm::smoothstep(0.10f, 0.45f, local.y);
        pole = glm::mix(pole, vec3(sg * 0.9f, -0.35f, 0.1f), raised);
        pole = chest * pole;
        if (glm::dot(toHand, toHand) > 1e-6f) pole = glm::angleAxis(glm::radians(sg * arm.elbow), glm::normalize(toHand)) * pole;
        const vec3 bindA = body::kUpperArmWay * mirror, bindF = glm::normalize(body::kArmWay * mirror), flex = -pole; // the elbow bends the forearm towards the thumb
        // Hand: hinge = towards the thumb, about which it bends; along the fingers; out of the palm, towards the body
        const vec3 hinge = frame(bindF, kZ)[2], palm = -sg * glm::cross(hinge, bindF);
        const quat turned = about(bindF, -sg * arm.wrist.y) * about(hinge, -sg * arm.wrist.x) * about(palm, sg * arm.wrist.z);
        const quat inFist = glm::quat_cast(glm::mat3(glm::cross(hinge, bindF), hinge, bindF));
        Limb limb = reachFor(shoulder, target, body::kUpperArm, body::kForearm + body::kPalm, pole);
        for (int round = 0;; ++round) { // the wrist comes to lie where the bent hand brings the fist to the target
            const vec3 a = limb.middle - shoulder, f = limb.end - limb.middle;
            out[upper].rotation = glm::quat_cast(frame(a, flex) * glm::transpose(frame(bindA, kZ)));
            out[fore] = {limb.middle, glm::quat_cast(frame(f, flex) * glm::transpose(frame(bindF, kZ)))};
            hang(hand, turned);
            if (hold.turned) out[hand].rotation = glm::normalize(*hold.turned * glm::conjugate(inFist));
            if (round == 3) break;
            limb = reachFor(shoulder, target - out[hand].rotation * (body::kPalm * bindF + 0.012f * palm), body::kUpperArm, body::kForearm, pole);
        }
        const float curl = -sg * (18.0f + 92.0f * arm.grip);
        hang(sided(J::FingersL, s), about(hinge, curl));
        hang(sided(J::ThumbL, s), about(bindF, -sg * 38.0f * arm.grip) * about(hinge, -sg * 30.0f * arm.grip));
        const vec3 fist = bindOf(hand) + body::kPalm * bindF + 0.012f * palm;
        out.grips[static_cast<size_t>(s)] = {out.on(hand, fist), out[hand].rotation * inFist};
    }

    // --- Legs
    float forward = -1e9f, backward = 1e9f;
    for (const BodySide s : kBothSides) {
        const float sg = sign(s);
        const vec3 mirror{sg, 1.0f, 1.0f};
        const Controls::Leg& leg = c.leg(s);
        const J thigh = sided(J::ThighL, s), shin = sided(J::ShinL, s), foot = sided(J::FootL, s);
        hang(thigh, quat(1, 0, 0, 0));
        // The sole turns over the ball when the heel is up, over the heel when the toes are
        const float over = body::kBall * glm::smoothstep(0.0f, 6.0f, leg.pitch) - body::kHeel * glm::smoothstep(0.0f, 6.0f, -leg.pitch);
        const quat sole = about(kY, sg * leg.splay) * about(kX, leg.pitch), flat = about(kY, sg * leg.splay);
        const vec3 at = leg.foot * mirror, ankle = at + flat * vec3(0, 0, over) + sole * vec3(0.0f, body::kAnkle, -over);
        const float higher = reach.ground[static_cast<size_t>(s)];
        const vec3 onGround = ankle + vec3(0.0f, higher, 0.0f), withHips = out.on(J::Hips, ankle);
        const vec3 target = glm::mix(onGround, withHips, leg.free);
        const quat hips = out[J::Hips].rotation, stands = glm::slerp(sole, hips * sole, leg.free);
        vec3 knees = glm::mix(vec3(0, 0, 1), hips * vec3(0, 0, 1), std::max(leg.free, 0.35f));
        const vec3 root = out[thigh].position;
        knees = about(kY, sg * 0.6f * leg.splay) * knees;
        if (leg.knee != 0.0f) knees = glm::angleAxis(glm::radians(sg * leg.knee), -glm::normalize(target - root)) * knees;
        const Limb limb = reachFor(root, target, body::kThigh, body::kShin, knees);
        out.stretch = std::max(out.stretch, limb.beyond);
        const vec3 a = limb.middle - root, f = limb.end - limb.middle;
        out[thigh].rotation = glm::quat_cast(frame(a, knees) * glm::transpose(frame(-kY, kZ)));
        out[shin] = {limb.middle, glm::quat_cast(frame(f, knees) * glm::transpose(frame(-kY, kZ)))};
        out[foot] = {limb.end, stands};
        hang(sided(J::ToesL, s), about(kX, -std::clamp(leg.pitch, 0.0f, 48.0f) * (1.0f - leg.free)));
        const vec3 swung = glm::conjugate(hips) * a;
        const float swing = glm::degrees(std::atan2(swung.z, std::max(-swung.y, 0.02f)));
        forward = std::max(forward, swing), backward = std::min(backward, swing);
    }
    // Skirts are pushed by whichever leg is further out
    hang(J::SkirtF, about(kX, -std::clamp(0.92f * forward, -8.0f, 84.0f)) * euler(loose.skirt));
    hang(J::SkirtB, about(kX, -std::clamp(0.92f * backward, -60.0f, 78.0f)) * euler(loose.skirt));
    return out;
}

std::array<SkinMatrix, kJointCount> skinMatrices(const Skeletal& pose, const Build& build) {
    using J = Joint;
    std::array<glm::mat3, kJointCount> shape;
    shape.fill(glm::mat3(1.0f));
    auto thick = [&](J j, vec3 along, float k) { // thicker, but no longer
        along = glm::normalize(along);
        shape[index(j)] = glm::mat3(k) + (1.0f - k) * glm::outerProduct(along, along);
    };
    auto trunk = [&](J j, float x, float z) { shape[index(j)] = glm::mat3(vec3(x, 0, 0), vec3(0, 1, 0), vec3(0, 0, z)); };
    const float girth = build.girth, belly = build.belly;
    trunk(J::Hips, girth * build.hips * glm::mix(1.0f, belly, 0.5f), girth * glm::mix(1.0f, build.hips, 0.6f) * glm::mix(1.0f, belly, 0.6f));
    trunk(J::Spine, girth * build.waist * glm::mix(1.0f, belly, 0.8f), girth * glm::mix(1.0f, build.waist, 0.7f) * belly);
    trunk(J::Chest, girth + build.shoulders * 2.0f, girth);
    for (const J j : {J::SkirtF, J::SkirtB}) shape[index(j)] = shape[index(J::Hips)];
    for (const J j : {J::Head, J::EyeL, J::EyeR, J::LidL, J::LidR, J::BrowL, J::BrowR, J::Mouth, J::HairA, J::HairB}) shape[index(j)] = glm::mat3(build.head);
    trunk(J::Neck, glm::mix(1.0f, girth, 0.6f), glm::mix(1.0f, girth, 0.6f));
    for (const BodySide s : kBothSides) {
        const vec3 mirror{sign(s), 1.0f, 1.0f};
        thick(sided(J::UpperArmL, s), body::kUpperArmWay * mirror, build.limbs);
        thick(sided(J::ForearmL, s), body::kArmWay * mirror, build.limbs);
        thick(sided(J::ThighL, s), kY, glm::mix(1.0f, build.limbs, 0.8f));
        thick(sided(J::ShinL, s), kY, glm::mix(1.0f, build.limbs, 0.7f));
    }
    std::array<SkinMatrix, kJointCount> out;
    const vec3 headBind = bindOf(J::Head);
    for (size_t j = 0; j < kJointCount; ++j) {
        const glm::mat3 m = glm::mat3_cast(pose.bones[j].rotation) * shape[j];
        vec3 at = pose.bones[j].position;
        // What sits on the head moves out as the head grows
        if ((j >= index(J::EyeL) && j <= index(J::Mouth)) || j == index(J::HairA) || j == index(J::HairB)) at += pose[J::Head].rotation * ((build.head - 1.0f) * (skeleton()[j].bind - headBind));
        const vec3 t = at - m * skeleton()[j].bind;
        for (int r = 0; r < 3; ++r) {
            for (int k = 0; k < 3; ++k) out[j].rows[r][k] = m[k][r];
            out[j].rows[r][3] = t[r];
        }
    }
    return out;
}

vec3 transformed(const SkinMatrix& m, vec3 p) {
    vec3 out;
    for (int r = 0; r < 3; ++r) out[r] = m.rows[r][0] * p.x + m.rows[r][1] * p.y + m.rows[r][2] * p.z + m.rows[r][3];
    return out;
}

} // namespace ocean
