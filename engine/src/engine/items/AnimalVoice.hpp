#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

namespace ocean {

// What the animals of an island of one's own, and the pets, sound like (audio/layers/AnimalLayer.cpp)
enum class AnimalVoice : uint8_t { Hen, Goat, Sheep, Cow, Cat, Dog, Count };

struct NearAnimal { // one there is to be heard
    AnimalVoice voice = AnimalVoice::Hen;
    glm::vec3 at{0.0f};
    float stir = 1.0f;  // how much it has to say: 0 asleep, 1 as usual, more when it is excited
    bool loved = false; // somebody is stroking it
};

} // namespace ocean
