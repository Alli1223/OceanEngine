#pragma once

#include "Widgets.hpp"

// Pictures of what goes into a pack. `size`: half of how wide they are
namespace game {

void itemIcon(Canvas& draw, const ocean::ItemType& type, glm::vec2 at, float size, float alpha = 1.0f);
void weaponIcon(Canvas& draw, ocean::WeaponHold hold, glm::vec2 at, float size, float alpha = 1.0f);

} // namespace game
