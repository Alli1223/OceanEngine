#include "LookoutHud.hpp"

#include "Belt.hpp"
#include "HudText.hpp"
#include "Wayfinding.hpp"

#include <engine/items/ItemType.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/Scatter.hpp>
#include <engine/world/WorldColliders.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {

constexpr float kLowest = 2.5f, kHighest = 9.0f; // magnification

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }

struct Look {
    const char *call, *name; // shouted; written at the mark
    Color color;
    float height;            // of the mark above the sea, metres
};
const Look& lookOf(SightKind kind) {
    static const std::array<Look, static_cast<size_t>(SightKind::Count)> looks{{
        {"Over there!", "Look here", Color(255, 244, 214, 235), 3.0f},
        {"Land ho!", "Land", Color(255, 226, 150, 240), 45.0f},
        {"Sail ho!", "A ship", Color(255, 226, 150, 240), 27.0f},
        {"Storm ahead!", "Storm", Color(255, 160, 130, 240), 110.0f},
        {"Fog bank!", "Fog", Color(205, 216, 220, 240), 50.0f},
        {"There she blows!", "Whales", Color(160, 224, 236, 240), 7.0f},
        {"Wreck below!", "A wreck", Color(255, 226, 150, 240), 5.0f},
    }};
    return looks[std::min(static_cast<size_t>(kind), looks.size() - 1)];
}

std::string listed(const std::vector<std::string>& words) { // a, b and c
    std::string all;
    for (size_t i = 0; i < words.size(); ++i) all += (i == 0 ? "" : i + 1 == words.size() ? " and " : ", ") + words[i];
    return all;
}

// What there is to see on an island that is close enough.
std::vector<std::string> describe(const GameClient& client, const Island& island) {
    const float across = 2.0f * island.radius;
    const char* size = across < 220.0f ? "small" : across < 420.0f ? "fair-sized" : across < 960.0f ? "large" : "huge";
    constexpr std::array kCovers{"bare", "grassy", "wooded", "densely wooded"};
    std::vector<std::string> lines{islandName(*client.world(), island), std::format("A {}, {} island, {} across", size, kCovers[std::min(static_cast<size_t>(island.cover), kCovers.size() - 1)], distanceText(across))};
    std::vector<std::string> marks;
    if (island.village) marks.push_back(std::format("a {} of {} houses", island.town().name, island.houses));
    if (island.village) marks.push_back(island.town().pier == PierKind::Grand ? "a grand pier" : "a pier");
    if (const WorldColliders* colliders = client.colliders()) {
        if (const auto layout = colliders->layoutSoon(island)) {
            const auto has = [&](PropKind kind) { return std::ranges::any_of(layout->props, [&](const PlacedProp& p) { return p.kind == kind; }); };
            for (const auto& [kind, name] : {std::pair(PropKind::Windmill, "a windmill"), std::pair(PropKind::Lighthouse, "a lighthouse"), std::pair(PropKind::Smithy, "a smithy"), std::pair(PropKind::StandingStone, "standing stones"), std::pair(PropKind::Statue, "a statue"), std::pair(PropKind::Tent, "a camp")})
                if (has(kind)) marks.push_back(name);
        }
    }
    std::string text = listed(marks);
    if (!island.village) text = marks.empty() ? "nobody lives there" : "nobody lives there, but there is " + text;
    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    lines.push_back(text);
    return lines;
}

} // namespace

std::vector<std::string> traderReport(const GameClient& client, const BoatState& boat) {
    const Trading& t = boat.trading;
    const auto island = client.world()->islandInCell(t.cellX, t.cellZ);
    const std::string there = island ? islandName(*client.world(), *island) : "another island";
    std::string goods = t.good > 0 && t.good <= itemTypes().size() ? itemTypes()[t.good - 1u].name : "";
    if (goods.starts_with("a ")) goods = goods.substr(2);
    std::string doing;
    switch (t.task) {
    case TradeTask::Unloading: doing = "Unloading"; break;
    case TradeTask::Clearing:
    case TradeTask::Stocking: doing = "Between two cargoes"; break;
    case TradeTask::Loading: doing = "Loading"; break;
    case TradeTask::Ready: doing = "Ready to sail for " + there; break;
    case TradeTask::Leaving: doing = "Putting to sea for " + there; break;
    case TradeTask::Waiting: doing = "Waiting for a place at the pier of " + there; break;
    case TradeTask::Entering: doing = "Coming in to " + there; break;
    default: doing = "Bound for " + there; break;
    }
    std::vector<std::string> lines{std::format("Trading {}", boat.spec().family), doing};
    if (!goods.empty() && t.aboard >= 0.5f) lines.push_back(std::format("Cargo: {} x {}", std::lround(t.aboard), goods));
    return lines;
}

void Spyglass::update(bool wanted, float scroll, float dt) {
    m_raised = std::clamp(m_raised + (wanted ? dt : -dt) / 0.22f, 0.0f, 1.0f);
    if (wanted) m_power = std::clamp(m_power * std::pow(1.15f, scroll), kLowest, kHighest);
}

