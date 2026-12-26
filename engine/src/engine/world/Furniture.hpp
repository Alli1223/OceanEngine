#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

// Furniture for ships and houses. To add a piece: name it here with its size, and
// draw it in meshes/Decor.cpp.
namespace ocean {

// Furniture stands on `at`, its front towards local +Z, its back to the wall at -Z.
enum class Furniture : uint8_t {
    CaptainBed, Bunk, Hammock, SeaChest, Desk, Chair, Stool, ArmChair, TeaTable, Bookshelf, Globe, Rug, Plant, Cat, Stove, Counter, Dresser, MessTable, Bench,
    Barrel, Apples, Crate, Sacks, Toilet, WashStand, Bathtub, TowelRack, Treasure,
    Bed, Hearth, BarCounter, WallShelf, HangingLamp, Painting, Wardrobe, WoodBasket, Herbs, KegRack, WallNet,
};
struct Furnishing {
    Furniture kind;
    glm::vec3 at;
    float yaw = 0.0f;
    int variant = 0;
};
// Collision: half extents and height; height 0 = walk over or through it.
inline glm::vec3 furnitureSize(Furniture kind) {
    using F = Furniture;
    switch (kind) {
    case F::CaptainBed: return {0.80f, 0.62f, 1.10f};
    case F::Bunk: return {0.98f, 1.75f, 0.42f};
    case F::Hammock: return {0.36f, 1.0f, 1.05f};
    case F::SeaChest: return {0.42f, 0.55f, 0.27f};
    case F::Desk: return {0.90f, 0.80f, 0.42f};
    case F::Chair: return {0.24f, 0.46f, 0.24f};
    case F::Stool: return {0.19f, 0.46f, 0.19f};
    case F::ArmChair: return {0.42f, 0.46f, 0.38f};
    case F::TeaTable: return {0.40f, 0.62f, 0.40f};
    case F::Bookshelf: return {0.65f, 1.9f, 0.18f};
    case F::Globe: return {0.25f, 1.1f, 0.25f};
    case F::Plant: return {0.20f, 0.9f, 0.20f};
    case F::Stove: return {0.68f, 1.05f, 0.45f};
    case F::Counter: return {0.90f, 0.90f, 0.31f};
    case F::Dresser: return {0.62f, 1.8f, 0.24f};
    case F::MessTable: return {1.20f, 0.78f, 0.42f};
    case F::Bench: return {1.10f, 0.44f, 0.16f};
    case F::Barrel:
    case F::Apples: return {0.32f, 0.85f, 0.32f};
    case F::Crate: return {0.36f, 0.72f, 0.36f};
    case F::Sacks: return {0.40f, 0.55f, 0.30f};
    case F::Toilet: return {0.42f, 0.50f, 0.32f};
    case F::WashStand: return {0.36f, 0.85f, 0.22f};
    case F::Bathtub: return {0.44f, 0.62f, 0.85f};
    case F::TowelRack: return {0.35f, 1.0f, 0.10f};
    case F::Treasure: return {0.95f, 0.60f, 0.65f};
    case F::Bed: return {0.78f, 0.62f, 1.08f};
    case F::Hearth: return {0.86f, 1.26f, 0.36f};
    case F::BarCounter: return {1.55f, 1.02f, 0.34f};
    case F::Wardrobe: return {0.55f, 1.95f, 0.28f};
    case F::WoodBasket: return {0.26f, 0.5f, 0.26f};
    case F::KegRack: return {1.30f, 1.15f, 0.32f};
    default: return {0.0f, 0.0f, 0.0f};
    }
}

// Pieces that shine: a lamp or fire in the furniture's own space.
struct FurnitureLight {
    glm::vec3 at, color;
    float radius, intensity, flicker, dayFactor;
};
inline std::optional<FurnitureLight> furnitureLight(Furniture kind) {
    switch (kind) {
    case Furniture::HangingLamp: return FurnitureLight{{0.0f, 1.84f, 0.0f}, {1.0f, 0.76f, 0.52f}, 8.5f, 0.55f, 0.12f, 8.0f};
    case Furniture::Hearth: return FurnitureLight{{0.0f, 0.62f, 0.62f}, {1.0f, 0.50f, 0.22f}, 7.5f, 0.80f, 1.0f, 8.5f};
    case Furniture::Stove: return FurnitureLight{{0.0f, 0.55f, 0.70f}, {1.0f, 0.42f, 0.15f}, 3.5f, 0.30f, 0.8f, 8.0f};
    default: return std::nullopt;
    }
}

// Colours of a house's furniture (meshes/Decor.cpp).
enum class HousePaint : uint8_t { Cottage, Island };

} // namespace ocean
