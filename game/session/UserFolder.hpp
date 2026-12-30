#pragma once

#include <filesystem>
#include <string_view>

namespace game {

// The game's own folder in one that belongs to the user, such as ~/.config. The game used to be called Ocean:
// whoever has only the folder of that name keeps it, with their worlds and settings.
std::filesystem::path userFolder(const std::filesystem::path& parent, std::string_view inIt); // inIt: the file or folder that is looked for

} // namespace game
