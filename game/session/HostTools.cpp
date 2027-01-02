#include "HostTools.hpp"

#include "SessionOptions.hpp"

#include <engine/boats/Damage.hpp>
#include <engine/core/Log.hpp>
#include <engine/crew/Crew.hpp>
#include <engine/homestead/Homestead.hpp>
#include <engine/items/ItemType.hpp>
#include <engine/world/IslandName.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <span>
#include <thread>
#include <vector>

namespace game {

const char* const kHostHelp =
    "gold N | furniture | hire | map PLAYER | chest PLAYER ITEM\n"
    "stock X Z|all ITEM|raw|goods N          (into the yard of an island of the crew's own)\n"
    "teleport PLAYER ship [SHIP] | player PLAYER | island X Z\n"
    "hole SHIP 1..3 | refloat SHIP | ship TYPE | fleet on|off | damage on|off | traders N\n"
    "time HOURS | clock run|stop | day MINUTES | weather MODE | sea NAME=VALUE...\n";

namespace {
using ocean::GameServer;
using Words = std::vector<std::string_view>;

// The sliders of the debugging window
struct Slider {
    const char *name, *label;
    float low, high;
    float& (*of)(ocean::SeaSettings&);
};
constexpr std::array<Slider, 12> kSliders{{
    {"storms", "Storms", 0.0f, 2.0f, [](ocean::SeaSettings& s) -> float& { return s.weather.storms; }},
    {"fog", "Fog areas", 0.0f, 2.0f, [](ocean::SeaSettings& s) -> float& { return s.weather.fog; }},
    {"storm-waves", "Storm waves (m)", 2.0f, 16.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.stormHeight; }},
    {"storm-wind", "Storm wind (m/s)", 12.0f, 40.0f, [](ocean::SeaSettings& s) -> float& { return s.weather.stormWind; }},
    {"wind", "Wind speed (m/s)", 1.0f, 20.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.windSpeed; }},
    {"wind-direction", "Wind direction (°)", 0.0f, 360.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.windDirectionDeg; }},
    {"choppiness", "Choppiness", 0.0f, 1.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.choppiness; }},
    {"waves", "Wave height", 0.0f, 3.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.amplitudeScale; }},
    {"swell", "Swell height (m)", 0.0f, 3.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.swellHeight; }},
    {"swell-length", "Swell length (m)", 20.0f, 150.0f, [](ocean::SeaSettings& s) -> float& { return s.waves.swellWavelength; }},
    {"surf", "Surf height", 0.0f, 2.0f, [](ocean::SeaSettings& s) -> float& { return s.surfScale; }},
    {"surf-period", "Surf period (s)", 4.0f, 12.0f, [](ocean::SeaSettings& s) -> float& { return s.surfPeriod; }},
}};
constexpr std::array<const char*, 3> kRaw{"timber", "stone", "iron"};
constexpr float kAround = 3500.0f; // metres: islands that are offered
constexpr size_t kMostIslands = 120;

struct Refused {
    std::string why;
};

