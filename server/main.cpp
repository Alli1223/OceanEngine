#include <DedicatedServer.hpp>
#include <HostTools.hpp>

#include <engine/core/Log.hpp>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string_view>

// The dedicated server: the same simulation the game hosts, without a window or a GPU.
int main(int argc, char** argv) {
    game::SessionOptions options;
    if (const char* file = std::getenv("OCEAN_COMMAND_FILE")) options.commandFile = file; // from the service: older versions take no notice
    for (int i = 1; i < argc; ++i) {
        const auto next = [&]() -> std::string_view { return i + 1 < argc ? std::string_view(argv[++i]) : std::string_view{}; };
        const std::string_view arg = argv[i];
        if (game::parseSessionArg(arg, next, options) == game::ArgResult::Ok) continue;
        const bool help = arg == "--help" || arg == "-h";
        if (!help) std::fprintf(stderr, "fairwinds_server: cannot use '%s'\n", argv[i]);
        std::fprintf(help ? stdout : stderr,
                     "usage: fairwinds_server [--port N] [--seed N] [--ship galleon|galleon-80s|sloop|barge|junk|war-galleon|great-britain|royal-clipper|royal-clipper-bare]\n"
                     "                    [--weather dynamic|clear|rain|gale|storm|fog] [--time HOURS] [--freeze-time]\n"
                     "                    [--world name=value]... [--sim name=value]...\n"
                     "                    [--traders N]          (ships of the islanders, 0 to 12; 6 unless told otherwise)\n"
                     "                    [--status-file PATH]   (state as JSON, every second)\n"
                     "                    [--command-file PATH]  (does what somebody writes there: a new number and one of the commands below)\n"
                     "                    [--save-file PATH]     (the world is kept there, and goes on from there)\n"
                     "                    [--save-interval SECONDS]   (30 unless told otherwise)\n"
                     "Listens on UDP port %u unless told otherwise.\n"
                     "Commands:\n%s",
                     static_cast<unsigned>(ocean::kDefaultPort), game::kHostHelp);
        return help ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    try {
        return game::runDedicatedServer(options);
    } catch (const std::exception& e) {
        ocean::log::error("Fatal: {}", e.what());
        return EXIT_FAILURE;
    }
}
