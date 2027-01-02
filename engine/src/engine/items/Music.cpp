#include "engine/items/Music.hpp"

#include "engine/items/ItemType.hpp"
#include "engine/player/Player.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

std::span<const TuneType> tunes() {
    static constexpr std::array<TuneType, 4> all{{
        {"The Fair Wind", "A shanty for hauling and for harbours"},
        {"Drunken Sailor", "Everybody knows this one"},
        {"The Cat's Breakfast", "A jig, and a quick one"},
        {"Lanterns on the Water", "A slow waltz, for the evening", true},
    }};
    return all;
}

std::span<const InstrumentType> instruments() {
    using K = PropKind;
    static constexpr std::array<InstrumentType, 4> all{{
        {"concertina", "a concertina", "Squeezes a tune and its chords out of thin air.", 70, K::Concertina, Motion::Concertina},
        {"fiddle", "a fiddle", "Makes feet move before heads agree.", 85, K::Fiddle, Motion::PlayFiddle},
        {"tin-whistle", "a tin whistle", "Small, bright, and heard over any wind.", 30, K::TinWhistle, Motion::PlayWhistle},
        {"hand-drum", "a hand drum", "Keeps the others together.", 45, K::HandDrum, Motion::PlayDrum},
    }};
    return all;
}
int instrumentOf(uint8_t carrying) {
    if (!carrying || carrying > itemTypes().size()) return -1;
    const InstrumentType* i = itemTypes()[carrying - 1u].instrument;
    return i ? static_cast<int>(i - instruments().data()) : -1;
}
int instrumentOf(const PlayerState& p) { return p.tool == Tool::Instrument && p.held < instruments().size() ? p.held : instrumentOf(p.carrying); }

std::span<const EmoteType> emotes() {
    static constexpr std::array<EmoteType, 10> all{{
        {"Wave", Motion::Wave, 2.6f},
        {"Point", Motion::Point, 2.6f},
        {"Cheer", Motion::Cheer, 2.8f},
        {"Clap", Motion::Clap},
        {"Bow", Motion::Bow, 2.6f, true},
        {"Laugh", Motion::Laugh, 3.2f},
        {"Dance", Motion::Dance, 0.0f, true},
        {"Hornpipe", Motion::Hornpipe, 0.0f, true},
        {"Think", Motion::Ponder},
        {"Sit down", Motion::SitDown, 0.0f, true},
    }};
    return all;
}

const MusicAt* musicNear(std::span<const MusicAt> all, glm::vec3 at, float reach) {
    const MusicAt* best = nullptr;
    for (const MusicAt& m : all)
        if (const float d = glm::length(m.at - at); d < reach) reach = d, best = &m;
    return best;
}

Motion movedBy(const MusicAt& music, uint32_t seed) {
    if (tunes()[music.tune % tunes().size()].slow) return seed % 3u == 0u ? Motion::ArmsFolded : Motion::Sway;
    constexpr std::array kWays{Motion::Dance, Motion::Clap, Motion::Hornpipe, Motion::Clap, Motion::Dance, Motion::Sway};
    return kWays[(seed >> 3) % kWays.size()];
}

MusicAt programme(double time, glm::vec3 at) {
    const auto n = static_cast<int64_t>(std::floor(time / (2.0 * kTuneSeconds)));
    const auto count = static_cast<int64_t>(tunes().size());
    return {at, static_cast<uint8_t>((n % count + count) % count), 2.0 * kTuneSeconds * static_cast<double>(n)};
}

} // namespace ocean
