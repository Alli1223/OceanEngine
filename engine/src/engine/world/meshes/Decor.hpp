#pragma once

#include "engine/boats/BoatType.hpp"
#include "engine/world/Furniture.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/ShipParts.hpp"

// Paints, small shapes and furniture, for ships and houses alike.
namespace ocean::decor {

using namespace ship;

inline const vec3 kTeal{0.045f, 0.22f, 0.25f}, kSea{0.10f, 0.40f, 0.42f}, kCream{0.80f, 0.70f, 0.52f}, kWhite{0.86f, 0.83f, 0.76f}, kCoral{0.70f, 0.13f, 0.09f}, kPink{0.80f, 0.36f, 0.34f},
    kGold{0.78f, 0.47f, 0.09f}, kHoney{0.52f, 0.31f, 0.13f}, kWalnut{0.24f, 0.12f, 0.055f}, kSun{0.86f, 0.56f, 0.12f}, kLeaf{0.13f, 0.34f, 0.09f}, kSky{0.36f, 0.62f, 0.74f},
    kChart{0.74f, 0.61f, 0.40f}, kChartEdge{0.46f, 0.32f, 0.17f}, kLilac{0.42f, 0.32f, 0.58f}, kSteel{0.24f, 0.26f, 0.29f}, kBread{0.62f, 0.33f, 0.11f};

// One set of paints per style; the shapes are the same.
struct Paint {
    vec3 teal, sea, cream, white, coral, pink, gold, honey, walnut, sun, sky, lilac, steel;
    vec3 panel, front, enamel, seat, tub, stove, leather;       // furniture
    vec3 boards, trim, rail, baluster, band, bottom, whale, belly; // the ship
    std::array<std::pair<vec3, vec3>, 5> quilts;
    bool hearts, tiles, toys;
    bool faded = false; // bunting that has seen some summers
};
const Paint& paintOf(ShipStyle style);
const Paint& paintOf(HousePaint style);

class Painter : public MeshBuilder {
public:
    Painter(const MeshBuilder& b, const Paint& paint) : MeshBuilder(b), c(paint) {}
    Painter(const MeshBuilder& b, ShipStyle style) : Painter(b, paintOf(style)) {}
    const Paint& c;
};

void lathe(Painter& b, vec3 base, const std::vector<glm::vec2>& profile, vec3 color, int segments = 14, MeshMaterial mat = kStd);
void ball(Painter& b, vec3 c, vec3 r, vec3 color, int detail = 2);
void cushion(Painter& b, vec3 c, vec3 half, const std::function<vec3(vec3)>& color, float squareness = 5.0f, int detail = 3);
void cushion(Painter& b, vec3 c, vec3 half, vec3 color, float squareness = 5.0f, int detail = 2);
void ring(Painter& b, vec3 c, vec3 normal, float radius, float thick, vec3 color, int steps = 18);
void disc(Painter& b, vec3 c, vec3 normal, float inner, float outer, vec3 color, MeshMaterial mat = kStd, int steps = 24);
glm::vec2 heartCurve(float t);
void heart(Painter& b, vec3 c, float size, vec3 color, vec3 right = {1, 0, 0}, vec3 up = {0, 1, 0}, float puff = 0.35f);
void star(Painter& b, vec3 c, float size, vec3 color, vec3 right = {1, 0, 0}, vec3 up = {0, 1, 0});
void bunting(Painter& b, vec3 from, vec3 to, float sag, int flags, float size);
void cabinLantern(Painter& b, vec3 at, float ceiling);
inline const vec3 kPaperGlow{0.95f, 0.66f, 0.36f}, kRedGlow{0.78f, 0.14f, 0.055f};
void hoopLantern(Painter& b, vec3 at, float r, vec3 color); // round, of paper over hoops; `at` is its middle
void planter(Painter& b, vec3 at, float r, vec3 color);
void blossoms(Painter& b, vec3 at, float spread, int count, float size);
void book(Painter& b, vec3 at, vec3 half, vec3 color);
void mug(Painter& b, vec3 at, vec3 color);
void painting(Painter& b, vec3 at, float w, float h, float yaw, int picture);

void pot(Painter& b, vec3 at, float r, vec3 color, bool lid);
void masonryBlock(Painter& b, vec3 c, vec3 half, vec3 stone, float course); // stones in rough courses
void furnish(Painter& b, const Furnishing& f);

} // namespace ocean::decor
