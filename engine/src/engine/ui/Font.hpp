#pragma once

#include "engine/core/NonCopyable.hpp"

#include <glm/vec2.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ocean::ui {

enum class Face : uint8_t { Text, Title, Count };

// Takes the next character off a UTF-8 text. Broken bytes come out as U+FFFD.
char32_t takeCharacter(std::string_view& text);
void appendUtf8(std::string& to, char32_t character);

// The letters of the interface, as distance fields in one texture: sharp at any
// size, with outlines and shadows for free. Letters are added when first needed.
class FontAtlas : NonMovable {
public:
    static constexpr uint32_t kSize = 2048;

    explicit FontAtlas(const std::array<std::filesystem::path, static_cast<size_t>(Face::Count)>& files);
    ~FontAtlas();

    struct Glyph {
        glm::vec2 lo{0.0f}, hi{0.0f};     // about the pen on the baseline, for a text size of 1
        glm::vec2 uvLo{0.0f}, uvHi{0.0f};
        float advance = 0.0f;             // for a text size of 1
        float reach = 0.0f;               // how far from the outline distances are known, for a text size of 1
        int index = 0;                    // in the font, for kerning
    };
    // pixels: how large it will be on the screen
    const Glyph& glyph(Face face, char32_t character, float pixels);
    float kerning(Face face, const Glyph& left, const Glyph& right) const;
    float ascent(Face face) const;     // for a text size of 1
    float lineHeight(Face face) const;

    // Advance width and height; lines break at '\n' and, if `wrap` > 0, before that width is exceeded.
    glm::vec2 measure(Face face, float size, std::string_view text, float wrap = 0.0f);
    std::vector<std::string_view> lines(Face face, float size, std::string_view text, float wrap);

    void beginFrame();                 // starts over if the texture ran full
    bool takeDirty() { return std::exchange(m_dirty, false); }
    const std::vector<uint8_t>& pixels() const { return m_pixels; }

private:
    struct FaceData;
    float width(Face face, std::string_view line);

    std::array<std::unique_ptr<FaceData>, static_cast<size_t>(Face::Count)> m_faces;
    std::unordered_map<uint64_t, Glyph> m_glyphs;
    std::vector<uint8_t> m_pixels;
    uint32_t m_x = 1, m_y = 1, m_row = 0; // shelf being filled
    bool m_dirty = true, m_full = false;
};

} // namespace ocean::ui
