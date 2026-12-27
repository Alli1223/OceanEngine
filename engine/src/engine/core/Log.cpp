#include "engine/core/Log.hpp"

#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace ocean::log {

namespace {
std::mutex g_mutex;
const auto g_start = std::chrono::steady_clock::now();

struct LevelStyle {
    const char* tag;
    const char* color;
};

LevelStyle styleFor(Level level) {
    switch (level) {
    case Level::Debug: return {"debug", "\x1b[90m"};
    case Level::Info: return {"info ", "\x1b[36m"};
    case Level::Warn: return {"warn ", "\x1b[33m"};
    case Level::Error: return {"error", "\x1b[31m"};
    }
    return {"?", ""};
}

// Whether colours are seen as such: not in log files.
bool isTerminal() {
#if defined(_WIN32)
    const HANDLE console = GetStdHandle(STD_ERROR_HANDLE);
    DWORD mode = 0;
    return GetConsoleMode(console, &mode) && SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
    return isatty(STDERR_FILENO) != 0;
#endif
}
} // namespace

void write(Level level, std::string_view message) {
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    const LevelStyle style = styleFor(level);
    std::scoped_lock lock(g_mutex);
    static const bool colored = isTerminal();
    const std::string line = std::format("{}[{:8.3f}] {}{} {}\n", colored ? style.color : "", seconds, style.tag, colored ? "\x1b[0m" : "", message);
    std::fputs(line.c_str(), stderr);
}

} // namespace ocean::log
