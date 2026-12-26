#pragma once

#include <cstdint>
#include <filesystem>
#include <span>

namespace ocean {

// Writes 8-bit RGBA pixels (row-major, top row first) as an uncompressed PNG.
bool writePng(const std::filesystem::path& path, uint32_t width, uint32_t height, std::span<const uint8_t> rgba);

} // namespace ocean
