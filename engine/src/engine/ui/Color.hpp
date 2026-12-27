#pragma once

#include <algorithm>
#include <cstdint>

namespace ocean::ui {

// As seen on the screen (sRGB); the shader turns it into light.
struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
    constexpr Color() = default;
    constexpr Color(int red, int green, int blue, int alpha = 255)
        : r(static_cast<uint8_t>(red)), g(static_cast<uint8_t>(green)), b(static_cast<uint8_t>(blue)), a(static_cast<uint8_t>(alpha)) {}
    constexpr uint32_t packed() const { return uint32_t{r} | uint32_t{g} << 8 | uint32_t{b} << 16 | uint32_t{a} << 24; }
    constexpr bool operator==(const Color&) const = default;
};

constexpr Color fade(Color c, float alpha) {
    c.a = static_cast<uint8_t>(static_cast<float>(c.a) * std::clamp(alpha, 0.0f, 1.0f));
    return c;
}
constexpr Color mix(Color a, Color b, float t) {
    const auto m = [t](uint8_t x, uint8_t y) { return static_cast<int>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

} // namespace ocean::ui
