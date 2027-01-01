#include "engine/homestead/Settler.hpp"

#include "engine/homestead/Homestead.hpp"
#include "engine/homestead/Town.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Uses.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>

namespace ocean {

namespace {
glm::vec3 turned(glm::vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}
glm::vec3 along(const std::vector<glm::vec3>& way, float metres) {
    for (size_t i = 1; i < way.size(); ++i) {
        const float leg = glm::length(way[i] - way[i - 1]);
        if (metres <= leg) return glm::mix(way[i - 1], way[i], leg > 1e-4f ? std::max(metres, 0.0f) / leg : 1.0f);
        metres -= leg;
    }
    return way.empty() ? glm::vec3(0.0f) : way.back();
}
} // namespace

const SettlerTradeInfo& settlerTrade(SettlerTrade trade) {
    static constexpr std::array<SettlerTradeInfo, kSettlerTrades> all{{
        {"rest", "idler", "Takes the day off, every day.", "", Outfit::Elder},
        {"farmer", "farmer", "Waters the fields, brings in the harvest and sows the same again.", "Fields, and a well or a rain barrel", Outfit::Farmer},
        {"woodcutter", "woodcutter", "Fells trees for timber, and plants new ones.", "Trees within reach", Outfit::Joiner},
        {"quarryman", "quarry worker", "Breaks up rocks for stone, and finds some iron.", "Rocks within reach", Outfit::Smith},
        {"fisher", "fisher", "Fishes from the pier, and salts what they catch.", "A pier", Outfit::Fisher},
        {"porter", "porter", "Brings to the yard what lies about, and wheels the wagons home.", "Somebody who leaves things lying", Outfit::Harbour},
        {"cook", "cook", "Mills, bakes and cooks what is ordered, or else enough for all.", "A stove, and a mill for flour", Outfit::Cook},
        {"crafter", "crafter", "Works through the orders at saw bench, anvil and loom.", "A workshop, and orders for it", Outfit::Weaver},
        {"herder", "herder", "Feeds the animals, and brings in eggs, milk and wool.", "A pen with animals, and feed in the yard", Outfit::Farmer},
    }};
    return all[std::min(static_cast<size_t>(trade), kSettlerTrades - 1)];
}

const ChoreInfo& choreInfo(Chore chore) {
    static constexpr std::array<ChoreInfo, static_cast<size_t>(Chore::Count)> all{{
        {"having a look round", Tool::Hands, Motion::LookAround},
        {"looking at their new home", Tool::Hands, Motion::LookAround},
        {"out for a stroll", Tool::Hands, Motion::HandsOnHips},
        {"sitting down for a while"},
        {"warming up by the fire"},
        {"having a chat", Tool::Hands, Motion::Talk},
        {"asleep"},
        {"having a bite to eat", Tool::Hands, Motion::Eat},
        {"bringing in the harvest", Tool::Hands, Motion::Rummage, true},
        {"fetching water", Tool::WateringCan, Motion::None, true},
        {"watering the fields", Tool::WateringCan, Motion::None, true},
        {"sowing", Tool::Hands, Motion::Rummage, true},
        {"felling a tree", Tool::Axe, Motion::None, true},
        {"breaking up rocks", Tool::Pickaxe, Motion::None, true},
        {"fishing", Tool::Rod, Motion::None, true},
        {"fetching what lies about", Tool::Hands, Motion::Rummage, true},
        {"carrying something to the yard", Tool::Hands, Motion::None, true},
        {"fetching a wagon", Tool::Hands, Motion::None, true},
        {"wheeling a wagon to the yard", Tool::Hands, Motion::None, true},
        {"at work", Tool::Hands, Motion::None, true},
        {"on the way to the pier, with their things packed", Tool::Hands, Motion::Wave},
        {"fetching something for the animals", Tool::Hands, Motion::Rummage, true},
        {"feeding the animals", Tool::Hands, Motion::Rummage, true},
        {"seeing to the animals", Tool::Hands, Motion::Rummage, true},
        {"playing at the bandstand"},
        {"at the dance", Tool::Hands, Motion::Dance},
    }};
    return all[std::min(static_cast<size_t>(chore), all.size() - 1)];
}

float Errand::length() const {
    float sum = 0.0f;
    for (size_t i = 1; i < way.size(); ++i) sum += glm::length(way[i] - way[i - 1]);
    return sum;
}
glm::vec3 Settler::position(double time) const { return along(now.way, static_cast<float>(std::clamp(time - now.start, 0.0, 1e5)) * now.pace); }

SettlerBody bodyOf(const Settler& s, double time) {
    const Errand& e = s.now;
    const ChoreInfo& info = choreInfo(e.chore);
    SettlerBody body;
    PlayerState& p = body.state;
    const float length = e.length(), gone = static_cast<float>(std::clamp(time - e.start, 0.0, 1e5)) * e.pace;
    p.position = along(e.way, gone);
    p.grounded = true;
    p.yaw = e.yaw;
    p.canful = 8;
    p.carrying = e.load;
    if (!e.load) p.tool = info.tool;
    if (info.tool == Tool::Rod) p.rod = 1;
    if (gone < length) {
        const glm::vec3 to = along(e.way, gone + 0.35f) - along(e.way, gone - 0.25f);
        if (glm::length(glm::vec2(to.x, to.z)) > 0.02f) p.yaw = std::atan2(to.x, to.z);
        p.velocity = e.pace * glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw));
        return body;
    }
    if (time > e.ends() + 0.5) return body; // done: they are thinking about what comes next
    if (e.use) {
        p.use = e.use, p.position = e.at, p.useYaw = e.yaw, p.carrying = 0, p.tool = Tool::Hands;
        return body;
    }
    p.acting = info.tool != Tool::Hands && info.tool != Tool::Rod && !e.load;
    if (!e.load) body.pose = info.pose;
    if (e.chore == Chore::Perform) body.instrument = instrumentOf(e.load);
    body.talking = e.chore == Chore::Chat && std::fmod(time + static_cast<double>(s.seed % 7u), 5.0) < 2.6;
    body.eating = e.chore == Chore::Eat;
    return body;
}