template <typename T> T number(std::string_view word, T low, T high, const char* what) {
    T value{};
    if (!parseNumber(word, value) || !(value >= low && value <= high)) throw Refused{std::format("{} must be from {} to {}", what, low, high)};
    return value;
}
bool onOff(std::string_view word) {
    if (word != "on" && word != "off") throw Refused{"That is either on or off"};
    return word == "on";
}
const ocean::ItemType* itemNamed(std::string_view id) {
    const auto it = std::ranges::find(ocean::itemTypes(), id, &ocean::ItemType::id);
    return it != ocean::itemTypes().end() ? &*it : nullptr;
}
std::string bareName(const ocean::ItemType& type) { // "a keg of rum": Keg of rum
    std::string name = type.name;
    for (const std::string_view article : {"a ", "an ", "some "})
        if (name.starts_with(article)) {
            name.erase(0, article.size());
            break;
        }
    if (!name.empty() && name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
    return name;
}
GameServer::Crewmate mate(const GameServer& server, std::string_view word) {
    const auto id = number<int>(word, 1, 255, "The player");
    for (const GameServer::Crewmate& m : server.crewmates())
        if (m.id == id) return m;
    throw Refused{"That player has left"};
}
uint16_t shipNamed(std::string_view word) { return number<uint16_t>(word, 1, 65535, "The ship"); }

std::string islandAt(const GameServer& server, int x, int z) {
    const auto world = server.world();
    const auto island = world->islandInCell(x, z);
    return island ? ocean::islandName(*world, *island) : "the island";
}

std::string teleport(GameServer& server, const Words& w) {
    const GameServer::Crewmate who = mate(server, w[1]);
    GameServer::Moved moved = GameServer::Moved::Nobody;
    std::string where;
    if (w[2] == "ship" && w.size() <= 4) {
        moved = server.board(who.id, w.size() == 4 ? shipNamed(w[3]) : uint16_t{0});
        where = w.size() == 4 ? "aboard that ship" : "aboard their ship";
        for (const ocean::BoatState& b : server.boatsAt(server.time()))
            if (w.size() == 4 && b.id == shipNamed(w[3])) where = "aboard the " + b.spec().name;
    } else if (w[2] == "player" && w.size() == 4) {
        const GameServer::Crewmate to = mate(server, w[3]);
        if (to.id == who.id) throw Refused{"They are there already"};
        moved = server.join(who.id, to.id);
        where = "with " + to.name;
    } else if (w[2] == "island" && w.size() == 5) {
        const int x = number<int>(w[3], -30000, 30000, "The island"), z = number<int>(w[4], -30000, 30000, "The island");
        where = "that island";
        for (int i = 0; i < 200; ++i) { // the ground is made in the background; the others play on
            moved = server.land(who.id, x, z);
            if (moved != GameServer::Moved::Loading) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    } else throw Refused{"Teleport them where?"};
    switch (moved) {
    case GameServer::Moved::Yes:
        if (w[2] == "island") where = "on " + islandAt(server, number<int>(w[3], -30000, 30000, "The island"), number<int>(w[4], -30000, 30000, "The island"));
        return std::format("{} is now {}", who.name, where);
    case GameServer::Moved::Loading: throw Refused{"That island takes too long to load. Try again"};
    case GameServer::Moved::Nobody: throw Refused{"That player has left"};
    case GameServer::Moved::Nowhere: break;
    }
    throw Refused{"There is nowhere to stand"};
}

std::string stock(GameServer& server, const Words& w) {
    const bool all = w[1] == "all";
    if (w.size() != (all ? 4u : 5u)) throw Refused{"Stock what, and where?"};
    const std::string_view what = w[w.size() - 2];
    const int count = number<int>(w.back(), 1, ocean::kMostInYard, "How many");
    std::vector<std::string> items;
    if (what == "raw") items.assign(kRaw.begin(), kRaw.end());
    else if (what == "goods") {
        for (const ocean::ItemType& type : ocean::itemTypes())
            if (type.goods()) items.push_back(type.id);
    } else if (const ocean::ItemType* type = itemNamed(what); type && type->goods()) items.push_back(type->id);
    else throw Refused{"There are no such goods"};
    const int x = all ? 0 : number<int>(w[1], -30000, 30000, "The island"), z = all ? 0 : number<int>(w[2], -30000, 30000, "The island");
    size_t filled = 0;
    const auto lands = server.homesteads();
    server.modifyLand([&](ocean::Homesteads& own, ocean::SimulationWorld&) {
        for (const ocean::Homestead& land : lands) {
            if (!all && (land.cellX != x || land.cellZ != z)) continue;
            for (const std::string& item : items) own.stock(land.cellX, land.cellZ, item, count);
            ++filled;
        }
    });
    if (!filled) throw Refused{"The crew has no island of its own there: only those have a yard"};
    return std::format("{} {} added {}", count, items.size() > 1 ? "of each" : bareName(*itemNamed(items.front())),
                       all ? std::format("to {} island{}", filled, filled == 1 ? "" : "s") : "to " + islandAt(server, x, z)) + std::format(" (a yard holds {} of a kind)", ocean::kMostInYard);
}

std::string obey(GameServer& server, const Words& w) {
    const std::string_view what = w.empty() ? std::string_view{} : w[0];
    const auto words = [&](size_t n) {
        if (w.size() != n) throw Refused{"That command is not complete"};
    };
    if (what == "teleport") {
        if (w.size() < 3) words(3);
        return teleport(server, w);
    }
    if (what == "stock") {
        if (w.size() < 4) words(4);
        return stock(server, w);
    }
    if (what == "gold") {
        words(2);
        const auto gold = number<uint32_t>(w[1], 1, 100'000, "Gold");
        uint32_t now = 0;
        server.modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            if (a.state().gold <= 1'000'000'000) a.earn(gold);
            now = a.state().gold;
        });
        return std::format("{} gold added: the crew has {}", gold, now);
    }
    if (what == "furniture") {
        words(1);
        server.modifyAdventure([](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            for (size_t t = 0; t < ocean::itemTypes().size(); ++t)
                if (ocean::furniturePrice(static_cast<uint8_t>(t)) > 0) a.stow(static_cast<uint8_t>(t));
        });
        return "One of all furniture is in the store";
    }
    if (what == "hire") {
        words(1);
        std::string name;
        server.modifyCrew([&](ocean::CrewMind& crew, double time) {
            if (crew.book().hands.size() >= ocean::kMostHands) return;
            const ocean::Applicant who = ocean::anybody(crew.book(), std::random_device{}());
            crew.hire(who, time);
            name = crew.book().hands.back().name;
        });
        if (name.empty()) throw Refused{"The crew is full"};
        return name + " has signed on";
    }
    if (what == "map") {
        words(2);
        const GameServer::Crewmate who = mate(server, w[1]);
        bool given = false;
        server.modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>& boats, ocean::SimulationWorld& sim) {
            const glm::vec3 p = ocean::worldPose(who.state, boats).position;
            given = a.giveMap(1, who.id, {p.x, p.z}, sim);
        });
        if (!given) throw Refused{"No treasure map: the crew has too many, or there is no island for it"};
        return who.name + " has a treasure map";
    }
    if (what == "chest") {
        words(3);
        const GameServer::Crewmate who = mate(server, w[1]);
        const ocean::ItemType* type = itemNamed(w[2]);
        if (!type || !type->treasure) throw Refused{"There is no such chest"};
        const auto index = static_cast<uint8_t>(type - ocean::itemTypes().data());
        bool there = false;
        server.modifyAdventure([&](ocean::Adventure& a, const std::vector<ocean::BoatState>&, ocean::SimulationWorld&) {
            const glm::vec3 ahead{1.3f * std::sin(who.state.yaw), 0.6f, 1.3f * std::cos(who.state.yaw)};
            there = a.spawn(index, who.state.position + ahead, who.state.boat, static_cast<uint16_t>(60 + 120 * index)) != nullptr;
        });
        if (!there) throw Refused{"Too many things are lying about already"};
        return std::format("{} is at the feet of {}", bareName(*type), who.name);
    }
    if (what == "hole") {
        words(3);
        const uint16_t id = shipNamed(w[1]);
        const int size = number<int>(w[2], 1, 3, "The size");
        if (!server.config().damage) throw Refused{"Ships cannot be damaged at the moment"};
        std::string name;
        server.modifyBoats([&](std::vector<ocean::BoatState>& boats) {
            const auto boat = std::ranges::find(boats, id, &ocean::BoatState::id);
            if (boat == boats.end() || boat->spec().leakSites.empty()) return;
            const auto& sites = boat->spec().leakSites;
            ocean::springLeak(*boat, sites[std::random_device{}() % sites.size()].position, size);
            name = boat->spec().name;
        });
        if (name.empty()) throw Refused{"There is no such ship"};
        return "There is a hole in the " + name;
    }
    if (what == "refloat") {
        words(2);
        if (!server.refloatShip(shipNamed(w[1]))) throw Refused{"There is no such ship"};
        return "The ship is back at her berth, as good as new";
    }

    // The rest is in the configuration: for everybody at the next step
    using Change = std::function<void(ocean::SessionConfig&, double)>;
    const auto set = [&](std::string said, const Change& change) {
        server.modifyConfig(change);
        return said;
    };
    if (what == "time") {
        words(2);
        const auto hours = static_cast<double>(number<float>(w[1], 0.0f, 24.0f, "The hour"));
        const int minutes = static_cast<int>(std::lround(hours * 60.0)) % 1440;
        return set(std::format("It is {:02}:{:02}", minutes / 60, minutes % 60), [&](ocean::SessionConfig& c, double now) { c.setHours(now, std::floor(c.hoursAt(now) / 24.0) * 24.0 + hours); });
    }
    if (what == "clock") {
        words(2);
        if (w[1] != "run" && w[1] != "stop") throw Refused{"The clock can run or stop"};
        const bool stop = w[1] == "stop";
        return set(stop ? "The time of day stands still" : "The time of day passes", [&](ocean::SessionConfig& c, double now) { c.setHours(now, c.hoursAt(now)), c.clockPaused = stop; });
    }
    if (what == "day") {
        words(2);
        const auto minutes = number<float>(w[1], 1.0f, 60.0f, "The length of a day in minutes");
        return set(std::format("A day takes {} minutes", minutes), [&](ocean::SessionConfig& c, double now) { c.setHours(now, c.hoursAt(now)), c.dayLengthMinutes = minutes; });
    }
    if (what == "weather") {
        words(2);
        for (size_t m = 0; m < static_cast<size_t>(ocean::WeatherMode::Count); ++m)
            if (const auto mode = static_cast<ocean::WeatherMode>(m); w[1] == ocean::weatherModeName(mode))
                return set("The weather is changing", [&](ocean::SessionConfig& c, double now) {
                    if (c.sea.weather.mode != mode) c.sea.weather.change(mode, now);
                });
        throw Refused{"There is no such weather"};
    }
    if (what == "sea") {
        if (w.size() < 2) words(2);
        std::vector<std::pair<const Slider*, float>> values;
        for (const std::string_view word : std::span(w).subspan(1)) {
            const size_t eq = word.find('=');
            const auto slider = std::ranges::find_if(kSliders, [&](const Slider& s) { return word.substr(0, eq) == s.name; });
            if (eq == std::string_view::npos || slider == kSliders.end()) throw Refused{"There is no such setting of the sea"};
            values.emplace_back(&*slider, number<float>(word.substr(eq + 1), slider->low, slider->high, slider->label));
        }
        return set("The sea has changed", [&](ocean::SessionConfig& c, double) { for (const auto& [slider, value] : values) slider->of(c.sea) = value; });
    }
    if (what == "damage") {
        words(2);
        const bool on = onOff(w[1]);
        return set(on ? "Ships can be damaged and sink" : "Ships cannot be damaged", [&](ocean::SessionConfig& c, double) { c.damage = on; });
    }
    if (what == "fleet") {
        words(2);
        const bool on = onOff(w[1]);
        return set(on ? "The other ships lie at anchor nearby" : "The other ships are gone", [&](ocean::SessionConfig& c, double) { c.fleet = on; });
    }
    if (what == "traders") {
        words(2);
        const int count = number<int>(w[1], 0, static_cast<int>(ocean::kMaxTraders), "Trading ships");
        return set(std::format("Up to {} trading ships sail nearby", count), [&](ocean::SessionConfig& c, double) { c.traders = count; });
    }
    if (what == "ship") {
        words(2);
        const auto ships = ocean::shipTypes();
        const auto type = std::ranges::find(ships, w[1], &ocean::BoatType::id);
        if (type == ships.end()) throw Refused{"There is no such ship"};
        return set("The crew now sails the " + type->name, [&](ocean::SessionConfig& c, double) { c.ship = static_cast<uint16_t>(type - ships.begin()); });
    }
    throw Refused{"There is no such command"};
}

