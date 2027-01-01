#include "SpeechBubbles.hpp"

#include "HudText.hpp"

#include <engine/world/WorldColliders.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>

namespace game {

using namespace ocean;

namespace {
constexpr float kReadable = 14.0f; // metres

struct Town {
    Island island;
    std::shared_ptr<const VillageLife> life;
};
std::optional<Town> townAround(const GameClient& client) {
    if (!client.playing() || !client.simulation()) return std::nullopt;
    const glm::vec3 p = worldPose(client.predicted(), client.boats()).position;
    const auto island = client.world()->nearestIsland({p.x, p.z}, 100.0f);
    if (!island || !island->village) return std::nullopt;
    auto life = client.colliders()->life(*island);
    return life ? std::optional(Town{*island, std::move(life)}) : std::nullopt;
}
float voiceOf(const Villager& v) { return (v.job().child ? 1.5f : 0.82f) + 0.35f * v.tint; }
} // namespace

std::vector<SpeechBubbles::Voice> SpeechBubbles::follow(const GameClient& client, float dt) {
    std::vector<Voice> voices;
    std::erase_if(m_crew, [&](const auto& b) { return client.viewTime() > b.second.since + kSayingSeconds; });
    std::vector<const Hand*> crew;
    for (const Hand& h : client.crew().hands) crew.push_back(&h);
    for (const Castaway& c : client.crew().castaways) crew.push_back(&c.hand);
    for (const Hand* who : crew) {
        const Hand& h = *who;
        const auto body = std::ranges::find(client.others(), h.id, &PlayerSnapshot::id);
        if (h.saying.until <= client.viewTime() || body == client.others().end()) continue;
        std::string text = crewLine(h.temper, h.saying);
        if (text.empty()) continue;
        const auto [it, fresh] = m_crew.try_emplace(h.id);
        if (!fresh && it->second.text == text) continue;
        it->second = {0, std::move(text), h.id, client.viewTime()};
        voices.push_back({worldPose(body->state, client.boats()).position + glm::vec3(0.0f, 1.4f, 0.0f), 0.80f + 0.012f * static_cast<float>(h.key % 32), h.saying.topic == CrewTopic::Sight || h.mischief == Mischief::Alarm ? 1.3f : 0.9f});
    }
    if (const Homestead* land = client.homestead())
        for (const Settler& s : land->settlers)
            if (const auto said = settlerRemark(*land, s, client.viewTime()); said && std::exchange(m_said[s.id], said->since) != said->since)
                voices.push_back({s.position(client.viewTime()) + glm::vec3(0.0f, 1.4f, 0.0f), 0.80f + 0.012f * static_cast<float>(s.seed % 32), 0.8f});
    const auto town = townAround(client);
    if (!town) {
        m_bubbles.clear();
        return voices;
    }
    const AdventureState& a = client.adventure();
    const double now = client.viewTime();
    const uint64_t id = town->island.id();
    std::erase_if(m_bubbles, [&](const auto& b) { return now > b.second.since + kSpeakSeconds || b.first.first != id; });
    for (const Chat& c : a.chats) {
        if (c.line == 0 || c.cellX != town->island.cellX || c.cellZ != town->island.cellZ || now > c.until || c.villager >= town->life->people.size()) continue;
        Bubble& b = m_bubbles[{id, c.villager}];
        if (b.line == c.line) continue;
        const double since = c.until - kSpeakSeconds;
        b = {c.line, gossip(*client.simulation(), town->island, *town->life, c.villager, c.line, since, a.gluts, a.taken, a.standings).text, c.villager, now};
        const Villager& v = town->life->people[c.villager];
        const VillagerPose p = client.simulation()->pose(town->island, *town->life, c.villager, c.held);
        voices.push_back({p.position + glm::vec3(0.0f, 1.3f * v.size, 0.0f), voiceOf(v), p.doing == Doing::Sleep ? 0.4f : 1.0f});
    }
    // Company makes itself heard
    const glm::vec3 ear = worldPose(client.predicted(), client.boats()).position;
    for (size_t i = 0; i < town->life->people.size(); ++i) {
        const Villager& v = town->life->people[i];
        if (m_rng.uniform() > 0.11f * dt) continue;
        const VillagerPose p = client.simulation()->pose(town->island, *town->life, i, villagerTime(a.chats, town->island, i, now));
        if (p.walking ? p.doing != Doing::Play : p.doing != Doing::Chat && p.doing != Doing::Dance && p.doing != Doing::Drink && p.doing != Doing::Keep) continue;
        if (glm::length(p.position - ear) < 22.0f) voices.push_back({p.position + glm::vec3(0.0f, 1.3f * v.size, 0.0f), voiceOf(v), 0.45f});
    }
    return voices;
}

void SpeechBubbles::bubble(Ui& ui, const Bubble& b, glm::vec2 at, float distance, double now, double lasts) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const float age = static_cast<float>(now - b.since), left = static_cast<float>(lasts) - age;
    const float alpha = glm::clamp(age * 8.0f, 0.0f, 1.0f) * glm::clamp(left * 3.0f, 0.0f, 1.0f) * glm::clamp(1.8f - 1.5f * distance / kReadable, 0.0f, 1.0f);
    const size_t shown = std::min(b.text.size(), static_cast<size_t>(std::max(age, 0.0f) * 42.0f));
    const float wrap = std::min(500.0f, 0.42f * screen.x);
    const TextStyle style{.size = 23.0f, .color = fade(kInk, alpha), .wrap = wrap};
    const glm::vec2 extent = draw.measure(b.text, style);
    const glm::vec2 pad{17.0f, 11.0f};
    glm::vec2 corner{at.x - 0.5f * extent.x - pad.x, at.y - 20.0f - extent.y - 2.0f * pad.y};
    corner.x = std::clamp(corner.x, 12.0f, std::max(screen.x - extent.x - 2.0f * pad.x - 12.0f, 12.0f));
    corner.y = std::clamp(corner.y, 12.0f, std::max(screen.y - extent.y - 160.0f, 12.0f));
    const glm::vec2 end{corner.x + extent.x + 2.0f * pad.x, corner.y + extent.y + 2.0f * pad.y};
    auto ink = [&](int r, int g, int bl, float strength = 1.0f) { return Color(r, g, bl, static_cast<int>(255.0f * alpha * strength)); };
    draw.box({{corner.x + 3, corner.y + 4}, {end.x + 3, end.y + 4}}, ink(0, 0, 0, 0.3f), 14.0f);
    const float tail = std::clamp(at.x, corner.x + 26.0f, end.x - 26.0f);
    draw.box({corner, end}, ink(240, 226, 192), 14.0f, 2.5f, ink(74, 46, 24));
    if (at.y > end.y + 4.0f) {
        const float tip = std::min(at.y - 3.0f, end.y + 17.0f);
        draw.triangle({tail - 11, end.y - 3}, {tail + 9, end.y - 3}, {tail - 1, tip}, ink(240, 226, 192));
        draw.line({tail - 11, end.y - 1}, {tail - 1, tip}, ink(74, 46, 24), 2.5f);
        draw.line({tail + 9, end.y - 1}, {tail - 1, tip}, ink(74, 46, 24), 2.5f);
    }
    // Broken into lines as a whole, so that words don't jump while it appears
    const size_t rest = shown;
    float y = corner.y + pad.y + 0.5f * draw.lineHeight(style);
    for (const std::string_view line : draw.lines(b.text, style)) {
        const size_t begin = static_cast<size_t>(line.data() - b.text.data());
        if (begin >= rest) break;
        draw.text({corner.x + pad.x, y}, line.substr(0, rest - begin), {.size = style.size, .color = style.color});
        y += draw.lineHeight(style);
    }
}

