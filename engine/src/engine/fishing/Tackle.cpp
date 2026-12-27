#include "engine/fishing/Tackle.hpp"

#include <algorithm>
#include <array>

namespace ocean {

namespace {
// clang-format off
constexpr std::array<RodType, kRodCount> kRods{{
    //                                   strength reel  cast  line  lure  length price start
    {"stick",     "a bent stick",          30.f, 1.5f, 11.f, 18.f, 0.90f, 1.45f,    0, 4, "It was lying on a beach. It still thinks it is."},
    {"bamboo",    "a bamboo pole",         48.f, 2.0f, 15.f, 25.f, 1.00f, 2.10f,   25, 2, "Light, springy, and beloved by grandfathers."},
    {"ash",       "an ash rod",            75.f, 2.6f, 20.f, 34.f, 1.00f, 1.95f,   80, 1, "An honest rod with a wooden reel."},
    {"mop",       "a mop with a line on it", 60.f, 1.8f, 13.f, 24.f, 1.25f, 1.60f, 45, 0, "The odder the fish, the better it likes this."},
    {"sea-rod",   "a sailor's sea rod",   130.f, 2.9f, 26.f, 46.f, 1.00f, 2.05f,  180, 0, "Bound in tarred twine. For fish that argue."},
    {"coral",     "a coral rod",          115.f, 3.2f, 28.f, 44.f, 1.60f, 2.00f,  280, 0, "Grown, not made. Fish come up to look at it."},
    {"clockwork", "a clockwork rod",      175.f, 4.3f, 32.f, 55.f, 1.10f, 1.95f,  450, 0, "Winds itself in. Ticks when it is excited."},
    {"whalebone", "a whalebone rod",      300.f, 3.3f, 28.f, 75.f, 1.00f, 1.85f,  700, 0, "Made for things with an opinion about boats."},
    {"admiral",   "the Admiral's golden rod", 380.f, 4.4f, 40.f, 90.f, 1.40f, 2.15f, 1600, 0, "He never caught a thing with it."},
}};
constexpr std::array<BobberType, kBobberCount> kBobbers{{
    //                                      window lure   favours             grip price start
    {"cork",    "a cork",                   1.10f, 1.00f, Favours::All,       2.2f,   0, true,  "From a bottle of something good."},
    {"red",     "a red and white float",    1.25f, 1.05f, Favours::All,       2.2f,   0, true,  "Easy to see."},
    {"quill",   "a goose quill",            1.70f, 1.00f, Favours::All,       2.6f,  20, false, "Shows the smallest nibble, and gives you longer to strike."},
    {"glass",   "a glass ball",             1.15f, 1.05f, Favours::Deep,      1.9f,  45, false, "Fish of the deep water come up to see themselves in it."},
    {"lantern", "a lantern float",          1.20f, 1.10f, Favours::Night,     2.2f,  60, false, "Lit from within. Night fish can't stay away."},
    {"duck",    "a rubber duck",            1.20f, 1.05f, Favours::Silly,     2.0f,  35, false, "Attracts a certain kind of fish."},
    {"boat",    "a little boat",            1.30f, 1.00f, Favours::Trolling,  1.0f,  55, false, "Tow it behind the ship: fast fish chase it."},
    {"skull",   "a grinning skull",         1.00f, 0.80f, Favours::Big,       2.8f, 120, false, "Small fish are afraid of it. Big ones are not."},
}};
// clang-format on
} // namespace

const RodType& rodType(RodKind kind) { return kRods[std::min(static_cast<size_t>(kind), kRodCount - 1)]; }
const BobberType& bobberType(BobberKind kind) { return kBobbers[std::min(static_cast<size_t>(kind), kBobberCount - 1)]; }

} // namespace ocean
