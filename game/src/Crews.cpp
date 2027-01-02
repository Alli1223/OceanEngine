#include "Crews.hpp"

#include <engine/homestead/Town.hpp>
#include <engine/items/Uses.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <format>

namespace game {

using namespace ocean;

namespace {
constexpr float kNear = 14.0f;      // metres: next to somebody who is not of their crew
constexpr float kShipTag = 450.0f;  // and how far a ship tells whose she is
constexpr float kDistance = 60.0f;  // from there on a shipmate's tag says how far it is
const Color kMate{255, 214, 120, 240}, kOther{255, 246, 224, 230};

std::string owned(const std::string& name) { return name + (name.ends_with('s') ? "'" : "'s"); }

glm::vec3 tagOver(const GameClient& client, const PlayerSnapshot& p, glm::vec3 feet) {
    if (!p.state.use) return feet + glm::vec3(0.0f, 2.04f * heightOf(p.look), 0.0f);
    const BoatState* boat = p.state.boat ? findBoat(client.boats(), p.state.boat) : nullptr;
    const glm::vec3 eyes = glm::angleAxis(p.state.useYaw, glm::vec3(0.0f, 1.0f, 0.0f)) * useEye(uses()[p.state.use - 1u]) + glm::vec3(0.0f, 0.42f, 0.0f);
    return feet + (boat ? boat->rotation * eyes : eyes);
}
} // namespace

bool player(uint8_t id) { return !isHand(id) && !isSettler(id); }
size_t playersHere(const GameClient& client) { return static_cast<size_t>(std::ranges::count_if(client.others(), [](const PlayerSnapshot& p) { return player(p.id); })) + 1; }

std::string shipTitle(const GameClient& client, uint16_t ship) {
    const BoatState* boat = findBoat(client.boats(), ship);
    if (!boat) return "the ship";
    const auto fitted = std::ranges::find(client.ships(), ship, &FittedBoat::boat);
    if (fitted != client.ships().end() && !fitted->title.empty()) return "the " + fitted->title;
    const std::string& owner = client.ownerOf(ship);
    return (owner.empty() ? "the" : owner == client.name() ? "your" : owned(owner)) + " " + boat->spec().name;
}

std::string townTitle(const GameClient& client, const Homestead& land) {
    return (land.founder.empty() ? "the" : land.founder == client.name() ? "your" : owned(land.founder)) + " " + uncapital(stageInfo(land.stage).name);
}

void drawNameTags(Ui& ui, const GameClient& client, const FlyCamera& camera) {
    Canvas& draw = ui.canvas;
    const glm::vec2 size = ui.screen();
    const glm::mat4 viewProj = camera.projection(size.x / size.y) * camera.view();
    const auto onScreen = [&](glm::vec3 p) -> std::optional<glm::vec2> {
        const glm::vec4 clip = viewProj * glm::vec4(p, 1.0f);
        if (clip.w < 0.3f) return std::nullopt;
        return glm::vec2{(clip.x / clip.w * 0.5f + 0.5f) * size.x, (0.5f + clip.y / clip.w * 0.5f) * size.y};
    };
    const PlayerState& self = client.self();
    const glm::vec3 here = worldPose(self, client.boats()).position;
    const auto text = [&](glm::vec2 at, const std::string& words, float high, Color color, float shown) {
        draw.text(at, words, {.size = high, .color = fade(color, shown), .align = 0.5f, .outline = 1.5f, .outlineColor = kIron});
    };

    const size_t players = playersHere(client);
    for (const BoatState& b : client.boats()) {
        const std::string& owner = client.ownerOf(b.id);
        if (owner.empty() || b.id == self.boat || (owner == client.name() && players == 1)) continue;
        const float distance = glm::length(b.position - here);
        const auto at = onScreen(b.position + glm::vec3(0.0f, 8.0f + 0.35f * boatModel(b.type).halfLength, 0.0f));
        if (!at || distance > kShipTag) continue;
        const float shown = std::min(1.0f, 4.0f * (1.0f - distance / kShipTag));
        text(*at, capital(shipTitle(client, b.id)), 18.0f, b.id == self.ship ? kMate : kOther, 0.85f * shown);
    }

    // The nearest keep their place; those behind them, on a far deck for example, go above
    struct Tag {
        glm::vec2 at;
        float distance;
        const PlayerSnapshot* who;
        bool mate;
    };
    std::vector<Tag> tags;
    for (const PlayerSnapshot& p : client.others()) {
        const glm::vec3 feet = worldPose(p.state, client.boats()).position;
        const float distance = glm::length(feet - here);
        const bool mate = player(p.id) && client.shipmate(p);
        if (!mate && distance > kNear) continue;
        if (const auto at = onScreen(tagOver(client, p, feet))) tags.push_back({*at, distance, &p, mate});
    }
    std::ranges::sort(tags, {}, &Tag::distance);
    std::vector<Rect> taken;
    for (Tag& t : tags) {
        const bool far = t.mate && t.distance > kDistance, crew = !t.mate && player(t.who->id) && t.who->state.ship;
        const std::string second = far ? t.distance < 1000.0f ? std::format("{:.0f} m", 10.0 * std::round(static_cast<double>(t.distance) / 10.0)) : std::format("{:.1f} km", static_cast<double>(t.distance) / 1000.0)
                                 : crew ? "sails on " + shipTitle(client, t.who->state.ship) : "";
        const float high = second.empty() ? 20.0f : 36.0f, half = 0.5f * std::max(draw.measure(t.who->name, {.size = 19.0f}).x, second.empty() ? 0.0f : draw.measure(second, {.size = 15.0f}).x) + 3.0f;
        const auto box = [&] { return Rect{{t.at.x - half, t.at.y - high + 10.0f}, {t.at.x + half, t.at.y + 10.0f}}; };
        for (int tries = 0; tries < 16; ++tries) {
            const Rect b = box();
            const auto in = std::ranges::find_if(taken, [&](const Rect& o) { return b.lo.x < o.hi.x && o.lo.x < b.hi.x && b.lo.y < o.hi.y && o.lo.y < b.hi.y; });
            if (in == taken.end()) break;
            t.at.y = in->lo.y - 10.5f;
        }
        taken.push_back(box());
        const float shown = t.mate ? 1.0f : std::min(1.0f, 3.0f * (1.0f - t.distance / kNear) + 0.1f);
        const Color color = t.mate ? kMate : kOther;
        text(second.empty() ? t.at : t.at - glm::vec2(0.0f, 16.0f), t.who->name, 19.0f, color, shown);
        if (!second.empty()) text(t.at, second, 15.0f, color, 0.85f * shown);
    }
}

} // namespace game
