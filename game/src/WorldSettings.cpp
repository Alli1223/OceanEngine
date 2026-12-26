#include "WorldSettings.hpp"

#include <imgui.h>

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>

namespace game {

namespace {

using ocean::kIslandCovers;

// Widgets that report an edit once it is finished, not on every step of a drag.
struct Editor {
    bool changed = false;
    void done() { changed |= ImGui::IsItemDeactivatedAfterEdit(); }
    void slider(const char* label, float& v, float lo, float hi, const char* format = "%.2f") {
        ImGui::SliderFloat(label, &v, lo, hi, format);
        done();
    }
    void slider(const char* label, int& v, int lo, int hi) {
        ImGui::SliderInt(label, &v, lo, hi);
        done();
    }
    void range(const char* label, ocean::Range& r, float lo, float hi, const char* format = "%.0f") {
        ImGui::DragFloatRange2(label, &r.min, &r.max, (hi - lo) * 0.004f, lo, hi, format, nullptr, ImGuiSliderFlags_AlwaysClamp);
        done();
    }
    void range(const char* label, ocean::IntRange& r, int lo, int hi) {
        ImGui::DragIntRange2(label, &r.min, &r.max, 0.05f, lo, hi, "%d", nullptr, ImGuiSliderFlags_AlwaysClamp);
        done();
    }
    void color(const char* label, glm::vec3& c) {
        ImGui::ColorEdit3(label, &c.x, ImGuiColorEditFlags_Float);
        done();
    }
};

void drawType(Editor& e, ocean::IslandType& type) {
    if (ImGui::TreeNode("Landscape")) {
        ocean::TerrainShape& t = type.terrain;
        e.range("Hill height (m)", t.peak, 0.0f, 120.0f);
        e.range("Beach width (m)", t.beachWidth, 3.0f, 50.0f);
        e.slider("Ridges", t.ridges, 0.0f, 1.0f);
        e.slider("Roughness", t.roughness, 0.0f, 2.0f);
        e.slider("Irregular coast", t.coastWarp, 0.0f, 0.7f);
        e.slider("Cliffs", t.cliffs, 0.0f, 1.0f);
        e.range("Cliff height (m)", t.cliffHeight, 0.0f, 30.0f);
        e.range("Bays", t.bays, 0, 6);
        e.range("Coves", t.coves, 0, 4);
        e.range("Peninsulas", t.peninsulas, 0, 5);
        e.range("Islets", t.islets, 0, 6);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Trees and plants (density)")) {
        for (ocean::FloraLayer& layer : type.flora) e.slider(layer.name.c_str(), layer.density, 0.0f, 1.0f);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Wildlife (groups per island)")) {
        for (ocean::WildlifeSpec& w : type.wildlife) e.range(w.name.c_str(), w.groups, 0, 60);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Landmarks (chance)")) {
        for (ocean::IslandFeature& f : type.features) e.slider(f.name.c_str(), f.chance, 0.0f, 1.0f);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Ground colours")) {
        ocean::GroundPalette& g = type.ground;
        e.color("Sand", g.sand);
        e.color("Grass, dark", g.grassDark);
        e.color("Grass, light", g.grassLight);
        e.color("Forest floor", g.forestFloor);
        e.color("Bare ground", g.bare);
        e.color("Rock", g.rock);
        e.color("Sea floor", g.seabed);
        ImGui::TreePop();
    }
}

template <typename T> std::optional<T> parse(std::string_view text) {
    T v{};
    const auto r = std::from_chars(text.data(), text.data() + text.size(), v);
    if (r.ec != std::errc{} || r.ptr != text.data() + text.size()) return std::nullopt;
    return v;
}

} // namespace

bool drawWorldSettings(ocean::WorldParams& p) {
    static bool automatic = true;
    Editor e;
    ImGui::PushItemWidth(ImGui::GetFontSize() * 11.0f);
    ImGui::Checkbox("Apply changes at once", &automatic);

    int seed = static_cast<int>(p.seed);
    if (ImGui::InputInt("Seed", &seed)) p.seed = static_cast<uint32_t>(seed);
    e.done();
    e.slider("Island chance", p.islandChance, 0.0f, 1.0f);
    e.slider("Island spacing (m)", p.cellSize, 400.0f, 2000.0f, "%.0f");
    e.range("Island radius (m)", p.radius, 30.0f, 600.0f);
    e.slider("Huge islands", p.giantChance, 0.0f, 1.0f);
    e.range("Their radius (m)", p.giantRadius, 490.0f, 740.0f);
    e.slider("Bays and coves", p.coastDetail, 0.0f, 2.0f);

    ImGui::SeparatorText("How common");
    for (ocean::IslandType& t : p.types) e.slider(t.name.c_str(), t.weight, 0.0f, 1.0f);
    for (size_t i = 0; i < p.coverWeights.size(); ++i) e.slider(kIslandCovers[i].name, p.coverWeights[i], 0.0f, 1.0f);
    e.slider("Villages", p.villageChance, 0.0f, 1.0f);
    e.range("Houses", p.villageHouses, 1, 50);
    e.slider("Landmarks", p.featureChance, 0.0f, 3.0f);

    ImGui::SeparatorText("How dense");
    e.slider("Trees", p.treeDensity, 0.0f, 1.5f);
    e.slider("Undergrowth", p.plantDensity, 0.0f, 1.5f);
    e.slider("Rocks", p.rockDensity, 0.0f, 3.0f);
    e.slider("Sea floor plants", p.marineDensity, 0.0f, 1.5f);

    if (ImGui::TreeNode("Home island")) {
        if (ImGui::BeginCombo("Type", p.types[static_cast<size_t>(p.homeType)].name.c_str())) {
            for (size_t i = 0; i < p.types.size(); ++i)
                if (ImGui::Selectable(p.types[i].name.c_str(), static_cast<int>(i) == p.homeType)) {
                    p.homeType = static_cast<int>(i);
                    e.changed = true;
                }
            ImGui::EndCombo();
        }
        if (ImGui::BeginCombo("Cover", kIslandCovers[static_cast<size_t>(p.homeCover)].name)) {
            for (size_t i = 0; i < kIslandCovers.size(); ++i)
                if (ImGui::Selectable(kIslandCovers[i].name, i == static_cast<size_t>(p.homeCover))) {
                    p.homeCover = static_cast<ocean::IslandCover>(i);
                    e.changed = true;
                }
            ImGui::EndCombo();
        }
        e.changed |= ImGui::Checkbox("Village", &p.homeVillage);
        e.slider("Radius (m)", p.homeRadius, 60.0f, 740.0f, "%.0f");
        ImGui::TreePop();
    }
    ImGui::SeparatorText("Island types");
    for (ocean::IslandType& t : p.types)
        if (ImGui::TreeNode(t.id.c_str(), "%s", t.name.c_str())) {
            drawType(e, t);
            ImGui::TreePop();
        }
    ImGui::Separator();
    ImGui::PopItemWidth();
    return e.changed && automatic;
}

bool setWorldParam(ocean::WorldParams& p, std::string_view name, std::string_view value) {
    // Named choices for the home island
    if (name == "home") {
        for (size_t i = 0; i < p.types.size(); ++i)
            if (p.types[i].id == value) {
                p.homeType = static_cast<int>(i);
                return true;
            }
        return false;
    }
    auto coverFrom = [](std::string_view s) -> std::optional<size_t> {
        for (size_t i = 0; i < kIslandCovers.size(); ++i)
            if (s == kIslandCovers[i].name || (s == "forest" && i == static_cast<size_t>(ocean::IslandCover::Forest))) return i;
        return std::nullopt;
    };
    if (name == "cover") {
        const auto c = coverFrom(value);
        if (c) p.homeCover = static_cast<ocean::IslandCover>(*c);
        return c.has_value();
    }

    const auto number = parse<float>(value);
    if (!number) return false;
    const float v = std::max(*number, 0.0f);
    if (const auto c = coverFrom(name)) {
        p.coverWeights[*c] = v;
        return true;
    }
    for (ocean::IslandType& t : p.types)
        if (t.id == name) {
            t.weight = v;
            return true;
        }
    if (name == "village") p.homeVillage = v != 0.0f;
    else if (name == "size") p.homeRadius = std::max(v, 30.0f);
    else if (name == "villages") p.villageChance = v;
    else if (name == "houses-min") p.villageHouses.min = static_cast<int>(v);
    else if (name == "houses-max") p.villageHouses.max = static_cast<int>(v);
    else if (name == "trees") p.treeDensity = v;
    else if (name == "plants") p.plantDensity = v;
    else if (name == "rocks") p.rockDensity = v;
    else if (name == "marine") p.marineDensity = v;
    else if (name == "landmarks") p.featureChance = v;
    else if (name == "coast") p.coastDetail = v;
    else if (name == "chance") p.islandChance = v;
    else if (name == "spacing") p.cellSize = std::max(v, 300.0f);
    else if (name == "giants") p.giantChance = v;
    else if (name == "size-min") p.radius.min = std::max(v, 30.0f);
    else if (name == "size-max") p.radius.max = std::max(v, 30.0f);
    else return false;
    return true;
}

std::string describeIsland(const ocean::WorldGenerator& world, const ocean::Island& island) {
    return std::format("{}, {}{}, {:.0f} m across", world.type(island).name, kIslandCovers[static_cast<size_t>(island.cover)].name,
                       island.village ? std::format(", {} of up to {} houses", island.town().name, island.houses) : "", static_cast<double>(2.0f * island.radius));
}

} // namespace game
