#include "engine/homestead/Settler.hpp"
#include "engine/items/ItemView.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Uses.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

// Music and gestures as they look: who plays what, who dances to it, and how instruments are held.
namespace ocean {

namespace {
constexpr float kAnswers = 6.0f;  // metres within which a wave is waved back
constexpr glm::vec3 kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr bool isPlayer(uint8_t id) { return !isHand(id) && !isSettler(id); }
constexpr double kTakesIn = 0.9;  // ...after so many seconds
bool idle(const ItemView::Person& p) { // nothing in their hands or on their mind
    const PlayerState& s = p.state;
    const bool waits = p.pose == Motion::None || p.pose == Motion::Dance || p.pose == Motion::HandsOnHips || p.pose == Motion::LookAround || p.pose == Motion::ArmsFolded || p.pose == Motion::Talk || p.pose == Motion::Listen;
    return !isPlayer(p.id) && p.performs == Motion::None && waits && !p.talking && !p.eating && s.mode == PlayerMode::Walk && s.station < 0 && !s.use && !s.carrying && !s.lineOut && !s.acting && s.tool == Tool::Hands && glm::length(glm::vec2(s.velocity.x, s.velocity.z)) < 0.3f;
}
} // namespace

const Gesture* gestureNear(std::span<const Gesture> all, glm::vec3 at, double time) {
    for (const Gesture& g : all)
        if (glm::length(g.at - at) < kAnswers && time > g.since + kTakesIn && time < g.since + kTakesIn + static_cast<double>(g.seconds)) return &g;
    return nullptr;
}

void ItemView::concert(std::vector<Person>& people, const AdventureState& adventure, std::span<const BoatState> boats, double time) {
    m_music.clear(), m_gestures.clear();
    for (const Performance& x : adventure.performances) {
        const auto p = std::ranges::find(people, x.player, &Person::id);
        if (p == people.end()) continue;
        const glm::vec3 at = worldPose(p->state, boats).position;
        p->since = x.since;
        if (x.tune != Performance::kNone) {
            p->instrument = instrumentOf(p->state), p->tune = x.tune;
            if (p->instrument < 0) continue; // the news about one of the two is late
            p->performs = instruments()[static_cast<size_t>(p->instrument)].plays;
            m_music.push_back({at, x.tune, x.since});
        } else {
            const EmoteType& e = emotes()[x.emote];
            p->performs = e.motion, p->still = e.still;
            if (e.seconds > 0.0f && e.motion != Motion::Point) m_gestures.push_back({at, e.motion, x.since, e.seconds});
        }
        if (!p->throughTheirEyes && glm::length(glm::vec2(p->state.velocity.x, p->state.velocity.z)) < 0.35f) p->state.yaw = x.yaw; // they can look round meanwhile
    }
    // The crew and the villagers of one's own island: players set the tune, if there are any
    const size_t lead = m_music.size();
    for (Person& p : people) {
        if (isPlayer(p.id) || p.instrument < 0) continue;
        const glm::vec3 at = worldPose(p.state, boats).position;
        const MusicAt* with = musicNear(std::span(m_music).first(lead), at);
        const MusicAt plays = with ? MusicAt{at, with->tune, with->since} : programme(time, at);
        p.performs = instruments()[static_cast<size_t>(p.instrument)].plays, p.tune = plays.tune, p.since = plays.since;
        m_music.push_back(plays);
    }
    for (Person& p : people) {
        if (!idle(p)) continue;
        const PlayerPose here = worldPose(p.state, boats);
        if (const Gesture* g = gestureNear(m_gestures, here.position, time)) p.performs = g->motion, p.since = g->since + kTakesIn;
        else if (const MusicAt* music = musicNear(m_music, here.position)) {
            p.performs = movedBy(*music, p.id * 37u), p.since = music->since, p.still = true;
            if (const glm::vec3 to = music->at - here.position; glm::length(glm::vec2(to.x, to.z)) > 0.5f) p.state.yaw += std::remainder(std::atan2(to.x, to.z) - here.yaw, glm::two_pi<float>());
        }
    }
}

// How each instrument is held (meshes/Instruments.cpp), from where the hands are at the moment
void ItemView::play(const Person& person, const Actor& body) {
    const float size = body.scale();
    const glm::vec4 plain{0.5f, 0.0f, 1.0f, 0.0f};
    const glm::vec3 r = body.grip(BodySide::Right).position, l = body.grip(BodySide::Left).position;
    const auto facing = [](glm::vec3 z, glm::vec3 up) { // +Z that way, +Y as near to `up` as can be
        z = glm::normalize(z);
        const glm::vec3 x = glm::normalize(glm::cross(up, z));
        return glm::quat_cast(glm::mat3(x, glm::cross(z, x), z));
    };
    const glm::vec3 up = body.rotation() * kY, ahead = body.rotation() * glm::vec3(0, 0, 1), left = body.rotation() * glm::vec3(1, 0, 0);
    const Bone& head = body.bones()[Joint::Head];
    const auto onHead = [&](glm::vec3 p) { return body.world(head.position + head.rotation * p); };
    switch (instruments()[static_cast<size_t>(person.instrument)].mesh) {
    case PropKind::Concertina: {
        const glm::vec3 x = glm::normalize(l - r), y = glm::normalize(up - x * glm::dot(x, up));
        const float inside = glm::length(l - r) - 0.10f * size;
        const glm::quat q = glm::quat_cast(glm::mat3(x, y, glm::cross(x, y)));
        add(PropKind::ConcertinaEnd, l - x * (0.035f * size), q, plain, size);
        add(PropKind::ConcertinaEnd, r + x * (0.035f * size), q * turn(glm::pi<float>(), kY), plain, size);
        constexpr int kFolds = 10;
        for (int i = 0; i < kFolds; ++i) add(PropKind::ConcertinaFold, 0.5f * (l + r) + x * (inside * ((static_cast<float>(i) + 0.5f) / kFolds - 0.5f)), q, plain, size);
        break;
    }
    case PropKind::Fiddle: { // under the chin, the neck in the left hand; the bow lies on the strings wherever the right one is
        const glm::vec3 chin = onHead({0.075f, -0.035f, 0.055f}), neck = l + 0.015f * size * up;
        const glm::quat q = facing(neck - chin, up - 0.35f * left);
        const glm::vec3 from = neck - q * glm::vec3(0.0f, 0.0f, 0.42f * size), strings = from + q * glm::vec3(0.0f, 0.075f * size, 0.235f * size);
        add(PropKind::Fiddle, from, q, plain, size);
        add(PropKind::FiddleBow, r, facing(strings - r, q * kY), plain, size);
        break;
    }
    case PropKind::TinWhistle: {
        const glm::vec3 lips = onHead({0.0f, 0.045f, 0.125f});
        add(PropKind::TinWhistle, lips, facing(0.5f * (l + r) + 0.02f * size * ahead - lips, up), plain, size);
        break;
    }
    default: { // the drum: on its rim against the left arm, the skin turned to the other hand
        const glm::quat q = facing(0.75f * ahead - 0.75f * left, up);
        add(PropKind::HandDrum, l - q * (size * glm::vec3(0.0f, 0.20f, -0.02f)), q, plain, size);
        const Bone fist = body.grip(BodySide::Right);
        add(PropKind::Drumstick, r, facing(0.6f * (l - r) + 0.3f * size * ahead + 0.02f * (fist.rotation * kY), up), plain, size);
    }
    }
}

} // namespace ocean
