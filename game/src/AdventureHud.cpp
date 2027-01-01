#include "AdventureHud.hpp"

#include "BookPanel.hpp"
#include "HudText.hpp"
#include "LookoutHud.hpp"
#include "Paper.hpp"
#include "Widgets.hpp"
#include "Wayfinding.hpp"

#include <engine/items/Pet.hpp>
#include <engine/homestead/Office.hpp>
#include <engine/homestead/Town.hpp>
#include <engine/core/Hash.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/Scatter.hpp>
#include <engine/world/WorldGenerator.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

// Maps have north at the top: north is -Z, and the sun rises in the east, +X.
#include <engine/homestead/Homestead.hpp>

namespace game {

using namespace ocean;

namespace {

constexpr int kRows = 210, kColumns = 105;
constexpr std::array<float, 5> kLevels{0.0f, 2.0f, 9.0f, 17.0f, 26.0f};
constexpr std::array<const char*, 3> kTierNames{"A castaway's chest", "A seafarer's chest", "A captain's chest"};

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }

} // namespace

const MapPicture& AdventureHud::picture(const GameClient& client, const Hunt& hunt) {
    const std::shared_ptr<const WorldGenerator> shared = client.world();
    const WorldGenerator& world = *shared;
    const uint32_t seed = client.config().world.seed;
    if (const auto it = std::ranges::find_if(m_pictures, [&](const MapPicture& p) { return p.hunt == hunt.id && p.seed == seed; }); it != m_pictures.end()) return *it;
    if (m_pictures.size() > 8) m_pictures.erase(m_pictures.begin());
    MapPicture m;
    m.hunt = hunt.id;
    m.seed = seed;
    m.island = world.islandInCell(hunt.cellX, hunt.cellZ).value_or(Island{});
    m.name = islandName(world, m.island);

    // How far out there is land: that fills the sheet.
    m.reach = 0.5f * m.island.radius;
    for (int i = 0; i < 48; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 48.0f;
        for (float r = 1.7f * m.island.radius; r > m.reach; r -= 5.0f)
            if (world.height(m.island, m.island.center + r * glm::vec2(std::cos(a), std::sin(a))) > 0.0f) m.reach = r;
    }
    m.reach = std::max(m.reach, glm::length(hunt.spot - m.island.center)); // that may be at the bottom of the sea
    m.reach *= 1.1f;
    std::array<float, kColumns + 1> h{};
    for (int row = 0; row < kRows; ++row) {
        const float y = 2.0f * (static_cast<float>(row) + 0.5f) / kRows - 1.0f;
        auto x = [](int c) { return 2.0f * static_cast<float>(c) / kColumns - 1.0f; };
        for (int c = 0; c <= kColumns; ++c) h[static_cast<size_t>(c)] = world.height(m.island, m.island.center + m.reach * glm::vec2(x(c), y));
        for (int layer = 0; layer < static_cast<int>(kLevels.size()); ++layer) {
            const float level = kLevels[static_cast<size_t>(layer)];
            float from = h[0] > level ? -1.0f : 2.0f;
            for (int c = 0; c < kColumns; ++c) {
                const float a = h[static_cast<size_t>(c)] - level, b = h[static_cast<size_t>(c) + 1] - level;
                if ((a > 0.0f) == (b > 0.0f)) continue;
                const float at = glm::mix(x(c), x(c + 1), a / (a - b));
                if (b > 0.0f) from = at;
                else m.spans.push_back({from, at, row, layer}), from = 2.0f;
            }
            if (from < 1.5f) m.spans.push_back({from, 1.0f, row, layer});
        }
    }
    std::ranges::stable_sort(m.spans, {}, &MapPicture::Span::layer);

    // Landmarks to find one's way by
    auto local = [&](glm::vec2 p) { return (p - m.island.center) / m.reach; };
    auto free = [&](glm::vec2 p, float room) { return std::ranges::none_of(m.marks, [&](const MapPicture::Mark& o) { return glm::length(o.at - p) < room; }); };
    const glm::vec2 target = local(hunt.spot);
    using M = MapPicture::Mark;
    for (const PlacedProp& prop : layoutIsland(world, m.island).props) {
        std::optional<M::Kind> kind;
        if (houseType(prop.kind)) kind = M::House;
        else if (prop.kind == PropKind::Lighthouse) kind = M::Lighthouse;
        else if (prop.kind == PropKind::StandingStone) kind = M::Stones;
        else if (prop.kind == PropKind::Statue) kind = M::Statue;
        else if (prop.kind == PropKind::Tent) kind = M::Camp;
        const glm::vec2 p = local({prop.instance.positionScale.x, prop.instance.positionScale.z});
        if (kind && free(p, *kind == M::House ? 0.06f : 0.10f)) m.marks.push_back({*kind, p});
    }
    Rng rng(hashCombine(m.island.seed, 5));
    const bool palms = world.type(m.island).warmth > 0.75f;
    for (int i = 0; i < 900 && m.marks.size() < 150; ++i) {
        const glm::vec2 p{rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f)}, at = m.island.center + m.reach * p;
        if (world.height(m.island, at) > 2.2f && world.forest(m.island, at) > 0.5f && free(p, 0.055f) && glm::length(p - target) > 0.08f) m.marks.push_back({palms ? M::Palm : M::Tree, p});
    }
    std::ranges::stable_sort(m.marks, {}, [](const M& k) { return k.at.y; });
    m_pictures.push_back(std::move(m));
    return m_pictures.back();
}

