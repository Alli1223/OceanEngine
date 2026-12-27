#pragma once

#include <engine/items/ItemType.hpp>

#include <string>

namespace game {

// Dark wood and lamplight: how the panels look that belong to the game itself. Lasts as long as the object.
class PanelLook {
public:
    PanelLook();
    ~PanelLook();
    PanelLook(const PanelLook&) = delete;
    PanelLook& operator=(const PanelLook&) = delete;
};

std::string itemTitle(const ocean::ItemType& type); // "a deep sofa" -> "Deep sofa"

} // namespace game
