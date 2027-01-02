#include "FishingHud.hpp"

#include "Belt.hpp"
#include <engine/items/Uses.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {

Color hex(uint32_t c) { return {static_cast<int>(c >> 16 & 255u), static_cast<int>(c >> 8 & 255u), static_cast<int>(c & 255u)}; }
float plump(FishKind kind) { // height of the body by its length, as in world/meshes/Fish.cpp
    switch (kind) {
    case FishKind::Moonfish: case FishKind::Butterflyfish: return 0.62f;
    case FishKind::Pufferfish: case FishKind::Discofish: case FishKind::Anglerfish: return 0.50f;
    case FishKind::Barracuda: case FishKind::Swordfish: case FishKind::GoldenSailfish: case FishKind::Squid: return 0.17f;
    case FishKind::Sardine: case FishKind::Mackerel: case FishKind::Salmon: case FishKind::Cod: case FishKind::Bananafish: return 0.24f;
    case FishKind::LostSole: return 0.26f;
    default: return 0.36f;
    }
}

} // namespace

void fishPicture(Canvas& draw, FishKind kind, glm::vec2 c, float w, bool known, float alpha) {
    const FishType& f = fishType(kind);
    const Color body = fade(known ? hex(f.color) : Color(92, 66, 40), alpha), second = fade(known ? hex(f.second) : Color(92, 66, 40), alpha), dark = fade(kInk, alpha);
    const float h = plump(kind) * w;
    const auto p = [&](float x, float y) { return c + glm::vec2(x * w, y * h); };
    std::array<glm::vec2, 22> outline;
    for (size_t i = 0; i < outline.size(); ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(outline.size()), x = std::cos(a);
        outline[i] = p(-0.08f + 0.40f * x, 0.5f * std::sin(a) * (1.0f - 0.22f * x));
    }
    const std::array<glm::vec2, 5> tail{p(0.26f, 0.0f), p(0.50f, -0.42f), p(0.43f, 0.0f), p(0.50f, 0.42f), p(0.26f, 0.05f)};
    const std::array<glm::vec2, 3> fin{p(-0.16f, -0.40f), p(0.06f, -0.78f), p(0.16f, -0.36f)};
    draw.polygon(tail, second), draw.polyline(tail, dark, 1.4f, true);
    draw.polygon(fin, second), draw.polyline(fin, dark, 1.4f, true);
    if (kind == FishKind::Swordfish || kind == FishKind::GoldenSailfish) draw.line(p(-0.44f, 0.0f), p(-0.72f, 0.0f), dark, 2.6f);
    draw.polygon(outline, body);
    if (known)
        for (const float x : {-0.10f, 0.04f, 0.17f}) draw.line(p(x, -0.30f), p(x + 0.02f, 0.26f), second, 0.045f * w);
    draw.polyline(outline, dark, 1.6f, true);
    if (known) draw.circle(p(-0.34f, -0.10f), 0.045f * w, fade({250, 248, 240}, alpha)), draw.circle(p(-0.35f, -0.10f), 0.024f * w, fade({20, 16, 14}, alpha));
}

void fishingPrompts(const GameClient& client, std::vector<std::string>& lines) {
    const PlayerState& self = client.predicted();
    const auto held = std::ranges::find(client.adventure().items, client.id(), &ItemState::holder);
    if (self.use && self.carrying && itemTypes()[self.carrying - 1u].isFish()) {
        lines = {self.charge < 0.92f ? "It is not done yet..." : self.charge < 1.4f ? "Now! Take it off the fire" : "It is burning!", "F  take it off the fire"};
        return;
    }
    if (held != client.adventure().items.end() && held->spec().isFish() && fishDone(held->worth) != Doneness::Raw && !self.use) lines.push_back(std::format("X  eat {}", itemName(held->type, held->worth)));
    if (self.tool != Tool::Rod || !self.rod || self.carrying || self.use || self.station >= 0 || self.mode != PlayerMode::Walk) return;
    const auto line = client.line();
    if (!line) {
        if (self.lineOut) lines.clear();
        else if (self.charge > 0.0f) lines = {"Let go to cast"};
        else {
            if (lines.empty()) lines = {"Hold click  cast, the longer the further"};
            lines.push_back(std::format("Q / R  another bobber: {}     J  the book", bobberType(static_cast<BobberKind>(self.bobber)).name));
        }
        return;
    }
    switch (line->phase) {
    case LinePhase::Flight: lines.clear(); break;
    case LinePhase::Adrift: lines = {"Wait for a fish", "Hold click  wind the line in     F  leave off"}; break;
    case LinePhase::Stalk: lines = {"Something is coming up to it...", "Hold click  wind the line in     F  leave off"}; break;
    case LinePhase::Nibble: lines = {"It nibbles. Wait until the bobber goes under!"}; break;
    case LinePhase::Bite: lines = {"Click  strike!"}; break;
    case LinePhase::Fight: lines = {line->tension > 0.88f ? "Let go! It takes too much of the line" : "Hold click  wind it in     Look against its pull to tire it"}; break;
    default: lines.clear(); break;
    }
}

