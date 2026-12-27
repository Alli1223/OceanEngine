#pragma once

#include "engine/characters/Actor.hpp"
#include "engine/characters/Appearance.hpp"

#include <glm/vec3.hpp>

#include <string>
#include <vector>

namespace ocean {
class CharacterRenderer;
class FlyCamera;
} // namespace ocean

namespace game {

// For whoever models or animates (--stage): a row of people in front of the camera, showing one
// motion at successive moments, or one after the other whatever can be chosen for a feature.
//   --stage walk | run | back | side | swim | crawl | any Clip's name    moments of a motion
//   --stage hair | hat | skin | ... (names of features)                  the choices
//   --stage looks                                                        random sailors
// Each of them can be followed by ":DEGREES" to turn them, ":FIRST" to start further on, and
// ":SECONDS" between moments; "live" as the last word lets them move.
class CharacterStage {
public:
    explicit CharacterStage(const std::string& what);
    static bool valid(const std::string& what);
    void draw(ocean::CharacterRenderer& out, const ocean::FlyCamera& camera, float dt);

private:
    struct Figure {
        ocean::Act act;
        ocean::Actor actor;
        ocean::Dressed look;
    };
    std::vector<Figure> m_figures;
    float m_turn = 0.0f, m_high = 1.95f, m_middle = 0.90f, m_spacing = 0.80f; // metres: how much is seen, and what is in the middle
    bool m_live = false;
};

} // namespace game
