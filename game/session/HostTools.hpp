#pragma once

#include <engine/multiplayer/GameServer.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace game {

// What the host of a game has in the debugging window, for a server without one: see kHostHelp.
struct HostAnswer {
    bool ok = false;
    std::string message;
};
// One command, as words with spaces between them. May take a few seconds when something has to be loaded.
HostAnswer carryOut(ocean::GameServer& server, std::string_view command);
extern const char* const kHostHelp;

// What there is to choose from, and how things are set: a JSON object.
std::string hostJson(const ocean::GameServer& server);

std::string jsonText(std::string_view text); // quoted

// Commands that somebody leaves in a file: "<number> <command>". What is there at the start has been done.
class HostCommands {
public:
    explicit HostCommands(std::string path);
    bool look(ocean::GameServer& server); // whether there was a new one
    std::string answerJson() const;       // to the last one
private:
    std::string read() const;
    std::string m_path, m_last;
    uint64_t m_number = 0;
    HostAnswer m_answer;
};

} // namespace game
