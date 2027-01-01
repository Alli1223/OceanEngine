#include "GestureWheel.hpp"

#include <engine/audio/Scores.hpp>
#include <engine/characters/Motions.hpp>
#include <engine/items/Adventure.hpp>
#include <engine/items/Music.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace game {

using namespace ocean;

namespace {
// A little figure doing it, straight from the motion itself. `feet`: where it stands, `metre`: how long that is
void figure(Canvas& draw, glm::vec2 feet, float metre, Motion motion, float time, Color color) {
    const Clip& c = clip(motion);
    const Controls pose = sample(c, c.loops ? std::fmod(time, c.length) : std::min(std::fmod(time, c.length + 0.5f), c.length));
    const auto at = [&](glm::vec2 p) { return feet + metre * glm::vec2(p.x, -p.y); };
    const float bend = glm::radians(pose.pelvis.x + pose.spine.x + pose.chest.x), lean = glm::radians(pose.spine.z), pen = 0.085f * metre;
    const glm::vec2 hips{pose.hips.x, 0.74f + pose.hips.y}, neck = hips + 0.50f * std::cos(bend) * glm::vec2(-std::sin(lean), std::cos(lean));
    const glm::vec2 head = neck + glm::vec2(-0.10f * std::sin(glm::radians(pose.head.z)), 0.21f - 0.10f * std::sin(std::max(bend, 0.0f)));
    const auto limb = [&](glm::vec2 from, glm::vec2 to, float length, glm::vec2 out) { // with a knee or an elbow in the middle
        const float d = glm::length(to - from), side = std::sqrt(std::max(0.25f * length * length - 0.25f * d * d, 0.0f));
        const glm::vec2 joint = 0.5f * (from + to) + side * out;
        draw.line(at(from), at(joint), color, pen), draw.line(at(joint), at(to), color, pen);
        draw.circle(at(joint), 0.5f * pen, color), draw.circle(at(to), 0.62f * pen, color);
    };
    for (const float s : {1.0f, -1.0f}) { // their left is on our right
        const auto& leg = s > 0.0f ? pose.leftLeg : pose.rightLeg;
        const auto& arm = s > 0.0f ? pose.left : pose.right;
        limb(hips + glm::vec2(0.06f * s, 0.0f), {s * leg.foot.x + 0.10f * s * std::max(leg.foot.z, 0.0f), leg.foot.y + 0.05f}, 0.70f, glm::normalize(glm::vec2(s, 0.35f)));
        limb(neck + glm::vec2(0.15f * s, -0.06f), {s * (arm.hand.x + 0.25f * std::max(arm.hand.z - 0.35f, 0.0f)), arm.hand.y + pose.hips.y}, 0.54f, glm::normalize(glm::vec2(s, -0.5f)));
    }
    draw.line(at(hips), at(neck), color, 2.3f * pen);
    draw.circle(at(hips), 1.15f * pen, color), draw.circle(at(neck), 1.15f * pen, color);
    draw.circle(at(head), 0.155f * metre, color);
}
// How a tune begins, as written down
void staff(Canvas& draw, glm::vec2 centre, float half, int tune, Color color) {
    for (int i = -2; i <= 2; ++i) draw.line(centre + glm::vec2(-half, 5.0f * static_cast<float>(i)), centre + glm::vec2(half, 5.0f * static_cast<float>(i)), fade(color, 0.35f), 1.0f);
    constexpr std::array<int, 12> kLine{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}; // where in an octave a key is written
    const Score& s = score(tune);
    constexpr size_t kNotes = 6;
    for (size_t i = 0; i < kNotes; ++i) {
        const Note& n = s.first[i + (tune == 1 ? 5 : 0)];
        const int line = 7 * (n.key / 12 - 5) + kLine[static_cast<size_t>(n.key % 12)]; // over middle C
        const glm::vec2 at = centre + glm::vec2(half * (2.0f * (static_cast<float>(i) + 0.7f) / kNotes - 1.0f), 2.5f * static_cast<float>(6 - line));
        const float stem = line > 6 ? 15.0f : -15.0f, side = line > 6 ? -3.2f : 3.2f;
        draw.circle(at, 3.9f, color), draw.line(at + glm::vec2(side, 0.0f), at + glm::vec2(side, stem), color, 1.6f);
        if (n.beats * s.beat < 0.3f) draw.line(at + glm::vec2(side, stem), at + glm::vec2(side + 5.0f, 0.55f * stem), color, 1.8f);
    }
}
} // namespace

