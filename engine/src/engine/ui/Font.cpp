#include "engine/ui/Font.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/Log.hpp"

#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace ocean::ui {

namespace {
// Letters are drawn at one of two sizes, whichever is close to what is needed.
struct Bake {
    float size;
    int padding;
};
constexpr std::array<Bake, 2> kBakes{{{44.0f, 8}, {104.0f, 14}}};
} // namespace

char32_t takeCharacter(std::string_view& text) {
    const auto lead = static_cast<unsigned char>(text.front());
    const size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
    if (length == 0 || length > text.size()) {
        text.remove_prefix(1);
        return U'\uFFFD';
    }
    char32_t c = length == 1 ? lead : lead & (0x7Fu >> length);
    for (size_t i = 1; i < length; ++i) {
        const auto next = static_cast<unsigned char>(text[i]);
        if ((next & 0xC0) != 0x80) {
            text.remove_prefix(i);
            return U'\uFFFD';
        }
        c = c << 6 | (next & 0x3Fu);
    }
    text.remove_prefix(length);
    return c;
}

void appendUtf8(std::string& to, char32_t c) {
    const auto put = [&](char32_t byte) { to.push_back(static_cast<char>(byte)); };
    if (c < 0x80) put(c);
    else if (c < 0x800) put(0xC0 | c >> 6), put(0x80 | (c & 0x3F));
    else if (c < 0x10000) put(0xE0 | c >> 12), put(0x80 | (c >> 6 & 0x3F)), put(0x80 | (c & 0x3F));
    else put(0xF0 | c >> 18), put(0x80 | (c >> 12 & 0x3F)), put(0x80 | (c >> 6 & 0x3F)), put(0x80 | (c & 0x3F));
}

struct FontAtlas::FaceData {
    std::vector<unsigned char> file;
    stbtt_fontinfo info{};
    float unit = 1.0f; // font units -> a text size of 1
    float ascent = 0.0f, lineHeight = 1.0f;
};

FontAtlas::FontAtlas(const std::array<std::filesystem::path, static_cast<size_t>(Face::Count)>& files) : m_pixels(size_t{kSize} * kSize, 0) {
    for (size_t i = 0; i < files.size(); ++i) {
        auto face = std::make_unique<FaceData>();
        std::ifstream in(files[i], std::ios::binary);
        face->file.assign(std::istreambuf_iterator<char>(in), {});
        if (face->file.size() < 12 || !stbtt_InitFont(&face->info, face->file.data(), stbtt_GetFontOffsetForIndex(face->file.data(), 0)))
            fatal("Could not read the font '{}'", files[i].string());
        face->unit = stbtt_ScaleForMappingEmToPixels(&face->info, 1.0f);
        int ascent = 0, descent = 0, gap = 0;
        stbtt_GetFontVMetrics(&face->info, &ascent, &descent, &gap);
        face->ascent = static_cast<float>(ascent) * face->unit;
        face->lineHeight = static_cast<float>(ascent - descent + gap) * face->unit;
        m_faces[i] = std::move(face);
    }
}

FontAtlas::~FontAtlas() = default;

void FontAtlas::beginFrame() {
    if (!m_full) return;
    m_glyphs.clear();
    std::ranges::fill(m_pixels, uint8_t{0});
    m_x = m_y = 1, m_row = 0;
    m_full = false;
    m_dirty = true;
}