float Spyglass::fovY(float ordinary) const { return 2.0f * std::atan(std::tan(0.5f * ordinary) / magnification()); }

WorldFocus Spyglass::focus(const FlyCamera& camera, float aspect, bool aloft, float dt) {
    m_since = m_raised > 0.0f ? 0.0f : m_since + dt;
    if (m_raised > 0.0f) {
        const glm::vec2 way = flat(camera.forward());
        if (glm::length(way) > 1e-3f) m_last.direction = glm::normalize(way);
        m_last.halfAngle = std::atan(std::tan(0.5f * camera.fovY()) * aspect) + 0.04f;
        m_last.zoom = m_power;
        m_last.furthest = kFurthest;
    } else if (m_since > 8.0f) {
        m_last.zoom = 1.0f;
        m_last.halfAngle = 0.0f;
    }
    m_reach += ((aloft ? 1.35f : 1.0f) - m_reach) * (1.0f - std::exp(-0.7f * dt));
    m_last.reach = m_reach;
    return m_last;
}

const char* sightCall(SightKind kind) { return lookOf(kind).call; }

const char* relativeBearing(float angle) {
    constexpr std::array kWords{"dead ahead", "off the starboard bow", "on the starboard beam", "off the starboard quarter", "astern", "off the port quarter", "on the port beam", "off the port bow"};
    return kWords[static_cast<size_t>(std::lround(angle / glm::quarter_pi<float>()) + 16) % 8];
}

std::string sightMessage(const GameClient& client, const Sighting& s, const std::string& who) {
    std::string text = std::format("{}: \"{}\"  ", who, sightCall(s.kind));
    if (s.kind == SightKind::Land && s.clear)
        if (const auto island = client.world()->nearestIsland(s.position, 1.0f)) text += islandName(*client.world(), *island) + ", ";
    const PlayerState& self = client.predicted();
    const BoatState* ship = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    const glm::vec2 way = s.position - flat(ship ? ship->position : self.position);
    return text + (ship ? relativeBearing(bearing(way) - bearing({std::sin(ship->heading()), std::cos(ship->heading())})) : std::string("to the ") + compassPoint(bearing(way)));
}

void LookoutHud::draw(Ui& ui, const GameClient& client, const FlyCamera& camera, const Spyglass& glass) {
    if (!client.playing() || !client.simulation() || !client.sea()) return;
    if (glass.raised() > 0.0f) drawGlass(ui, client, camera, glass.raised());
    drawSightings(ui, client, camera);
}

void LookoutHud::drawGlass(Ui& ui, const GameClient& client, const FlyCamera& camera, float raised) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen(), centre{0.5f * screen.x, 0.5f * screen.y};
    const float open = 0.44f * screen.y, corner = std::hypot(centre.x, centre.y);
    const float r = glm::mix(1.15f * corner, open, std::sqrt(raised));
    // Dark all round, softer towards the picture, with a brass edge
    draw.ring(centre, r + 0.5f * corner, {8, 5, 3}, corner);
    for (int i = 0; i < 10; ++i) draw.ring(centre, r - 1.0f - 3.0f * static_cast<float>(i), {8, 5, 3, 150 - 15 * i}, 3.6f);
    draw.ring(centre, r + 7.0f, {92, 56, 18}, 16.0f);
    draw.ring(centre, r + 9.0f, {168, 112, 40}, 6.0f);
    draw.ring(centre, r + 10.0f, {236, 190, 104}, 2.0f);
    draw.ring(centre, r + 0.5f, {30, 16, 6}, 2.5f);
    if (raised < 0.95f) return;

    const PlayerState& self = client.predicted();
    const Sight sight = lookOut(camera.position(), camera.forward(), true, self.boat, client.boats(), *client.world(), *client.sea());
    std::vector<std::string> lines;
    const std::string where = std::format("{} to the {}", distanceText(sight.distance), compassPoint(bearing(sight.position - flat(camera.position()))));
    switch (sight.kind) {
    case SightKind::Land:
        if (sight.clear && sight.island) lines = describe(client, *sight.island);
        else lines = {"Land", "Too far off to make out. One sees further from the crow's nest"};
        break;
    case SightKind::Ship:
        if (const BoatState* boat = findBoat(client.boats(), sight.boat)) {
            const bool anchored = boat->holding, sailing = glm::length(flat(boat->velocity)) > 1.0f;
            lines = {boat->spec().name, linesTied(*boat) > 0 ? "Moored" : anchored ? "Lying at anchor" : sailing ? "Under way" : "Drifting"};
            if (isTrader(boat->id)) lines = traderReport(client, *boat);
        }
        break;
    case SightKind::Storm: lines = {"A storm", sight.distance < 900.0f ? "Close: high waves and gales" : "High waves and gales"}; break;
    case SightKind::Fog: lines = {"A bank of fog"}; break;
    case SightKind::Whales:
        if (sight.pod) {
            std::string name = creatureName(sight.pod->kind, sight.pod->members > 1);
            if (sight.pod->members > 1) name = std::format("{} {}", sight.pod->members, name);
            name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
            lines = {name, "Coming up to breathe"};
        }
        break;
    case SightKind::Wreck: lines = {"A wreck", "On the bottom: dive for it"}; break;
    case SightKind::Spot:
    case SightKind::Count: return;
    }
    lines.push_back(where);
    // On a label under the picture
    float wide = 0.0f;
    const auto styleOf = [](size_t i) { return i == 0 ? TextStyle{.size = 28.0f, .color = kInk, .face = Face::Title, .align = 0.5f} : TextStyle{.size = 18.0f, .color = kInk, .align = 0.5f}; };
    for (size_t i = 0; i < lines.size(); ++i) wide = std::max(wide, draw.measure(lines[i], styleOf(i)).x);
    const float high = 40.0f + 24.0f * static_cast<float>(lines.size() - 1) + 14.0f;
    const Rect label = Rect::around({centre.x, std::min(centre.y + 0.74f * r, screen.y - 0.5f * high - 142.0f - kBeltRoom)}, {wide + 52.0f, high});
    sheet(draw, label, 8.0f, 3.0f, 0.94f);
    float y = label.lo.y + 25.0f;
    for (size_t i = 0; i < lines.size(); ++i) {
        draw.text({centre.x, y}, lines[i], styleOf(i));
        y += i == 0 ? 29.0f : 24.0f;
    }
}