bool GestureWheel::ready(const PlayerState& self) {
    return self.mode == PlayerMode::Walk && self.station < 0 && !self.use && !self.lineOut && (!self.carrying || instrumentOf(self.carrying) >= 0);
}

std::optional<uint16_t> GestureWheel::draw(Ui& ui, const GameClient& client, double time) {
    if (!m_open) return std::nullopt;
    const PlayerState& self = client.predicted();
    if (!ready(self)) return close(), std::nullopt;
    const Ui::Scope scope(ui, "gestures");
    Canvas& draw = ui.canvas;
    const bool music = self.carrying > 0;
    const size_t count = music ? tunes().size() : emotes().size();
    const auto mine = std::ranges::find(client.adventure().performances, client.id(), &Performance::player);
    const bool busy = mine != client.adventure().performances.end();
    const size_t now = !busy ? count : music ? mine->tune : mine->emote;

    const glm::vec2 middle = 0.5f * ui.screen() + glm::vec2(0.0f, 6.0f);
    const float ring = std::min(252.0f, 0.5f * ui.screen().y - 96.0f), round = music ? 82.0f : std::min(63.0f, 0.27f * ring);
    draw.circle(middle, ring + round + 12.0f, fade(kIron, 0.45f));
    draw.ring(middle, ring + round + 12.0f, fade(kBrass, 0.8f), 3.0f);
    std::optional<uint16_t> order;
    std::optional<size_t> over;
    for (size_t i = 0; i < count; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(count);
        const glm::vec2 at = middle + ring * (music ? 0.86f : 1.0f) * glm::vec2(std::sin(a), -std::cos(a));
        const Ui::Scope one(ui, i);
        const Ui::Response r = ui.button(ui.id("it"), Rect::around(at, glm::vec2(1.8f * round)));
        if (r.hovered || (r.focused && !over)) over = i;
        const float size = round + 4.0f * r.glow;
        draw.circle(at + glm::vec2(0.0f, 4.0f), size + 3.0f, fade(kIron, 0.5f));
        draw.circle(at, size + 3.0f, i == now ? kGold : kBrass), draw.circle(at, size - 1.0f, kDarkWood), draw.circle(at, size - 4.0f, r.glow > 0.5f ? Color(244, 222, 176) : kPaper);
        if (music) {
            staff(draw, at - glm::vec2(0.0f, 0.26f * size), 0.66f * size, static_cast<int>(i), kInk);
            draw.text(at + glm::vec2(0.0f, 0.34f * size), tunes()[i].name, {.size = 17.0f, .color = kInk, .align = 0.5f, .wrap = 1.35f * size});
        }
        else {
            figure(draw, at + glm::vec2(0.0f, 0.44f * size), 0.66f * size, emotes()[i].motion, r.glow > 0.3f ? static_cast<float>(std::fmod(time, 1000.0)) : 0.3f * clip(emotes()[i].motion).length, kInk);
            draw.text(at + glm::vec2(0.0f, 0.68f * size), emotes()[i].name, {.size = 17.0f, .color = kInk, .align = 0.5f});
        }
        if (r.clicked) order = orderFor(music ? Order::Play : Order::Emote, static_cast<uint8_t>(i)), m_open = false;
    }
    if (music) {
        const size_t shown = over.value_or(now < count ? now : 0);
        if (over || now < count) {
            draw.text(middle - glm::vec2(0.0f, 26.0f), tunes()[shown].name, {.size = 25.0f, .color = kCream, .align = 0.5f, .outline = 1.5f});
            draw.text(middle + glm::vec2(0.0f, 2.0f), tunes()[shown].about, {.size = 17.0f, .color = kSoft, .align = 0.5f});
        } else {
            draw.text(middle - glm::vec2(0.0f, 20.0f), "What shall it be?", {.size = 25.0f, .color = kCream, .align = 0.5f, .outline = 1.5f});
            draw.text(middle + glm::vec2(0.0f, 6.0f), "Others nearby can join in", {.size = 17.0f, .color = kSoft, .align = 0.5f});
        }
    } else draw.text(middle - glm::vec2(0.0f, 20.0f), over ? emotes()[*over].name : "Show them!", {.size = 30.0f, .color = kCream, .align = 0.5f, .outline = 1.5f});
    if (busy) {
        if (smallButton(ui, "stop", Rect::around(middle + glm::vec2(0.0f, 42.0f), {130.0f, 36.0f}), "Stop")) order = orderFor(Order::StopPerforming, 0), m_open = false;
    } else prompt(ui, middle + glm::vec2(0.0f, 42.0f), "T  close", {.size = 18.0f, .backed = false});
    return order;
}

} // namespace game
