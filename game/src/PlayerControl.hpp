#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/platform/Input.hpp>
#include <engine/render/Camera.hpp>
#include <engine/world/WorldGenerator.hpp>

namespace game {

enum class ViewMode { FirstPerson, ThirdPerson };

// Keyboard and mouse -> what the player does.
ocean::PlayerControls readControls(const ocean::Input& input, bool captured, float sensitivity);
// Puts the camera behind the player's eyes, or behind their back.
void followPlayer(ocean::FlyCamera& camera, const ocean::GameClient& client, const ocean::WorldGenerator& world, ViewMode mode);
// Prompts, station help and name tags, drawn over the scene.
void drawHud(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera, bool captured, bool panelOpen);
// The same while flying about in no-clip.
void drawFlightHud(Ui& ui, const ocean::FlyCamera& camera, bool captured);

} // namespace game
