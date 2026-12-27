#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace ocean::fs {

// Directory containing the running executable. Runtime assets (compiled shaders, fonts)
// are located relative to it so the program works from any working directory.
std::filesystem::path executableDir();

// Path of a compiled shader, e.g. shaderPath("terrain.vert") -> <exe>/shaders/terrain.vert.spv
std::filesystem::path shaderPath(const std::string& name);

// Path of a file from assets/, e.g. assetPath("fonts/Overlock-Black.ttf") -> <exe>/assets/fonts/...
std::filesystem::path assetPath(const std::string& name);

std::vector<std::uint32_t> readSpirv(const std::filesystem::path& path);

} // namespace ocean::fs
