#pragma once

#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Cats and dogs. A pet is an item: it can be carried in one's arms, set down wherever it is to stay,
// aboard as well, and be called to come along (ItemState::follows). Merchants know somebody who has one
// to give away. A new one is a row in petTypes(), one in itemTypes() and its meshes
// (world/meshes/Pets.cpp).
namespace ocean {

struct PetType {
    bool dog = false; // it digs, barks and finds things; a cat keeps people company
    uint16_t price = 60;
    const char* about = "";
    PropKind stands, sits, lies, tail;
    glm::vec3 tailStanding{0.0f}, tailSitting{0.0f}; // where that begins
    float speed = 4.6f; // m/s, at a run
};
const std::vector<std::pair<std::string, PetType>>& petTypes(); // by the id of their item

std::string petName(uint16_t worth); // ItemState::worth of a pet

inline constexpr float kSniffs = 30.0f; // metres at which a dog knows about buried treasure

// What it is up to while it stays somewhere: the same for everybody
struct PetPose {
    enum class Kind : uint8_t { Stand, Sit, Lie } kind = Kind::Sit;
    float busy = 0.0f; // washing itself, or scratching: how far into it, 0..1
};
PetPose petPose(const PetType& type, uint16_t id, double time);

} // namespace ocean
