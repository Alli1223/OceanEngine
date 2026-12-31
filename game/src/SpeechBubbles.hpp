#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace game {

// What villagers and the hired hands say, over their heads, for everybody near to read.
class SpeechBubbles {
public:
    struct Voice { // somebody has begun to speak
        glm::vec3 position;
        float pitch, gain;
    };
    // New voices since last time; also people chatting among themselves.
    std::vector<Voice> follow(const ocean::GameClient& client, float dt);
    void draw(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera) const;

private:
    struct Bubble {
        uint8_t line = 0;
        std::string text;
        size_t who = 0;
        double since = 0.0;
    };
    std::map<std::pair<uint64_t, uint8_t>, Bubble> m_bubbles; // by island and villager
    std::map<uint8_t, Bubble> m_crew;                         // by hired hand
    std::map<uint8_t, double> m_said;                         // when a villager of their own last said something
    static void bubble(Ui& ui, const Bubble& bubble, glm::vec2 at, float distance, double now, double lasts);
    ocean::Rng m_rng{0x7a1cu};
};

} // namespace game
