#pragma once

#include "engine/characters/Skeleton.hpp"

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

// Models the pieces people are made of (parts/). Rounded things are sculpted: shapes that melt
// into each other, turned into a mesh of any fineness, with every point following the bones of
// the shapes nearest to it. Thin ones are drawn out as tubes and turned on a lathe.
namespace ocean {

// Colours are chosen by whoever wears it; a part only says which one goes where.
enum class Paint : uint8_t { Skin, Hair, Top, Over, Bottom, Shoes, Hat, Neck, White, Ink, Leather, Metal, Iris, Straw, Mouth, Glass, Count };
enum class Weave : uint8_t { Plain, Skin, Hair, Cloth, Stripes, Knit, Leather, Metal, Eye, Straw, Checks, Count }; // shaders/character.frag

struct CharacterVertex { // GPU layout: shaders/include/character.glsl
    glm::vec3 position;
    uint32_t normal;  // octahedral, two signed 16 bit numbers
    uint32_t paint;   // Paint, shade (128 = as it is), Weave, blush
    uint32_t joints;  // four of them,
    uint32_t weights; // and how much each counts, of 255
    uint32_t pad = 0;
};
static_assert(sizeof(CharacterVertex) == 32);
struct CharacterMesh {
    std::vector<CharacterVertex> vertices;
    std::vector<uint32_t> indices;
};

struct Weights {
    std::array<float, kJointCount> of{};
    static Weights to(Joint j) {
        Weights w;
        w.of[index(j)] = 1.0f;
        return w;
    }
    Weights& add(const Weights& o, float k) {
        for (size_t i = 0; i < kJointCount; ++i) of[i] += k * o.of[i];
        return *this;
    }
    static Weights mix(const Weights& a, const Weights& b, float t) { return Weights{}.add(a, 1.0f - t).add(b, t); }
};
using Bind = std::function<Weights(glm::vec3)>;
inline Bind to(Joint j) {
    return [j](glm::vec3) { return Weights::to(j); };
}
Weights trunk(glm::vec3 p); // hips to head, by height
Weights skirt(glm::vec3 p); // the same, but from the hips down cloth that the legs push about

class Sculpt {
public:
    Sculpt(Paint paintOf, Weave weaveOf) : paint(paintOf), weave(weaveOf) {}
    Paint paint;
    Weave weave;
    std::function<float(glm::vec3)> relief;                    // added to the distance: folds, strands
    std::function<float(glm::vec3)> shade, blush;              // 1 = as it is; 0 = none

    // Shapes. melt: how softly it joins what is there already, metres.
    Sculpt& cone(glm::vec3 a, glm::vec3 b, float ra, float rb, Bind bind, float melt = 0.02f); // with round ends
    Sculpt& ball(glm::vec3 c, glm::vec3 r, Bind bind, float melt = 0.02f, const glm::mat3& turned = glm::mat3(1.0f));
    Sculpt& block(glm::vec3 c, glm::vec3 half, float rounded, Bind bind, float melt = 0.01f, const glm::mat3& turned = glm::mat3(1.0f));
    struct Ring {
        float y, rx, rz, z = 0.0f;
    };
    // An upright body of oval sections; shell > 0: hollow, with walls that thick; pleats move them in and out
    Sculpt& loft(std::vector<Ring> rings, Bind bind, float melt = 0.02f, float shell = 0.0f, std::function<float(glm::vec3)> pleats = {});
    // Taken away from everything so far
    Sculpt& cut(std::function<float(glm::vec3)> distance, float soft = 0.006f);
    Sculpt& cutBall(glm::vec3 c, glm::vec3 r, float soft = 0.006f);
    Sculpt& cutAbove(glm::vec3 at, glm::vec3 normal, float soft = 0.004f);

    float distance(glm::vec3 p) const;
    Weights weights(glm::vec3 p) const;
    glm::vec3 normal(glm::vec3 p, float step = 0.002f) const;
    void bounds(glm::vec3& low, glm::vec3& high) const { low = m_low, high = m_high; }
    mutable float cell = 0.01f; // of the mesh being made: walls must not be thinner

private:
    struct Shape {
        std::function<float(glm::vec3, float cell)> distance;
        Bind bind; // empty: a cut
        float melt;
    };
    void grow(glm::vec3 low, glm::vec3 high);
    std::vector<Shape> m_shapes;
    glm::vec3 m_low{1e9f}, m_high{-1e9f};
};

class PartBuilder {
public:
    PartBuilder(CharacterMesh& mesh, int lod) : m_mesh(mesh), m_lod(lod) {}
    int lod() const { return m_lod; }
    float detail(float cell) const { return cell * (m_lod == 0 ? 1.0f : m_lod == 1 ? 1.85f : 3.4f); }

    void sculpt(const Sculpt& s, float cell); // cell: the size of its triangles close up
    // Along a line; flat: thickness across `up` compared with the width
    struct Look {
        Paint paint = Paint::Leather;
        Weave weave = Weave::Plain;
        float shade = 1.0f;
    };
    void tube(const std::vector<glm::vec3>& line, const std::vector<float>& radius, const Bind& bind, Look look, int sides = 8, float flat = 1.0f, glm::vec3 up = {0, 1, 0}, bool closed = false);
    // profile: distance from the axis and height along it. turned: columns are the axes (the second one is that of the lathe)
    void lathe(glm::vec3 at, const std::vector<glm::vec2>& profile, const Bind& bind, Look look, int sides = 28, const glm::mat3& turned = glm::mat3(1.0f), glm::vec2 oval = {1.0f, 1.0f});
    void ball(glm::vec3 c, glm::vec3 r, const Bind& bind, Look look, int rows = 8, const glm::mat3& turned = glm::mat3(1.0f));
    void box(glm::vec3 c, glm::vec3 half, const Bind& bind, Look look, const glm::mat3& turned = glm::mat3(1.0f));
    void sheet(size_t columns, size_t rows, const std::function<glm::vec3(float u, float v)>& at, const Bind& bind, Look look); // a curved surface, seen from both sides

    // What hair does under a hat: nothing above its brim stands out from the head
    void tuck();
    void finish(); // turns every triangle the way its normals say
    uint32_t vertex(glm::vec3 p, glm::vec3 n, const Weights& w, Look look, float blush = 0.0f);
    void triangle(uint32_t a, uint32_t b, uint32_t c) { m_mesh.indices.insert(m_mesh.indices.end(), {a, b, c}); }

private:
    CharacterMesh& m_mesh;
    int m_lod;
};
glm::vec3 unpackNormal(uint32_t packed);
float hatLine(float z); // height of the brim of any hat on the head

} // namespace ocean
