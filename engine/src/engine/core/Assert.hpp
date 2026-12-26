#pragma once

#include <format>
#include <source_location>
#include <stdexcept>
#include <string>

namespace ocean {

// Unrecoverable engine error. Thrown during initialisation (missing GPU features,
// missing files, ...) and caught at the top of main() so the user gets a message.
class FatalError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

template <typename... Args> [[noreturn]] void fatal(std::format_string<Args...> fmt, Args&&... args) {
    throw FatalError(std::format(fmt, std::forward<Args>(args)...));
}

[[noreturn]] void assertFailed(const char* expression, const std::string& message,
                               std::source_location where = std::source_location::current());

} // namespace ocean

// Always-on assertion for invariants that would otherwise corrupt GPU state.
#define OCEAN_ASSERT(cond, msg)                                                                         \
    do {                                                                                               \
        if (!(cond)) ::ocean::assertFailed(#cond, (msg));                                              \
    } while (false)