void LookoutHud::drawSightings(Ui& ui, const GameClient& client, const FlyCamera& camera) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const glm::mat4 view = camera.view(), projection = camera.projection(screen.x / screen.y);
    const glm::vec2 here = flat(camera.position());
    const double now = client.adventure().time;
    for (const Sighting& s : client.adventure().sightings) {
        const Look& look = lookOf(s.kind);
        const float left = static_cast<float>(s.until - now);
        const std::optional<Island> island = s.kind == SightKind::Land ? client.world()->nearestIsland(s.position, 1.0f) : std::nullopt;
        const float away = glm::length(s.position - here) - (island ? island->radius : 0.0f);
        if (left <= 0.0f || (island && away < 60.0f)) continue; // they are there
        const float alpha = std::min(left / 4.0f, 1.0f);
        const glm::vec3 seen{view * glm::vec4(s.position.x, look.height, s.position.y, 1.0f)};
        // Off the screen it waits at the edge, on the side to turn to
        const float half = 0.5f * screen.x - 70.0f;
        glm::vec2 at;
        int turn = 0;
        if (seen.z < -1.0f) {
            const glm::vec4 clip = projection * glm::vec4(seen, 1.0f);
            at = {(clip.x / clip.w) * 0.5f * screen.x, (clip.y / clip.w) * 0.5f * screen.y};
            turn = at.x > half ? 1 : at.x < -half ? -1 : 0;
        } else {
            turn = seen.x > 0.0f ? 1 : -1;
            at = {0.0f, 0.0f};
        }
        if (turn) at.x = static_cast<float>(turn) * half;
        const glm::vec2 p{0.5f * screen.x + at.x, std::clamp(0.5f * screen.y + at.y, 0.14f * screen.y, 0.70f * screen.y)};
        const Color color = fade(look.color, alpha), dark = fade(Color(0, 0, 0, 150), alpha);
        if (turn) {
            const float d = static_cast<float>(turn);
            draw.triangle({p.x + 23.0f * d, p.y}, {p.x + 6.0f * d, p.y - 11.0f}, {p.x + 6.0f * d, p.y + 11.0f}, dark);
            draw.triangle({p.x + 20.0f * d, p.y}, {p.x + 7.0f * d, p.y - 8.0f}, {p.x + 7.0f * d, p.y + 8.0f}, color);
        } else {
            draw.triangle({p.x - 10.0f, p.y - 16.0f}, {p.x + 10.0f, p.y - 16.0f}, {p.x, p.y + 1.0f}, dark);
            draw.triangle({p.x - 7.0f, p.y - 14.0f}, {p.x + 7.0f, p.y - 14.0f}, {p.x, p.y - 2.0f}, color);
        }
        const std::string name = island && s.clear ? islandName(*client.world(), *island) : look.name;
        const float x = p.x - 10.0f * static_cast<float>(turn), align = turn > 0 ? 1.0f : turn < 0 ? 0.0f : 0.5f;
        hudText(draw, {x, p.y - (turn ? 24.0f : 48.0f)}, color, name, 1.05f, align);
        hudText(draw, {x, p.y - (turn ? -24.0f : 29.0f)}, fade(color, 0.9f), distanceText(std::max(away, 0.0f)), 0.85f, align);
    }
}

} // namespace game
