#include "engine/items/Lantern.hpp"

#include <array>

namespace ocean {

std::span<const LanternType> lanterns() {
    using K = PropKind;
    static constexpr std::array<LanternType, 6> all{{
        {.id = "candle-lantern", .name = "a candle lantern", .about = "A stub of candle behind glass. Better than the dark.", .price = 12, .market = true, .mesh = K::CandleLantern, .hangs = 0.25f, .color = {1.0f, 0.56f, 0.24f}, .radius = 7.0f, .intensity = 2.0f, .flicker = 0.55f},
        {.id = "ship-lantern", .name = "a ship's lantern", .about = "Oil and a good wick: steady in any wind.", .price = 35, .market = true, .mesh = K::HandLantern, .hangs = 0.315f, .radius = 11.0f, .intensity = 2.8f, .flicker = 0.22f},
        {.id = "paper-lantern", .name = "a paper lantern", .about = "On a stick of bamboo. Soft, rosy, and a little festive.", .price = 50, .mesh = K::PaperLantern, .hangs = 0.42f, .color = {1.0f, 0.50f, 0.36f}, .radius = 12.0f, .intensity = 2.5f, .flicker = 0.08f},
        {.id = "bullseye-lantern", .name = "a bullseye lantern", .about = "Its lens throws the light a long way ahead.", .price = 90, .mesh = K::BullseyeLantern, .hangs = 0.30f, .color = {1.0f, 0.80f, 0.52f}, .radius = 13.0f, .intensity = 3.6f, .flicker = 0.05f, .throws = 7.0f},
        {.id = "glow-jar", .name = "a jar of glowing plankton", .about = "Cold blue light. The only one that burns under water.", .price = 140, .mesh = K::GlowJar, .hangs = 0.27f, .color = {0.20f, 0.85f, 1.0f}, .radius = 12.0f, .intensity = 2.6f, .flicker = 0.12f, .wet = true},
        {.id = "storm-lantern", .name = "a storm lantern", .about = "Brass, heavy, and as bright as a small lighthouse.", .price = 180, .mesh = K::StormLantern, .hangs = 0.44f, .color = {1.0f, 0.76f, 0.46f}, .radius = 18.0f, .intensity = 4.2f, .flicker = 0.06f},
    }};
    return all;
}

} // namespace ocean
