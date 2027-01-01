#pragma once

#include <engine/items/ShipDesign.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// The ships this player has designed: one file each, in a folder beside that of the worlds.
namespace game {

struct SavedDesign {
    std::filesystem::path path;
    ocean::ShipDesign design;
    double age = 0.0; // seconds since it was last saved
};

std::filesystem::path designsFolder(); // empty if there is no home directory
std::vector<SavedDesign> savedDesigns(const std::filesystem::path& folder); // the latest first, without those that cannot be read
// Under that name; one that is called the same is replaced. False: it did not work.
bool saveDesign(const std::filesystem::path& folder, ocean::ShipDesign design);
std::string freeDesignName(const std::vector<SavedDesign>& designs, const std::string& ship); // for players who don't type one

} // namespace game
