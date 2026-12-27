#include "engine/characters/parts/Shapes.hpp"

// Hats sit on the hat line (hatLine): a plane that rises towards the forehead.
namespace ocean {

using namespace parts;

namespace {

const vec3 kUp = glm::normalize(vec3(0.0f, 1.0f, -0.259f)), kFront = glm::normalize(vec3(0.0f, 0.259f, 1.0f));
const glm::mat3 kHatAxes(vec3(1, 0, 0), kUp, kFront);
const vec3 kSeat{0.0f, 1.499f, 0.0f};
constexpr float kRound = 0.171f; // of the opening
constexpr vec2 kOval{0.975f, 1.035f};

vec3 hat(float x, float y, float z) { return kSeat + kHatAxes * vec3(x, y, z); }
vec3 rim(float angle, float r, float y) { return hat(r * kOval.x * std::sin(angle), y, r * kOval.y * std::cos(angle)); } // 0 = in front
const Bind kHead = to(J::Head);

std::vector<vec3> circle(float r, float y, int n = 36) {
    std::vector<vec3> line;
    for (int i = 0; i < n; ++i) line.push_back(rim(kTau * static_cast<float>(i) / static_cast<float>(n), r, y));
    return line;
}
void band(PartBuilder& b, float r, float y, float high, Look look) { b.lathe(kSeat, {{r - 0.004f, y - 0.5f * high}, {r, y - 0.45f * high}, {r, y + 0.45f * high}, {r - 0.004f, y + 0.5f * high}}, kHead, look, 32, kHatAxes, kOval); }

// A brim whose height and width can change on the way round, as a thin body with two sides
void brim(PartBuilder& b, const std::function<vec2(float angle, float out)>& shape, Look top, Look under, float thick = 0.005f) {
    for (const bool below : {false, true})
        b.sheet(44, 6, [&](float u, float v) {
            const vec2 s = shape(kTau * u, v);
            return rim(kTau * u, s.x, s.y - (below ? thick : 0.0f));
        }, kHead, below ? under : top);
    std::vector<vec3> edge;
    for (int i = 0; i < 48; ++i) {
        const float a = kTau * static_cast<float>(i) / 48.0f;
        const vec2 s = shape(a, 1.0f);
        edge.push_back(rim(a, s.x, s.y - 0.5f * thick));
    }
    b.tube(edge, {0.75f * thick}, kHead, top, 6, 1.0f, kUp, true);
}

void tricorn(PartBuilder& b) {
    const Look felt{P::Hat, W::Cloth}, lace{P::Metal, W::Metal, 1.1f};
    b.lathe(kSeat, {{kRound + 0.004f, -0.012f}, {kRound + 0.003f, 0.05f}, {kRound - 0.010f, 0.119f}, {kRound - 0.050f, 0.149f}, {0.06f, 0.160f}, {0.0f, 0.162f}}, kHead, felt, 32, kHatAxes, kOval);
    const auto shape = [](float a, float out) { // turned up between three corners: one in front, two behind
        const float corner = std::pow(0.5f + 0.5f * std::cos(3.0f * a), 2.2f), flat = glm::mix(0.36f, 1.0f, corner);
        return vec2(kRound + 0.002f + 0.135f * out * flat, 0.004f + 0.118f * std::pow(out, 1.3f) * (1.0f - 0.80f * corner));
    };
    brim(b, shape, felt, {P::Hat, W::Cloth, 0.85f}, 0.006f);
    std::vector<vec3> edge;
    for (int i = 0; i < 48; ++i) {
        const float a = kTau * static_cast<float>(i) / 48.0f;
        const vec2 s = shape(a, 1.0f);
        edge.push_back(rim(a, s.x, s.y - 0.003f));
    }
    b.tube(edge, {0.0065f}, kHead, lace, 6, 1.0f, kUp, true);
    b.ball(rim(0.62f, kRound + 0.052f, 0.075f), vec3(0.018f, 0.018f, 0.009f), kHead, {P::Metal, W::Metal, 1.2f}, 6);
}
void bandana(PartBuilder& b) {
    Sculpt s(P::Hat, W::Cloth);
    s.ball(body::kHeadCentre + vec3(0, 0.023f, -0.007f), {0.176f, 0.182f, 0.184f}, kHead, 0.0f);
    s.cut([](vec3 p) { return glm::dot(p - kSeat, kUp) + 0.020f; }, 0.008f);
    s.relief = [](vec3 p) { return 0.0020f * std::sin(60.0f * p.y + 70.0f * std::max(-p.z, 0.0f)) * glm::smoothstep(0.02f, -0.12f, p.z); };
    s.ball({0.0f, 1.462f, -0.190f}, {0.026f, 0.022f, 0.020f}, kHead, 0.008f);
    b.sculpt(s, 0.011f);
    for (const float x : {-1.0f, 1.0f}) // the ends of the knot
        b.sheet(4, 8, [=](float u, float v) { return vec3(x * (0.012f + 0.052f * v) + 0.030f * (u - 0.5f) * (0.5f + v), 1.460f - 0.125f * v, -0.196f - 0.034f * v + 0.012f * std::sin(5.0f * v)); },
                [](vec3 p) { return Weights::mix(Weights::to(J::Head), Weights::to(J::HairA), glm::smoothstep(1.46f, 1.38f, p.y)); }, {P::Hat, W::Cloth, 0.92f});
    b.tube(circle(0.180f, -0.013f), {0.0085f}, kHead, {P::Hat, W::Cloth, 0.86f}, 7, 1.4f, kUp, true);
}
void straw(PartBuilder& b) {
    const Look plait{P::Straw, W::Straw}, under{P::Straw, W::Straw, 0.72f};
    b.lathe(kSeat, {{kRound + 0.004f, -0.010f}, {kRound + 0.002f, 0.055f}, {kRound - 0.014f, 0.122f}, {kRound - 0.060f, 0.146f}, {0.05f, 0.154f}, {0.0f, 0.155f}}, kHead, plait, 32, kHatAxes, kOval);
    brim(b, [](float a, float out) { return vec2(kRound + 0.115f * out, 0.002f - 0.020f * out * out + 0.010f * out * std::sin(3.0f * a + 0.7f) - 0.014f * out * std::cos(a)); }, plait, under);
    band(b, kRound + 0.0075f, 0.020f, 0.034f, {P::Hat, W::Cloth});
}
void woolly(PartBuilder& b) {
    Sculpt s(P::Hat, W::Knit);
    s.ball(kSeat + kHatAxes * vec3(0, 0.030f, -0.006f), {0.180f, 0.160f, 0.190f}, kHead, 0.0f, kHatAxes);
    s.ball(kSeat + kHatAxes * vec3(0, 0.155f, -0.030f), {0.095f, 0.060f, 0.095f}, kHead, 0.05f, kHatAxes);
    s.cut([](vec3 p) { return glm::dot(p - kSeat, kUp) + 0.012f; }, 0.006f);
    s.relief = [](vec3 p) { return 0.0018f * std::sin(46.0f * std::atan2(p.x, p.z)) * glm::smoothstep(0.05f, 0.12f, glm::length(vec2(p.x, p.z))); };
    b.sculpt(s, 0.0105f);
    b.tube(circle(0.183f, 0.012f), {0.0155f}, kHead, {P::Hat, W::Knit, 0.88f}, 9, 1.7f, kUp, true);
}
void flatCap(PartBuilder& b) {
    Sculpt s(P::Hat, W::Checks);
    s.ball(hat(0, 0.050f, 0.004f), {0.196f, 0.060f, 0.206f}, kHead, 0.0f, kHatAxes);
    s.ball(hat(0, 0.030f, -0.010f), {0.186f, 0.128f, 0.190f}, kHead, 0.03f, kHatAxes);
    s.cut([](vec3 p) { return glm::dot(p - kSeat, kUp) + 0.014f; }, 0.006f);
    b.sculpt(s, 0.0112f);
    for (const bool below : {false, true})
        b.sheet(18, 5, [=](float u, float v) { const float a = glm::mix(-0.95f, 0.95f, u); return rim(a, kRound + 0.004f + 0.066f * v * std::cos(0.95f * a), 0.012f - 0.026f * v * v - (below ? 0.006f : 0.0f)); }, kHead, {P::Hat, W::Cloth, below ? 0.6f : 0.85f});
}
void headscarf(PartBuilder& b) { // tied under the chin
    Sculpt s(P::Hat, W::Cloth);
    s.ball(body::kHeadCentre + vec3(0, 0.020f, -0.012f), {0.178f, 0.184f, 0.186f}, kHead, 0.0f);
    s.cone({0, 1.40f, -0.080f}, {0, 1.27f, -0.075f}, 0.125f, 0.090f, [](vec3 p) { return trunk(p); }, 0.06f);
    s.cut([](vec3 p) { return std::max(p.y - 1.545f + 1.2f * p.x * p.x, 0.045f - 0.35f * (1.44f - p.y) - p.z); }, 0.012f);
    for (const float x : {-1.0f, 1.0f}) { // down the cheeks
        const Bind both = [](vec3 p) { return Weights::mix(Weights::to(J::Head), trunk(p), glm::smoothstep(1.36f, 1.26f, p.y) * 0.5f); };
        s.cone({0.158f * x, 1.470f, 0.030f}, {0.142f * x, 1.385f, 0.045f}, 0.022f, 0.026f, kHead, 0.03f);
        s.cone({0.142f * x, 1.385f, 0.045f}, {0.098f * x, 1.305f, 0.080f}, 0.026f, 0.024f, both, 0.02f);
        s.cone({0.098f * x, 1.305f, 0.080f}, {0.0f, 1.258f, 0.122f}, 0.024f, 0.013f, both, 0.02f);
    }
    s.relief = [](vec3 p) { return 0.0020f * std::sin(55.0f * p.y + 40.0f * p.z); };
    b.sculpt(s, 0.0112f);
    b.ball({0, 1.256f, 0.132f}, {0.017f, 0.014f, 0.013f}, kHead, {P::Hat, W::Cloth, 0.85f}, 6);
    for (const float x : {-1.0f, 1.0f}) b.sheet(3, 4, [=](float u, float v) { return vec3(x * (0.008f + 0.036f * v) + 0.024f * (u - 0.5f) * (0.4f + v), 1.252f - 0.058f * v, 0.138f + 0.004f * v); }, kHead, {P::Hat, W::Cloth, 0.95f});
}
void souwester(PartBuilder& b) {
    const Look oil{P::Hat, W::Leather};
    b.lathe(kSeat, {{kRound + 0.006f, -0.010f}, {kRound + 0.004f, 0.045f}, {kRound - 0.018f, 0.119f}, {kRound - 0.070f, 0.152f}, {0.04f, 0.164f}, {0.0f, 0.165f}}, kHead, oil, 32, kHatAxes, kOval);
    brim(b, [](float a, float out) { // short in front, long over the neck
        const float back = 0.5f - 0.5f * std::cos(a);
        return vec2(kRound + 0.004f + glm::mix(0.040f, 0.105f, back) * out, 0.004f - glm::mix(-0.012f, 0.085f, back) * out * out);
    }, oil, {P::Hat, W::Leather, 0.7f}, 0.006f);
}
void cook(PartBuilder& b) {
    Sculpt s(P::White, W::Cloth);
    s.ball(hat(0, 0.125f, -0.012f), {0.205f, 0.072f, 0.205f}, kHead, 0.0f, kHatAxes);
    s.cone(hat(0, 0.03f, 0), hat(0, 0.10f, 0), 0.150f, 0.160f, kHead, 0.03f);
    s.relief = [](vec3 p) { return 0.0045f * std::sin(17.0f * std::atan2(p.x, p.z)) * glm::smoothstep(0.04f, 0.12f, glm::length(vec2(p.x, p.z))) * glm::smoothstep(0.03f, 0.10f, glm::dot(p - kSeat, kUp)); };
    s.cut([](vec3 p) { return glm::dot(p - kSeat, kUp) + 0.004f; }, 0.004f);
    b.sculpt(s, 0.0125f);
    b.lathe(kSeat, {{kRound + 0.004f, -0.014f}, {kRound + 0.008f, -0.010f}, {kRound + 0.007f, 0.062f}, {kRound + 0.000f, 0.066f}}, kHead, {P::White, W::Cloth, 1.08f}, 32, kHatAxes, kOval);
}
void brimmed(PartBuilder& b) { // broad, of felt, one side pinned up, with a feather
    const Look felt{P::Hat, W::Cloth};
    b.lathe(kSeat, {{kRound + 0.004f, -0.010f}, {kRound - 0.002f, 0.060f}, {kRound - 0.020f, 0.136f}, {kRound - 0.050f, 0.154f}, {0.06f, 0.146f}, {0.0f, 0.140f}}, kHead, felt, 32, kHatAxes, kOval);
    brim(b, [](float a, float out) {
        const float up = std::pow(std::max(std::sin(a), 0.0f), 3.0f);
        return vec2(kRound + 0.120f * out * (1.0f - 0.55f * up), 0.002f + 0.115f * std::pow(out, 1.4f) * up - 0.016f * out * out * (1.0f - up));
    }, felt, {P::Hat, W::Cloth, 0.8f}, 0.006f);
    band(b, kRound + 0.0055f, 0.022f, 0.028f, {P::Leather, W::Leather});
    b.sheet(5, 12, [](float u, float v) { // the feather
        const vec3 spine = rim(1.35f - 1.15f * v, kRound + 0.012f + 0.018f * v, 0.040f + 0.155f * std::sin(1.35f * v));
        return spine + kHatAxes * vec3(0.0f, 0.044f * (u - 0.5f) * std::sin(kPi * std::min(v * 0.92f + 0.05f, 1.0f)), 0.012f * std::abs(u - 0.5f));
    }, kHead, {P::White, W::Hair, 1.15f});
}

} // namespace

void addHats(PartList& list) {
    const std::array<void (*)(PartBuilder&), 9> hats{tricorn, bandana, straw, woolly, flatCap, headscarf, souwester, cook, brimmed};
    for (size_t i = 0; i < hats.size(); ++i) list.push_back({"hat/" + std::to_string(i + 1), hats[i]});
}

} // namespace ocean
