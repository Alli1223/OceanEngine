#include "engine/foraging/FindType.hpp"

#include "engine/world/IslandType.hpp"

namespace ocean {

const FindType& findType(FindKind kind) {
    using H = Habitat;
    static const std::array<FindType, kFindKindCount> types{{
        {.id = "honeycomb", .name = "a honeycomb", .island = "temperate", .habitat = H::Edge, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 10, .meal = 150.0f, .size = 0.14f,
         .where = "In beehives at the edge of the woods. Best after dark", .remark = "Bees sleep at night and stay in when it rains"},
        {.id = "mushroom", .name = "a penny bun", .island = "temperate", .habitat = H::Forest, .spacing = 13.0f, .density = 0.42f, .low = 2.0f, .high = 1000.0f, .price = 5, .size = 0.17f,
         .where = "In the woods", .remark = "Smells of rain and old leaves"},
        {.id = "chanterelle", .name = "a golden chanterelle", .island = "temperate", .habitat = H::Forest, .spacing = 30.0f, .density = 0.30f, .low = 5.0f, .high = 1000.0f, .price = 16, .size = 0.16f,
         .where = "Deep in the woods, on higher ground. Rare", .remark = "Cooks would sell their hats for it"},
        {.id = "blackberries", .name = "a handful of blackberries", .island = "temperate", .habitat = H::Edge, .spacing = 12.0f, .density = 0.42f, .low = 1.8f, .high = 1000.0f, .price = 4, .meal = 40.0f, .size = 0.30f,
         .where = "Where the woods end", .remark = "Purple fingers give you away"},
        {.id = "apple", .name = "a wild apple", .island = "temperate", .habitat = H::Open, .spacing = 14.0f, .density = 0.36f, .low = 2.0f, .high = 1000.0f, .price = 4, .meal = 60.0f, .size = 0.13f,
         .where = "In meadows", .remark = "Sour, crisp, and gone in six bites"},
        {.id = "hazelnuts", .name = "a cluster of hazelnuts", .island = "temperate", .habitat = H::Forest, .spacing = 15.0f, .density = 0.38f, .low = 2.0f, .high = 1000.0f, .price = 5, .meal = 50.0f, .size = 0.13f,
         .where = "In the woods", .remark = "The squirrels are watching you"},
        {.id = "lavender", .name = "a sprig of lavender", .island = "temperate", .habitat = H::Open, .spacing = 12.0f, .density = 0.38f, .low = 2.5f, .high = 1000.0f, .price = 6, .size = 0.30f,
         .where = "In sunny meadows", .remark = "Keeps moths out of the sails"},
        {.id = "clover", .name = "a four-leaf clover", .island = "temperate", .habitat = H::Open, .spacing = 34.0f, .density = 0.26f, .low = 2.0f, .high = 1000.0f, .price = 28, .size = 0.13f,
         .where = "Somewhere in a meadow. Very rare", .remark = "Every sailor needs a little luck"},
        {.id = "amber", .name = "a lump of amber", .island = "temperate", .habitat = H::Anywhere, .spacing = 26.0f, .density = 0.24f, .low = 0.45f, .high = 1.4f, .price = 34, .size = 0.12f,
         .where = "Washed up on the beach. Rare", .remark = "There is a very old gnat in it"},

        {.id = "coconut", .name = "a coconut", .island = "tropical", .habitat = H::Anywhere, .spacing = 13.0f, .density = 0.45f, .low = 1.0f, .high = 3.6f, .price = 6, .meal = 70.0f, .size = 0.17f,
         .where = "Under the palms by the beach", .remark = "Best not stand underneath"},
        {.id = "mango", .name = "a mango", .island = "tropical", .habitat = H::Forest, .spacing = 14.0f, .density = 0.36f, .low = 2.2f, .high = 1000.0f, .price = 5, .meal = 70.0f, .size = 0.13f,
         .where = "In the jungle", .remark = "Impossible to eat with dignity"},
        {.id = "pineapple", .name = "a pineapple", .island = "tropical", .habitat = H::Open, .spacing = 13.0f, .density = 0.36f, .low = 1.8f, .high = 1000.0f, .price = 7, .meal = 80.0f, .size = 0.28f,
         .where = "In clearings", .remark = "Wears its own crown"},
        {.id = "bananas", .name = "a bunch of bananas", .island = "tropical", .habitat = H::Forest, .spacing = 16.0f, .density = 0.36f, .low = 2.0f, .high = 40.0f, .price = 5, .meal = 80.0f, .size = 0.20f,
         .where = "In the jungle, not too high up", .remark = "Mind where you drop the peel"},
        {.id = "hibiscus", .name = "a hibiscus flower", .island = "tropical", .habitat = H::Edge, .spacing = 12.0f, .density = 0.40f, .low = 1.8f, .high = 1000.0f, .price = 5, .size = 0.26f,
         .where = "Where the jungle ends", .remark = "Goes behind the left ear, or the right"},
        {.id = "orchid", .name = "a moon orchid", .island = "tropical", .habitat = H::Forest, .spacing = 31.0f, .density = 0.28f, .low = 5.0f, .high = 1000.0f, .price = 26, .size = 0.28f,
         .where = "Deep in the jungle, on higher ground. Rare", .remark = "Said to open only when nobody looks"},
        {.id = "conch", .name = "a conch", .island = "tropical", .habitat = H::Anywhere, .spacing = 19.0f, .density = 0.32f, .low = 0.45f, .high = 1.4f, .price = 13, .size = 0.17f,
         .where = "On the beach", .remark = "You can hear the sea. You could anyway"},
        {.id = "pearl", .name = "a pearl oyster", .island = "tropical", .habitat = H::Anywhere, .spacing = 30.0f, .density = 0.22f, .low = 0.35f, .high = 1.1f, .price = 42, .size = 0.14f,
         .where = "At the water's edge. Very rare", .remark = "It has been polishing that for years"},

        {.id = "scallop", .name = "a scallop shell", .island = "", .habitat = H::Anywhere, .spacing = 10.0f, .density = 0.34f, .low = 0.45f, .high = 1.4f, .price = 3, .size = 0.13f,
         .where = "On any beach", .remark = "No two have the same stripes"},
    }};
    return types[static_cast<size_t>(kind)];
}

std::span<const BookPage> bookPages() {
    static constexpr std::array<BookPage, 2> pages{{
        {"temperate", "Woods and meadows", 300},
        {"tropical", "Palms and jungle", 300},
    }};
    return pages;
}
bool onPage(FindKind kind, const BookPage& page) {
    const std::string& island = findType(kind).island;
    return island.empty() || island == page.island;
}

} // namespace ocean
