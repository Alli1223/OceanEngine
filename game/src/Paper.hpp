#pragma once

#include <engine/multiplayer/GameClient.hpp>

#include <glm/vec2.hpp>
#include <imgui.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Drawing with ink on old paper: what treasure maps, delivery notes and the sea chart have in common.
namespace game {

// Colours as they should look: the interface is blended in linear light, which would bleach them.
ImU32 shade(int r, int g, int b, int a);
ImU32 fade(ImU32 color, float alpha);
inline const ImU32 kInk = shade(64, 38, 18, 255), kRed = shade(168, 32, 20, 255);

void paper(ImDrawList& draw, ImVec2 lo, ImVec2 hi, uint32_t seed); // with an uneven edge
void cross(ImDrawList& draw, ImVec2 at, float size, float thick);
enum class MapMark : uint8_t { Tree, Palm, House, Lighthouse, Stones, Statue, Camp };
void mark(ImDrawList& draw, MapMark kind, ImVec2 at, float size);
void shipMark(ImDrawList& draw, ImVec2 at, float heading, float size);
const ocean::BoatState* shipOnChart(const ocean::GameClient& client); // the one they are on, or else the first

// The islands the crew has on its chart, as far as each is known.
class ChartIslands {
public:
    // at: from the world to the screen. scale: pixels per metre. lo, hi: what can be seen.
    void draw(ImDrawList& draw, const ocean::GameClient& client, const std::function<ImVec2(glm::vec2)>& at, float scale, ImVec2 lo, ImVec2 hi, float text);
    std::vector<ocean::Island> shown; // by the last draw()

private:
    struct Coast {
        std::string name;
        std::vector<glm::vec2> shape; // about the centre
    };
    std::map<uint64_t, Coast> m_coasts;
    uint32_t m_seed = 0;
    const void* m_world = nullptr;
};

} // namespace game
