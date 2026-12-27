#pragma once

#include "engine/ui/Color.hpp"
#include "engine/ui/Font.hpp"
#include "engine/ui/Rect.hpp"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

namespace ocean::ui {

// What a surface is made of. Must match shaders/ui.frag.
enum class Material : uint32_t { Flat, Text, Box, Shadow, Wood, Paper, Brass, Rope };

struct Surface {
    Material material = Material::Box;
    Color fill{};
    float radius = 0.0f;           // of the corners
    float border = 0.0f;
    Color edge{0, 0, 0, 0};        // of the border
    Color lower{0, 0, 0, 0};       // Box: colour at the bottom, if it has any alpha
    float soft = 0.0f;             // Shadow: blur. Paper: how ragged the edge is
    float seed = 0.0f;             // no two boards are alike
    float glow = 0.0f;             // lamplight falling on it, 0..1
    float plank = 0.0f;            // Wood: width of a board; 0 = one piece
    float alpha = 1.0f;
    float angle = 0.0f;            // radians, about the middle
};

struct TextStyle {
    float size = 20.0f;
    Color color{};
    Face face = Face::Text;
    float align = 0.0f;            // 0 = to the right of the point, 0.5 = centred on it, 1 = to the left
    float outline = 0.0f;
    Color outlineColor{0, 0, 0, 255};
    float shadow = 0.0f;           // how strong, 0..1
    float wrap = 0.0f;             // width to break lines at
    float angle = 0.0f;            // radians, about the point
};

// Collects what is to be drawn this frame, back to front. Coordinates are
// independent of the resolution: `scale` pixels to the unit.
class Canvas {
public:
    explicit Canvas(FontAtlas& fonts) : m_fonts(fonts) {}

    void begin(glm::vec2 screen, float scale); // screen in units
    glm::vec2 screen() const { return m_screen; }
    Rect area() const { return {{0.0f, 0.0f}, m_screen}; }
    float scale() const { return m_scale; }

    void surface(const Rect& where, const Surface& look);
    void box(const Rect& where, Color fill, float radius = 0.0f, float border = 0.0f, Color edge = {0, 0, 0, 0});
    void shadow(const Rect& where, float radius, float blur, float strength, glm::vec2 offset = {0.0f, 4.0f});
    void rect(glm::vec2 lo, glm::vec2 hi, Color color); // hard edges: many side by side leave no seams
    void line(glm::vec2 a, glm::vec2 b, Color color, float width = 1.0f);
    void rope(glm::vec2 a, glm::vec2 b, float width, Color color);
    void circle(glm::vec2 centre, float radius, Color color);
    void ring(glm::vec2 centre, float radius, Color color, float width);
    void triangle(glm::vec2 a, glm::vec2 b, glm::vec2 c, Color color);
    void polygon(std::span<const glm::vec2> points, Color color); // any simple outline
    void polyline(std::span<const glm::vec2> points, Color color, float width, bool closed = false);

    // `at`: the middle of the first line's height
    void text(glm::vec2 at, std::string_view text, const TextStyle& style);
    glm::vec2 measure(std::string_view text, const TextStyle& style) { return m_fonts.measure(style.face, style.size, text, style.wrap); }
    std::vector<std::string_view> lines(std::string_view text, const TextStyle& style) { return m_fonts.lines(style.face, style.size, text, style.wrap); }
    float lineHeight(const TextStyle& style) const { return m_fonts.lineHeight(style.face) * style.size; }

    void pushClip(const Rect& clip); // within the current one
    void popClip();
    const Rect& clip() const { return m_clips.back(); }

    // For the renderer; layouts match shaders/ui.vert and ui.frag.
    struct Vertex {
        glm::vec2 position, uv;
        uint32_t color, shape;
    };
    struct Shape {
        glm::vec2 half{0.0f};
        float radius = 0.0f, border = 0.0f;
        uint32_t fill = 0, lower = 0, edge = 0;
        Material material = Material::Flat;
        float soft = 0.0f, seed = 0.0f, glow = 0.0f, plank = 0.0f;
    };
    static_assert(sizeof(Vertex) == 24 && sizeof(Shape) == 48);
    struct Command {
        Rect clip;
        uint32_t firstIndex = 0, indexCount = 0;
    };
    const std::vector<Vertex>& vertices() const { return m_vertices; }
    const std::vector<uint32_t>& indices() const { return m_indices; }
    const std::vector<Shape>& shapes() const { return m_shapes; }
    const std::vector<Command>& commands() const { return m_commands; }

private:
    uint32_t vertex(glm::vec2 p, Color color, glm::vec2 uv = {0.0f, 0.0f}, uint32_t shape = 0);
    void index(std::initializer_list<uint32_t> all);
    void quad(glm::vec2 centre, glm::vec2 half, float angle, uint32_t shape); // uv: distance from the middle
    void textLines(glm::vec2 at, std::span<const std::string_view> lines, const TextStyle& style, uint32_t shape, float size);

    FontAtlas& m_fonts;
    glm::vec2 m_screen{1.0f};
    float m_scale = 1.0f;
    std::vector<Vertex> m_vertices;
    std::vector<uint32_t> m_indices;
    std::vector<Shape> m_shapes;
    std::vector<Command> m_commands;
    std::vector<Rect> m_clips;
};

} // namespace ocean::ui
