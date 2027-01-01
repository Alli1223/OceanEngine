#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Drawing with ink on old paper: what treasure maps, delivery notes and the sea chart have in common.
namespace game {

void paper(Canvas& draw, glm::vec2 lo, glm::vec2 hi, uint32_t seed); // with an uneven edge
void cross(Canvas& draw, glm::vec2 at, float size, float thick);
enum class MapMark : uint8_t { Tree, Palm, House, Lighthouse, Stones, Statue, Camp, Anchor };
void mark(Canvas& draw, MapMark kind, glm::vec2 at, float size);
void shipMark(Canvas& draw, glm::vec2 at, float heading, float size);
const ocean::BoatState* shipOnChart(const ocean::GameClient& client); // the one they are on, or else the first

// The islands the crew has on its chart, as far as each is known.
class ChartIslands {
public:
    // at: from the world to the screen. scale: pixels per metre. lo, hi: what can be seen.
    void draw(Canvas& draw, const ocean::GameClient& client, const std::function<glm::vec2(glm::vec2)>& at, float scale, glm::vec2 lo, glm::vec2 hi, float text);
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