std::vector<SettlerBed> settlerBeds(const Homestead& h, const WorldGenerator& world) {
    std::vector<SettlerBed> all;
    const auto add = [&](uint16_t piece, Furniture kind, int variant, glm::vec3 at, float yaw) {
        if (kind == Furniture::Hammock) return;
        for (size_t i = 0; i < uses().size(); ++i) {
            const FurnitureUse& u = uses()[i];
            if (u.kind != kind || u.stance != Stance::Lie || (u.variant >= 0 && u.variant != variant)) continue;
            const auto number = static_cast<uint8_t>(std::ranges::count(all, piece, &SettlerBed::piece));
            // Beside it or at its foot: whatever the walk map finds nearest to there
            const glm::vec3 size = furnitureSize(kind), out = kind == Furniture::Bunk ? glm::vec3(0.0f, 0.0f, size.z + 0.4f) : glm::vec3(0.0f, 0.0f, size.z + 0.35f);
            all.push_back({piece, number, static_cast<uint8_t>(i), at + turned(u.at, yaw), yaw + u.yaw, at + turned(out, yaw)});
            return;
        }
    };
    for (size_t k = 1; k < h.pieces.size(); ++k) { // the first is the main building: that is for the crew
        const Built& p = h.pieces[k];
        const Buildable& b = p.spec();
        if (b.house)
            for (const Furnishing& f : b.house->furniture) add(p.id, f.kind, f.variant, p.position + turned(f.at, p.yaw), p.yaw + f.yaw);
        else if (b.furniture() && !standsOn(p, h.pieces.front())) {
            const FurniturePiece& f = kPieces[static_cast<size_t>(b.piece)];
            add(p.id, f.kind, f.variant, p.position, p.yaw);
        }
    }
    (void)world;
    return all;
}

// --- Words

