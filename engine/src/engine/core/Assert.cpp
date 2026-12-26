#include "engine/core/Assert.hpp"

#include "engine/core/Log.hpp"

namespace ocean {

void assertFailed(const char* expression, const std::string& message, std::source_location where) {
    log::error("Assertion failed: {} ({}) at {}:{}", expression, message, where.file_name(), where.line());
    throw FatalError(std::format("Assertion failed: {} ({})", expression, message));
}

} // namespace ocean
