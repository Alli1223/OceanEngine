#include "engine/core/Log.hpp"

#include <chrono>
#include <cstdio>
#include <mutex>
#include <print>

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
} // namespace

void write(Level level, std::string_view message) {
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    const LevelStyle style = styleFor(level);
    std::scoped_lock lock(g_mutex);
    std::println(stderr, "{}[{:8.3f}] {}\x1b[0m {}", style.color, seconds, style.tag, message);
}

} // namespace ocean::log
