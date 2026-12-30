#include "UserFolder.hpp"

#include <system_error>

namespace game {

std::filesystem::path userFolder(const std::filesystem::path& parent, std::string_view inIt) {
#if defined(_WIN32)
    const std::filesystem::path now = parent / "Fairwinds", before = parent / "Ocean";
#else
    const std::filesystem::path now = parent / "fairwinds", before = parent / "ocean";
#endif
    std::error_code error;
    return !std::filesystem::exists(now / inIt, error) && std::filesystem::exists(before / inIt, error) ? before : now;
}

} // namespace game