void SpeechBubbles::draw(Ui& ui, const GameClient& client, const FlyCamera& camera) const {
    // The hired hands
    {
        const glm::vec2 screen = ui.screen();
        const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
        for (const auto& [id, b] : m_crew) {
            const auto body = std::ranges::find(client.others(), id, &PlayerSnapshot::id);
            if (body == client.others().end()) continue;
            const glm::vec3 top = worldPose(body->state, client.boats()).position + glm::vec3(0.0f, 2.15f, 0.0f); // above their name
            const glm::vec4 clip = viewProj * glm::vec4(top, 1.0f);
            const float distance = glm::length(top - camera.position());
            if (clip.w < 0.2f || distance > kReadable) continue;
            bubble(ui, b, {(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y}, distance, client.viewTime(), kSayingSeconds);
        }
    }
    if (const Homestead* land = client.homestead()) { // the villagers of their own
        const glm::vec2 screen = ui.screen();
        const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
        for (const Settler& s : land->settlers) {
            const auto said = settlerRemark(*land, s, client.viewTime());
            if (!said) continue;
            const SettlerBody body = bodyOf(s, client.viewTime());
            const glm::vec3 top = body.state.position + glm::vec3(0.0f, 1.95f, 0.0f);
            const glm::vec4 clip = viewProj * glm::vec4(top, 1.0f);
            const float distance = glm::length(top - camera.position());
            if (clip.w < 0.2f || distance > kReadable) continue;
            bubble(ui, {0, said->text, s.id, said->since}, {(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y}, distance, client.viewTime(), kRemarkSeconds);
        }
    }
    const auto town = townAround(client);
    if (!town) return;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
    const AdventureState& a = client.adventure();
    const double now = client.viewTime();
    auto above = [&](size_t who, float& distance) -> std::optional<glm::vec2> { // on the screen, over their head
        const Villager& v = town->life->people[who];
        const VillagerPose p = client.simulation()->pose(town->island, *town->life, who, villagerTime(a.chats, town->island, who, now));
        const glm::vec3 top = p.position + glm::vec3(0.0f, p.lying ? 0.75f : p.seated() ? 1.92f * v.size : 1.86f * v.size, 0.0f);
        distance = glm::length(top - camera.position());
        const glm::vec4 clip = viewProj * glm::vec4(top, 1.0f);
        if (clip.w < 0.2f) return std::nullopt;
        return glm::vec2{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
    };

    // Whoever would like something has a mark over them
    for (const Wish& w : wishesAt(*client.world(), town->island, *town->life, now, a.taken)) {
        if (m_bubbles.contains({town->island.id(), w.villager})) continue;
        float distance = 0.0f;
        const auto at = above(w.villager, distance);
        const VillagerPose p = client.simulation()->pose(town->island, *town->life, w.villager, now);
        if (!at || distance > 18.0f || p.doing == Doing::Sleep || (p.indoors && distance > 6.0f)) continue;
        const int alpha = static_cast<int>(230.0f * glm::clamp(1.3f - distance / 18.0f, 0.0f, 1.0f));
        const float bob = 2.0f * static_cast<float>(std::sin(std::fmod(now, 1000.0) * 2.4));
        draw.circle({at->x, at->y - 10.0f + bob}, 11.0f, Color(238, 222, 184, alpha));
        draw.ring({at->x, at->y - 10.0f + bob}, 11.0f, Color(74, 46, 24, alpha), 2.0f);
        hudText(draw, {at->x, at->y - 10.0f + bob}, Color(120, 62, 22, alpha), "!", 1.0f, 0.5f, false);
    }

    for (const auto& [key, b] : m_bubbles) {
        float distance = 0.0f;
        const auto at = b.who < town->life->people.size() ? above(b.who, distance) : std::nullopt;
        if (!at || distance > kReadable) continue;
        bubble(ui, b, *at, distance, now, kSpeakSeconds);
    }
}

} // namespace game
