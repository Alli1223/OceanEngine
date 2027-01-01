#pragma once

#include "Widgets.hpp"

#include <engine/homestead/Homestead.hpp>
#include <engine/items/ItemView.hpp>
#include <engine/multiplayer/GameClient.hpp>
#include <engine/platform/Input.hpp>
#include <engine/render/Camera.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace game {

// Something for the server that says where, as well as what
struct LandOrder {
    uint16_t order = 0;
    glm::vec2 mark{0.0f};
    float height = 0.0f, angle = 0.0f;
    uint16_t extra = 0;
};

// Claiming an island, and creator mode: the view leaves the plans in the land office and flies over the
// island, where things are put down, moved about and taken away, and the land itself is shaped. What
// there is to build comes from buildables(); whether it fits, from the rules the server has too.
class BuildMode {
public:
    void openPlans(const ocean::GameClient& client, const ocean::FlyCamera& camera, float aspect);
    void openClaim() { m_state = State::Claim, m_turned = 0.0f; }
    void close();
    bool creating() const { return m_state == State::Create; }
    bool claiming() const { return m_state == State::Claim; }
    // Esc: lets go of what is in hand first. False if there was nothing.
    bool letGo();

    // Creator mode: has the camera to itself. Orders for the server come out of take().
    void update(ocean::Input& input, const Ui& ui, ocean::FlyCamera& camera, const ocean::GameClient& client, float dt);
    // Claiming, through the player's own eyes
    void update(const ocean::Input& input, const ocean::FlyCamera& camera, const ocean::GameClient& client);
    std::optional<LandOrder> take();
    void show(ocean::ItemView& view, const ocean::GameClient& client) const; // what is planned
    void draw(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera);
    void say(std::string text) { m_note = std::move(text), m_noteAge = 0.0f; } // the server could not do it

    // For pictures
    void choose(std::string_view buildable);
    void choosePage(size_t tool) { m_tool = static_cast<Tool>(tool); }
    void aimAt(glm::vec3 where) { m_forced = where; }

private:
    enum class State : uint8_t { Closed, Claim, Create };
    enum class Tool : uint8_t { Build, Move, TakeDown, Land, Clear, Count };
    void fly(ocean::Input& input, ocean::FlyCamera& camera, const ocean::GameClient& client, float dt);
    std::optional<glm::vec3> pointed(const Ui& ui, const ocean::FlyCamera& camera, const ocean::GameClient& client, float low, bool floors) const;
    const ocean::Built* pieceAt(const Ui& ui, const ocean::FlyCamera& camera, const ocean::Homestead& land) const;
    void palette(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    void brushes(Ui& ui, const ocean::GameClient& client, Rect r);
    void stores(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land);
    void ring(Ui& ui, const ocean::FlyCamera& camera, const ocean::GameClient& client, glm::vec3 middle, float radius, Color color) const;

    State m_state = State::Closed;
    Tool m_tool = Tool::Build;
    size_t m_group = 0;
    std::optional<uint16_t> m_kind; // in hand: of buildables()
    uint16_t m_piece = 0;           // Move: this one of what stands there
    uint16_t m_under = 0;           // the pointer is on this one
    float m_turned = 0.0f;
    struct Plan {
        uint16_t kind = 0;
        ocean::Site site;
        float floor = 0.0f;
        ocean::Obstacle obstacle = ocean::Obstacle::None;
    };
    std::vector<Plan> m_plans; // where it would go; the claim has three
    std::optional<glm::vec3> m_at, m_forced;
    size_t m_brush = 0;
    float m_radius = 6.0f, m_level = 0.0f, m_sinceStroke = 0.0f, m_deep = 0.0f;
    std::optional<ocean::Felled> m_tree;
    std::optional<glm::vec2> m_last; // while something is drawn in a row
    uint32_t m_waiting = 0;          // the revision of the land when something was last put down
    float m_patience = 0.0f;         // seconds until another try
    std::vector<LandOrder> m_orders;
    std::vector<Rect> m_covered; // by the interface, in this frame and the last
    bool m_wasDown = false, m_overUi = false;
    std::string m_note;
    float m_noteAge = 99.0f;
    glm::vec3 m_eye{0.0f};
    float m_yaw = 0.0f, m_pitch = -0.6f; // of the camera: (sin yaw, cos yaw)
};

} // namespace game
