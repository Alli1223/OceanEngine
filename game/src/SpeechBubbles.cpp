#include "SpeechBubbles.hpp"

#include "HudText.hpp"

#include <engine/world/WorldColliders.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <imgui.h>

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
        b = {c.line, gossip(*client.simulation(), town->island, *town->life, c.villager, c.line, since, a.gluts, a.taken).text, c.villager, now};
        const Villager& v = town->life->people[c.villager];
        const VillagerPose p = town->life->pose(c.villager, c.held, client.simulation()->clock);
        voices.push_back({p.position + glm::vec3(0.0f, 1.3f * v.size, 0.0f), voiceOf(v), p.doing == Doing::Sleep ? 0.4f : 1.0f});
    }
    // Company makes itself heard
    const glm::vec3 ear = worldPose(client.predicted(), client.boats()).position;
    for (size_t i = 0; i < town->life->people.size(); ++i) {
        const Villager& v = town->life->people[i];
        if (m_rng.uniform() > 0.11f * dt) continue;
        const VillagerPose p = town->life->pose(i, villagerTime(a.chats, town->island, i, now), client.simulation()->clock);
        if (p.walking ? p.doing != Doing::Play : p.doing != Doing::Chat && p.doing != Doing::Drink && p.doing != Doing::Keep) continue;
        if (glm::length(p.position - ear) < 22.0f) voices.push_back({p.position + glm::vec3(0.0f, 1.3f * v.size, 0.0f), voiceOf(v), 0.45f});
    }
    return voices;
}

void SpeechBubbles::draw(const GameClient& client, const FlyCamera& camera) const {
    const auto town = townAround(client);
    if (!town) return;
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
    const AdventureState& a = client.adventure();
    const double now = client.viewTime();
    auto above = [&](size_t who, float& distance) -> std::optional<ImVec2> { // on the screen, over their head
        const Villager& v = town->life->people[who];
        const VillagerPose p = town->life->pose(who, villagerTime(a.chats, town->island, who, now), client.simulation()->clock);
        const glm::vec3 top = p.position + glm::vec3(0.0f, p.lying ? 0.75f : p.seated() ? 1.92f * v.size : 1.86f * v.size, 0.0f);
        distance = glm::length(top - camera.position());
        const glm::vec4 clip = viewProj * glm::vec4(top, 1.0f);
        if (clip.w < 0.2f) return std::nullopt;
        return ImVec2{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
    };

    // Whoever would like something has a mark over them
    for (const Wish& w : wishesAt(*client.world(), town->island, *town->life, now, a.taken)) {
        if (m_bubbles.contains({town->island.id(), w.villager})) continue;
        float distance = 0.0f;
        const auto at = above(w.villager, distance);
        const VillagerPose p = town->life->pose(w.villager, now, client.simulation()->clock);
        if (!at || distance > 18.0f || p.doing == Doing::Sleep || (p.indoors && distance > 6.0f)) continue;
        const int alpha = static_cast<int>(230.0f * glm::clamp(1.3f - distance / 18.0f, 0.0f, 1.0f));
        const float bob = 2.0f * static_cast<float>(std::sin(std::fmod(now, 1000.0) * 2.4));
        draw.AddCircleFilled({at->x, at->y - 10.0f + bob}, 11.0f, IM_COL32(238, 222, 184, alpha));
        draw.AddCircle({at->x, at->y - 10.0f + bob}, 11.0f, IM_COL32(74, 46, 24, alpha), 0, 2.0f);
        hudText(draw, {at->x, at->y - 10.0f + bob}, IM_COL32(120, 62, 22, alpha), "!", 1.0f, 0.5f, false);
    }

    ImFont* font = ImGui::GetFont();
    for (const auto& [key, b] : m_bubbles) {
        float distance = 0.0f;
        const auto at = b.who < town->life->people.size() ? above(b.who, distance) : std::nullopt;
        if (!at || distance > kReadable) continue;
        const float age = static_cast<float>(now - b.since), left = static_cast<float>(kSpeakSeconds) - age;
        const float alpha = glm::clamp(age * 8.0f, 0.0f, 1.0f) * glm::clamp(left * 3.0f, 0.0f, 1.0f) * glm::clamp(1.8f - 1.5f * distance / kReadable, 0.0f, 1.0f);
        const size_t shown = std::min(b.text.size(), static_cast<size_t>(std::max(age, 0.0f) * 42.0f));
        const float size = ImGui::GetFontSize() * kTextScale * 1.3f, width = std::min(500.0f, 0.42f * screen.x);
        const ImVec2 extent = font->CalcTextSizeA(size, width, width, b.text.c_str());
        const ImVec2 pad{17.0f, 11.0f};
        ImVec2 corner{at->x - 0.5f * extent.x - pad.x, at->y - 20.0f - extent.y - 2.0f * pad.y};
        corner.x = std::clamp(corner.x, 12.0f, std::max(screen.x - extent.x - 2.0f * pad.x - 12.0f, 12.0f));
        corner.y = std::clamp(corner.y, 12.0f, std::max(screen.y - extent.y - 160.0f, 12.0f));
        const ImVec2 end{corner.x + extent.x + 2.0f * pad.x, corner.y + extent.y + 2.0f * pad.y};
        auto ink = [&](int r, int g, int bl, float strength = 1.0f) { return IM_COL32(r, g, bl, static_cast<int>(255.0f * alpha * strength)); };
        draw.AddRectFilled({corner.x + 3, corner.y + 4}, {end.x + 3, end.y + 4}, ink(0, 0, 0, 0.3f), 14.0f);
        const float tail = std::clamp(at->x, corner.x + 26.0f, end.x - 26.0f);
        draw.AddRectFilled(corner, end, ink(240, 226, 192), 14.0f);
        draw.AddRect(corner, end, ink(74, 46, 24), 14.0f, 2.5f);
        if (at->y > end.y + 4.0f) {
            const float tip = std::min(at->y - 3.0f, end.y + 17.0f);
            draw.AddTriangleFilled({tail - 11, end.y - 3}, {tail + 9, end.y - 3}, {tail - 1, tip}, ink(240, 226, 192));
            draw.AddLine({tail - 11, end.y - 1}, {tail - 1, tip}, ink(74, 46, 24), 2.5f);
            draw.AddLine({tail + 9, end.y - 1}, {tail - 1, tip}, ink(74, 46, 24), 2.5f);
        }
        draw.AddText(font, size, {corner.x + pad.x, corner.y + pad.y}, ink(56, 34, 18), b.text.c_str(), b.text.c_str() + shown, width);
    }
}

} // namespace game
