#pragma once

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>

#include "Paper.hpp"

#include <cstdint>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace game {

// A treasure map drawn on paper: an island from above, the way its hunter knew it.
struct MapPicture {
    struct Span {
        float x0, x1; // -1..1
        int row;
        int layer;
    };
    struct Mark {
        using Kind = MapMark;
        using enum MapMark;
        Kind kind;
        glm::vec2 at; // -1..1
    };
    uint16_t hunt = 0;
    uint32_t seed = 0;
    ocean::Island island;
    std::string name;
    float reach = 1.0f; // metres from the centre to the edge
    std::vector<Span> spans;
    std::vector<Mark> marks;
};

inline constexpr std::array<const char*, 12> kToolKeys{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "="}; // for Tool

// Everything on the screen that has to do with things, maps and gold.
class AdventureHud {
public:
    // New events since last time, already worked into the messages shown.
    std::vector<ocean::AdventureEvent> follow(const ocean::GameClient& client);
    void draw(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera);
    void nextMap() { ++m_page; }
    bool showSelf = true; // on the treasure map
    bool compassAboard = false; // on the screen there too, besides the real one by the wheel

private:
    struct Message {
        std::string text;
        float age = 0.0f;
    };
    void drawMap(Ui& ui, const ocean::GameClient& client, const ocean::Hunt& hunt, size_t page, size_t pages);
    void drawDelivery(Ui& ui, const ocean::GameClient& client, const ocean::Delivery& job, size_t page, size_t pages);
    void drawChart(Ui& ui, const ocean::GameClient& client, const ocean::Island& goal, glm::vec2 corner, float size);
    void drawCompass(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera, std::optional<glm::vec2> target);
    void drawBelt(Ui& ui, const ocean::GameClient& client);
    void drawPurse(Ui& ui, const ocean::GameClient& client);
    const MapPicture& picture(const ocean::GameClient& client, const ocean::Hunt& hunt);

    void followChart(const ocean::GameClient& client);

    ChartIslands m_islands;
    std::map<std::pair<int16_t, int16_t>, ocean::Known> m_charted; // what is known to be on the chart
    uint32_t m_chartRevision = 0;
    const void* m_chartWorld = nullptr;
    std::vector<Message> m_messages;
    std::vector<MapPicture> m_pictures;
    uint16_t m_seen = 0;
    bool m_started = false;
    size_t m_page = 0;
};

} // namespace game
