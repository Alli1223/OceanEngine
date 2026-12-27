#pragma once

#include "Widgets.hpp"

#include <engine/fishing/FishType.hpp>
#include <engine/multiplayer/GameClient.hpp>

#include <optional>
#include <string>
#include <vector>

namespace game {

void fishPicture(Canvas& draw, ocean::FishKind kind, glm::vec2 centre, float width, bool known = true, float alpha = 1.0f); // unknown: only its shadow
void fishingPrompts(const ocean::GameClient& client, std::vector<std::string>& lines); // what the keys do for somebody with a rod, or a fish

// On the screen while fishing: how far the cast goes, how the fight stands, what has been caught.
class FishingHud {
public:
    void follow(const ocean::GameClient& client, const ocean::AdventureEvent& event);
    void draw(Ui& ui, const ocean::GameClient& client);

private:
    struct Card {
        ocean::FishKind kind;
        uint16_t worth = 0;
        bool first = false, best = false;
        std::string who; // empty: it is one's own
        float age = 0.0f;
    };
    std::optional<Card> m_card;
    float m_lean = 0.0f;
};

} // namespace game
