#include "engine/homestead/Crop.hpp"

#include <algorithm>

namespace ocean {

const std::vector<CropType>& crops() {
    using K = PropKind;
    static const std::vector<CropType> all{
        {.id = "carrots", .name = "carrots", .about = "Quick, and hard to get wrong.", .item = "carrot-crate", .yield = 2, .seconds = 300.0f, .seed = 3, .grown = K::Carrots, .ripe = K::CarrotsRipe, .inRow = 8},
        {.id = "cabbages", .name = "cabbages", .about = "Every ship's cook asks for them.", .item = "cabbage-crate", .yield = 2, .seconds = 420.0f, .seed = 4, .grown = K::Cabbages, .ripe = K::CabbagesRipe, .inRow = 6},
        {.id = "wheat", .name = "wheat", .about = "Gold in the evening sun.", .item = "wheat-sheaf", .yield = 3, .seconds = 540.0f, .seed = 5, .grown = K::Wheat, .ripe = K::WheatRipe, .inRow = 11},
        {.id = "sunflowers", .name = "sunflowers", .about = "Taller than whoever planted them.", .item = "sunflower-pail", .yield = 2, .seconds = 660.0f, .seed = 7, .grown = K::Sunflowers, .ripe = K::SunflowersRipe, .inRow = 5},
        {.id = "tomatoes", .name = "tomatoes", .about = "Up their sticks, in the sun.", .item = "tomato-crate", .yield = 3, .seconds = 780.0f, .seed = 9, .grown = K::Tomatoes, .ripe = K::TomatoesRipe, .inRow = 5},
        {.id = "peppers", .name = "fire peppers", .about = "They bear again after the harvest.", .item = "pepper-crate", .yield = 2, .seconds = 960.0f, .seed = 18, .again = 0.45f, .grown = K::Peppers, .ripe = K::PeppersRipe, .inRow = 6},
        {.id = "pumpkins", .name = "pumpkins", .about = "They take their time, and all the room.", .item = "pumpkin-crate", .yield = 3, .seconds = 1080.0f, .seed = 12, .grown = K::Pumpkins, .ripe = K::PumpkinsRipe, .inRow = 3},
        {.id = "tea", .name = "tea", .about = "The bushes stay, and grow new leaves.", .item = "tea-chest", .yield = 2, .seconds = 1500.0f, .seed = 30, .again = 0.5f, .grown = K::Tea, .ripe = K::TeaRipe, .inRow = 4},
    };
    return all;
}
uint8_t cropIndex(std::string_view id) {
    const auto it = std::ranges::find(crops(), id, &CropType::id);
    return it == crops().end() ? kNoCrop : static_cast<uint8_t>(it - crops().begin());
}

float Plot::wetAt(double now) const { return std::clamp(wet - static_cast<float>(std::max(now - since, 0.0)), 0.0f, kWetSeconds); }
float Plot::grownAt(double now) const {
    const float watered = std::min(static_cast<float>(std::clamp(now - since, 0.0, 1e6)), wet);
    return std::clamp((grown + watered) / spec().seconds, 0.0f, 1.0f);
}
void Plot::settle(double now) {
    grown = grownAt(now) * spec().seconds, wet = wetAt(now);
    since = now;
}

} // namespace ocean
