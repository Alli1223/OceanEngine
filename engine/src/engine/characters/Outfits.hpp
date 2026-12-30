#pragma once

#include "engine/characters/Appearance.hpp"

// What people of the islands wear, by what they are. Everybody looks a little different (seed).
// A new one: a name here and a case in dress().
namespace ocean {

enum class Outfit : uint8_t { Farmer, Matron, Elder, Granny, Fisher, Cook, Weaver, Boy, Girl, Smith, Watch, Trader, Merchant, Joiner, Barber, Harbour, Count };
Appearance dress(Outfit outfit, uint32_t seed);

} // namespace ocean
