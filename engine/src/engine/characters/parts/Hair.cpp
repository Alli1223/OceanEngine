#include "engine/characters/parts/Shapes.hpp"

#include <format>
#include <functional>

// Hair and beards, in locks rather than strands. Every hair style has a second version that
// fits under a hat (PartBuilder::tuck). Long hair hangs from the joints HairA and HairB.
namespace ocean {

using namespace parts;

namespace {

const vec3 kSkull = body::kHeadCentre + vec3(0, 0.022f, -0.006f), kSkullRadii{0.158f, 0.166f, 0.166f};

vec3 onSkull(float turn, float up, float out) { // degrees: 0 = the front, 90 = left; up from the ears
    const float a = glm::radians(turn), h = glm::radians(up);
    return kSkull + (kSkullRadii + out) * vec3(std::sin(a) * std::cos(h), std::sin(h), std::cos(a) * std::cos(h));
}

Weights hanging(vec3 p) { // from the back of the head down
    const float a = glm::smoothstep(1.42f, 1.33f, p.y), b = glm::smoothstep(1.27f, 1.15f, p.y);
    return Weights{}.add(Weights::to(J::Head), 1.0f - a).add(Weights::to(J::HairA), a * (1.0f - b)).add(Weights::to(J::HairB), a * b);
}
Weights besideFace(vec3 p) { // locks at the sides swing half as much
    return Weights::mix(Weights::to(J::Head), hanging(p), 0.55f);
}

Sculpt hairOf() { return Sculpt(P::Hair, W::Hair); }

// The cap all styles start from: `thick` metres on the skull, down to `nape`, with the face left free up to `line`
void cap(Sculpt& s, float thick, float nape, float line = 1.553f, float sideburn = 1.40f) {
    s.ball(kSkull + vec3(0, 0.002f, -0.004f), kSkullRadii + thick, to(J::Head), 0.0f);
    s.cone({0, nape + 0.03f, -0.120f}, {0, 1.45f, -0.105f}, 0.055f + thick, 0.060f + thick, to(J::Head), 0.05f);
    s.cut([=](vec3 p) { // the face: a window with an arched top, and room for the ears
        const float side = glm::smoothstep(0.075f, 0.150f, std::abs(p.x));
        const float top = line - 0.022f * (std::abs(p.x) / 0.10f) * (std::abs(p.x) / 0.10f) - (line - sideburn) * side * 0.35f;
        const float front = 0.046f + 0.10f * glm::smoothstep(top - 0.05f, top + 0.02f, p.y) - 0.012f * side;
        return std::max(p.y - top, front - p.z) * 0.8f;
    }, 0.012f);
    s.cut([=](vec3 p) { return p.y - glm::mix(sideburn, nape, glm::smoothstep(0.02f, -0.06f, p.z)); }, 0.014f);
    for (const float x : {-1.0f, 1.0f}) s.cutBall({0.172f * x, 1.428f, 0.004f}, {0.030f, 0.044f, 0.036f}, 0.012f);
}

float strands(vec3 p, float depth, float count = 34.0f) { // grooves running down from the crown
    const vec3 d = p - kSkull;
    const float a = std::atan2(d.x, d.z + 0.03f);
    return depth * glm::smoothstep(0.03f, 0.10f, glm::length(vec2(d.x, d.z + 0.03f))) * std::sin(count * a + 2.0f * std::sin(9.0f * p.y + 3.0f * a));
}

void lock(Sculpt& s, std::initializer_list<vec3> way, float from, float to_, const Bind& bind, float melt = 0.012f) {
    const std::vector<vec3> p(way);
    const auto n = static_cast<float>(p.size() - 1);
    for (size_t i = 0; i + 1 < p.size(); ++i) s.cone(p[i], p[i + 1], glm::mix(from, to_, static_cast<float>(i) / n), glm::mix(from, to_, static_cast<float>(i + 1) / n), bind, i ? 0.004f : melt);
}

void cropped(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.010f, 1.375f);
    b.sculpt(s, 0.0105f);
}
void parted(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.017f, 1.365f);
    const Bind head = to(J::Head);
    lock(s, {onSkull(28, 62, 0.016f), onSkull(-2, 48, 0.034f), onSkull(-34, 38, 0.034f), onSkull(-62, 26, 0.022f)}, 0.030f, 0.024f, head, 0.03f);
    lock(s, {onSkull(30, 70, 0.016f), onSkull(-20, 66, 0.030f), onSkull(-60, 48, 0.026f), onSkull(-84, 30, 0.018f)}, 0.030f, 0.026f, head, 0.03f);
    lock(s, {onSkull(34, 60, 0.012f), onSkull(56, 44, 0.020f), onSkull(74, 28, 0.016f)}, 0.024f, 0.020f, head, 0.03f);
    s.relief = [](vec3 p) { return 0.0022f * std::sin(150.0f * p.y + 45.0f * p.x + 30.0f * p.z); };
    b.sculpt(s, 0.0100f);
}
void tousled(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.016f, 1.350f);
    const Bind head = to(J::Head);
    const std::array<std::array<float, 4>, 15> tufts{{{0, 50, 14, 26}, {-26, 48, -44, 24}, {26, 50, 48, 28}, {-8, 72, 20, 54}, {40, 70, 70, 52}, {-46, 68, -80, 50}, {-62, 40, -76, 16}, {64, 40, 80, 18}, {96, 56, 116, 34}, {-98, 56, -120, 34}, {140, 60, 160, 36}, {-144, 60, -164, 38}, {180, 34, 186, 8}, {130, 26, 138, 0}, {-130, 26, -140, 0}}};
    for (const auto& t : tufts) lock(s, {onSkull(t[0], t[1], 0.010f), onSkull(0.5f * (t[0] + t[2]), 0.5f * (t[1] + t[3]), 0.034f), onSkull(t[2], t[3], 0.036f)}, 0.030f, 0.009f, head, 0.016f);
    b.sculpt(s, 0.0098f);
}
void swept(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.018f, 1.330f, 1.572f);
    const Bind head = to(J::Head);
    for (const float x : {-44.0f, -22.0f, 0.0f, 22.0f, 44.0f}) lock(s, {onSkull(x, 50, 0.012f), onSkull(1.5f * x, 74, 0.032f), onSkull(180.0f - x, 62, 0.032f), onSkull(180.0f - 0.8f * x, 20, 0.022f), onSkull(180.0f - 0.7f * x, -14, 0.016f)}, 0.028f, 0.020f, head, 0.02f);
    s.relief = [](vec3 p) { return 0.0025f * std::sin(165.0f * p.x); };
    b.sculpt(s, 0.0100f);
}
void curls(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.030f, 1.335f, 1.560f, 1.41f);
    s.ball(kSkull + vec3(0, 0.040f, -0.028f), {0.186f, 0.172f, 0.176f}, to(J::Head), 0.03f);
    s.cut([](vec3 p) { return std::max(p.y - 1.550f + 2.2f * p.x * p.x, 0.070f - p.z); }, 0.02f);
    s.relief = [](vec3 p) { return 0.0075f * std::sin(78.0f * p.x) * std::sin(78.0f * p.y + 1.0f) * std::sin(78.0f * p.z + 2.0f) - 0.002f; };
    b.sculpt(s, 0.0100f);
}
void bowl(PartBuilder& b) {
    Sculpt s = hairOf();
    s.ball(kSkull + vec3(0, 0.004f, -0.004f), kSkullRadii + 0.024f, to(J::Head), 0.0f);
    s.cut([](vec3 p) { return p.y - glm::mix(1.425f, 1.520f, glm::smoothstep(-0.02f, 0.10f, p.z)); }, 0.012f);
    s.relief = [](vec3 p) { return strands(p, 0.0020f, 40.0f); };
    b.sculpt(s, 0.0100f);
}
void bob(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.022f, 1.300f, 1.560f, 1.30f);
    const Bind side = besideFace;
    for (const float x : {-1.0f, 1.0f}) {
        lock(s, {onSkull(70 * x, 40, 0.016f), {0.178f * x, 1.43f, 0.030f}, {0.176f * x, 1.35f, 0.044f}, {0.156f * x, 1.292f, 0.052f}}, 0.034f, 0.026f, side, 0.03f);
        lock(s, {onSkull(112 * x, 30, 0.016f), {0.168f * x, 1.40f, -0.060f}, {0.158f * x, 1.30f, -0.055f}}, 0.042f, 0.034f, side, 0.03f);
        lock(s, {onSkull(16 * x, 58, 0.010f), onSkull(44 * x, 42, 0.026f), onSkull(66 * x, 22, 0.024f)}, 0.024f, 0.022f, to(J::Head), 0.03f);
    }
    lock(s, {onSkull(180, 24, 0.012f), {0, 1.38f, -0.172f}, {0, 1.295f, -0.140f}}, 0.056f, 0.044f, hanging, 0.03f);
    s.relief = [](vec3 p) { return strands(p, 0.0022f, 36.0f); };
    b.sculpt(s, 0.0102f);
}
void longHair(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.020f, 1.310f, 1.562f, 1.36f);
    const Bind side = besideFace;
    for (const float x : {-1.0f, 1.0f}) {
        lock(s, {onSkull(12 * x, 62, 0.010f), onSkull(44 * x, 44, 0.026f), {0.170f * x, 1.440f, 0.050f}, {0.172f * x, 1.33f, 0.046f}, {0.150f * x, 1.20f, 0.062f}, {0.126f * x, 1.10f, 0.100f}}, 0.024f, 0.017f, side, 0.03f);
        lock(s, {onSkull(116 * x, 30, 0.012f), {0.150f * x, 1.36f, -0.082f}, {0.126f * x, 1.18f, -0.128f}, {0.092f * x, 1.03f, -0.146f}}, 0.044f, 0.022f, hanging, 0.03f);
    }
    lock(s, {onSkull(180, 24, 0.010f), {0, 1.35f, -0.165f}, {0, 1.17f, -0.150f}, {0, 0.985f, -0.150f}}, 0.058f, 0.026f, hanging, 0.04f);
    s.relief = [](vec3 p) { return p.y > 1.34f ? strands(p, 0.0024f, 32.0f) : 0.0024f * std::sin(120.0f * p.x + 6.0f * std::sin(14.0f * p.y)); };
    b.sculpt(s, 0.0104f);
}
void tiedBack(PartBuilder& b, const std::function<void(Sculpt&)>& tail) {
    Sculpt s = hairOf();
    cap(s, 0.014f, 1.350f, 1.560f);
    tail(s);
    s.relief = [](vec3 p) { return p.y > 1.40f && p.z > -0.16f ? 0.0022f * std::sin(130.0f * p.y + 60.0f * std::abs(p.x)) : 0.0020f * std::sin(120.0f * p.x + 20.0f * p.y); };
    b.sculpt(s, 0.0100f);
}
void ponytail(PartBuilder& b) {
    tiedBack(b, [](Sculpt& s) {
        s.cone({0, 1.505f, -0.165f}, {0, 1.500f, -0.200f}, 0.026f, 0.024f, to(J::Head), 0.012f);
        lock(s, {{0, 1.500f, -0.200f}, {0, 1.455f, -0.240f}, {0, 1.330f, -0.235f}, {0, 1.190f, -0.200f}, {0, 1.090f, -0.190f}}, 0.030f, 0.010f, hanging, 0.01f);
        s.ball({0, 1.36f, -0.236f}, {0.040f, 0.090f, 0.032f}, hanging, 0.03f);
    });
    b.tube({{-0.001f, 1.503f, -0.182f}, {0.0f, 1.500f, -0.196f}}, {0.031f}, to(J::Head), {P::Leather, W::Leather, 1.2f}, 12);
}
void braid(PartBuilder& b) {
    tiedBack(b, [](Sculpt& s) {
        for (int i = 0; i < 9; ++i) {
            const float y = 1.385f - 0.044f * static_cast<float>(i), x = i % 2 ? 0.012f : -0.012f, r = 0.031f - 0.0014f * static_cast<float>(i);
            s.ball({x, y, -0.166f + 0.010f * std::min(static_cast<float>(i), 3.0f)}, {r, 0.030f, 0.024f}, hanging, 0.006f, glm::mat3(glm::normalize(vec3(1, i % 2 ? -0.5f : 0.5f, 0)), glm::normalize(vec3(i % 2 ? 0.5f : -0.5f, 1, 0)), vec3(0, 0, 1)));
        }
        lock(s, {{0, 0.995f, -0.137f}, {0, 0.930f, -0.140f}}, 0.018f, 0.008f, hanging, 0.004f);
    });
    b.tube({{0, 1.004f, -0.137f}, {0, 0.990f, -0.137f}}, {0.021f}, hanging, {P::Neck, W::Cloth}, 10);
}
void bun(PartBuilder& b) {
    tiedBack(b, [](Sculpt& s) {
        s.ball({0, 1.590f, -0.150f}, {0.062f, 0.056f, 0.056f}, to(J::Head), 0.012f);
        for (const float x : {-1.0f, 1.0f}) lock(s, {onSkull(66 * x, 26, 0.008f), {0.164f * x, 1.42f, 0.070f}, {0.158f * x, 1.355f, 0.078f}}, 0.009f, 0.004f, besideFace, 0.01f);
    });
    b.tube({{0.062f, 1.625f, -0.190f}, {-0.070f, 1.560f, -0.120f}}, {0.0045f, 0.0030f}, to(J::Head), {P::Leather, W::Plain, 1.8f}, 6);
}
void locks(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.016f, 1.350f, 1.560f);
    for (int i = 0; i < 17; ++i) {
        const float turn = 48.0f + 264.0f * static_cast<float>(i) / 16.0f, a = glm::radians(turn), sx = std::sin(a), sz = std::cos(a);
        const float low = 1.10f + 0.06f * std::sin(3.7f * static_cast<float>(i)), out = 0.012f * std::sin(5.1f * static_cast<float>(i));
        const Bind bind = sz > 0.1f ? Bind(besideFace) : Bind(hanging);
        lock(s, {onSkull(turn, 52, 0.010f), onSkull(turn, 18, 0.020f), {(0.172f + out) * sx, 1.36f, 0.168f * sz - 0.010f}, {(0.150f + out) * sx, low + 0.10f, 0.160f * sz - 0.018f}, {(0.140f + out) * sx, low, 0.158f * sz - 0.018f}}, 0.0175f, 0.0110f, bind, 0.012f);
    }
    s.relief = [](vec3 p) { return 0.0022f * std::sin(210.0f * p.y); };
    b.sculpt(s, 0.0098f);
}
void crest(PartBuilder& b) {
    Sculpt s = hairOf();
    cap(s, 0.004f, 1.375f);
    for (int i = 0; i < 7; ++i) {
        const float turn = 0.0f, up = 50.0f + 25.0f * static_cast<float>(i), len = 0.075f * std::sin(kPi * (0.22f + 0.11f * static_cast<float>(i)));
        const vec3 root = onSkull(turn, up, 0.0f), out = glm::normalize(root - kSkull);
        lock(s, {root, root + out * 0.55f * len, root + out * len + vec3(0, 0, -0.02f)}, 0.026f, 0.010f, to(J::Head), 0.016f);
    }
    b.sculpt(s, 0.0100f);
}