const FontAtlas::Glyph& FontAtlas::glyph(Face face, char32_t character, float pixels) {
    const size_t bake = pixels > 34.0f ? 1 : 0;
    const uint64_t key = static_cast<uint64_t>(face) << 40 | static_cast<uint64_t>(bake) << 32 | character;
    if (const auto it = m_glyphs.find(key); it != m_glyphs.end()) return it->second;

    const FaceData& f = *m_faces[static_cast<size_t>(face)];
    const auto [size, padding] = kBakes[bake];
    Glyph g;
    g.index = stbtt_FindGlyphIndex(&f.info, static_cast<int>(character));
    if (g.index == 0) g.index = stbtt_FindGlyphIndex(&f.info, '?');
    int advance = 0, bearing = 0;
    stbtt_GetGlyphHMetrics(&f.info, g.index, &advance, &bearing);
    g.advance = static_cast<float>(advance) * f.unit;
    g.reach = static_cast<float>(padding) / size;

    int w = 0, h = 0, x = 0, y = 0;
    unsigned char* field = stbtt_GetGlyphSDF(&f.info, f.unit * size, g.index, padding, 128, 128.0f / static_cast<float>(padding), &w, &h, &x, &y);
    if (field) {
        const auto width = static_cast<uint32_t>(w), height = static_cast<uint32_t>(h);
        if (m_x + width + 1 > kSize) m_x = 1, m_y += m_row + 1, m_row = 0;
        if (m_y + height + 1 > kSize) {
            if (!m_full) log::warn("The font texture is full; starting over");
            m_full = true; // this letter is missing for one frame
        } else {
            for (uint32_t row = 0; row < height; ++row) std::copy_n(field + row * width, width, m_pixels.begin() + static_cast<std::ptrdiff_t>((m_y + row) * kSize + m_x));
            g.lo = glm::vec2(x, y) / size;
            g.hi = glm::vec2(x + w, y + h) / size;
            g.uvLo = glm::vec2(m_x, m_y) / static_cast<float>(kSize);
            g.uvHi = glm::vec2(m_x + width, m_y + height) / static_cast<float>(kSize);
            m_x += width + 1;
            m_row = std::max(m_row, height);
            m_dirty = true;
        }
        stbtt_FreeSDF(field, nullptr);
    }
    return m_glyphs.emplace(key, g).first->second;
}

float FontAtlas::kerning(Face face, const Glyph& left, const Glyph& right) const {
    const FaceData& f = *m_faces[static_cast<size_t>(face)];
    return static_cast<float>(stbtt_GetGlyphKernAdvance(&f.info, left.index, right.index)) * f.unit;
}

float FontAtlas::ascent(Face face) const { return m_faces[static_cast<size_t>(face)]->ascent; }
float FontAtlas::lineHeight(Face face) const { return m_faces[static_cast<size_t>(face)]->lineHeight; }

float FontAtlas::width(Face face, std::string_view line) {
    float x = 0.0f;
    const Glyph* last = nullptr;
    while (!line.empty()) {
        const Glyph& g = glyph(face, takeCharacter(line), 1.0f);
        if (last) x += kerning(face, *last, g);
        x += g.advance;
        last = &g;
    }
    return x;
}

std::vector<std::string_view> FontAtlas::lines(Face face, float size, std::string_view text, float wrap) {
    std::vector<std::string_view> all;
    for (bool more = true; more;) {
        const size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        more = end != std::string_view::npos;
        if (more) text.remove_prefix(end + 1);
        while (wrap > 0.0f && width(face, line) * size > wrap) {
            // As many words as fit; a word that is too long by itself is broken anywhere
            size_t fits = 0, chars = 0;
            for (size_t space = line.find(' '); space != std::string_view::npos; space = line.find(' ', space + 1)) {
                if (width(face, line.substr(0, space)) * size > wrap) break;
                fits = space;
            }
            if (fits == 0) {
                for (std::string_view rest = line; !rest.empty();) {
                    takeCharacter(rest);
                    const size_t upTo = line.size() - rest.size();
                    if (chars > 0 && width(face, line.substr(0, upTo)) * size > wrap) break;
                    chars = upTo;
                }
                if (chars >= line.size()) break;
                all.push_back(line.substr(0, chars));
                line.remove_prefix(chars);
            } else {
                all.push_back(line.substr(0, fits));
                line.remove_prefix(fits);
                while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
            }
        }
        all.push_back(line);
    }
    return all;
}

glm::vec2 FontAtlas::measure(Face face, float size, std::string_view text, float wrap) {
    const auto all = lines(face, size, text, wrap);
    float widest = 0.0f;
    for (const std::string_view line : all) widest = std::max(widest, width(face, line));
    return {widest * size, static_cast<float>(all.size()) * lineHeight(face) * size};
}

} // namespace ocean::ui
