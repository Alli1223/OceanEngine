#include "engine/items/Adventure.hpp"
#include "engine/items/Gossip.hpp"
#include "engine/items/Music.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// Who plays, dances and waves, and what an audience thinks of it.
namespace ocean {

namespace {
constexpr float kBusking = 20.0f;      // seconds between two coins
constexpr uint32_t kPurse = 60;        // gold that one village has for music in a day
constexpr double kListens = 45.0;      // seconds that somebody on their way stays for
constexpr size_t kMostListeners = 6;   // of them at once
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
bool handsFree(const PlayerState& p) { return p.mode == PlayerMode::Walk && p.station < 0 && !p.use && !p.lineOut; }
} // namespace

bool Adventure::performOrder(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, double now) {
    if (what != Order::Emote && what != Order::Play && what != Order::StopPerforming) return false;
    auto& all = m_state.performances;
    const auto mine = std::ranges::find(all, id, &Performance::player);
    const Performance before = mine != all.end() ? *mine : Performance{};
    if (what == Order::StopPerforming) return std::erase_if(all, [&](const Performance& x) { return x.player == id; }), true;
    if (!handsFree(p)) return true;
    Performance next{.player = id, .since = now, .yaw = p.yaw};
    if (what == Order::Emote) {
        if (which >= emotes().size() || p.carrying) return true;
        next.emote = which;
    } else {
        if (instrumentOf(p) < 0 || (which != kAnyTune && which >= tunes().size())) return true;
        // Whoever plays here already sets the pace; a tune somebody chooses, the others take up
        const auto here = worldPose(p, boats).position;
        const auto together = [&](const Performance& x) {
            const auto who = std::ranges::find(m_toes, x.player, &Toes::id);
            if (x.player == id || x.tune == Performance::kNone || who == m_toes.end()) return false;
            const BoatState* boat = who->boat ? findBoat(boats, who->boat) : nullptr;
            return glm::length((boat ? boat->toWorld(who->position) : who->position) - here) < kEarshot;
        };
        const auto band = std::ranges::find_if(all, together);
        next.tune = which != kAnyTune ? which : band != all.end() ? band->tune : m_lastTune.contains(id) ? m_lastTune[id] : uint8_t{0};
        if (which == kAnyTune || (band != all.end() && band->tune == which)) {
            if (band != all.end()) next.since = band->since;
        } else if (before.tune == which) return true;
        else
            for (Performance& x : all)
                if (together(x)) x.tune = next.tune, x.since = now;
        m_lastTune[id] = next.tune;
        if (p.tool != Tool::Instrument) p.tool = Tool::Hands;
    }
    if (mine != all.end()) *mine = next;
    else if (all.size() < kMaxPerformances) all.push_back(next);
    return true;
}

std::vector<MusicAt> Adventure::music(std::span<const Person> people, std::span<const BoatState> boats) const {
    std::vector<MusicAt> all;
    for (const Performance& x : m_state.performances)
        if (const auto who = std::ranges::find(people, x.player, &Person::id); x.tune != Performance::kNone && who != people.end()) all.push_back({worldPose(*who->state, boats).position, x.tune, x.since});
    return all;
}
bool Adventure::musicAboard(uint16_t boat) const { return boat && std::ranges::contains(m_musicAboard, boat); }

void Adventure::stepMusic(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, float dt) {
    const double now = sim.sea->time();
    std::erase_if(m_state.performances, [&](const Performance& x) {
        const auto who = std::ranges::find(people, x.player, &Person::id);
        if (who == people.end() || !handsFree(*who->state) || x.since > now + 5.0) return true;
        const PlayerState& p = *who->state;
        if (x.tune != Performance::kNone) return instrumentOf(p) < 0;
        const EmoteType& e = emotes()[x.emote];
        const bool walks = glm::length(flat(p.velocity)) > 0.6f || !p.grounded;
        return p.carrying || p.tool != Tool::Hands || (e.seconds > 0.0f && now > x.since + static_cast<double>(e.seconds)) || ((e.still || e.seconds == 0.0f) && walks && now > x.since + 0.3);
    });
    for (Performance& x : m_state.performances)
        if (const auto who = std::ranges::find(people, x.player, &Person::id); who != people.end() && glm::length(flat(who->state->velocity)) > 0.6f) x.yaw = who->state->yaw;
    m_music = music(people, boats);
    m_musicAboard.clear();
    for (const Performance& x : m_state.performances)
        if (const auto who = std::ranges::find(people, x.player, &Person::id); x.tune != Performance::kNone && who != people.end() && who->state->boat) m_musicAboard.push_back(who->state->boat);

    // The people of a village stop and listen, and a coin comes flying now and then
    m_sinceCoin += dt;
    const bool coins = m_sinceCoin > kBusking;
    if (coins) m_sinceCoin = 0.0f;
    if (m_music.empty()) return void(m_sinceCoin = std::min(m_sinceCoin, 0.0f));
    std::vector<uint64_t> paid; // a band shares
    for (const Performance& x : m_state.performances) {
        if (x.tune == Performance::kNone) continue;
        const auto who = std::ranges::find(people, x.player, &Person::id);
        if (who == people.end() || who->state->boat) continue;
        const glm::vec3 here = who->state->position;
        const auto island = sim.world->nearestIsland(flat(here), 60.0f);
        const auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
        if (!life) continue;
        uint32_t audience = 0;
        size_t held = static_cast<size_t>(std::ranges::count(m_state.chats, 0, &Chat::line));
        for (size_t i = 0; i < life->people.size(); ++i) {
            const double at = villagerTime(m_state.chats, *island, i, now);
            const VillagerPose pose = sim.pose(*island, *life, i, at);
            if (pose.indoors || pose.lying || glm::length(pose.position - here) > kEarshot) continue;
            ++audience;
            if (!pose.walking || sim.clock.paused || now - at > kListens || glm::length(pose.position - here) > 0.6f * kEarshot) continue;
            const Chat* c = chatWith(m_state.chats, *island, i);
            if (c ? now < c->until - 0.3 : held >= kMostListeners) continue;
            if (c) m_state.chats.erase(m_state.chats.begin() + (c - m_state.chats.data()));
            else ++held;
            if (m_state.chats.size() >= kMaxChats) continue; // whoever is being talked to comes first
            m_state.chats.push_back({static_cast<int16_t>(island->cellX), static_cast<int16_t>(island->cellZ), static_cast<uint8_t>(i), 0, at, now + 0.5});
        }
        if (!coins || !audience || std::ranges::contains(paid, island->id())) continue;
        paid.push_back(island->id());
        auto& [day, given] = m_purses[island->id()];
        if (const auto today = static_cast<int32_t>(std::floor(sim.clock.hoursAt(now) / 24.0)); today != day) day = today, given = 0;
        const uint32_t tip = std::min(1u + audience / 2u, kPurse - std::min(given, kPurse)) * (sim.celebrating(*island, now) ? 2u : 1u);
        if (!tip) continue;
        given += tip, m_state.gold += tip;
        tell(EventKind::Tipped, x.player, static_cast<uint16_t>(tip));
    }
}

} // namespace ocean
