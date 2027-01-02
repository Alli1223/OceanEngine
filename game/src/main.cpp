#include "DedicatedServer.hpp"
#include "OceanGame.hpp"

#include <engine/core/Assert.hpp>
#include <engine/core/Log.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>

namespace {

void printUsage() {
    ocean::log::info("usage: fairwinds [--validation] [--seed N] [--spacing METRES] [--camera 0-9] [--watch SPECIES|trader|trader-at-pier|trader-at-sea|trader-waiting|whales|orcas|pod] [--view 0-4]\n"
                     "             [--time HOURS] [--freeze-time] [--fly M/S] [--probe] [--sim name=value] [--world name=value]\n"
                     "             [--quality low|medium|high] [--render-scale 0.25-1] [--no-vsync]\n"
                     "             [--join HOST[:PORT] | --host | --saved WORLD | --server (or --headless)] [--port N] [--name NAME] [--third-person] [--noclip] [--tool 0-13] [--gold N] [--standing N] [--full-store] [--holes N] [--flood 0-1] [--give ITEM] [--treasure-map] [--dive wreck|cave[:helmet]] [--weapon NAME[:aim|fire|load]] [--muster rest|aim|fire|load[:SHARE[:DEGREES]]] [--show PAGE] [--stage WHAT[:DEGREES[:FIRST[:SECONDS]]][:live]] [--mute] [--record-audio FILE.wav] [--autosail] [--at-anchor] [--salvo SECONDS] [--crew N] [--lag MS] [--loss PERCENT]\n"
                     "             [--save-file PATH] [--save-interval SECONDS]   (with --server or --host)\n"
                     "             [--clock SECONDS] [--traders N] [--ship galleon|galleon-80s|sloop|barge|junk|war-galleon|great-britain|royal-clipper|royal-clipper-bare] [--ship-angle DEGREES] [--aboard X Y Z DEGREES] [--house NAME X Y Z DEGREES TILT] [--ship-at X Z] [--weather dynamic|clear|rain|gale|storm|fog]\n"
                     "             [--screenshot FILE.png [--frames N] [--shots N] [--shot-interval FRAMES] [--hide-ui]]");
}

bool parseArgs(int argc, char** argv, game::LaunchOptions& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        auto next = [&]() -> std::string_view { return i + 1 < argc ? std::string_view(argv[++i]) : std::string_view{}; };
        const game::ArgResult session = game::parseSessionArg(arg, next, options);
        if (session == game::ArgResult::Bad) return false;
        if (session == game::ArgResult::Ok) continue;
        if (arg == "--validation") {
            options.validation = true;
        } else if (arg == "--spacing") {
            float spacing = 0.0f;
            if (!game::parseNumber(next(), spacing)) return false;
            options.particleSpacing = spacing;
        } else if (arg == "--fly") {
            if (!game::parseNumber(next(), options.flySpeed)) return false;
        } else if (arg == "--camera") {
            int preset = 0;
            if (!game::parseNumber(next(), preset)) return false;
            options.cameraPreset = preset;
        } else if (arg == "--watch") {
            options.watch = std::string(next());
        } else if (arg == "--view") {
            if (!game::parseNumber(next(), options.debugView)) return false;
        } else if (arg == "--screenshot") {
            const std::string_view path = next();
            if (path.empty()) return false;
            options.screenshotPath = std::filesystem::path(path);
        } else if (arg == "--frames") {
            if (!game::parseNumber(next(), options.screenshotFrame)) return false;
        } else if (arg == "--shots") {
            if (!game::parseNumber(next(), options.screenshotCount) || options.screenshotCount < 1) return false;
        } else if (arg == "--shot-interval") {
            if (!game::parseNumber(next(), options.screenshotInterval) || options.screenshotInterval < 1) return false;
        } else if (arg == "--server" || arg == "--headless") {
            options.dedicated = true;
        } else if (arg == "--host") {
            options.host = true;
        } else if (arg == "--saved") {
            options.saved = std::string(next());
            if (options.saved.empty()) return false;
        } else if (arg == "--join") {
            options.join = std::string(next());
            if (options.join.empty()) return false;
        } else if (arg == "--name") {
            options.name = std::string(next());
        } else if (arg == "--third-person") {
            options.thirdPerson = true;
        } else if (arg == "--noclip") {
            options.noClip = true;
        } else if (arg == "--tool") {
            if (!game::parseNumber(next(), options.tool)) return false;
        } else if (arg == "--gold") {
            if (!game::parseNumber(next(), options.gold)) return false;
        } else if (arg == "--standing") {
            if (!game::parseNumber(next(), options.standing)) return false;
        } else if (arg == "--holes") {
            if (!game::parseNumber(next(), options.holes)) return false;
        } else if (arg == "--flood") {
            if (!game::parseNumber(next(), options.flood)) return false;
        } else if (arg == "--full-store") {
            options.fullStore = true;
        } else if (arg == "--give") {
            options.give = std::string(next());
            if (std::ranges::find(ocean::itemTypes(), options.give, &ocean::ItemType::id) == ocean::itemTypes().end()) return false;
        } else if (arg == "--rod") {
            options.rod = std::string(next());
        } else if (arg == "--weapon") {
            options.weapon = std::string(next());
            if (std::ranges::find(ocean::weapons(), options.weapon.substr(0, options.weapon.find(':')), &ocean::WeaponType::id) == ocean::weapons().end()) return false;
        } else if (arg == "--muster") {
            options.muster = std::string(next());
            if (options.muster.empty()) return false;
            if (!options.cameraPreset) options.cameraPreset = 0; // against the sky
        } else if (arg == "--finds") {
            options.finds = true;
        } else if (arg == "--dive") {
            options.dive = std::string(next());
            if (options.dive.ends_with(":helmet")) options.helmets = true, options.dive.resize(options.dive.size() - 7);
            if (options.dive != "wreck" && options.dive != "cave") return false;
        } else if (arg == "--gather") {
            options.gather = std::string(next());
            bool known = false;
            for (size_t k = 0; k < ocean::kFindKindCount; ++k) known |= ocean::findType(static_cast<ocean::FindKind>(k)).id == options.gather;
            if (!known) return false;
        } else if (arg == "--fish") {
            options.fish = std::string(next());
        } else if (arg == "--show") {
            constexpr std::array kPages{"crews", "tags", "land-residents", "bag", "belt", "harbour-tools", "trade-tools", "land-tools", "ships", "shipyard", "shipyard-store", "gestures", "tunes", "busking", "land-dance", "land", "land-plans", "land-place", "land-brush", "land-stock", "land-rules", "land-island", "land-board", "land-paths", "land-quay", "land-quay-side", "land-town", "land-claim", "land-chop", "land-farm", "land-hens", "land-paddock", "land-animals", "land-herder", "land-food", "land-arms", "land-pets", "land-pet", "land-dogs", "land-sow", "land-water", "land-wagon", "land-wagons", "land-building", "land-harbour", "land-grand", "land-park", "land-push", "land-village", "land-villagers", "land-villager", "land-craft", "land-workshops", "land-baker", "land-sawing", "land-mine", "land-yard", "land-pier", "land-office", "land-walk", "bunk", "castaway", "castaway-talk", "crew", "crew-board", "crew-talk", "jobs", "jobs-crew", "job-board", "title", "worlds", "join", "connecting", "pause", "settings", "trade", "deliveries", "shop", "store", "chart", "chart-port", "manifest", "manifest-board", "stores", "creator", "barber", "tackle", "bobbers", "book", "basket", "book-temperate", "book-tropical", "book-volcanic", "book-snowy", "book-cherry", "book-bugs", "book-pools", "finds", "tackle-shop", "weapons", "weapon-upgrades", "weapon-ammunition", "range", "ship", "harbour", "harbour-sails", "harbour-ship", "options"};
            options.show = std::string(next());
            if (std::ranges::find(kPages, options.show) == kPages.end() && !options.show.starts_with("land-hall") && !options.show.starts_with("land-built-") && !options.show.starts_with("land-house") && !options.show.starts_with("emote")) return false; // "land-hall7": that one of offices()
        } else if (arg == "--hire") { // tasks, with commas between them
            std::string all(next());
            while (!all.empty()) {
                const size_t comma = all.find(',');
                const std::string one = all.substr(0, comma);
                bool known = one == "anybody" || one == "plank" || one == "trouble" || one == "mutiny" || one == "uniform" || one == "wish";
                for (size_t t = 0; t < ocean::kCrewTasks; ++t) known |= one == ocean::crewTask(static_cast<ocean::CrewTask>(t)).id;
                if (!known) return false;
                options.hire.push_back(one);
                all = comma == std::string::npos ? std::string{} : all.substr(comma + 1);
            }
        } else if (arg == "--salvo") {
            float seconds = 0.0f;
            if (!game::parseNumber(next(), seconds)) return false;
            options.salvo = seconds;
        } else if (arg == "--post") {
            float n = 0.0f;
            if (!game::parseNumber(next(), n) || n < 0.0f) return false;
            options.post = static_cast<int>(n);
        } else if (arg == "--use" || arg == "--use-ashore") {
            options.useAshore = arg == "--use-ashore";
            options.use = std::string(next());
            const auto piece = std::ranges::find(ocean::itemTypes(), options.use.substr(0, options.use.find_first_of(":@")), &ocean::ItemType::id);
            if (!(options.useAshore && options.use.starts_with("hot-spring")) && (piece == ocean::itemTypes().end() || !piece->furniture())) return false;
        } else if (arg == "--meet") {
            options.meet = std::string(next());
            if (!options.cameraPreset) options.cameraPreset = 8;
        } else if (arg == "--stage") {
            options.stage.emplace_back(next());
            if (!game::CharacterStage::valid(options.stage.back())) return false;
            if (!options.cameraPreset) options.cameraPreset = 8;
        } else if (arg == "--treasure-map") {
            options.treasureMap = true;
        } else if (arg == "--mute") {
            options.mute = true;
        } else if (arg == "--record-audio") {
            options.recordAudio = std::filesystem::path(next());
        } else if (arg == "--autosail") {
            options.autosail = true;
        } else if (arg == "--at-anchor") {
            options.atAnchor = true;
        } else if (arg == "--ship-angle") {
            if (!game::parseNumber(next(), options.shipAngle)) return false;
        } else if (arg == "--aboard") {
            glm::vec4 at{0.0f};
            for (int k = 0; k < 4; ++k)
                if (!game::parseNumber(next(), at[k])) return false;
            options.aboard = at;
            options.cameraPreset = 9;
        } else if (arg == "--house") {
            options.house = next();
            std::ranges::replace(options.house, '_', ' ');
            if (std::ranges::find(ocean::houseTypes(), options.house, &ocean::HouseType::id) == ocean::houseTypes().end()) return false;
            for (float& value : options.houseEye)
                if (!game::parseNumber(next(), value)) return false;
            options.cameraPreset = 10;
        } else if (arg == "--ship-at") {
            glm::vec2 at{0.0f};
            if (!game::parseNumber(next(), at.x) || !game::parseNumber(next(), at.y)) return false;
            options.shipAt = at;
        } else if (arg == "--crew") {
            if (!game::parseNumber(next(), options.crew)) return false;
        } else if (arg == "--lag") {
            float ms = 0.0f;
            if (!game::parseNumber(next(), ms)) return false;
            options.net.latency = ms * 0.0005f; // there and back
            options.net.jitter = ms * 0.0002f;
        } else if (arg == "--loss") {
            float percent = 0.0f;
            if (!game::parseNumber(next(), percent)) return false;
            options.net.loss = percent * 0.01f;
        } else if (arg == "--probe") {
            options.probe = true;
        } else if (arg == "--quality") {
            const std::string_view q = next();
            if (q == "low") options.quality = 0;
            else if (q == "medium") options.quality = 1;
            else if (q == "high") options.quality = 2;
            else return false;
        } else if (arg == "--no-vsync") {
            options.noVsync = true;
        } else if (arg == "--render-scale") {
            float scale = 1.0f;
            if (!game::parseNumber(next(), scale) || scale < 0.25f || scale > 1.0f) return false;
            options.renderScale = scale;
        } else if (arg == "--hide-ui") {
            options.hideUI = true;
        } else {
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    game::LaunchOptions options;
    if (!parseArgs(argc, argv, options)) {
        printUsage();
        return EXIT_FAILURE;
    }
    try {
        if (options.dedicated) return game::runDedicatedServer(options, options.net);
        game::OceanGame game(options);
        game.run();
    } catch (const std::exception& e) {
        ocean::log::error("Fatal: {}", e.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