std::vector<AdventureEvent> AdventureHud::follow(const GameClient& client) {
    std::vector<AdventureEvent> fresh;
    if (!client.playing()) {
        m_started = false;
        return fresh;
    }
    const AdventureState& a = client.adventure();
    if (a.time <= 0.0) return fresh;
    followChart(client);
    for (const AdventureEvent& e : a.events)
        if (m_started && static_cast<int16_t>(e.sequence - m_seen) > 0) fresh.push_back(e);
    if (!a.events.empty()) m_seen = a.events.back().sequence;
    m_started = true;
    for (const AdventureEvent& e : fresh) {
        const bool me = e.player == client.id();
        const auto mate = std::ranges::find(client.others(), e.player, &PlayerSnapshot::id);
        const std::string who = me ? "You" : mate != client.others().end() ? mate->name : "A shipmate";
        const auto fish = [](uint16_t kind) { return std::string(fishType(static_cast<FishKind>(std::min<size_t>(kind & 0xff, kFishKindCount - 1))).name); };
        std::string text;
        switch (e.kind) {
        case EventKind::MapInBottle: text = who + (me ? " find" : " finds") + " a treasure map in the bottle!  (3 to read it)"; break;
        case EventKind::MapFromTrader: text = who + (me ? " are" : " is") + " given an old treasure map  (3 to read it)"; break;
        case EventKind::TreasureFound: text = who + (me ? " dig up " : " digs up ") + itemTypes()[std::min<size_t>(e.value, 2)].name + "!"; break;
        case EventKind::Salvaged: text = who + (me ? " find " : " finds ") + itemTypes()[std::min<size_t>(e.value, 2)].name + " at the bottom of the sea!"; break;
        case EventKind::Fainted: text = who + (me ? " run" : " runs") + " out of breath: the crew has pulled " + (me ? "you" : "them") + " out"; break;
        case EventKind::HandHired:
        case EventKind::HandDismissed:
            if (const Hand* hand = client.crew().find(static_cast<uint8_t>(e.value))) text = e.kind == EventKind::HandHired ? hand->name + " signs on, and goes aboard" : who + (me ? " let " : " lets ") + hand->name + " go";
            else text = e.kind == EventKind::HandHired ? "Somebody new signs on, and goes aboard" : "One of the crew leaves the ship";
            break;
        case EventKind::HandPlanked: text = who + " has walked the plank!"; break;
        case EventKind::HandLearned:
            if (const Hand* hand = client.crew().find(static_cast<uint8_t>(e.value & 0xff))) text = hand->name + " is getting better: " + uncapital(crewTask(static_cast<CrewTask>(std::min<size_t>(e.value >> 8, kCrewTasks - 1))).name);
            break;
        case EventKind::HandWish:
            if (const Hand* hand = client.crew().find(static_cast<uint8_t>(e.value))) text = hand->name + "'s wish has come true!";
            break;
        case EventKind::SharesPaid: text = who + std::format(" {} the crew their share: {} gold", me ? "pay" : "pays", e.value); break;
        case EventKind::Mutiny: text = "Mutiny! The crew has taken the ship"; break;
        case EventKind::Peace: text = "The mutiny is over: she is yours again"; break;
        case EventKind::HandAshore: text = "Somebody has washed up on a beach"; break;
        case EventKind::HandBack:
            if (const Hand* hand = client.crew().find(static_cast<uint8_t>(e.value))) text = hand->name + " is back in the crew";
            break;
        case EventKind::CrewFull: text = me ? "There is no bunk left for another" : ""; break;
        case EventKind::NothingHere: text = me ? "Nothing here but worms" : ""; break;
        case EventKind::Sold: text = who + std::format(" {} the treasure for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::TooManyMaps: text = me ? "Follow one of your maps first: you have enough" : ""; break;
        case EventKind::NoMapsLeft: text = me ? "Nobody has hidden anything around here" : ""; break;
        case EventKind::Bought: text = who + (me ? " buy " : " buys ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name + ": it is in the ship's store"; break;
        case EventKind::SoldBack: text = who + (me ? " sell " : " sells ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name + std::format(" for {} gold", furnitureReturn(static_cast<uint8_t>(e.value))); break;
        case EventKind::ShipBrought: {
            const auto ship = std::ranges::find(client.ships(), e.value, &FittedBoat::boat);
            text = who + (me ? " bring " : " brings ") + (me ? "your" : "their") + " own ship" + (ship != client.ships().end() && !ship->title.empty() ? ": " + ship->title : "");
            break;
        }
        case EventKind::NotForSale: text = me ? "That came with somebody's own ship: it is not yours to sell" : ""; break;
        case EventKind::CannotAfford: text = me ? "There is not enough gold for that" : ""; break;
        case EventKind::StoreFull: text = me ? "There is no room for another in the store" : ""; break;
        case EventKind::ShipFull: text = me ? "There is no room left on this ship" : ""; break;
        case EventKind::Holed: text = "The hull is holed! All hands!"; break;
        case EventKind::Foundering: text = "She is full of water and going down!"; break;
        case EventKind::ShipLost: text = "The ship is lost. Another is waiting for you: press H"; break;
        case EventKind::BoughtGoods: text = who + (me ? " buy " : " buys ") + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name; break;
        case EventKind::SoldGoods: text = who + std::format(" {} it for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::JobTaken:
            if (const auto job = std::ranges::find(a.deliveries, e.value, &Delivery::id); job != a.deliveries.end())
                text = who + (me ? " take on " : " takes on ") + itemTypes()[job->type].name + " for " + islandName(*client.world(), client.world()->islandInCell(job->cellX, job->cellZ).value_or(Island{})) + "  (3 for the way)";
            break;
        case EventKind::Delivered: text = std::format("Delivered! {} gold", e.value); break;
        case EventKind::DeliveredLate: text = std::format("Delivered late: {} gold", e.value); break;
        case EventKind::JobLost: text = "Lost on the way: " + itemTypes()[std::min<size_t>(e.value, itemTypes().size() - 1)].name; break;
        case EventKind::TooManyJobs: text = me ? "The crew has enough to deliver already" : ""; break;
        case EventKind::PierFull: text = me ? "There is no more room here: take something aboard first" : ""; break;
        case EventKind::Knocked: text = std::format("Careful, the glass! {} % is still whole", e.value); break;
        case EventKind::WishGranted: text = std::format("\"Oh, thank you!\"  {} gold", e.value); break;
        case EventKind::RegardRose:
        case EventKind::FestivalCalled:
            if (e.value < a.standings.size()) {
                const Standing& s = a.standings[e.value];
                const std::string place = islandName(*client.world(), client.world()->islandInCell(s.cellX, s.cellZ).value_or(Island{}));
                if (e.kind == EventKind::RegardRose) text = std::format("On {} you are {} now", place, regardInfo(regardFor(s.points)).saying) + (regardFor(s.points) == Regard::Friend ? ": the merchant has special things for you to take" : ": better prices for you");
                else text = std::format("{} will hold a festival for you, {}!", place, festivalText(s, client.simulation()->clock.hoursAt(a.time)));
            }
            break;
        case EventKind::FestivalPresent: text = std::format("\"To the crew!\"  The village has collected {} gold for you", e.value); break;
        case EventKind::Called:
            if (const auto s = std::ranges::find(a.sightings, e.value, &Sighting::id); s != a.sightings.end()) text = sightMessage(client, *s, who);
            break;
        case EventKind::MarkReached: {
            const auto& course = client.chart().course;
            const std::string next = e.value && !course.empty() ? std::format("  The next one lies {}, {}", compassPoint(bearing(course.front().at - flat(worldPose(client.self(), client.boats()).position))), distanceText(glm::length(course.front().at - flat(worldPose(client.self(), client.boats()).position)))) : "";
            text = "That is the mark on the chart!" + next;
            break;
        }
        case EventKind::BellRung: {
            text = who + (me ? " ring" : " rings") + " the ship's bell: all hands on deck!";
            const glm::vec3 here = worldPose(client.self(), client.boats()).position;
            if (const BoatState* ship = findBoat(client.boats(), e.value); ship && client.self().boat != e.value)
                text += std::format("  It comes from {}, {}", compassPoint(bearing(flat(ship->position) - flat(here))), distanceText(glm::length(flat(ship->position) - flat(here))));
            break;
        }
        case EventKind::Struck:
            if (const BoatState* ship = findBoat(client.boats(), e.value)) text = client.self().boat == e.value ? std::format("We are hit! {} fired on us", me ? "You" : who) : who + std::format(" {} the {}!", me ? "hit" : "hits", ship->spec().name);
            break;
        case EventKind::Caught: break; // FishingHud shows it
        case EventKind::LineLost: {
            constexpr std::array<const char*, static_cast<size_t>(LineNews::Count)> kNews{"It took the bait and is gone", "You have frightened it off: wait until the bobber goes under", "The line breaks! Give it line while it pulls, or get a stronger rod", "It has shaken off the hook: keep the line tight", "The line is caught under the ship. While she is moving, fish from the stern", "That is the deck, not the sea", "There are no fish on land"};
            if (me) text = kNews[std::min<size_t>(e.value, kNews.size() - 1)];
            break;
        }
        case EventKind::Released: text = fish(e.value) + " swims away"; break;
        case EventKind::CookedFish: text = me ? "Done to a turn!  (X to eat it)" : who + " has cooked " + fish(e.value); break;
        case EventKind::BurntFish: text = who + (me ? " have burnt " : " has burnt ") + fish(e.value); break;
        case EventKind::StillRaw: text = me ? "It is still raw" : ""; break;
        case EventKind::Ate: text = !me ? "" : e.value & kWasMeal ? "That was good! You feel strong" : e.value & 0x100 ? "It tastes of charcoal" : "Delicious! You feel strong"; break;
        case EventKind::SharedMeal: text = who + (me ? " share " : " shares ") + (e.value & kWasMeal ? itemTypes()[std::min<size_t>(e.value & 0xff, itemTypes().size() - 1)].name : fish(e.value)) + " with everybody. Delicious!"; break;
        case EventKind::StoresLaidIn:
        case EventKind::StoresBought: {
            const ProvisionInfo& info = provisionInfo(e.value >> 8 ? Provision::Wood : Provision::Food);
            const int units = e.value & 0xff;
            text = std::format("{} {} {} {} for the ship", who, e.kind == EventKind::StoresBought ? (me ? "buy" : "buys") : (me ? "put by" : "puts by"), units, units == 1 ? info.unit : info.units);
            break;
        }
        case EventKind::StoresFull: text = me ? std::format("There is no room for more {}", e.value ? "wood" : "food") : ""; break;
        case EventKind::StoresLow:
            if (e.value & 0xff) text = e.value & kNoneLeft ? "That was the last of the wood. Scraps have to do" : "There is not much wood left aboard";
            else text = e.value & kNoneLeft ? "There is no food left in the ship's stores" : "The ship's food is running low";
            break;
        case EventKind::AteStores: text = me ? "That was good! You feel strong" : ""; break;
        case EventKind::ChestFull: text = me ? "There is no room in it for another fish" : ""; break;
        case EventKind::ChestNotEmpty: text = me ? "There are still fish in it" : ""; break;
        case EventKind::RodsAllOut: text = me ? "Somebody else has that one" : ""; break;
        case EventKind::SoldFish: text = who + std::format(" {} the fish for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::BoughtTackle: text = who + (me ? " buy " : " buys ") + (e.value & kIsBobber ? bobberType(static_cast<BobberKind>(e.value & 0xff)).name : rodType(static_cast<RodKind>(e.value & 0xff)).name) + (e.value & kIsBobber ? "" : ": it is in the rack aboard"); break;
        case EventKind::BoughtWeapon: text = who + (me ? " buy " : " buys ") + "a " + uncapital(weapons()[std::min<size_t>(e.value, weapons().size() - 1)].name) + "  (8 to take it in hand)"; break;
        case EventKind::BoughtUpgrade: {
            const auto weapon = static_cast<uint8_t>(e.value >> 4);
            const auto fit = upgradesFor(weapon);
            if (const size_t which = e.value & 15u; which < fit.size()) text = std::format("{}: the {} is better for it", fit[which]->name, uncapital(weapons()[weapon].name));
            break;
        }
        case EventKind::BoughtAmmo: {
            const AmmoType& ammo = ammoType(static_cast<Ammo>(e.value));
            text = who + std::format(" {} {} {}", me ? "buy" : "buys", ammo.bundle, ammo.name);
            break;
        }
        case EventKind::BoughtBoat: text = who + (me ? " buy " : " buys ") + "another rowing boat: she is with the ship"; break;
        case EventKind::BoughtRefit: text = std::format("{}: {}", refitType(static_cast<Refit>(std::min<size_t>(e.value, kRefitCount - 1))).name, e.value == static_cast<uint16_t>(Refit::Helmets) ? "everybody puts one on to dive" : "every rowing boat of yours has it"); break;
        case EventKind::NewLook: {
            const size_t part = std::min<size_t>(e.value >> 4, kLookParts - 1);
            text = std::format("{}: {}", partName(static_cast<LookPart>(part)), uncapital(choices(static_cast<LookPart>(part))[std::min<size_t>(e.value & 15, choices(static_cast<LookPart>(part)).size() - 1)].name));
            break;
        }
        case EventKind::AmmoFull: text = me ? "There is no room for more in the chest" : ""; break;
        case EventKind::TargetHit: text = e.value >= 10 ? (me ? "Bullseye! 10 points" : who + " hits the bullseye!") : me ? std::format("{} points", e.value) : ""; break;
        case EventKind::Gathered: {
            const auto kind = static_cast<FindKind>(std::min<size_t>(e.value & 0xff, kFindKindCount - 1));
            const int count = std::max(e.value >> 12, 1);
            const std::string what = count > 1 ? std::format("{} {}s", count, uncapital(findTitle(kind))) : findType(kind).name;
            text = e.value & kFirstOfItsKind ? std::format("New in the book: {}!  (J to see it)", what) : me ? std::format("{} for the basket: {} in it now", what, client.forage().have(kind)) : "";
            if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
            break;
        }
        case EventKind::BasketFull: text = me ? "There is no room in the basket for more of those: sell some to a merchant" : ""; break;
        case EventKind::PageFilled: {
            const BookPage& page = bookPages()[std::min<size_t>(e.value, bookPages().size() - 1)];
            text = std::format("\"{}\" is complete! The crew earns {} gold", page.title, page.reward);
            break;
        }
        case EventKind::SoldFinds: text = who + std::format(" {} it for {} gold", me ? "sell" : "sells", e.value); break;
        case EventKind::AteFind: text = me ? "Delicious! You feel strong" : ""; break;
        case EventKind::TreeFelled: text = me ? std::format("Timber!  {} to carry", e.value == 1 ? std::string("One bundle") : std::format("{} bundles", e.value)) : ""; break;
        case EventKind::RockBroken: text = me ? std::format("It breaks: {} of stone", e.value == 1 ? std::string("one load") : std::format("{} loads", e.value)) : ""; break;
        case EventKind::IslandClaimed: text = who + (me ? " claim " : " claims ") + "the island for the crew! There are plans in the main building"; break;
        case EventKind::TooMuchLand: text = me ? "The crew has enough islands to look after" : ""; break;
        case EventKind::CannotBuild: text = me ? obstacleText(static_cast<Obstacle>(e.value)) : ""; break;
        case EventKind::ShipUnloaded: text = e.value == 0 ? (me ? "There was nothing to unload" : "") : who + std::format(" {} the ship: {} into the yard", me ? "unload" : "unloads", e.value); break;
        case EventKind::YardSold: text = std::format("A trading ship has bought goods from your island: {} gold", e.value); break;
        case EventKind::YardBought: text = std::format("A trading ship has brought goods to your island, for {} gold", e.value); break;
        case EventKind::Harvested: {
            const CropType& crop = crops()[std::min<size_t>(e.value & 0xff, crops().size() - 1)];
            text = who + std::format(" harvest{} the {}: {}{}", me ? "" : "s", crop.name, (e.value >> 8) & 0x7f, e.value & kIntoTheYard ? ", carted to the yard" : " to carry");
            break;
        }
        case EventKind::Tended: {
            const LivestockType& kind = livestock()[std::min<size_t>(e.value & 0xff, livestock().size() - 1)];
            const int count = (e.value >> 8) & 0x7f;
            text = who + std::format(" {}{}: {}{}{}", kind.verb.substr(0, kind.verb.find(' ')), (me ? "" : "s") + (kind.together ? std::string(" the eggs") : " the " + kind.name), count == 1 ? "" : std::format("{} times ", count), itemTypes()[itemType(kind.item)].name, e.value & kIntoTheYard ? ", carted to the yard" : " to carry");
            break;
        }
        case EventKind::BeastBought:
        case EventKind::BeastBorn:
            for (const Homestead& h : client.homesteads())
                if (const Beast* b = h.beast(e.value)) text = e.kind == EventKind::BeastBorn ? std::format("A young {} is born on your island: {}", b->spec().name, b->name()) : std::format("{} the {} moves in", b->name(), b->spec().name);
            break;
        case EventKind::BeastSold: text = std::format("The {} goes to a good home", livestock()[std::min<size_t>(e.value, livestock().size() - 1)].name); break;
        case EventKind::PenFed: text = me ? "They all come running" : ""; break;
        case EventKind::PetStroked:
        case EventKind::PetComes:
        case EventKind::PetStays:
            if (const ItemState* pet = client.item(e.value); pet && pet->spec().pet && me)
                text = itemName(pet->type, pet->worth) + (e.kind == EventKind::PetComes ? " comes along" : e.kind == EventKind::PetStays ? " will wait here" : pet->spec().pet->dog ? " wags all over" : " purrs");
            break;
        case EventKind::BeastStroked: break;
        case EventKind::Tipped: text = std::format("The people toss {} {} gold", me ? "you" : who, e.value); break;
        case EventKind::WagonLoaded: text = e.value ? who + std::format(" load{} {} {} into the wagon", me ? "" : "s", e.value, e.value == 1 ? "thing" : "things") : ""; break;
        case EventKind::WagonEmptied: text = who + std::format(" unload{} the wagon: {} into the {}", me ? "" : "s", e.value & 0xff, e.value & kIntoTheYard ? "yard" : "ship's store"); break;
        case EventKind::WagonBought: text = who + std::format(" order{} {}: it waits in front of the yard", me ? "" : "s", e.value < itemTypes().size() ? itemTypes()[e.value].name : "a wagon"); break;
        case EventKind::OfficeRebuilt: text = who + (me ? " have" : " has") + " the main building rebuilt" + (e.value < offices().size() ? std::format(": a {}", offices()[e.value].house) : ""); break;
        case EventKind::TownReady: text = std::format("Your town could become a {}: everything for the feast is there. See the stock board", uncapital(stageInfo(static_cast<TownStage>(e.value)).name)); break;
        case EventKind::TownGrew: {
            const auto stage = static_cast<TownStage>(e.value);
            const auto open = newAt(stage);
            text = std::format("Your town is a {} now!", uncapital(stageInfo(stage).name));
            for (size_t i = 0; i < open.size(); ++i) text += (i == 0 ? " New in the plans: " : i + 1 == open.size() ? " and " : ", ") + open[i]->name;
            break;
        }
        case EventKind::MarketDay: text = std::format("Visitors left {} gold in your town this morning", e.value); break;
        case EventKind::RoundStood: text = who + std::format(" stand{} everybody a drink. Somebody leans over...", me ? "" : "s"); break;
        case EventKind::ShipMended: text = "The shipyard has mended every hole in your ship"; break;
        case EventKind::PacketCame: text = std::format("A boat has taken {} {} from one of your islands to another", e.value, e.value == 1 ? "crate" : "crates"); break;
        case EventKind::StoryCame:
        case EventKind::StoryThanks:
            for (const Homestead& h : client.homesteads())
                if (const Settler* s = h.settler(static_cast<uint8_t>(e.value)))
                    if (const Story* story = storyOf(*s)) text = e.kind == EventKind::StoryCame ? std::format("{} {} has come to your town. Go and say hello!", story->name, story->title) : std::format("{}: \"{}\"", story->name, story->thanks);
            break;
        case EventKind::PlanFound: text = e.value < buildables().size() ? std::format("A rare plan: {}! It is with the others in your main building", buildables()[e.value].name) : ""; break;
        case EventKind::WorkStep:
        case EventKind::WorkDone:
            if (e.value < buildables().size()) text = e.kind == EventKind::WorkDone ? std::format("The {} is finished! People will speak of it for a hundred years", buildables()[e.value].name) : std::format("The {} has grown by another step", buildables()[e.value].name);
            break;
        case EventKind::Crafted: text = me && e.value < recipes().size() ? std::format("Done: {}. It is in the yard", recipes()[e.value].name) : ""; break;
        case EventKind::SettlerCame:
        case EventKind::SettlerLeft: {
            const Settler* one = nullptr;
            for (const Homestead& h : client.homesteads())
                if (const Settler* s = h.settler(static_cast<uint8_t>(e.value))) one = s;
            const std::string name = one ? one->name : "Somebody";
            text = e.kind == EventKind::SettlerLeft ? name + " packs their things, and leaves your island" : one ? std::format("{} has come to live on your island, as a {}", name, settlerTrade(one->trade).name) : "Somebody has come to live on your island";
            break;
        }
        case EventKind::Count: break;
        }
        if (!text.empty()) m_messages.push_back({text, 0.0f});
    }
    return fresh;
}

// What has been added to the chart since last time
void AdventureHud::followChart(const GameClient& client) {
    const SeaChart& chart = client.chart();
    if (chart.revision == 0 || chart.revision == m_chartRevision) return;
    const bool first = m_chartRevision == 0 || chart.revision < m_chartRevision || m_chartWorld != client.world().get();
    m_chartRevision = chart.revision;
    m_chartWorld = client.world().get();
    if (first) m_charted.clear();
    std::vector<std::string> seen, heard;
    for (const ChartedIsland& c : chart.islands) {
        Known& known = m_charted[{c.cellX, c.cellZ}];
        if (!first && known < Known::Seen && c.known > known)
            if (const auto island = client.world()->islandInCell(c.cellX, c.cellZ)) (c.known == Known::Heard ? heard : seen).push_back(islandName(*client.world(), *island));
        known = c.known;
    }
    for (const auto& [names, words] : {std::pair(&seen, "Drawn on the chart: "), std::pair(&heard, "Marked on the chart, from what they say: ")}) {
        if (names->empty()) continue;
        std::string text = words;
        for (size_t i = 0; i < std::min<size_t>(names->size(), 3); ++i) text += (i ? ", " : "") + (*names)[i];
        if (names->size() > 3) text += std::format(" and {} more", names->size() - 3);
        m_messages.push_back({text, 0.0f});
    }
}

void AdventureHud::drawCompass(Ui& ui, const GameClient& client, const FlyCamera& camera, std::optional<glm::vec2> target) {
    (void)client;
    Canvas& draw = ui.canvas;
    const float cx = ui.screen().x * 0.5f, y = 44.0f, half = 230.0f;
    const float facing = bearing(flat(camera.forward()));
    const Rect strip{{cx - half - 14.0f, y - 21.0f}, {cx + half + 14.0f, y + 21.0f}};
    draw.shadow(strip, 9.0f, 12.0f, 0.5f);
    draw.surface(strip, {.material = Material::Brass, .fill = kBrass, .radius = 9.0f, .border = 1.5f, .edge = {60, 36, 10}});
    draw.surface(strip.inset(5.0f), {.material = Material::Wood, .fill = kDarkWood, .radius = 5.0f, .border = 1.5f, .edge = kIron, .seed = 3.0f});
    auto place = [&](float angle) -> std::optional<float> {
        const float off = std::remainder(angle - facing, glm::two_pi<float>()) / glm::radians(75.0f);
        return std::abs(off) < 1.0f ? std::optional(cx + off * half) : std::nullopt;
    };
    constexpr std::array kNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int i = 0; i < 24; ++i)
        if (const auto x = place(glm::radians(15.0f * static_cast<float>(i)))) {
            const float a = std::min(1.0f, 3.0f * (1.0f - std::abs(*x - cx) / half));
            if (i % 3 == 0) hudText(draw, {*x, y - 2.0f}, fade(i == 0 ? Color(240, 120, 90, 255) : Color(255, 245, 220, 235), a), kNames[static_cast<size_t>(i / 3)], i % 6 ? 0.8f : 1.05f);
            else draw.line({*x, y - 5}, {*x, y + 3}, fade(Color(255, 245, 220, 150), a), 1.5f);
        }
    draw.triangle({cx - 8, y - 25}, {cx + 8, y - 25}, {cx, y - 12}, Color(196, 48, 28));
    if (target)
        if (const auto x = place(bearing(*target - flat(camera.position())))) cross(draw, {*x, y + 9.0f}, 5.5f, 3.0f);
}

void AdventureHud::drawChart(Ui& ui, const GameClient& client, const Island& goal, glm::vec2 corner, float size) {
    Canvas& draw = ui.canvas;
    const glm::vec2 here = flat(worldPose(client.self(), client.boats()).position);
    const glm::vec2 middle = 0.5f * (here + goal.center);
    const float reach = std::max(0.5f * std::max(std::abs(here.x - goal.center.x), std::abs(here.y - goal.center.y)) + 420.0f, 800.0f);
    paper(draw, {corner.x, corner.y}, {corner.x + size, corner.y + size}, 77);
    const float inner = 0.06f * size, scale = (0.5f * size - inner) / reach;
    const glm::vec2 centre{corner.x + 0.5f * size, corner.y + 0.5f * size};
    auto at = [&](glm::vec2 p) { return glm::vec2{centre.x + (p.x - middle.x) * scale, centre.y + (p.y - middle.y) * scale}; };
    draw.pushClip({{corner.x + inner, corner.y + inner}, {corner.x + size - inner, corner.y + size - inner}});
    m_islands.draw(draw, client, at, scale, {corner.x, corner.y}, {corner.x + size, corner.y + size}, 0.72f);
    // A dotted line to follow
    const glm::vec2 way = goal.center - here;
    const int dots = static_cast<int>(glm::length(way) * scale / 9.0f);
    for (int i = 1; i < dots; ++i) draw.circle(at(here + way * (static_cast<float>(i) / static_cast<float>(dots))), 1.6f, fade(kRed, 0.75f));
    cross(draw, at(goal.center), 7.0f, 3.0f);
    if (const BoatState* ship = shipOnChart(client)) shipMark(draw, at(flat(ship->position)), ship->heading(), 1.0f);
    draw.popClip();
    hudText(draw, {corner.x + size - 0.10f * size, corner.y + 0.10f * size}, kInk, "N", 0.8f, 0.5f, false);
    draw.triangle({corner.x + 0.90f * size - 4, corner.y + 0.075f * size}, {corner.x + 0.90f * size + 4, corner.y + 0.075f * size}, {corner.x + 0.90f * size, corner.y + 0.045f * size}, kInk);
}

void AdventureHud::drawMap(Ui& ui, const GameClient& client, const Hunt& hunt, size_t page, size_t pages) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const MapPicture& m = picture(client, hunt);
    const float size = std::min(0.64f * screen.y, 0.44f * screen.x), head = 0.12f * size;
    const glm::vec2 here = flat(worldPose(client.self(), client.boats()).position);
    const float away = glm::length(here - m.island.center);
    const bool there = away < 1.25f * m.reach;
    const float chart = there ? 0.0f : 0.62f * size, gap = there ? 0.0f : 0.03f * size;
    const glm::vec2 lo{0.5f * (screen.x - size - chart - gap) + chart + gap, 0.5f * (screen.y - size - head) + 18.0f};
    paper(draw, {lo.x, lo.y}, {lo.x + size, lo.y + size + head}, 1000u + hunt.id);

    const float inner = 0.055f * size, half = 0.5f * size - inner;
    const glm::vec2 centre{lo.x + 0.5f * size, lo.y + head + half + 0.2f * inner};
    auto at = [&](glm::vec2 p) { return glm::vec2{centre.x + p.x * half, centre.y + p.y * half}; };
    const float rowHeight = 2.0f * half / kRows;
    const std::array<Color, 5> kFills{Color(226, 200, 142, 255), Color(200, 178, 112, 255), Color(182, 156, 92, 255), Color(162, 132, 76, 255), Color(142, 112, 66, 255)};
    draw.pushClip({{lo.x + 0.4f * inner, lo.y + 0.4f * inner}, {lo.x + size - 0.4f * inner, lo.y + size + head - 0.4f * inner}});
    auto rows = [&](int layer, Color color, float grow) {
        for (const MapPicture::Span& s : m.spans) {
            if (s.layer != layer) continue;
            const float y = centre.y - half + rowHeight * static_cast<float>(s.row);
            draw.rect({centre.x + s.x0 * half - grow, y - grow}, {centre.x + s.x1 * half + grow, y + rowHeight + grow}, color);
        }
    };
    rows(0, Color(176, 160, 122, 255), 9.0f); // shallows
    rows(0, Color(204, 180, 134, 255), 6.5f);
    rows(0, kInk, 1.8f);
    for (int layer = 0; layer < static_cast<int>(kFills.size()); ++layer) rows(layer, kFills[static_cast<size_t>(layer)], 0.0f);
    const float s = 0.022f * size;
    for (const MapPicture::Mark& k : m.marks) mark(draw, k.kind, at(k.at), k.kind == MapPicture::Mark::Tree || k.kind == MapPicture::Mark::Palm ? 0.8f * s : 1.15f * s);
    const glm::vec2 x = (hunt.spot - m.island.center) / m.reach;
    cross(draw, at(x), 0.028f * size, 0.010f * size);
    if (showSelf && there) {
        const PlayerPose pose = worldPose(client.self(), client.boats());
        const float a = bearing({std::sin(pose.yaw), std::cos(pose.yaw)});
        const glm::vec2 p = at((here - m.island.center) / m.reach);
        const glm::vec2 f{std::sin(a), -std::cos(a)}, r{-f.y, f.x};
        auto q = [&](float fwd, float side) { return glm::vec2{p.x + (f.x * fwd + r.x * side) * s, p.y + (f.y * fwd + r.y * side) * s}; };
        draw.triangle(q(0.95f, 0), q(-0.6f, 0.62f), q(-0.6f, -0.62f), Color(48, 82, 110, 255));
        const std::array<glm::vec2, 3> arrow{q(0.95f, 0), q(-0.6f, 0.62f), q(-0.6f, -0.62f)};
        draw.polyline(arrow, Color(245, 230, 195, 255), 1.5f, true);
    }
    draw.popClip();

    // Compass rose and scale
    const glm::vec2 rose{lo.x + size - 1.9f * inner, lo.y + size + head - 2.2f * inner};
    for (int i = 0; i < 8; ++i) {
        const float a = glm::quarter_pi<float>() * static_cast<float>(i), r = (i % 2 ? 0.55f : 1.0f) * 0.9f * inner;
        const glm::vec2 tip{rose.x + r * std::sin(a), rose.y - r * std::cos(a)}, side{0.16f * inner * std::cos(a), 0.16f * inner * std::sin(a)};
        draw.triangle(tip, {rose.x + side.x, rose.y + side.y}, {rose.x - side.x, rose.y - side.y}, i == 0 ? kRed : kInk);
    }
    hudText(draw, {rose.x, rose.y - 1.28f * inner}, kInk, "N", 0.75f, 0.5f, false);
    const float step = m.reach > 260.0f ? 100.0f : 50.0f, bar = step / m.reach * half;
    const glm::vec2 rule{lo.x + 1.4f * inner, lo.y + size + head - 1.3f * inner};
    draw.line(rule, {rule.x + bar, rule.y}, kInk, 2.0f);
    for (const float e : {0.0f, bar}) draw.line({rule.x + e, rule.y - 4}, {rule.x + e, rule.y + 4}, kInk, 2.0f);
    hudText(draw, {rule.x + 0.5f * bar, rule.y - 11.0f}, kInk, std::format("{:.0f} m", static_cast<double>(step)), 0.75f, 0.5f, false);

    // Words
    draw.text({lo.x + 0.5f * size, lo.y + 0.42f * head}, m.name, {.size = 32.0f, .color = kInk, .face = Face::Title, .align = 0.5f});
    const std::string where = there ? std::string(client.world()->height(hunt.spot) < -2.0f ? "You are at this island: the X is out in the water, dive there" : "You are at this island: dig at the X") : std::format("{} to the {}", distanceText(away), compassPoint(bearing(m.island.center - here)));
    hudText(draw, {lo.x + 0.5f * size, lo.y + 0.80f * head}, fade(kInk, 0.85f), std::string(kTierNames[hunt.tier % kTierNames.size()]) + ".  " + where, 0.86f, 0.5f, false);
    if (pages > 1) prompt(ui, {lo.x + 0.5f * size, lo.y + size + head + 24.0f}, std::format("Map {} of {}     3  next map     1  put it away", page + 1, pages), {.size = 17.0f});
    else prompt(ui, {lo.x + 0.5f * size, lo.y + size + head + 24.0f}, "1  put it away", {.size = 17.0f});
    if (!there) drawChart(ui, client, m.island, {lo.x - gap - chart, lo.y + head}, chart);
}

// Where a parcel has to go: the chart, with a label pinned under it.
void AdventureHud::drawDelivery(Ui& ui, const GameClient& client, const Delivery& job, size_t page, size_t pages) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Island goal = client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{});
    const glm::vec2 way = goal.square - flat(worldPose(client.self(), client.boats()).position);
    const float size = std::min(0.50f * screen.y, 0.44f * screen.x), label = 0.22f * size;
    const glm::vec2 lo{0.5f * (screen.x - size), 0.5f * (screen.y - size - label) + 14.0f};
    drawChart(ui, client, goal, lo, size);
    paper(draw, {lo.x + 0.03f * size, lo.y + size + 4.0f}, {lo.x + 0.97f * size, lo.y + size + label}, 2000u + job.id);
    const float x = lo.x + 0.5f * size, y = lo.y + size + 4.0f;
    const std::string what = itemTypes()[job.type].name;
    hudText(draw, {x, y + 0.24f * label}, kInk, "Deliver " + what + " to " + islandName(*client.world(), goal), 0.82f, 0.5f, false);
    hudText(draw, {x, y + 0.50f * label}, fade(kInk, 0.85f), glm::length(way) < 120.0f ? "You are there: the merchant is at the pier" : std::format("{} to the {}", distanceText(glm::length(way)), compassPoint(bearing(way))), 0.8f, 0.5f, false);
    const double now = client.adventure().time;
    hudText(draw, {x, y + 0.74f * label}, now > job.due ? kRed : fade(kInk, 0.85f), jobText(job, now), 0.8f, 0.5f, false);
    prompt(ui, {x, y + label + 24.0f}, pages > 1 ? std::format("Map {} of {}     3  next map     1  put it away", page + 1, pages) : "1  put it away", {.size = 17.0f});
}

void AdventureHud::draw(Ui& ui, const GameClient& client, const FlyCamera& camera) {
    const float dt = ui.dt();
    if (!client.playing() || !client.simulation()) return;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const AdventureState& a = client.adventure();
    const PlayerState& self = client.predicted();

    // Bottles glint where they can be seen
    const glm::mat4 viewProj = camera.projection(screen.x / screen.y) * camera.view();
    for (const ItemState& item : a.items) {
        if (item.holder || item.spec().use != ItemUse::Read) continue;
        const glm::vec3 p = worldPosition(item, client.boats()) + glm::vec3(0.0f, 0.2f, 0.0f), d = p - camera.position();
        const float distance = glm::length(d);
        const glm::vec4 clip = viewProj * glm::vec4(p, 1.0f);
        if (clip.w < 0.3f || distance > 60.0f || distance < 1.6f) continue;
        bool hidden = false;
        for (float t = 0.1f; t < 0.95f; t += 0.1f) hidden |= client.world()->height(flat(camera.position() + d * t)) > camera.position().y + d.y * t + 0.05f;
        if (hidden) continue;
        const float twinkle = std::pow(std::max(std::sin(static_cast<float>(std::fmod(client.viewTime(), 1000.0)) * 2.6f + static_cast<float>(item.id)), 0.0f), 3.0f);
        const float r = 3.0f + 8.0f * twinkle;
        const glm::vec2 at{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
        const Color c = fade(Color(255, 250, 220, 255), 0.35f + 0.65f * twinkle);
        draw.line({at.x - r, at.y}, {at.x + r, at.y}, c, 1.6f);
        draw.line({at.x, at.y - r}, {at.x, at.y + r}, c, 1.6f);
        draw.circle(at, 1.8f, c);
    }

    // The outline of a piece of furniture: the one looked at, or the one in the hands where it would go
    const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    auto outline = [&](const ItemType& type, glm::vec3 position, float yaw, Color color) {
        const Solid room = roomOf(type, position, yaw);
        std::array<std::optional<glm::vec2>, 8> corner;
        for (size_t i = 0; i < 8; ++i) {
            const glm::vec2 side = room.directionToWorld({(i & 1 ? 1.0f : -1.0f) * room.half.x, (i & 4 ? 1.0f : -1.0f) * room.half.z});
            const glm::vec4 clip = viewProj * glm::vec4(boat->toWorld(room.center + glm::vec3(side.x, (i & 2 ? 1.0f : -1.0f) * room.half.y, side.y)), 1.0f);
            if (clip.w > 0.05f) corner[i] = glm::vec2{(clip.x / clip.w * 0.5f + 0.5f) * screen.x, (clip.y / clip.w * 0.5f + 0.5f) * screen.y};
        }
        for (size_t i = 0; i < 8; ++i)
            for (const size_t bit : {1u, 2u, 4u})
                if (!(i & bit) && corner[i] && corner[i | bit]) draw.line(*corner[i], *corner[i | bit], color, 2.0f);
    };
    if (boat && self.station < 0) {
        if (const auto where = client.placement(); where && self.carrying) outline(itemTypes()[self.carrying - 1u], where->position, where->yaw, where->fits ? Color(150, 235, 130, 220) : Color(240, 80, 50, 220));
        else if (const auto what = client.interaction(); what && what->kind == Interaction::Kind::PickUp)
            if (const Fitting* f = client.fitting(what->target)) outline(f->spec(), f->position, f->yaw, Color(255, 225, 150, 200));
    }

    std::optional<glm::vec2> target;
    if (!client.chart().course.empty()) target = client.chart().course.front().at;
    if (self.tool == Tool::Map && self.station < 0) {
        const size_t pages = a.hunts.size() + a.deliveries.size();
        if (pages == 0) prompt(ui, {0.5f * screen.x, 0.42f * screen.y}, "No maps yet. Look for bottles on the beach, or ask the trader in a village.");
        else {
            const size_t page = m_page % pages;
            if (page >= a.hunts.size()) {
                const Delivery& job = a.deliveries[page - a.hunts.size()];
                drawDelivery(ui, client, job, page, pages);
                target = client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{}).square;
            } else {
            const Hunt& hunt = a.hunts[page];
            drawMap(ui, client, hunt, page, pages);
            const Island goal = client.world()->islandInCell(hunt.cellX, hunt.cellZ).value_or(Island{});
            if (glm::length(goal.center - flat(camera.position())) > 1.25f * goal.radius) target = goal.center;
            }
        }
        if (!self.boat || compassAboard) drawCompass(ui, client, camera, target);
    } else if (boat && compassAboard && self.station >= 0 && boat->spec().stations[static_cast<size_t>(self.station)].kind == StationKind::Helm) {
        drawCompass(ui, client, camera, target);
    }

    drawBelt(ui, client);
    drawPurse(ui, client);

    for (Message& m : m_messages) m.age += dt;
    std::erase_if(m_messages, [](const Message& m) { return m.age > 6.0f; });
    if (self.tool == Tool::Map && a.hunts.size() + a.deliveries.size() > 0) return; // the map is in front of them
    float line = 0.17f * screen.y;
    for (size_t i = 0; i < m_messages.size(); ++i) { // on strips of paper that unroll
        const Message& m = m_messages[i];
        const float alpha = std::min(m.age * 5.0f, 1.0f) * std::min((6.0f - m.age) * 1.2f, 1.0f), opened = 1.0f - std::pow(1.0f - std::min(m.age * 3.5f, 1.0f), 3.0f);
        const TextStyle style{.size = 23.0f, .color = fade(kInk, alpha), .align = 0.5f, .wrap = 0.62f * screen.x};
        const glm::vec2 extent = draw.measure(m.text, style);
        const Rect strip{{0.5f * screen.x - (0.5f * extent.x + 30.0f) * opened, line - 0.5f * draw.lineHeight(style) - 8.0f}, {0.5f * screen.x + (0.5f * extent.x + 30.0f) * opened, line - 0.5f * draw.lineHeight(style) + extent.y + 8.0f}};
        sheet(draw, strip, static_cast<float>(m.text.size() % 23), 3.0f, alpha);
        draw.pushClip(strip.inset(8.0f, 0.0f));
        draw.text({0.5f * screen.x, line}, m.text, style);
        draw.popClip();
        line += strip.height() + 9.0f;
    }
}

// What there is to hold
void AdventureHud::drawBelt(Ui& ui, const GameClient& client) {
    constexpr std::array kTools{"Hands", "Shovel", "Map", "Hammer", "Bucket", "Spyglass", "Rod", "Weapon", "Net", "Axe", "Pickaxe", "Watering can"};
    static_assert(kTools.size() == static_cast<size_t>(Tool::Count));
    Canvas& draw = ui.canvas;
    const AdventureState& a = client.adventure();
    const Ui::Scope scope(ui, "belt");
    float x = 20.0f;
    const float foot = ui.screen().y - 18.0f;
    for (size_t i = 0; i < kTools.size(); ++i) {
        const bool out = static_cast<size_t>(client.predicted().tool) == i;
        const float up = ui.ease(ui.id(kTools[i]), out ? 1.0f : 0.0f, 16.0f), size = 46.0f + 10.0f * up;
        if (static_cast<Tool>(i) == Tool::Rod && !client.predicted().rod) continue; // there is one in the rack
        const Rect slot{{x, foot - size}, {x + size, foot}};
        const float alpha = 0.72f + 0.28f * up;
        draw.shadow(slot, 8.0f, 8.0f, 0.45f);
        draw.surface(slot, {.material = Material::Wood, .fill = ocean::ui::mix(kDarkWood, kWood, up), .radius = 8.0f, .border = 1.8f + 1.0f * up, .edge = ocean::ui::mix(kIron, {232, 180, 86}, up), .seed = static_cast<float>(i) * 1.7f, .glow = 0.55f * up, .alpha = alpha});
        toolIcon(draw, static_cast<Tool>(i), slot.centre() + glm::vec2(1.0f, 2.0f), 0.31f * size, alpha);
        draw.text(slot.lo + glm::vec2(5.0f, 9.0f), kToolKeys[i], {.size = 14.0f, .color = fade(kCream, alpha), .outline = 1.5f, .outlineColor = kIron});
        if (const size_t maps = a.hunts.size() + a.deliveries.size(); static_cast<Tool>(i) == Tool::Map && maps > 0) { // how many
            const glm::vec2 at = slot.hi - glm::vec2(5.0f, 6.0f);
            draw.circle(at, 9.5f, kIron);
            draw.circle(at, 8.0f, {190, 52, 30});
            draw.text(at, std::to_string(maps), {.size = 14.0f, .align = 0.5f});
        }
        if (static_cast<Tool>(i) == Tool::WateringCan) // how full it is
            if (const float full = static_cast<float>(client.predicted().canful) / kCanful; full > 0.0f) {
                const Rect bar{{slot.lo.x + 6.0f, slot.hi.y - 7.0f}, {slot.hi.x - 6.0f, slot.hi.y - 3.0f}};
                draw.box(bar, fade(kIron, 0.8f), 2.0f);
                draw.box({bar.lo, {bar.lo.x + full * bar.width(), bar.hi.y}}, {110, 196, 220}, 2.0f);
            }
        if (up > 0.02f) draw.text({x + 0.5f * size, slot.lo.y - 14.0f}, kTools[i], {.size = 17.0f, .color = fade(kGold, up), .align = 0.5f, .outline = 1.4f, .outlineColor = kIron});
        x += size + 6.0f;
    }
}

// The crew's gold, and above it what is on its way
void AdventureHud::drawPurse(Ui& ui, const GameClient& client) {
    Canvas& draw = ui.canvas;
    const AdventureState& a = client.adventure();
    const glm::vec2 corner = ui.screen() - glm::vec2(20.0f, 18.0f);
    const float width = draw.measure(std::to_string(a.gold), {.size = 24.0f}).x + 68.0f;
    const Rect purse{{corner.x - width, corner.y - 44.0f}, corner};
    draw.shadow(purse, 8.0f, 8.0f, 0.45f);
    draw.surface(purse, {.material = Material::Wood, .fill = kDarkWood, .radius = 8.0f, .border = 1.8f, .edge = kIron, .seed = 5.0f});
    goldTag(draw, {purse.hi.x - 16.0f, purse.centre().y}, a.gold, 24.0f);
    float y = purse.lo.y - 20.0f;
    for (size_t i = a.deliveries.size(); i-- > 0;) {
        const Delivery& job = a.deliveries[i];
        const std::string to = islandName(*client.world(), client.world()->islandInCell(job.cellX, job.cellZ).value_or(Island{}));
        const double rest = job.due - a.time;
        const std::string text = std::format("{} to {}   {}", itemTypes()[job.type].name, to, rest < 0.0 ? "late" : clockText(rest));
        const float w = textWidth(draw, text, 0.85f);
        plate(draw, {{corner.x - w - 18.0f, y - 14.0f}, {corner.x + 4.0f, y + 14.0f}}, 0.85f);
        hudText(draw, {corner.x - 7.0f, y}, rest < 0.0 ? Color(255, 140, 110) : rest < 60.0 ? kGold : kCream, text, 0.85f, 1.0f);
        y -= 29.0f;
    }
}

} // namespace game
