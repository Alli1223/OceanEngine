#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>

#include <string>

// Who belongs to whom, in words: ships, their crews and towns.
namespace game {

std::string shipTitle(const ocean::GameClient& client, uint16_t ship);           // "your sloop", "the Sea Cloud", "Anna's sloop"
std::string townTitle(const ocean::GameClient& client, const ocean::Homestead& land); // "Anna's village", or "the village" that nobody has founded
bool player(uint8_t id);                                                         // not a hired hand, nor a villager
size_t playersHere(const ocean::GameClient& client);                             // themselves included

// Shipmates are found at any distance; everybody else has a name when one stands next to them. Ships of others say whose they are.
void drawNameTags(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera);

} // namespace game
