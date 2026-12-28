#include "engine/items/Gossip.hpp"

#include "engine/items/Adventure.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/IslandName.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <vector>

namespace ocean {

namespace {

using Lines = std::vector<const char*>;

const Lines& about(Doing doing) {
    static const std::array<Lines, static_cast<size_t>(Doing::Count)> lines{{
        {"Zzz...", "Mmf. Five more minutes...", "Zzz... no, the *big* fish..."},
        {"Come in, come in. Wipe your boots.", "Nothing like your own chair after a long day.", "Mind the cat. The cat owns the place."},
        {"Soup. It's always soup. It's good soup, though.", "Smells good, doesn't it? You can't have any.", "A pinch of salt. We've no shortage of that."},
        {"I sweep it out, the wind sweeps it in.", "Sand. Everywhere. Every day.", "Careful, I've just done that bit!"},
        {"They like a kind word with their water.", "Snails! I turn my back for one night...", "Give it a week and this will be all in flower."},
        {"No rest for the wicked, they say. I must have been dreadful.", "This won't mend itself.", "If a thing's worth doing, it's worth doing after lunch."},
        {"Shh. You'll frighten them.", "Had one this long yesterday. Well. This long.", "They're not biting. That's not really the point."},
        {"Have a look, it's free to look.", "Fresh today! Most of it.", "Can't leave the counter, but I can talk."},
        {"I only came out for one thing, and I've forgotten which.", "Is this fresh, do you think?", "Prices go up, my basket stays the same size."},
        {"We were just talking about you!", "And I said to them, that's no seagull...", "Oh, don't mind us, we'll be here for hours."},
        {"Sit down a minute. The sea will still be there.", "Best seat on the island, this.", "I'm not idle. I'm keeping an eye on things."},
        {"Your health!", "One more, and then I'm off home. I said that an hour ago.", "They tell better stories in here than in any book."},
        {"You can smell the weather coming, if you wait.", "I count the sails. None yet today but yours.", "I went out there once. Came straight back."},
        {"Can't catch me!", "You're it!", "When I'm big I'll have a ship. A bigger one than yours."},
        {"Come on, dance! Nobody's looking at your feet.", "I haven't danced like this since the last one!", "One, two, and round... mind the gramophone!", "All this is for you, you know."},
    }};
    return lines[static_cast<size_t>(doing)];
}

const Lines& anybody() {
    static const Lines lines{
        "Leave a line on the bollard when you go ashore. The tide has no manners.",
        "A chest is worth nothing at the bottom of the sea. Stow it below.",
        "If she springs a leak, planks first, bucket second.",
        "There's gold on the notice board for anybody with a ship.",
        "The glassmaker swears you can hear a crate being dropped from three islands off.",
        "Sell ten barrels in one place and nobody wants the eleventh.",
        "Turn the sails to the wind, not your back.",
        "I never lock the door. Who'd steal soup?",
        "They say there's nothing on some of those islands. That's where I'd hide something.",
        "Nice ship. Does she leak?",
    };
    return lines;
}
const Lines& children() {
    static const Lines lines{
        "Is it true you've got a cannon? No? Oh.", "I found a crab. It's in my pocket. It was in my pocket.", "Do you sleep on your ship? Do you ever fall out?",
        "I'm allowed to stay up till eight.", "My gran says pirates have no table manners.", "Have you got any treasure? Can I hold it?",
    };
    return lines;
}

// To a crew they know. By what they think of them, from Regard::Known on
const Lines& welcome(Regard regard) {
    static const std::array<Lines, static_cast<size_t>(Regard::Count) - 1> lines{{
        {"I know you! You brought that parcel, didn't you?", "Back again? Good. We like people who come back."},
        {"There you are! We were wondering when you'd be in again.", "The merchant has something put by for you. Not for everybody, that.", "Friends pay less here. Don't tell the others."},
        {"Look who's here! I'll tell everybody.", "You've done more for us than the last three mayors.", "We never worry about a parcel when it's you."},
        {"You're home! Have you eaten?", "I've stopped thinking of you as visitors, you know.", "My youngest wants to be you. All of you."},
    }};
    return lines[static_cast<size_t>(regard) - 1];
}

const char* pick(const Lines& lines, uint32_t n) { return lines[n % lines.size()]; }

std::string whereTo(glm::vec2 d) {
    constexpr std::array kPoints{"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    const char* point = kPoints[static_cast<size_t>(std::lround(std::atan2(d.x, -d.y) / glm::quarter_pi<float>()) + 16) % 8];
    const float km = glm::length(d) / 1000.0f;
    return km < 0.95f ? std::format("just {} of here", point) : std::format("{:.0f} km {} of here", static_cast<double>(std::max(std::round(km), 1.0f)), point);
}

// What there is to see out there
Talk tale(const WorldGenerator& world, const Island& island, uint32_t n) {
    std::vector<Island> found;
    world.islandsInBox(island.center - 6000.0f, island.center + 6000.0f, found);
    std::erase_if(found, [&](const Island& i) { return i.id() == island.id(); });
    if (found.empty()) return {};
    std::ranges::sort(found, {}, [&](const Island& i) { return glm::length(i.center - island.center); });
    const Island& i = found[n % std::min<size_t>(found.size(), 16)];
    const std::string name = islandName(world, i), where = whereTo(i.center - island.center);
    const uint32_t how = n / 16 % 2;
    if (i.village) return {how ? std::format("My cousin moved to {}, {}. Nice harbour, they say.", name, where) : std::format("There's good folk on {}, {}. Say hello from me.", name, where), i};
    if (i.cover == IslandCover::Barren) return {how ? std::format("There's {}, {}. Nothing on it but gulls and wind.", name, where) : std::format("Bare as an egg, {}. It's {}, if you like the quiet.", name, where), i};
    return {how ? std::format("Nobody lives on {}, {}. My gran swore she saw lights there.", name, where) : std::format("If it's timber and peace you want, try {}. It's {}.", name, where), i};
}

std::optional<Talk> prices(const WorldGenerator& world, const Island& island, uint32_t n, double time, std::span<const Glut> gluts, std::span<const Standing> standings) {
    struct Tip {
        int gain;
        std::string text;
        Island where;
    };
    std::vector<Tip> tips;
    std::vector<Island> villages = villagesAround(world, island.square);
    for (size_t t = 0; t < itemTypes().size(); ++t) {
        const auto type = static_cast<uint8_t>(t);
        const uint16_t here = quote(world, island, type, time, gluts, standings).buy;
        if (here == 0) continue;
        for (const Island& v : villages) {
            if (v.id() == island.id()) continue;
            const uint16_t there = quote(world, v, type, time, gluts, standings).sell;
            if (there > here * 5 / 4) tips.push_back({there - here, std::format("They pay {} gold for {} in {}, {}.", there, itemTypes()[t].name, islandName(world, v), whereTo(v.square - island.square)), v});
        }
    }
    if (tips.empty()) return std::nullopt;
    std::ranges::sort(tips, std::greater{}, &Tip::gain);
    const Tip& tip = tips[n % std::min<size_t>(tips.size(), 4)];
    return Talk{tip.text, tip.where};
}

} // namespace

const Chat* chatWith(std::span<const Chat> chats, const Island& island, size_t villager) {
    const auto it = std::ranges::find_if(chats, [&](const Chat& c) { return c.cellX == island.cellX && c.cellZ == island.cellZ && c.villager == villager; });
    return it != chats.end() ? &*it : nullptr;
}

double villagerTime(std::span<const Chat> chats, const Island& island, size_t villager, double time) {
    const Chat* c = chatWith(chats, island, villager);
    return !c ? time : time < c->until ? std::min(c->held, time) : std::min(c->held + (time - c->until) * kCatchUp, time);
}

std::vector<Wish> wishesAt(const WorldGenerator& world, const Island& island, const VillageLife& life, double time, std::span<const uint32_t> taken, std::span<const Standing> standings) {
    std::vector<uint8_t> foreign;
    for (size_t t = 0; t < itemTypes().size(); ++t)
        if (itemTypes()[t].goods() && !madeHere(world, island, static_cast<uint8_t>(t))) foreign.push_back(static_cast<uint8_t>(t));
    std::vector<Wish> out;
    if (foreign.empty() || life.people.empty()) return out;
    // They stand for two market periods: long enough to sail for it
    const float premium = 1.0f + 0.01f * static_cast<float>(premiumFor(regardOf(standings, island)));
    Rng rng(hashCombine(hashCombine(island.seed, 0x3154u), static_cast<uint32_t>(marketPeriod(time * 0.5))));
    for (int i = 0; i < 2 + static_cast<int>(life.people.size()) / 14; ++i) {
        const auto who = static_cast<size_t>(rng.rangeInt(0, static_cast<int>(life.people.size()) - 1));
        const uint8_t type = foreign[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(foreign.size()) - 1))];
        const Wish w{.key = rng.next(), .villager = static_cast<uint8_t>(who), .type = type, .pays = static_cast<uint16_t>(std::lround(static_cast<float>(itemTypes()[type].price) * rng.range(1.9f, 2.4f) * premium))};
        if (life.people[who].job().child || std::ranges::find(taken, w.key) != taken.end() || std::ranges::any_of(out, [&](const Wish& o) { return o.villager == w.villager; })) continue;
        out.push_back(w);
    }
    return out;
}

