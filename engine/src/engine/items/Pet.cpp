#include "engine/items/Pet.hpp"

#include "engine/core/Hash.hpp"

#include <algorithm>
#include <cmath>

namespace ocean {

const std::vector<std::pair<std::string, PetType>>& petTypes() {
    using K = PropKind;
    constexpr glm::vec3 kCat{0.0f, 0.215f, -0.165f}, kCatSits{0.0f, 0.045f, -0.150f}, kDog{0.0f, 0.375f, -0.265f}, kDogSits{0.0f, 0.070f, -0.225f};
    static const std::vector<std::pair<std::string, PetType>> all{
        {"pet-ginger-cat", {.about = "Sleeps on whatever is needed most.", .stands = K::GingerCat, .sits = K::GingerCatSits, .lies = K::GingerCatLies, .tail = K::GingerCatTail, .tailStanding = kCat, .tailSitting = kCatSits}},
        {"pet-tuxedo-cat", {.about = "Always dressed for dinner.", .stands = K::TuxedoCat, .sits = K::TuxedoCatSits, .lies = K::TuxedoCatLies, .tail = K::TuxedoCatTail, .tailStanding = kCat, .tailSitting = kCatSits}},
        {"pet-grey-cat", {.about = "Has been to sea before, and won't say where.", .stands = K::GreyCat, .sits = K::GreyCatSits, .lies = K::GreyCatLies, .tail = K::GreyCatTail, .tailStanding = kCat, .tailSitting = kCatSits}},
        {"pet-golden-dog", {.dog = true, .price = 90, .about = "Loves everybody, and digs for all of them.", .stands = K::GoldenDog, .sits = K::GoldenDogSits, .lies = K::GoldenDogLies, .tail = K::GoldenDogTail, .tailStanding = kDog, .tailSitting = kDogSits, .speed = 5.8f}},
        {"pet-spotted-dog", {.dog = true, .price = 90, .about = "One ear up, one ear down, and a nose for treasure.", .stands = K::SpottedDog, .sits = K::SpottedDogSits, .lies = K::SpottedDogLies, .tail = K::SpottedDogTail, .tailStanding = kDog, .tailSitting = kDogSits, .speed = 5.8f}},
        {"pet-black-dog", {.dog = true, .price = 90, .about = "Guards the ship. Mostly from gulls.", .stands = K::BlackDog, .sits = K::BlackDogSits, .lies = K::BlackDogLies, .tail = K::BlackDogTail, .tailStanding = kDog, .tailSitting = kDogSits, .speed = 5.8f}},
    };
    return all;
}

std::string petName(uint16_t worth) {
    static constexpr std::array kNames{"Captain", "Barnacle", "Pickles", "Mango", "Rusty", "Pebble", "Skipper", "Olive", "Smudge", "Anchor", "Kipper", "Nutmeg", "Bosun", "Tuppence", "Sailor", "Pepper",
                                       "Marlin", "Ginger", "Scupper", "Mittens", "Compass", "Waffles", "Plank", "Coco", "Rigby", "Luna", "Fergus", "Button", "Moss", "Salty", "Banjo", "Pip"};
    return kNames[worth % kNames.size()];
}

PetPose petPose(const PetType& type, uint16_t id, double time) {
    constexpr double kSpell = 21.0; // seconds of one thing
    const double t = time / kSpell + 0.37 * id;
    const double whole = std::floor(t);
    Rng rng(hashCombine(id, static_cast<uint32_t>(static_cast<int64_t>(whole))));
    const float what = rng.uniform();
    PetPose pose;
    pose.kind = what < (type.dog ? 0.42f : 0.36f) ? PetPose::Kind::Sit : what < 0.86f ? PetPose::Kind::Lie : PetPose::Kind::Stand;
    const auto in = static_cast<float>((t - whole) * kSpell);
    if (pose.kind == PetPose::Kind::Sit && rng.chance(0.6f)) pose.busy = std::clamp(std::min(in - 5.0f, 11.0f - in), 0.0f, 1.0f);
    return pose;
}

} // namespace ocean
