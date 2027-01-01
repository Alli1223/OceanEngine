#include "ShipDesigns.hpp"

#include "SavedWorlds.hpp"

#include <algorithm>
#include <chrono>
#include <random>
#include <system_error>

namespace game {

namespace {
constexpr const char* kEnding = ".ship";
}

std::filesystem::path designsFolder() {
    const std::filesystem::path worlds = worldsFolder();
    return worlds.empty() ? worlds : worlds.parent_path() / "ships";
}

std::vector<SavedDesign> savedDesigns(const std::filesystem::path& folder) {
    std::vector<SavedDesign> all;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (it->path().extension() != kEnding) continue;
        auto design = ocean::readDesign(it->path());
        if (!design) continue;
        SavedDesign& d = all.emplace_back(SavedDesign{.path = it->path(), .design = std::move(*design)});
        std::error_code unknown;
        if (const auto written = std::filesystem::last_write_time(d.path, unknown); !unknown) d.age = std::max(std::chrono::duration<double>(std::filesystem::file_time_type::clock::now() - written).count(), 0.0);
    }
    std::ranges::stable_sort(all, {}, &SavedDesign::age);
    return all;
}

bool saveDesign(const std::filesystem::path& folder, ocean::ShipDesign design) {
    if (folder.empty()) return false;
    design.name = ocean::cleanName(std::move(design.name));
    if (design.name.empty()) return false;
    const auto known = savedDesigns(folder);
    const auto old = std::ranges::find(known, design.name, [](const SavedDesign& d) { return d.design.name; });
    // The same ship goes on under her number; another one of that name gets a number of her own
    if (old != known.end() && old->design.type == design.type) design.id = old->design.id;
    else {
        std::random_device dice;
        design.id = static_cast<uint64_t>(dice()) << 32 | dice();
    }
    return ocean::writeDesign(old != known.end() ? old->path : freePath(folder, design.name, "ship", kEnding), design);
}

std::string freeDesignName(const std::vector<SavedDesign>& designs, const std::string& ship) {
    for (int n = 1;; ++n) {
        const std::string number = n > 1 ? " " + std::to_string(n) : "", name = ("My " + ship).substr(0, ocean::kMaxDesignName - number.size()) + number;
        if (std::ranges::none_of(designs, [&](const SavedDesign& d) { return d.design.name == name; })) return name;
    }
}

} // namespace game