// --- Beards. The chin takes them along
Weights chin(vec3 p) { return Weights::mix(Weights::to(J::Head), Weights::to(J::Mouth), 0.75f * glm::smoothstep(1.380f, 1.335f, p.y) * glm::smoothstep(0.0f, 0.08f, p.z)); }

void beard(PartBuilder& b, float thick, float length, float sides, float relief) { // along the jaw
    Sculpt s = hairOf();
    s.ball({0, 1.386f, 0.040f}, vec3(0.112f, 0.094f, 0.116f) + thick, chin, 0.0f);
    s.ball({0, 1.316f, 0.114f}, vec3(0.040f, 0.030f, 0.034f) + thick, chin, 0.045f);
    for (const float x : {-1.0f, 1.0f}) s.cone({0.150f * x, sides, 0.030f}, {0.110f * x, 1.350f, 0.085f}, 0.014f + thick, 0.022f + thick, chin, 0.04f);
    if (length > 0.0f) s.cone({0, 1.315f, 0.100f}, {0, 1.300f - length, 0.118f}, 0.066f + thick, 0.020f, chin, 0.05f);
    s.cut([=](vec3 p) { // cheeks and mouth stay free
        const float edge = 1.392f + 0.72f * std::max(std::abs(p.x) - 0.062f, 0.0f);
        return edge - p.y; // inside the cut above it
    }, 0.010f);
    s.cut([](vec3 p) { return p.z - 0.012f; }, 0.02f);
    s.cutBall({0, 1.360f, 0.170f}, {0.050f, 0.021f, 0.060f}, 0.010f);
    if (relief > 0.0f) s.relief = [=](vec3 p) { return relief * std::sin(150.0f * p.x + 8.0f * std::sin(40.0f * p.y)); };
    b.sculpt(s, 0.0088f);
}
void moustache(PartBuilder& b, float thick, float width, float droop, float curl) {
    Sculpt s = hairOf();
    for (const float x : {-1.0f, 1.0f}) {
        const vec3 a = onFace(0.006f * x, 1.3860f, 0.004f), m = onFace(0.55f * width * x, 1.3830f, 0.005f), e = onFace(width * x, 1.379f - droop, 0.005f);
        lock(s, {a, m, e}, thick, 0.45f * thick, to(J::Head), 0.004f);
        if (curl > 0.0f) lock(s, {e, e + vec3(0.016f * x, 0.006f, 0.004f), e + vec3(0.024f * x, 0.006f + curl, 0.004f)}, 0.45f * thick, 0.0025f, to(J::Head), 0.003f);
    }
    s.relief = [](vec3 p) { return 0.0010f * std::sin(260.0f * p.x + 150.0f * p.y); };
    b.sculpt(s, 0.0062f);
}
void goatee(PartBuilder& b) {
    Sculpt s = hairOf();
    s.ball(onFace(0, 1.318f, 0.0f), {0.034f, 0.030f, 0.020f}, chin, 0.0f);
    s.cone({0, 1.310f, 0.140f}, {0, 1.262f, 0.158f}, 0.026f, 0.008f, chin, 0.02f);
    b.sculpt(s, 0.0074f);
}

} // namespace

