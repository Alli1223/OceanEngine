#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <optional>
#include <string>

// The belt at the bottom of the screen: the first ten places of one's pack, which the number keys take from.
namespace game {

inline constexpr float kBeltRoom = 78.0f; // how much of the bottom of the screen it takes
inline constexpr int kEmptyHands = -1;

const char* beltKey(size_t slot); // "1" to "9" and "0"
// The key that takes it in hand; "I" if it is at the bottom of their bag, and nothing if they have none
std::string keyFor(const ocean::Pack& pack, ocean::Tool gear, uint8_t kind = ocean::kAnyKind);
// "3  take the net", or what is to be said to those without one
std::string takePrompt(const ocean::Pack& pack, ocean::Tool gear, std::string_view what, std::string_view without);

// One place, here or in the bag: how it looks. `lit`: how much it is the chosen one, 0..1
void packSlot(Ui& ui, const ocean::GameClient& client, const Rect& where, const ocean::ItemType* type, const char* key, float lit, float glow = 0.0f);

class Belt {
public:
    void draw(Ui& ui, const ocean::GameClient& client, int chosen);

private:
    int m_chosen = kEmptyHands;
    uint8_t m_type = 0;
    float m_since = 9.0f; // since something else was chosen: then its name shows for a moment
};

} // namespace game
