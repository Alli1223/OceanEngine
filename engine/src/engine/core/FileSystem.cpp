#include "engine/core/FileSystem.hpp"

#include "engine/core/Assert.hpp"

#include <fstream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ocean::fs {

std::filesystem::path executableDir() {
#if defined(_WIN32)
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
#else
    std::error_code ec;
    auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? std::filesystem::current_path() : exe.parent_path();
#endif
}

std::filesystem::path shaderPath(const std::string& name) {
    return executableDir() / "shaders" / (name + ".spv");
}

std::filesystem::path assetPath(const std::string& name) { return executableDir() / "assets" / name; }

std::vector<std::uint32_t> readSpirv(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) fatal("Could not open shader '{}'. Was the ocean_shaders target built?", path.string());
    const auto size = static_cast<std::size_t>(file.tellg());
    if (size == 0 || size % 4 != 0) fatal("Shader '{}' is not valid SPIR-V", path.string());
    std::vector<std::uint32_t> words(size / 4);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(size));
    return words;
}

} // namespace ocean::fs