void addHair(PartList& list) {
    const std::array<void (*)(PartBuilder&), 13> styles{cropped, parted, tousled, swept, curls, bowl, bob, longHair, ponytail, braid, bun, locks, crest};
    for (size_t i = 0; i < styles.size(); ++i) {
        list.push_back({std::format("hair/{}", i + 1), styles[i]});
        list.push_back({std::format("hair/{}+hat", i + 1), [make = styles[i]](PartBuilder& b) { make(b), b.tuck(); }});
    }
    list.push_back({"beard/1", [](PartBuilder& b) { beard(b, 0.0022f, 0.0f, 1.42f, 0.0f), moustache(b, 0.0062f, 0.034f, 0.004f, 0.0f); }});
    list.push_back({"beard/2", [](PartBuilder& b) { moustache(b, 0.0125f, 0.050f, 0.010f, 0.0f); }});
    list.push_back({"beard/3", [](PartBuilder& b) { moustache(b, 0.0105f, 0.056f, 0.004f, 0.022f); }});
    list.push_back({"beard/4", [](PartBuilder& b) { goatee(b), moustache(b, 0.0075f, 0.038f, 0.006f, 0.0f); }});
    list.push_back({"beard/5", [](PartBuilder& b) {
        Sculpt s = hairOf();
        for (const float x : {-1.0f, 1.0f}) {
            s.cone({0.156f * x, 1.455f, 0.040f}, onFace(0.118f * x, 1.395f, 0.0f), 0.017f, 0.026f, to(J::Head), 0.0f);
            s.cone(onFace(0.118f * x, 1.395f, 0.0f), onFace(0.088f * x, 1.355f, 0.0f), 0.026f, 0.022f, chin, 0.01f);
        }
        s.relief = [](vec3 p) { return 0.0018f * std::sin(190.0f * p.y); };
        b.sculpt(s, 0.0086f);
    }});
    list.push_back({"beard/6", [](PartBuilder& b) { beard(b, 0.010f, 0.0f, 1.44f, 0.0018f), moustache(b, 0.0105f, 0.044f, 0.008f, 0.0f); }});
    list.push_back({"beard/7", [](PartBuilder& b) { beard(b, 0.016f, 0.085f, 1.45f, 0.0028f), moustache(b, 0.0135f, 0.052f, 0.014f, 0.0f); }});
    list.push_back({"beard/8", [](PartBuilder& b) {
        beard(b, 0.013f, 0.0f, 1.45f, 0.0022f), moustache(b, 0.0120f, 0.054f, 0.016f, 0.0f);
        Sculpt s = hairOf();
        for (int i = 0; i < 4; ++i) s.ball({i % 2 ? 0.006f : -0.006f, 1.285f - 0.030f * static_cast<float>(i), 0.128f + 0.006f * static_cast<float>(i)}, {0.022f - 0.002f * static_cast<float>(i), 0.021f, 0.018f}, chin, 0.005f);
        s.cone({0, 1.175f, 0.150f}, {0, 1.140f, 0.152f}, 0.012f, 0.005f, chin, 0.004f);
        b.sculpt(s, 0.0070f);
        b.tube({{0, 1.187f, 0.149f}, {0, 1.170f, 0.150f}}, {0.0145f}, chin, {P::Metal, W::Metal}, 8);
    }});
}

} // namespace ocean