std::string list(const std::vector<std::string>& parts) {
    std::string out = "[";
    for (const std::string& part : parts) out += (out.size() > 1 ? "," : "") + part;
    return out + "]";
}
} // namespace

std::string jsonText(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 32) {
            out += std::format("\\u{:04x}", static_cast<unsigned>(static_cast<unsigned char>(c)));
            continue;
        }
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + '"';
}

HostAnswer carryOut(GameServer& server, std::string_view command) {
    Words words;
    for (size_t at = 0; at < command.size();) {
        const size_t begin = command.find_first_not_of(" \t\r\n", at);
        if (begin == std::string_view::npos) break;
        at = std::min(command.find_first_of(" \t\r\n", begin), command.size());
        words.push_back(command.substr(begin, at - begin));
    }
    try {
        return {true, obey(server, words)};
    } catch (const Refused& refused) {
        return {false, refused.why};
    }
}

std::string hostJson(const GameServer& server) {
    const auto world = server.world();
    const double now = server.time();
    const ocean::SessionConfig config = server.config();
    const std::vector<ocean::BoatState> boats = server.boatsAt(now);
    const std::vector<GameServer::Crewmate> mates = server.crewmates();
    const std::vector<ocean::Homestead> lands = server.homesteads();

    std::vector<glm::vec2> places{glm::vec2(0.0f)};
    if (!boats.empty()) places.emplace_back(boats.front().position.x, boats.front().position.z);
    std::vector<std::string> people, ships, yards, islands, sliders, goods, chests;
    for (const GameServer::Crewmate& m : mates) {
        const glm::vec3 p = ocean::worldPose(m.state, boats).position;
        const glm::vec2 at{p.x, p.z};
        places.push_back(at);
        const ocean::BoatState* ship = m.state.boat ? ocean::findBoat(boats, m.state.boat) : nullptr;
        const auto near = ship ? std::nullopt : world->nearestIsland(at, 1000.0f);
        people.push_back(std::format("{{\"id\":{},\"name\":{},\"where\":{}}}", m.id, jsonText(m.name),
                                     jsonText(ship ? "aboard the " + ship->spec().name : near ? (world->height(at) > 0.0f ? "on " : "near ") + ocean::islandName(*world, *near) : "at sea")));
    }
    for (const ocean::BoatState& b : boats)
        if (!b.spec().tender && !ocean::isTrader(b.id)) ships.push_back(std::format("{{\"id\":{},\"name\":{},\"leaks\":{}}}", b.id, jsonText(b.spec().name), ocean::openLeaks(b)));

    std::map<std::pair<int, int>, ocean::Island> offered;
    std::vector<ocean::Island> found;
    for (const ocean::Homestead& land : lands)
        if (const auto island = world->islandInCell(land.cellX, land.cellZ)) offered.emplace(std::pair(island->cellX, island->cellZ), *island);
    for (const glm::vec2 place : places) {
        found.clear();
        world->islandsInBox(place - kAround, place + kAround, found);
        for (const ocean::Island& island : found)
            if (offered.size() < kMostIslands) offered.emplace(std::pair(island.cellX, island.cellZ), island);
    }
    for (const auto& [cell, island] : offered) {
        const bool own = ocean::homesteadAt(lands, cell.first, cell.second) != nullptr;
        islands.push_back(std::format("{{\"x\":{},\"z\":{},\"name\":{},\"kind\":{},\"own\":{},\"away\":{:.0f}}}", cell.first, cell.second, jsonText(ocean::islandName(*world, island)),
                                      jsonText(world->type(island).name + (island.village ? std::string(", ") + island.town().name : "")), own, glm::length(island.center - places[std::min<size_t>(1, places.size() - 1)])));
    }
    ocean::SeaSettings sea = config.sea;
    for (const Slider& s : kSliders) sliders.push_back(std::format("{{\"name\":{},\"label\":{},\"low\":{},\"high\":{},\"value\":{}}}", jsonText(s.name), jsonText(s.label), s.low, s.high, s.of(sea)));
    for (const ocean::ItemType& type : ocean::itemTypes()) {
        const std::string entry = type.goods() || type.treasure ? std::format("{{\"id\":{},\"name\":{}}}", jsonText(type.id), jsonText(bareName(type))) : std::string{};
        if (type.goods()) goods.push_back(entry);
        if (type.treasure) chests.push_back(entry);
    }
    return std::format("{{\"gold\":{},\"crew\":{},\"most_crew\":{},\"hours\":{:.2f},\"clock\":{},\"day\":{},\"weather\":{},\"damage\":{},\"fleet\":{},\"traders\":{},\"ship\":{},"
                       "\"players\":{},\"ships\":{},\"islands\":{},\"sea\":{},\"goods\":{},\"chests\":{}}}",
                       server.adventure().gold, server.crew().hands.size(), ocean::kMostHands, std::fmod(config.hoursAt(now), 24.0), !config.clockPaused, config.dayLengthMinutes,
                       jsonText(ocean::weatherModeName(config.sea.weather.mode)), config.damage, config.fleet, config.traders, jsonText(ocean::boatTypes()[config.ship].id),
                       list(people), list(ships), list(islands), list(sliders), list(goods), list(chests));
}

HostCommands::HostCommands(std::string path) : m_path(std::move(path)), m_last(read()) {}

std::string HostCommands::read() const {
    std::string text;
    if (m_path.empty()) return text;
    if (std::ifstream file(m_path); file) {
        text.resize(1000);
        file.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<size_t>(file.gcount()));
    }
    return text;
}

bool HostCommands::look(GameServer& server) {
    const std::string text = read();
    if (text.empty() || text == m_last) return false;
    m_last = text;
    const size_t space = text.find(' ');
    if (space == std::string::npos || !parseNumber(std::string_view(text).substr(0, space), m_number)) return false;
    m_answer = carryOut(server, std::string_view(text).substr(space + 1));
    ocean::log::info("Server: told to '{}': {}", text.substr(space + 1, text.find_last_not_of(" \r\n") - space), m_answer.message);
    return true;
}

std::string HostCommands::answerJson() const {
    return std::format("{{\"id\":{},\"ok\":{},\"message\":{}}}", m_number, m_answer.ok, jsonText(m_answer.message));
}

} // namespace game
