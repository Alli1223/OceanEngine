#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

// Whales, orcas and dolphins of the open sea. Where they are follows from the world and the
// time alone, so everybody sees the same ones, the server's lookout too, and nothing is sent.
// (Turtles, rays and others that keep to one island are its wildlife: see Fauna.hpp.)
//
// Another kind: name it here, give it a row in SeaLife.cpp and a mesh.
namespace ocean {

class WorldGenerator;

enum class SeaCreature : uint8_t { Humpback, Orca, Dolphin, Count };

struct Pod { // they go round and round over deep water, all the way out of sight and back
    SeaCreature kind = SeaCreature::Humpback;
    uint32_t seed = 0;
    int members = 1;
    glm::vec2 centre{0.0f};
    float radius = 150.0f, way = 1.0f; // 1 or -1: which way round
};
struct SwimPose {
    glm::vec3 position{0.0f};         // of the middle of its body; y is measured from the surface of the water there
    glm::vec3 forward{0.0f, 0.0f, 1.0f};
    float roll = 0.0f;
    float stroke = 0.0f, arch = 0.0f; // phase of its tail; how much its back is bent, per metre
    float blow = -1.0f;               // seconds since it began to breathe out; < 0: it is not
    float splash = -1.0f;             // seconds since it fell back into the water; < 0: it has not
};

const char* creatureName(SeaCreature kind, bool many);
float creatureLength(SeaCreature kind);
float creatureBeat(SeaCreature kind); // how far its tail goes up and down, metres

std::optional<Pod> podInCell(const WorldGenerator& world, int32_t cx, int32_t cz);
void podsNear(const WorldGenerator& world, glm::vec2 p, float reach, std::vector<Pod>& out); // whose rounds come that near
glm::vec2 podPosition(const Pod& pod, double time); // of its leader
bool podShows(const Pod& pod, double time);         // one of them is at the surface, or has just been
SwimPose swim(const Pod& pod, int member, double time);
// A dolphin that leaps and dives, by itself: height, how steeply it goes, and what else belongs to it.
SwimPose porpoise(uint32_t seed, double time, float speed);

} // namespace ocean