Talk gossip(const SimulationWorld& sim, const Island& island, const VillageLife& life, size_t villager, uint8_t line, double time, std::span<const Glut> gluts, std::span<const uint32_t> taken, std::span<const Standing> standings) {
    const Villager& v = life.people[villager];
    const WorldGenerator& world = *sim.world;
    const VillagerPose pose = sim.pose(island, life, villager, time);
    const uint32_t n = line > 0 ? line - 1u : 0u, roll = hashCombine(v.seed, n);
    if (pose.doing == Doing::Sleep && !pose.walking) return {pick(about(Doing::Sleep), roll), {}};
    if (n % 3 == 0)
        for (const Wish& w : wishesAt(world, island, life, time, taken, standings))
            if (w.villager == villager) return {std::format("What I wouldn't give for {}! You can't get it here. Well, {} gold is what I'd give.", itemTypes()[w.type].name, w.pays), {}};
    const double hours = sim.clock.hoursAt(time), hour = hours - 24.0 * std::floor(hours / 24.0);
    if (pose.doing == Doing::Dance && !pose.walking) return {pick(about(Doing::Dance), v.seed + n), {}};
    const Regard regard = regardOf(standings, island);
    if (const Festival* f = sim.festivalAt(island); f && n % 2 == 0) {
        const double start = 24.0 * f->day + static_cast<double>(kFestivalFrom);
        if (sim.celebrating(island, time)) return {pose.walking && pose.doing == Doing::Dance ? "I'm off to the square. Come along!" : "Can you hear the music? Go on, it's for you!", {}};
        if (hours < start) return {std::format("There's a festival on the square {}, once work is done. It's for you, so don't be late!", hours > start - 17.0 ? "tonight" : "tomorrow"), {}};
    }
    if (regard > Regard::Stranger && n % 4 == 1) return {pick(welcome(regard), roll), {}};
    if (n == 0 && roll % 3 == 0) return {std::format("{} I'm {}.", hour < 5.0 ? "You're up late." : hour < 11.0 ? "Good morning!" : hour < 17.5 ? "Good day to you!" : "Good evening!", v.name), {}};
    if (v.job().child) return {n % 2 ? pick(children(), v.seed + n / 2) : pick(about(pose.doing), v.seed + n / 2), {}};
    switch ((n + v.seed) % 6) {
    case 0: return {pose.walking && pose.doing == Doing::Sleep ? "I'm off to bed. So should you be." : pick(about(pose.doing), v.seed / 5 + n), {}};
    case 1:
        if (roll % 3 == 0) { // the big town
            if (island.giant()) return {"They come from all over to see this pier. Mind the crane.", {}};
            if (const auto big = world.nearestGiant(island.square); big && big->village)
                return {std::format("You should see {}! {} houses, and a pier as wide as a street. It's {}.", islandName(world, *big), big->houses, whereTo(big->square - island.square)), big};
        }
        if (const auto tip = prices(world, island, roll, time, gluts, standings)) return *tip;
        break;
    case 2: { // where somebody else is
        const size_t other = roll % life.people.size();
        if (other == villager) break;
        const Villager& o = life.people[other];
        const VillagerPose p = sim.pose(island, life, other, time);
        const std::string who = std::format("{}, {}?", o.name, o.job().name);
        if (p.walking && p.doing != Doing::Play) return {std::format("{} Out and about, last I saw.", who), {}};
        return {std::format("{} {}{}, I should think.", who, static_cast<char>(std::toupper(doingInfo(p.doing).saying[0])), doingInfo(p.doing).saying + 1), {}};
    }
    case 3: { // the weather, when there is any
        const WeatherAmounts w = sim.sea->weather({v.day.front().way.front().x, v.day.front().way.front().z});
        if (w.x > 0.35f) return {"Listen to that! Nobody should be at sea in this.", {}};
        if (w.y > 0.4f) return {"Can't see my own washing in this fog.", {}};
        if (hour > 20.5 || hour < 4.5) return {"The lanterns are for people like you, coming in after dark.", {}};
        break;
    }
    case 4:
        if (Talk t = tale(world, island, hashCombine(roll, 0x7a1eu)); !t.text.empty()) return t;
        break;
    default: break;
    }
    return {pick(anybody(), v.seed / 7 + n), {}};
}

} // namespace ocean