void FishingHud::follow(const GameClient& client, const AdventureEvent& e) {
    if (e.kind != EventKind::Caught) return;
    const bool me = e.player == client.id();
    const auto mate = std::ranges::find(client.others(), e.player, &PlayerSnapshot::id);
    Card card{.kind = static_cast<FishKind>(std::min<size_t>(e.value & 0xff, kFishKindCount - 1)), .first = (e.value & kFirstOfItsKind) != 0, .best = (e.value & kHeaviestYet) != 0, .who = me ? "" : mate != client.others().end() ? mate->name : "A shipmate"};
    if (const auto item = std::ranges::find(client.adventure().items, e.player, &ItemState::holder); item != client.adventure().items.end() && item->spec().isFish()) card.worth = item->worth;
    if (!me && m_card && m_card->who.empty() && m_card->age < 5.0f) return; // one's own comes first
    m_card = card;
}

void FishingHud::draw(Ui& ui, const GameClient& client) {
    if (!client.playing()) return;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen(), centre = 0.5f * screen;
    const PlayerState& self = client.predicted();
    const auto line = client.line();
    if (self.use && self.carrying && itemTypes()[self.carrying - 1u].isFish()) { // how it is coming along
        const glm::vec2 at{centre.x, screen.y - 168.0f - kBeltRoom};
        const float half = 130.0f, share = std::min(self.charge / 2.0f, 1.0f);
        gauge(draw, at, half, 0.0f, share, self.charge < 0.92f ? Color(226, 164, 66) : self.charge < 1.65f ? Color(104, 168, 84) : Color(120, 52, 34));
        for (const float x : {0.46f, 0.825f}) draw.line({at.x - half + 2.0f * half * x, at.y - 10.0f}, {at.x - half + 2.0f * half * x, at.y + 10.0f}, kCream, 2.0f);
    }
    if (self.charge > 0.0f && !self.use) {
        gauge(draw, {centre.x, centre.y + 46.0f}, 90.0f, 0.0f, self.charge, ocean::ui::mix(Color(120, 175, 110), Color(226, 120, 50), self.charge));
    }
    if (line && line->phase == LinePhase::Bite) {
        const float beat = 1.0f + 0.12f * std::sin(24.0f * static_cast<float>(std::fmod(client.viewTime(), 100.0)));
        draw.text({centre.x, 0.36f * screen.y}, "Strike!", {.size = 54.0f * beat, .color = kGold, .face = Face::Title, .align = 0.5f, .outline = 2.5f, .outlineColor = kIron});
    }
    if (line && line->phase == LinePhase::Fight) {
        const glm::vec2 at{centre.x, screen.y - 172.0f - kBeltRoom};
        const float half = 150.0f, t = std::min(line->tension, 1.0f);
        const Color c = t > 0.88f ? Color(214, 58, 34) : t > 0.55f ? Color(226, 164, 66) : Color(104, 168, 84);
        gauge(draw, at, half, 0.0f, t, c);
        draw.line({at.x - half + 2.0f * half * 0.88f, at.y - 10.0f}, {at.x - half + 2.0f * half * 0.88f, at.y + 10.0f}, kCream, 2.0f);
        draw.text({at.x - half - 12.0f, at.y}, "Line", {.size = 18.0f, .color = kCream, .align = 1.0f, .outline = 1.4f, .outlineColor = kIron});
        draw.text({at.x + half + 12.0f, at.y}, std::format("{:.0f} m", static_cast<double>(line->length)), {.size = 18.0f, .color = kCream, .outline = 1.4f, .outlineColor = kIron});
        gauge(draw, {at.x, at.y - 28.0f}, half, 0.0f, line->stamina, {88, 146, 190});
        draw.text({at.x - half - 12.0f, at.y - 28.0f}, "Fish", {.size = 18.0f, .color = kCream, .align = 1.0f, .outline = 1.4f, .outlineColor = kIron});
        if (line->strain > 0.05f) draw.text({at.x, at.y - 58.0f}, line->strain > 0.6f ? "The line is about to break!" : "The line is creaking", {.size = 21.0f, .color = {255, 150, 120}, .align = 0.5f, .outline = 1.5f, .outlineColor = kIron});
        // Which way to look: against its run
        const glm::vec3 to = line->fish - worldPose(self, client.boats()).position;
        const glm::vec2 out = glm::normalize(glm::vec2(to.x, to.z) + 1e-4f), left{out.y, -out.x};
        const float across = glm::dot(glm::vec2(line->velocity.x, line->velocity.z), left);
        m_lean += (std::clamp(across, -2.0f, 2.0f) - m_lean) * (1.0f - std::exp(-5.0f * ui.dt()));
        if (std::abs(m_lean) > 0.5f) { // it runs to the left: look to the right
            const float d = m_lean > 0.0f ? 1.0f : -1.0f, strong = std::min(std::abs(m_lean) - 0.4f, 1.0f), x = centre.x + d * (120.0f + 8.0f * std::sin(7.0f * static_cast<float>(std::fmod(client.viewTime(), 100.0))));
            for (const float k : {0.0f, 20.0f}) {
                const std::array<glm::vec2, 3> arrow{glm::vec2(x + d * (k + 18.0f), centre.y), {x + d * k, centre.y - 15.0f}, {x + d * k, centre.y + 15.0f}};
                draw.polygon(arrow, fade(kGold, 0.9f * strong)), draw.polyline(arrow, fade(kIron, strong), 1.6f, true);
            }
        }
    } else m_lean = 0.0f;

    if (!m_card) return;
    Card& card = *m_card;
    card.age += ui.dt();
    if (card.age > 6.0f) return m_card.reset();
    if (!card.worth) // the fish may come a moment after the news
        if (const auto item = std::ranges::find(client.adventure().items, client.id(), &ItemState::holder); card.who.empty() && item != client.adventure().items.end() && item->spec().isFish()) card.worth = item->worth;
    const FishType& f = fishType(card.kind);
    const float in = 1.0f - std::pow(1.0f - std::min(3.0f * card.age, 1.0f), 3.0f), out = std::min(2.5f * (6.0f - card.age), 1.0f), alpha = std::min(in, out);
    const TextStyle remark{.size = 18.0f, .color = fade(kFaded, alpha), .wrap = 266.0f};
    const float high = 212.0f + draw.measure(f.remark, remark).y;
    const Rect r = Rect::at({screen.x - 330.0f * in, 0.20f * screen.y}, {306.0f, high});
    draw.shadow(r, 6.0f, 14.0f, 0.5f * alpha);
    sheet(draw, r, 8.0f, 3.0f, alpha);
    const float x = r.centre().x;
    draw.text({x, r.lo.y + 30.0f}, card.first ? "The first of its kind!" : card.best ? "The heaviest yet!" : card.who.empty() ? "A catch!" : card.who + " has caught", {.size = 27.0f, .color = fade(card.first || card.best ? kRed : kInk, alpha), .face = Face::Title, .align = 0.5f});
    fishPicture(draw, card.kind, {x, r.lo.y + 92.0f}, 150.0f, true, alpha);
    draw.text({x, r.lo.y + 152.0f}, itemTitle(itemTypes()[fishItem(card.kind)]), {.size = 24.0f, .color = fade(kInk, alpha), .align = 0.5f});
    if (card.worth) draw.text({x, r.lo.y + 178.0f}, std::format("{}, worth {} gold", weightText(fishWeight(card.worth)), fishPrice(card.kind, card.worth)), {.size = 19.0f, .color = fade(kGilt, alpha), .align = 0.5f});
    draw.text({r.lo.x + 20.0f, r.lo.y + 204.0f}, f.remark, remark);
}

} // namespace game
