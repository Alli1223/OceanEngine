#pragma once

#include "Widgets.hpp"

#include <string_view>

namespace game {

inline constexpr float kTextSize = 20.0f;

// align: 0 = to the right of `at`, 0.5 = centred on it, 1 = to the left
inline void hudText(Canvas& draw, glm::vec2 at, Color color, std::string_view text, float scale = 1.0f, float align = 0.5f, bool shadow = true) {
    draw.text(at, text, {.size = kTextSize * scale, .color = color, .align = align, .shadow = shadow ? 0.8f : 0.0f});
}
inline float textWidth(Canvas& draw, std::string_view text, float scale = 1.0f) { return draw.measure(text, {.size = kTextSize * scale}).x; }

} // namespace game