std::string settlerDoing(const Settler& s, double time) {
    const Errand& e = s.now;
    if (e.chore == Chore::Craft && s.there(time) && e.use)
        if (const auto bench = benchFor(uses()[e.use - 1u])) return benchInfo(*bench).doing;
    if (e.chore == Chore::Carry && e.load) return std::format("carrying {} to the yard", itemTypes()[e.load - 1u].name);
    if (e.chore == Chore::Sleep && !s.there(time)) return "on the way to bed";
    if (time > e.ends() + 2.0) return "thinking about what to do next";
    return choreInfo(e.chore).words;
}
std::string settlerMood(const Settler& s, double time) {
    const char* mood = s.mood > 80 ? "Very happy" : s.mood > 60 ? "Happy" : s.mood > 40 ? "Content" : s.mood > 20 ? "Not too happy" : "Unhappy";
    return std::string(mood) + (time > s.fed ? ", and hungry" : s.fed - time > 1200.0 ? ", and well fed" : "") + (s.home ? "" : ", without a bed");
}

namespace {
const char* pick(std::initializer_list<const char*> of, uint32_t dice) { return of.begin()[dice % of.size()]; }
} // namespace

std::string settlerThought(const Homestead& h, const Settler& s, double time) {
    const uint32_t dice = s.seed / 7u + static_cast<uint32_t>(std::max(time, 0.0) / 40.0);
    if (s.leaving) return "It was good to be here. Look after the place!";
    if (!s.home) return "I have nowhere to sleep. Is there a bed for me somewhere?";
    if (time > s.fed + 200.0) return pick({"My stomach is growling. There is nothing to eat in the yard!", "A crate of anything from the fields would do. Or bread!"}, dice);
    if (const Story* story = storyOf(s); story && (!s.granted || dice % 3u == 0)) return s.granted ? story->thanks : story->asks;
    const bool water = std::ranges::any_of(h.pieces, [](const Built& p) { return p.spec().water; }), fields = std::ranges::any_of(h.pieces, [](const Built& p) { return p.spec().field; });
    const auto bench = [&](std::initializer_list<Bench> of) {
        return std::ranges::any_of(h.pieces, [&](const Built& p) {
            const Buildable& b = p.spec();
            if (b.id == "saw-bench") return std::ranges::find(of, Bench::Saw) != of.end();
            return b.house && std::ranges::any_of(b.house->furniture, [&](const Furnishing& f) { FurnitureUse u; u.kind = f.kind; const auto is = benchFor(u); return is && std::ranges::find(of, *is) != of.end(); });
        });
    };
    switch (s.trade) {
    case SettlerTrade::Farmer:
        if (!fields) return "Give me a field and something to sow in it, and you will see!";
        if (!water) return "I could water the fields, if there were a well or a rain barrel.";
        if (h.plots.empty()) return "Sow something, and from then on I'll do it for you.";
        break;
    case SettlerTrade::Woodcutter:
        if (h.stocked(itemType("timber")) >= kPlentyRaw) return "There is timber enough in the yard for a fleet. I'll wait until some of it is used.";
        break;
    case SettlerTrade::Quarryman:
        if (h.stocked(itemType("stone")) >= kPlentyRaw) return "Where would we put more stone? The yard is full of it.";
        break;
    case SettlerTrade::Fisher:
        if (std::ranges::none_of(h.pieces, [](const Built& p) { return p.spec().footing == Footing::Deck; })) return "I need a pier to fish from. The surf makes a fool of me.";
        break;
    case SettlerTrade::Cook:
        if (!bench({Bench::Stove, Bench::Mill})) return "A cook without a stove is just somebody with a hat.";
        break;
    case SettlerTrade::Crafter:
        if (!bench({Bench::Saw, Bench::Anvil, Bench::Loom})) return "All I need is a saw bench, an anvil or a loom.";
        if (std::ranges::none_of(h.jobs, [](const Job& j) { return j.spec().bench != Bench::Stove && j.spec().bench != Bench::Mill; })) return "Nothing has been ordered. Tell me at the bench what you would like!";
        break;
    default: break;
    }
    if (const WishInfo* w = dice % 3u == 0 ? missing(h, dice) : nullptr) return w->words;
    switch (s.temper) {
    case Temper::Sunny: return pick({"What a morning! Every one of them, here.", "I sing to the carrots. It helps.", "I told my sister to come as well!"}, dice);
    case Temper::Grump: return pick({"It could be worse. It has been worse.", "Too many gulls on this island.", "Yes? I am working."}, dice);
    case Temper::Dreamer: return pick({"Have you seen the light on the water in the evening?", "I had a dream that the island was a whale.", "One could build a tower here, up to the clouds."}, dice);
    case Temper::Rascal: return pick({"I did not touch the pies. Which pies?", "Bet you can't jump over the fence.", "If somebody asks, I was here all day."}, dice);
    case Temper::OldSalt: return pick({"I sailed for forty years. Solid ground still feels odd.", "Red clouds tonight. You will want both lines on the pier.", "A good harbour, this. I have seen many."}, dice);
    case Temper::Timid: return pick({"Oh! You startled me.", "It is nice and quiet here. I like that.", "There are no monsters in the bay, are there?"}, dice);
    case Temper::Glutton: return pick({"Is that bread I smell?", "A house is where the stove is.", "What is for supper? And after that?"}, dice);
    case Temper::Peacock: return pick({"This hat came all the way from the capital.", "The statue should look more like me.", "You may admire my work. Everybody does."}, dice);
    default: return "It is good to be here.";
    }
}
namespace {
std::string remark(const Homestead& h, const Settler& s, double time, uint32_t dice) {
    if (time > s.fed + 200.0 || !s.home) return settlerThought(h, s, time);
    switch (s.now.chore) {
    case Chore::Chop: return pick({"Mind your heads!", "One more for the pile."}, dice);
    case Chore::Quarry: return pick({"Hard as my mother's biscuits.", "Something is glittering in there!"}, dice);
    case Chore::Harvest: return pick({"Look at the size of these!", "In with you."}, dice);
    case Chore::Water: return pick({"There you go, little ones.", "Drink up!"}, dice);
    case Chore::Fish: return pick({"They are biting today.", "Shh."}, dice);
    case Chore::Eat: return pick({"Mmh!", "That hits the spot."}, dice);
    case Chore::Chat: return pick({"And then the goat ate the map!", "You don't say!", "They pay double for honey cakes, I hear.", "I like the new house."}, dice);
    case Chore::Haul: return pick({"Make way!", "Who left this out here?"}, dice);
    case Chore::Revel: return pick({"Once more round!", "My feet are ten years younger.", "Play that one again!"}, dice);
    case Chore::Perform: return pick({"And a one, and a two...", "Everybody, now!"}, dice);
    case Chore::Craft: return pick({"Measure twice.", "Nearly there.", "This is a good one."}, dice);
    default: return settlerThought(h, s, time);
    }
}
} // namespace
std::optional<Remark> settlerRemark(const Homestead& h, const Settler& s, double time) {
    constexpr double kEvery = 26.0;
    if (s.now.chore == Chore::Sleep || time < 0.0) return std::nullopt;
    const double late = static_cast<double>(s.seed % 26u), t = time + late;
    const auto slot = static_cast<uint32_t>(t / kEvery);
    if (std::fmod(t, kEvery) > kRemarkSeconds || (s.seed / 31u + slot * 2654435761u) % 8u > 1u) return std::nullopt; // one in four
    const double since = static_cast<double>(slot) * kEvery - late;
    return Remark{remark(h, s, since, s.seed + slot), since};
}

std::vector<glm::vec3> thinned(std::vector<glm::vec3> way) {
    for (float slack = 0.06f; way.size() > 2; slack *= 1.6f) {
        std::vector<bool> keep(way.size(), false);
        keep.front() = keep.back() = true;
        std::vector<std::pair<size_t, size_t>> open{{0, way.size() - 1}};
        while (!open.empty()) {
            const auto [a, b] = open.back();
            open.pop_back();
            const glm::vec3 d = way[b] - way[a];
            const float len = glm::dot(d, d);
            float worst = slack;
            size_t at = 0;
            for (size_t i = a + 1; i < b; ++i) {
                const float t = len > 1e-6f ? std::clamp(glm::dot(way[i] - way[a], d) / len, 0.0f, 1.0f) : 0.0f;
                if (const float off = glm::length(way[i] - way[a] - t * d); off > worst) worst = off, at = i;
            }
            if (at) keep[at] = true, open.push_back({a, at}), open.push_back({at, b});
        }
        std::vector<glm::vec3> fewer;
        for (size_t i = 0; i < way.size(); ++i)
            if (keep[i]) fewer.push_back(way[i]);
        if (fewer.size() <= kMostCorners) return fewer;
    }
    return way;
}

} // namespace ocean
