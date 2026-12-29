#include "engine/foraging/FindType.hpp"

#include "engine/world/IslandType.hpp"

#include <string_view>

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

        {.id = "obsidian", .name = "a splinter of obsidian", .island = "volcanic", .habitat = H::Anywhere, .spacing = 19.0f, .density = 0.32f, .low = 9.0f, .high = 1000.0f, .price = 14, .size = 0.18f,
         .where = "High on the slopes of a volcano", .remark = "Black glass, straight from the oven"},
        {.id = "pumice", .name = "a pumice stone", .island = "volcanic", .habitat = H::Anywhere, .spacing = 14.0f, .density = 0.34f, .low = 0.45f, .high = 1.5f, .price = 4, .size = 0.15f,
         .where = "On black beaches", .remark = "The only stone that floats. Try it"},
        {.id = "sulphur", .name = "a lump of sulphur", .island = "volcanic", .habitat = H::Anywhere, .spacing = 22.0f, .density = 0.32f, .low = 14.0f, .high = 1000.0f, .price = 9, .size = 0.17f,
         .where = "Where the mountain smells of bad eggs", .remark = "No, that was not you"},
        {.id = "fire-opal", .name = "a fire opal", .island = "volcanic", .habitat = H::Anywhere, .spacing = 23.0f, .density = 0.36f, .low = 16.0f, .high = 1000.0f, .price = 46, .size = 0.13f,
         .where = "Near the top of a volcano. Very rare", .remark = "Still warm, whatever the time of day"},
        {.id = "ash-lily", .name = "an ash lily", .island = "volcanic", .habitat = H::Open, .spacing = 17.0f, .density = 0.36f, .low = 2.2f, .high = 1000.0f, .price = 12, .size = 0.3f,
         .where = "On open ground, in the ash", .remark = "The first to come back after an eruption"},
        {.id = "dragon-fruit", .name = "a dragon fruit", .island = "volcanic", .habitat = H::Anywhere, .spacing = 15.0f, .density = 0.36f, .low = 1.9f, .high = 14.0f, .price = 7, .meal = 75.0f, .size = 0.16f,
         .where = "Low down, in the green parts", .remark = "No dragons were asked"},

        {.id = "cloudberries", .name = "a handful of cloudberries", .island = "snowy", .habitat = H::Open, .spacing = 13.0f, .density = 0.4f, .low = 1.8f, .high = 1000.0f, .price = 9, .meal = 45.0f, .size = 0.24f,
         .where = "In open snowfields", .remark = "Taste of honey and cold feet"},
        {.id = "lingonberries", .name = "a handful of lingonberries", .island = "snowy", .habitat = H::Edge, .spacing = 12.0f, .density = 0.42f, .low = 1.8f, .high = 1000.0f, .price = 5, .meal = 40.0f, .size = 0.22f,
         .where = "Where the woods end", .remark = "Goes with everything, says everybody"},
        {.id = "snowdrops", .name = "a bunch of snowdrops", .island = "snowy", .habitat = H::Forest, .spacing = 14.0f, .density = 0.4f, .low = 2.0f, .high = 1000.0f, .price = 6, .size = 0.22f,
         .where = "In the woods", .remark = "Nobody has told them that it is winter"},
        {.id = "pine-cone", .name = "a frosted pine cone", .island = "snowy", .habitat = H::Forest, .spacing = 12.0f, .density = 0.4f, .low = 2.0f, .high = 1000.0f, .price = 4, .size = 0.17f,
         .where = "In the woods", .remark = "Opens when the weather turns fair"},
        {.id = "ice-crystal", .name = "an ice crystal", .island = "snowy", .habitat = H::Anywhere, .spacing = 31.0f, .density = 0.28f, .low = 9.0f, .high = 1000.0f, .price = 32, .size = 0.24f,
         .where = "On higher ground. Rare", .remark = "It has never once thought of melting"},
        {.id = "mitten", .name = "a lost mitten", .island = "snowy", .habitat = H::Anywhere, .spacing = 34.0f, .density = 0.26f, .low = 1.8f, .high = 1000.0f, .price = 20, .size = 0.17f,
         .where = "Somewhere in the snow. Rare", .remark = "The other one is on the next island"},

        {.id = "blossom", .name = "a sprig of cherry blossom", .island = "cherry", .habitat = H::Forest, .spacing = 12.0f, .density = 0.42f, .low = 2.0f, .high = 1000.0f, .price = 6, .size = 0.26f,
         .where = "Under the cherry trees", .remark = "Lasts a week, so look now"},
        {.id = "tea-leaves", .name = "a handful of tea leaves", .island = "cherry", .habitat = H::Open, .spacing = 14.0f, .density = 0.38f, .low = 3.0f, .high = 1000.0f, .price = 8, .size = 0.28f,
         .where = "On the terraces", .remark = "Two leaves and a bud, and patience"},
        {.id = "plum", .name = "a plum", .island = "cherry", .habitat = H::Edge, .spacing = 13.0f, .density = 0.4f, .low = 2.0f, .high = 1000.0f, .price = 5, .meal = 60.0f, .size = 0.12f,
         .where = "Where the groves end", .remark = "Makes a sour face, and then another one"},
        {.id = "bamboo-shoot", .name = "a bamboo shoot", .island = "cherry", .habitat = H::Edge, .spacing = 14.0f, .density = 0.38f, .low = 2.0f, .high = 45.0f, .price = 6, .meal = 50.0f, .size = 0.24f,
         .where = "Near bamboo", .remark = "Taller since you began reading this"},
        {.id = "persimmon", .name = "a persimmon", .island = "cherry", .habitat = H::Open, .spacing = 15.0f, .density = 0.36f, .low = 2.0f, .high = 1000.0f, .price = 6, .meal = 70.0f, .size = 0.13f,
         .where = "In meadows", .remark = "Wait until it is soft. No, softer"},
        {.id = "jade", .name = "a jade pebble", .island = "cherry", .habitat = H::Anywhere, .spacing = 30.0f, .density = 0.24f, .low = 0.45f, .high = 1.5f, .price = 38, .size = 0.13f,
         .where = "Washed up on the beach. Very rare", .remark = "Cool in the hand on the hottest day"},

        {.id = "ladybird", .name = "a ladybird", .island = "temperate", .habitat = H::Open, .spacing = 14.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 5, .size = 0.1f,
         .where = "In meadows, on a sunny day", .remark = "Seven spots, and very proud of each", .page = "bugs", .habit = Habit::Crawl, .hours = UpAt::Day, .net = false},
        {.id = "peacock-butterfly", .name = "a peacock butterfly", .island = "temperate", .habitat = H::Open, .spacing = 17.0f, .density = 0.36f, .low = 2.0f, .high = 1000.0f, .price = 9, .size = 0.16f,
         .where = "Over the meadows, by day", .remark = "Those are not its eyes. Do not tell the birds", .page = "bugs", .habit = Habit::Flutter, .hours = UpAt::Day, .net = true},
        {.id = "dragonfly", .name = "a dragonfly", .island = "temperate", .habitat = H::Edge, .spacing = 20.0f, .density = 0.34f, .low = 1.6f, .high = 1000.0f, .price = 14, .size = 0.16f,
         .where = "Where the woods end, by day", .remark = "Hovers, thinks, and is somewhere else", .page = "bugs", .habit = Habit::Dart, .hours = UpAt::Day, .net = true},
        {.id = "grasshopper", .name = "a grasshopper", .island = "temperate", .habitat = H::Open, .spacing = 16.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 6, .size = 0.13f,
         .where = "In meadows, by day", .remark = "Plays the fiddle with its knees", .page = "bugs", .habit = Habit::Hop, .hours = UpAt::Day, .net = true},
        {.id = "stag-beetle", .name = "a stag beetle", .island = "temperate", .habitat = H::Forest, .spacing = 24.0f, .density = 0.32f, .low = 2.0f, .high = 1000.0f, .price = 22, .size = 0.17f,
         .where = "In the woods, after dark", .remark = "All that armour, and it only wants tree sap", .page = "bugs", .habit = Habit::Crawl, .hours = UpAt::Night, .net = false},
        {.id = "firefly", .name = "a firefly", .island = "temperate", .habitat = H::Edge, .spacing = 18.0f, .density = 0.36f, .low = 2.0f, .high = 1000.0f, .price = 12, .size = 0.12f,
         .where = "At the edge of the woods, after dark", .remark = "A very small lighthouse", .page = "bugs", .habit = Habit::Drift, .hours = UpAt::Night, .net = true},
        {.id = "blue-morpho", .name = "a blue morpho", .island = "tropical", .habitat = H::Edge, .spacing = 22.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 20, .size = 0.18f,
         .where = "Where the jungle ends, by day", .remark = "A piece of sky that came loose", .page = "bugs", .habit = Habit::Flutter, .hours = UpAt::Day, .net = true},
        {.id = "jewel-beetle", .name = "a jewel beetle", .island = "tropical", .habitat = H::Forest, .spacing = 23.0f, .density = 0.32f, .low = 2.0f, .high = 1000.0f, .price = 24, .size = 0.14f,
         .where = "In the jungle", .remark = "Shines in colours that have no name yet", .page = "bugs", .habit = Habit::Crawl, .hours = UpAt::Any, .net = false},
        {.id = "ember-moth", .name = "an ember moth", .island = "volcanic", .habitat = H::Anywhere, .spacing = 24.0f, .density = 0.34f, .low = 4.0f, .high = 1000.0f, .price = 26, .size = 0.17f,
         .where = "On the slopes of a volcano, after dark", .remark = "Warms the hands, if it likes you", .page = "bugs", .habit = Habit::Flutter, .hours = UpAt::Night, .net = true},
        {.id = "frost-moth", .name = "a frost moth", .island = "snowy", .habitat = H::Open, .spacing = 23.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 24, .size = 0.17f,
         .where = "Over open snow", .remark = "Leaves tiny ice flowers where it lands", .page = "bugs", .habit = Habit::Flutter, .hours = UpAt::Any, .net = true},
        {.id = "cicada", .name = "a cicada", .island = "cherry", .habitat = H::Edge, .spacing = 18.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 10, .size = 0.14f,
         .where = "Where the groves end, by day", .remark = "Seventeen years asleep, and now this noise", .page = "bugs", .habit = Habit::Crawl, .hours = UpAt::Day, .net = false},
        {.id = "silk-moth", .name = "a silk moth", .island = "cherry", .habitat = H::Forest, .spacing = 23.0f, .density = 0.34f, .low = 2.0f, .high = 1000.0f, .price = 24, .size = 0.17f,
         .where = "Under the cherry trees, after dark", .remark = "Wears its own fur collar", .page = "bugs", .habit = Habit::Flutter, .hours = UpAt::Night, .net = true},

        {.id = "starfish", .name = "a starfish", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 8, .size = 0.16f,
         .where = "In rock pools", .remark = "Five arms, and no hurry at all", .page = "pools", .habit = Habit::Still, .hours = UpAt::Any, .net = false, .lives = 9.0f},
        {.id = "hermit-crab", .name = "a hermit crab", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 11, .size = 0.15f,
         .where = "In rock pools", .remark = "Looking for something with a sea view", .page = "pools", .habit = Habit::Scuttle, .hours = UpAt::Any, .net = false, .lives = 7.0f},
        {.id = "sea-urchin", .name = "a sea urchin", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 9, .size = 0.13f,
         .where = "In rock pools", .remark = "Wears a pebble as a hat", .page = "pools", .habit = Habit::Still, .hours = UpAt::Any, .net = false, .lives = 6.0f},
        {.id = "shrimp", .name = "a glass shrimp", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 10, .size = 0.13f,
         .where = "In rock pools. Quick!", .remark = "You can see what it had for lunch", .page = "pools", .habit = Habit::Swim, .hours = UpAt::Any, .net = true, .lives = 6.0f},
        {.id = "blenny", .name = "a blenny", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 12, .size = 0.15f,
         .where = "In rock pools. Quick!", .remark = "Always looks a little surprised", .page = "pools", .habit = Habit::Swim, .hours = UpAt::Any, .net = true, .lives = 6.0f},
        {.id = "sea-slug", .name = "a sea slug", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 18, .size = 0.13f,
         .where = "In rock pools", .remark = "Dressed for a carnival, on the way there since Tuesday", .page = "pools", .habit = Habit::Scuttle, .hours = UpAt::Any, .net = false, .lives = 4.0f},
        {.id = "seahorse", .name = "a seahorse", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 30, .size = 0.18f,
         .where = "In rock pools. Rare", .remark = "Holds on to the weed when it is windy", .page = "pools", .habit = Habit::Bob, .hours = UpAt::Any, .net = true, .lives = 2.4f},
        {.id = "octopus", .name = "a baby octopus", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 44, .size = 0.17f,
         .where = "In rock pools. Very rare", .remark = "It has worked out how the net works", .page = "pools", .habit = Habit::Scuttle, .hours = UpAt::Any, .net = true, .lives = 1.6f},
        {.id = "moon-jelly", .name = "a moon jelly", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 26, .size = 0.16f,
         .where = "In rock pools, after dark", .remark = "Lit from within, by nobody knows what", .page = "pools", .habit = Habit::Drift, .hours = UpAt::Night, .net = true, .lives = 4.5f},
        {.id = "sea-glass", .name = "a piece of sea glass", .island = "temperate", .habitat = H::Anywhere, .spacing = 0.0f, .density = 0.0f, .low = 0.0f, .high = 0.0f, .price = 14, .size = 0.11f,
         .where = "At the bottom of rock pools", .remark = "Once a bottle. The sea took off its corners", .page = "pools", .habit = Habit::Still, .hours = UpAt::Any, .net = false, .lives = 3.4f},
    }};
    return types[static_cast<size_t>(kind)];
}

std::span<const BookPage> bookPages() {
    static constexpr std::array<BookPage, 7> pages{{
        {"temperate", "Woods and meadows", 300},
        {"tropical", "Palms and jungle", 300},
        {"volcanic", "Ash and embers", 400},
        {"snowy", "Snow and spruces", 400},
        {"cherry", "Blossom and bamboo", 400},
        {"bugs", "Six legs and more", 600},
        {"pools", "In the rock pools", 600},
    }};
    return pages;
}
bool onPage(FindKind kind, const BookPage& page) {
    const FindType& t = findType(kind);
    if (!t.page.empty()) return t.page == page.island;
    return t.island == page.island || (t.island.empty() && std::string_view(page.island) != "bugs" && std::string_view(page.island) != "pools");
}

} // namespace ocean
