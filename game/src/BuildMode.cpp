#include "BuildMode.hpp"

#include <engine/homestead/HarbourPlan.hpp>
#include <engine/homestead/Homesteads.hpp>
#include <engine/homestead/Office.hpp>
#include <engine/homestead/Town.hpp>
#include <engine/world/HouseType.hpp>
#include <engine/world/IslandName.hpp>
#include <engine/world/WorldColliders.hpp>

#include <GLFW/glfw3.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>

namespace game {

using namespace ocean;

namespace {
constexpr float kStep = glm::pi<float>() / 12.0f; // one notch of the wheel
constexpr float kStrokes = 0.11f;                 // seconds between two strokes of a brush
constexpr Color kGood{120, 214, 190}, kBad{240, 110, 84};
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 heading(float yaw, float pitch) { return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)}; }

std::string costText(const Buildable& b) {
    std::string text;
    for (const ocean::Material& m : b.cost) text += std::format("{}{} {}", text.empty() ? "" : ", ", m.count, m.item);
    if (!b.work.empty()) text = std::format("In {} steps", b.work.size());
    if (b.gold) text += std::format("{}{} gold", text.empty() ? "" : ", ", b.gold);
    return text;
}
std::string titled(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
std::string depthText(float height) {
    if (height >= 0.0f) return std::format("{:.1f} m above the sea", static_cast<double>(height));
    return std::format("{:.1f} m deep{}", static_cast<double>(-height), height < -4.9f ? ": enough for ships" : height < -1.2f ? ": enough for a rowing boat" : "");
}
} // namespace

void BuildMode::openPlans(const GameClient& client, const FlyCamera&, float) {
    const Homestead* land = client.homestead();
    if (!land || land->pieces.empty()) return;
    m_state = State::Create;
    m_kind.reset(), m_piece = 0, m_plans.clear(), m_orders.clear(), m_last.reset(), m_patience = 0.0f, m_noteAge = 99.0f;
    m_wasDown = true; // the click that opened it does nothing else
    // From behind and above the office, looking out to sea over the yard
    const Built& office = land->pieces.front();
    m_yaw = office.yaw + 0.35f, m_pitch = -0.62f;
    m_eye = office.position + glm::vec3(0.0f, 4.0f, 0.0f) - 27.0f * heading(m_yaw, m_pitch);
}

void BuildMode::close() {
    m_state = State::Closed;
    m_kind.reset(), m_piece = 0, m_plans.clear(), m_forced.reset();
}
bool BuildMode::letGo() {
    if (m_state != State::Create || (!m_kind && !m_piece)) return false;
    m_kind.reset(), m_piece = 0;
    return true;
}
void BuildMode::choose(std::string_view what) {
    const uint16_t kind = buildableIndex(what);
    if (kind == kNoBuildable) return;
    m_tool = Tool::Build, m_kind = kind, m_group = static_cast<size_t>(buildables()[kind].group);
}

std::optional<LandOrder> BuildMode::take() {
    if (m_orders.empty()) return std::nullopt;
    const LandOrder first = m_orders.front();
    m_orders.erase(m_orders.begin());
    return first;
}

void BuildMode::fly(Input& input, FlyCamera& camera, const GameClient& client, float dt) {
    const bool looking = input.rawMouseDown(GLFW_MOUSE_BUTTON_RIGHT) && (!m_overUi || input.cursorCaptured());
    input.setCursorCaptured(looking);
    if (looking) {
        const glm::vec2 d = input.mouseDelta() * 0.0032f;
        m_yaw = std::remainder(m_yaw - d.x, glm::two_pi<float>());
        m_pitch = std::clamp(m_pitch - d.y, -1.5f, 0.9f);
    }
    const auto axis = [&](int up, int down) { return (input.keyDown(up) ? 1.0f : 0.0f) - (input.keyDown(down) ? 1.0f : 0.0f); };
    const float ahead = axis(GLFW_KEY_W, GLFW_KEY_S), right = axis(GLFW_KEY_D, GLFW_KEY_A), up = axis(GLFW_KEY_SPACE, GLFW_KEY_LEFT_CONTROL);
    const Homestead* land = client.homestead();
    const auto island = land ? client.world()->islandInCell(land->cellX, land->cellZ) : std::nullopt;
    if (!island) return;
    const float ground = std::max(client.world()->height(flat(m_eye)), 0.0f);
    const float speed = (4.0f + 0.55f * std::clamp(m_eye.y - ground, 0.0f, 45.0f)) * (input.keyDown(GLFW_KEY_LEFT_SHIFT) ? 2.4f : 1.0f); // faster from high up
    m_eye += dt * speed * (ahead * glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) + right * glm::vec3(-std::cos(m_yaw), 0.0f, std::sin(m_yaw)) + up * glm::vec3(0.0f, 0.8f, 0.0f));
    const float reach = 1.5f * island->radius + 70.0f;
    if (const glm::vec2 off = flat(m_eye) - island->center; glm::length(off) > reach) {
        const glm::vec2 p = island->center + off * (reach / glm::length(off));
        m_eye.x = p.x, m_eye.z = p.y;
    }
    m_eye.y = std::clamp(m_eye.y, std::max(client.world()->height(flat(m_eye)), 0.0f) + 0.9f, 140.0f);
    camera.lookAt(m_eye, m_eye + heading(m_yaw, m_pitch));
}

// The first thing the pointer meets: the ground, or whatever people can stand on
std::optional<glm::vec3> BuildMode::pointed(const Ui& ui, const FlyCamera& camera, const GameClient& client, float low, bool floors) const {
    if (m_forced) return m_forced;
    const Homestead* land = client.homestead();
    if (!ui.mouse() || !land) return std::nullopt;
    const Ray ray = camera.screenRay(*ui.mouse(), ui.screen());
    const auto surface = [&](glm::vec3 p) { return std::max(floors ? floorAt(*land, *client.world(), flat(p)) : client.world()->height(flat(p)), low); };
    float t = 0.0f, before = 0.0f;
    for (int i = 0; i < 240 && t < 320.0f; ++i) {
        const glm::vec3 p = ray.origin + t * ray.direction;
        const float over = p.y - surface(p);
        if (over <= 0.0f) {
            float a = before, b = t;
            for (int k = 0; k < 8; ++k) {
                const float c = 0.5f * (a + b);
                const glm::vec3 q = ray.origin + c * ray.direction;
                (q.y > surface(q) ? a : b) = c;
            }
            const glm::vec3 q = ray.origin + b * ray.direction;
            return glm::vec3(q.x, surface(q), q.z);
        }
        before = t, t += std::clamp(0.45f * over, 0.12f, 6.0f);
    }
    return std::nullopt;
}

const Built* BuildMode::pieceAt(const Ui& ui, const FlyCamera& camera, const Homestead& land) const {
    if (!ui.mouse()) return nullptr;
    const Ray ray = camera.screenRay(*ui.mouse(), ui.screen());
    const Built* best = nullptr;
    float nearest = 320.0f;
    for (const Built& b : land.pieces) {
        const Buildable& s = b.spec();
        const float c = std::cos(b.yaw), n = std::sin(b.yaw);
        const auto local = [&](glm::vec3 p) { return glm::vec3(c * p.x - n * p.z, p.y, n * p.x + c * p.z); };
        const glm::vec3 from = local(ray.origin - b.position) - glm::vec3(0.0f, 0.0f, s.ahead), way = local(ray.direction);
        const glm::vec3 lo{-s.half.x - 0.1f, -0.4f, -s.half.y - 0.1f}, hi{s.half.x + 0.1f, std::max(s.height, 0.15f), s.half.y + 0.1f};
        const glm::vec3 a = (lo - from) / way, d = (hi - from) / way, in = glm::min(a, d), out = glm::max(a, d);
        const float enter = std::max({in.x, in.y, in.z}), leave = std::min({out.x, out.y, out.z});
        if (enter > leave || leave < 0.0f || enter < 0.0f || enter > nearest) continue; // inside a house one means what is in it
        nearest = enter, best = &b;
    }
    return best;
}

void BuildMode::update(Input& input, const Ui& ui, FlyCamera& camera, const GameClient& client, float dt) {
    const Homestead* land = client.homestead();
    if (!land || land->pieces.empty() || glm::length(flat(client.predicted().position) - flat(planTable(land->pieces.front()))) > kOfficeReach) return close();
    m_noteAge += dt, m_sinceStroke += dt, m_patience -= dt;
    if (land->revision != m_waiting) m_patience = std::min(m_patience, 0.0f);
    m_overUi = ui.mouse() && std::ranges::any_of(m_covered, [&](const Rect& r) { return r.contains(*ui.mouse()); });
    fly(input, camera, client, dt);

    const WorldGenerator& world = *client.world();
    const auto island = world.islandInCell(land->cellX, land->cellZ);
    if (!island) return;
    for (int i = 0; i < static_cast<int>(Tool::Count); ++i)
        if (input.keyPressed(GLFW_KEY_1 + i)) m_tool = static_cast<Tool>(i), m_kind.reset(), m_piece = 0;
    const bool down = input.rawMouseDown(GLFW_MOUSE_BUTTON_LEFT) && !m_overUi, pressed = down && !m_wasDown;
    m_wasDown = input.rawMouseDown(GLFW_MOUSE_BUTTON_LEFT);
    if (!down) m_last.reset();
    const float notches = (m_overUi ? 0.0f : input.scrollDelta()) + (input.keyPressed(GLFW_KEY_R) ? 1.0f : 0.0f) - (input.keyPressed(GLFW_KEY_Q) ? 1.0f : 0.0f);
    m_plans.clear(), m_at.reset(), m_tree.reset(), m_under = 0;
    if ((m_overUi && !m_forced) || input.cursorCaptured()) return;

    if (m_tool == Tool::Land) {
        m_radius = std::clamp(m_radius + notches, kLeastBrush, kLargestBrush);
        m_at = pointed(ui, camera, client, 0.0f, false);
        if (!m_at) return;
        m_deep = world.height(flat(*m_at));
        if (pressed) m_level = std::max(m_deep, kBrushDepth);
        if (down && m_sinceStroke >= kStrokes) {
            m_sinceStroke = 0.0f;
            m_orders.push_back({.order = orderFor(Order::Landscape, static_cast<uint8_t>(m_brush | static_cast<size_t>(std::lround(m_radius)) << 4)), .mark = flat(*m_at), .height = m_level});
        }
        return;
    }
    if (m_tool == Tool::Clear) {
        m_at = pointed(ui, camera, client, 0.0f, false);
        if (!m_at || !client.colliders()) return;
        std::vector<Felled> near;
        client.colliders()->gatherRaw(flat(*m_at), 2.5f, near);
        const auto gone = world.edits().felled();
        std::erase_if(near, [&](const Felled& f) { return gone->contains(f.key()); });
        if (const auto best = std::ranges::min_element(near, {}, [&](const Felled& f) { return glm::length(f.at - flat(*m_at)); }); best != near.end()) m_tree = *best;
        if (m_tree && pressed) m_orders.push_back({.order = orderFor(Order::ClearTree, 0), .mark = m_tree->at});
        return;
    }
    if (m_tool == Tool::TakeDown || (m_tool == Tool::Move && !m_piece)) {
        const Built* b = pieceAt(ui, camera, *land);
        if (!b || b->spec().fixed) return;
        m_under = b->id;
        if (!pressed) return;
        if (m_tool == Tool::TakeDown) m_orders.push_back({.order = orderFor(Order::TakeDown, 0), .extra = b->id});
        else m_piece = b->id, m_turned = b->yaw;
        return;
    }

    // --- Something in hand, new or not
    const Built* moved = m_tool == Tool::Move ? land->find(m_piece) : nullptr;
    if (m_tool == Tool::Move && !moved) return void(m_piece = 0);
    if (!moved && !m_kind) return;
    const uint16_t kind = moved ? moved->kind : *m_kind;
    const Buildable& b = buildables()[kind];
    m_turned = std::remainder(m_turned + notches * kStep, glm::two_pi<float>());
    m_at = pointed(ui, camera, client, b.footing == Footing::Deck ? kPierDeck : 0.0f, b.footing == Footing::Floor);
    if (!m_at) return;
    if (b.plan) { // a whole harbour
        const glm::vec2 p = flat(*m_at);
        const PlannedHarbour all = plannedHarbour(*land, world, *island, *b.plan, {{p.x, 0.0f, p.y}, seaward(world, p) + m_turned});
        const Obstacle o = !opened(*land, b) ? Obstacle::NotYet : all.obstacle != Obstacle::None ? all.obstacle : affordable(*land, client.adventure().gold, all.price);
        for (const Built& part : all.parts) m_plans.push_back({.kind = part.kind, .site = part.site(), .obstacle = o});
        if (!pressed || m_patience > 0.0f) return;
        if (o != Obstacle::None) return say(obstacleText(o));
        m_orders.push_back({.order = orderFor(Order::Build, 0), .mark = flat(all.site.position), .height = 0.0f, .angle = all.site.yaw, .extra = kind});
        m_waiting = land->revision, m_patience = 0.7f;
        m_kind.reset();
        return;
    }
    Homestead others = *land; // it does not stand in its own way
    if (moved) std::erase_if(others.pieces, [&](const Built& o) { return o.id == m_piece || standsOn(o, *moved); });
    glm::vec2 at = flat(*m_at);
    const Built* before = m_last && b.path && !others.pieces.empty() ? &others.pieces.back() : nullptr;
    if (before && before->spec().path && glm::length(flat(before->position) - *m_last) < 0.7f) { // on from the end of the last one that is nearer
        const glm::vec2 half = glm::vec2(std::sin(before->yaw), std::cos(before->yaw)) * before->spec().half.y, middle = flat(before->position);
        const glm::vec2 end = glm::length(at - middle - half) < glm::length(at - middle + half) ? middle + half : middle - half, way = at - end;
        if (glm::length(way) < 0.98f * b.step) return;
        m_turned = std::atan2(way.x, way.y), at = end + way * (0.5f * b.step / glm::length(way));
    } else if (m_last && b.step > 0.0f) { // in a row, end to end, whichever way they draw
        const glm::vec2 way = at - *m_last;
        if (glm::length(way) < 0.98f * b.step) return;
        if (b.footing != Footing::Deck) m_turned = std::atan2(way.x, way.y), at = *m_last + way * (b.step / glm::length(way));
    }
    Plan plan{.kind = kind, .site = settled(others, world, b, {{at.x, 0.0f, at.y}, m_turned}, m_at->y), .floor = m_at->y};
    plan.obstacle = roomFor(others, world, *island, b, plan.site);
    if (plan.obstacle == Obstacle::None && !moved) plan.obstacle = opened(*land, b) ? affordable(*land, client.adventure().gold, b) : Obstacle::NotYet;
    m_plans.push_back(plan);
    const bool again = down && m_last && b.step > 0.0f;
    if ((!pressed && !again) || m_patience > 0.0f) return;
    if (plan.obstacle != Obstacle::None) {
        if (pressed) say(obstacleText(plan.obstacle));
        return;
    }
    m_orders.push_back({.order = orderFor(moved ? Order::MovePiece : Order::Build, 0), .mark = flat(plan.site.position), .height = plan.floor, .angle = plan.site.yaw, .extra = moved ? m_piece : kind});
    m_last = flat(plan.site.position), m_waiting = land->revision, m_patience = 0.7f;
    if (moved) m_piece = 0;
    if (!moved && b.furniture() && !input.keyDown(GLFW_KEY_LEFT_SHIFT)) m_kind.reset(); // one is usually enough
}

void BuildMode::update(const Input& input, const FlyCamera& camera, const GameClient& client) {
    const PlayerState& self = client.predicted();
    const WorldGenerator& world = *client.world();
    const auto island = world.nearestIsland(flat(self.position), 40.0f);
    m_plans.clear();
    if (self.boat || self.mode != PlayerMode::Walk || !island || !claimable(world, *island) || homesteadAt(client.homesteads(), island->cellX, island->cellZ)) return close();
    m_noteAge += 0.016f;
    m_turned += kStep * ((input.scrollDelta()) + (input.keyPressed(GLFW_KEY_R) ? 1.0f : 0.0f) - (input.keyPressed(GLFW_KEY_Q) ? 1.0f : 0.0f));
    const glm::vec3 f = camera.forward();
    const float yaw = std::atan2(f.x, f.z);
    const float far = std::clamp(f.y > -0.08f ? 26.0f : 1.6f / -std::min(f.y, -0.05f), 12.0f, 26.0f);
    const glm::vec2 at = flat(self.position) + far * glm::normalize(glm::vec2(f.x, f.z));
    const float turned = yaw + glm::pi<float>() + m_turned; // its door towards them
    const Obstacle o = roomToSettle(world, *island, at, turned);
    const std::vector<Built> pieces = firstPieces(at, turned);
    float height = 0.0f; // all at one, as they will be
    for (const Built& p : pieces) height += levelFor(world, p.spec(), p.site()) / static_cast<float>(pieces.size());
    for (const Built& p : pieces) {
        Plan plan{.kind = p.kind, .site = p.site(), .obstacle = o};
        plan.site.position.y = height;
        m_plans.push_back(plan);
    }
    if (input.mousePressed(GLFW_MOUSE_BUTTON_LEFT)) {
        if (o != Obstacle::None) say(obstacleText(o));
        else if (client.adventure().gold < claimPrice(*island)) say("There is not enough gold for that");
        else m_orders.push_back({.order = orderFor(Order::ClaimIsland, 0), .mark = at, .angle = turned});
    }
}

void BuildMode::show(ItemView& view, const GameClient& client) const {
    const PlayerState& self = client.predicted();
    const WorldGenerator& world = *client.world();
    const Homestead* land = client.homestead();
    const auto island = land ? world.islandInCell(land->cellX, land->cellZ) : world.nearestIsland(flat(self.position), 40.0f);
    if (!island) return;
    for (const Plan& p : m_plans) view.plan(buildables()[p.kind], p.site, p.obstacle == Obstacle::None, world, *island);
    if (const Built* b = land && m_under ? land->find(m_under) : nullptr) {
        Site s = b->site();
        if (b->spec().footing == Footing::Ground) s.position.y = world.height(flat(s.position));
        view.plan(b->spec(), s, m_tool != Tool::TakeDown, world, *island, 1.012f);
    }
}

// -------------------------------------------------------------------------------------------------

void BuildMode::ring(Ui& ui, const FlyCamera& camera, const GameClient& client, glm::vec3 middle, float radius, Color color) const {
    const glm::vec2 size = ui.screen();
    const glm::mat4 all = camera.projection(size.x / size.y) * camera.view();
    std::vector<glm::vec2> line;
    const auto flush = [&] {
        if (line.size() > 1) ui.canvas.polyline(line, fade(kIron, 0.55f), 5.0f), ui.canvas.polyline(line, color, 2.6f);
        line.clear();
    };
    for (int i = 0; i <= 48; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 48.0f;
        const glm::vec2 p = flat(middle) + radius * glm::vec2(std::cos(a), std::sin(a));
        const glm::vec4 clip = all * glm::vec4(p.x, std::max(client.world()->height(p), 0.0f) + 0.08f, p.y, 1.0f);
        if (clip.w < 0.1f) flush();
        else line.push_back({(clip.x / clip.w * 0.5f + 0.5f) * size.x, (clip.y / clip.w * 0.5f + 0.5f) * size.y});
    }
    flush();
}

// What the yard has for all this, along the top
void BuildMode::stores(Ui& ui, const GameClient& client, const Homestead& land) {
    Canvas& draw = ui.canvas;
    const Buildable* b = m_kind ? &buildables()[*m_kind] : nullptr;
    const TextStyle style{.size = 22.0f, .color = kCream, .shadow = 0.8f};
    struct Entry {
        std::string text;
        Color color;
    };
    std::vector<Entry> entries;
    for (const char* id : {"timber", "stone", "iron"}) {
        const int have = land.stocked(itemType(id));
        int need = 0;
        if (b)
            for (const ocean::Material& m : b->cost)
                if (m.item == id) need = m.count;
        entries.push_back({need ? std::format("{}  {} / {}", titled(id), need, have) : std::format("{}  {}", titled(id), have), need > have ? kBad : need ? kGold : kCream});
    }
    float wide = 150.0f;
    for (const Entry& e : entries) wide += draw.measure(e.text, style).x + 34.0f;
    const Rect bar = Rect::around({0.5f * (ui.screen().x + 400.0f), 34.0f}, {wide, 42.0f});
    draw.shadow(bar, 9.0f, 10.0f, 0.45f);
    draw.surface(bar, {.material = Material::Wood, .fill = kDarkWood, .radius = 9.0f, .border = 1.8f, .edge = kIron, .seed = 3.0f});
    float x = bar.lo.x + 22.0f;
    for (const Entry& e : entries) {
        draw.text({x, bar.centre().y}, e.text, {.size = style.size, .color = e.color, .shadow = 0.8f});
        x += draw.measure(e.text, style).x + 34.0f;
    }
    goldTag(draw, {bar.hi.x - 16.0f, bar.centre().y}, client.adventure().gold, 23.0f, b && b->gold > client.adventure().gold ? kBad : kGold);
    m_covered.push_back(bar);
}

void BuildMode::palette(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    const uint32_t gold = client.adventure().gold;
    // Groups, in two lines
    constexpr size_t kGroups = static_cast<size_t>(BuildGroup::Count);
    for (size_t k = 0; k < kGroups; k += 4) {
        Rect line = r.cutTop(34.0f);
        const float wide = line.width() / 4.0f;
        for (size_t i = k; i < std::min(k + 4, kGroups); ++i) {
            const Rect at = line.cutLeft(wide).inset(2.0f);
            const Ui::Response got = ui.button(ui.id(buildGroupName(static_cast<BuildGroup>(i))), at);
            if (got.clicked) m_group = i, m_kind.reset();
            const bool on = m_group == i;
            draw.surface(at, {.material = Material::Wood, .fill = on ? kWood : ocean::ui::mix(kWood, kPaper, 0.45f), .radius = 5.0f, .border = 1.5f, .edge = on ? kIron : fade(kIron, 0.6f), .seed = static_cast<float>(i), .glow = 0.6f * got.glow});
            draw.text(at.centre(), buildGroupName(static_cast<BuildGroup>(i)), {.size = 18.0f, .color = on ? kCream : kDarkWood, .align = 0.5f, .shadow = on ? 0.6f : 0.0f});
        }
    }
    r.cutTop(8.0f);
    const Rect facts = r.cutBottom(92.0f);
    r.cutBottom(6.0f);

    std::vector<uint16_t> list;
    for (size_t i = 0; i < buildables().size(); ++i)
        if (const Buildable& b = buildables()[i]; !b.fixed && static_cast<size_t>(b.group) == m_group && (land.freely || planKnown(land, b))) list.push_back(static_cast<uint16_t>(i));
    std::optional<uint16_t> over;
    {
        constexpr float kRow = 50.0f;
        const Scrolled scrolled(ui, buildGroupName(static_cast<BuildGroup>(m_group)), r, kRow * static_cast<float>(list.size()));
        Rect rows = scrolled.rows;
        for (const uint16_t kind : list) {
            const Buildable& b = buildables()[kind];
            const Ui::Scope one(ui, kind);
            const Rect row = rows.cutTop(kRow);
            if (row.hi.y < r.lo.y || row.lo.y > r.hi.y) continue;
            const Ui::Response got = ui.button(ui.id("pick"), row);
            if (got.clicked) {
                m_kind = m_kind == kind ? std::nullopt : std::optional(kind);
                if (b.plan) m_turned = 0.0f; // it turns to the sea by itself
            }
            if (got.hovered) over = kind;
            const bool on = m_kind == kind;
            if (on || got.glow > 0.01f) draw.box(row.inset(0.0f, 1.5f), {190, 124, 44, static_cast<int>(on ? 150.0f : 90.0f * got.glow)}, 6.0f, on ? 1.6f : 0.0f, kGilt);
            const bool can = affordable(land, gold, b) == Obstacle::None;
            const bool open = opened(land, b);
            draw.text({row.lo.x + 10.0f, row.lo.y + 16.0f}, titled(b.name), {.size = 20.0f, .color = open ? kInk : fade(kInk, 0.45f)});
            if (!open) {
                draw.text({row.lo.x + 10.0f, row.lo.y + 36.0f}, std::format("Once this is a {}", uncapital(stageInfo(b.stage).name)), {.size = 16.5f, .color = kGilt});
                continue;
            }
            const uint8_t own = b.furniture() ? itemType(kPieces[static_cast<size_t>(b.piece)].id) : uint8_t{0};
            const int have = b.furniture() ? land.stocked(own) : 0;
            draw.text({row.lo.x + 10.0f, row.lo.y + 36.0f}, have ? std::format("{} in the yard", have) : costText(b), {.size = 16.5f, .color = can ? kFaded : kRed});
        }
    }
    rule(draw, facts.lo.x, facts.hi.x, facts.lo.y);
    if (const auto shown = over ? over : m_kind) {
        const Buildable& b = buildables()[*shown];
        std::string more = b.about;
        if (b.produce) more += std::format("  One crate every {:.0f} minutes.", static_cast<double>(b.produce->seconds) / 60.0);
        draw.text({facts.lo.x + 6.0f, facts.lo.y + 20.0f}, titled(b.name), {.size = 21.0f, .color = kInk});
        draw.text({facts.lo.x + 6.0f, facts.lo.y + 43.0f}, more, {.size = 17.0f, .color = kFaded, .wrap = facts.width() - 10.0f});
    } else draw.text({facts.lo.x + 6.0f, facts.lo.y + 24.0f}, "Choose something, then click where it is to stand.", {.size = 18.0f, .color = kFaded, .wrap = facts.width() - 10.0f});
}

void BuildMode::brushes(Ui& ui, const GameClient&, Rect r) {
    Canvas& draw = ui.canvas;
    constexpr std::array<std::pair<const char*, const char*>, static_cast<size_t>(Brush::Count)> kBrushes{{
        {"Raise", "Heap up earth."}, {"Lower", "Dig away: under the sea it makes a harbour."}, {"Level", "As high as where you begin."}, {"Smooth", "Take the edges off."}}};
    for (size_t i = 0; i < kBrushes.size(); ++i) {
        const Rect row = r.cutTop(56.0f);
        const Ui::Response got = ui.button(ui.id(kBrushes[i].first), row);
        if (got.clicked) m_brush = i;
        const bool on = m_brush == i;
        if (on || got.glow > 0.01f) draw.box(row.inset(0.0f, 1.5f), {190, 124, 44, static_cast<int>(on ? 150.0f : 90.0f * got.glow)}, 6.0f, on ? 1.6f : 0.0f, kGilt);
        draw.text({row.lo.x + 12.0f, row.lo.y + 19.0f}, kBrushes[i].first, {.size = 21.0f, .color = kInk});
        draw.text({row.lo.x + 12.0f, row.lo.y + 41.0f}, kBrushes[i].second, {.size = 17.0f, .color = kFaded});
    }
    r.cutTop(16.0f);
    draw.text({r.lo.x + 6.0f, r.cutTop(28.0f).centre().y}, std::format("Size of the brush: {:.0f} m", static_cast<double>(2.0f * m_radius)), {.size = 19.0f, .color = kInk});
    slider(ui, "size", r.cutTop(34.0f), m_radius, kLeastBrush, kLargestBrush);
    r.cutTop(12.0f);
    draw.text({r.lo.x + 6.0f, r.lo.y + 14.0f}, "Ships need five metres of water beside a pier, over a length of six sections. What stands on level ground keeps it.",
              {.size = 17.5f, .color = kFaded, .wrap = r.width() - 12.0f});
}

void BuildMode::draw(Ui& ui, const GameClient& client, const FlyCamera& camera) {
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const auto note = [&](float y) {
        if (m_noteAge < 2.6f && !m_note.empty())
            draw.text({0.5f * screen.x, y}, m_note, {.size = 25.0f, .color = fade(kBad, std::min(1.0f, 2.0f * (2.6f - m_noteAge))), .align = 0.5f, .outline = 1.8f, .outlineColor = kIron});
    };
    if (m_state == State::Claim) {
        const auto island = client.world()->nearestIsland(flat(client.predicted().position), 40.0f);
        if (!island || m_plans.empty()) return;
        const bool fits = m_plans.front().obstacle == Obstacle::None;
        prompt(ui, {0.5f * screen.x, screen.y - 151.0f}, std::format("{} would be yours for {} gold", islandName(*client.world(), *island), claimPrice(*island)), {.size = 23.0f});
        prompt(ui, {0.5f * screen.x, screen.y - 112.0f}, fits ? "Click  settle here     Wheel, Q / R  turn it     B  not now" : std::format("{}     Wheel, Q / R  turn it     B  not now", obstacleText(m_plans.front().obstacle)), {.size = 20.0f});
        note(0.36f * screen.y);
        return;
    }
    const Homestead* land = client.homestead();
    if (m_state != State::Create || !land) return;
    ui.claimMouse();
    m_covered.clear();
    const Ui::Scope scope(ui, "plans");
    if (m_tool == Tool::Land && m_at) {
        ring(ui, camera, client, *m_at, m_radius, m_brush == static_cast<size_t>(Brush::Lower) ? kBad : kGood);
        if (ui.mouse()) prompt(ui, *ui.mouse() + glm::vec2(0.0f, 42.0f), depthText(m_deep), {.size = 18.0f});
    }
    if (m_tool == Tool::Clear && m_at) {
        if (m_tree) ring(ui, camera, client, {m_tree->at.x, 0.0f, m_tree->at.y}, 1.3f * m_tree->scale + 0.3f, kBad);
        if (ui.mouse()) prompt(ui, *ui.mouse() + glm::vec2(0.0f, 42.0f), m_tree ? std::format("{} {} for the yard", yieldOf(*m_tree), rawOf(m_tree->kind) == Raw::Stone ? "stone" : "timber") : "No tree or rock here", {.size = 18.0f});
    }
    if (ui.mouse() && !m_overUi) {
        const glm::vec2 at = *ui.mouse() + glm::vec2(0.0f, 42.0f);
        if (!m_plans.empty() && m_plans.front().obstacle != Obstacle::None) prompt(ui, at, obstacleText(m_plans.front().obstacle), {.size = 18.0f, .color = kBad});
        else if (const Built* b = m_under ? land->find(m_under) : nullptr) prompt(ui, at, m_tool == Tool::TakeDown ? std::format("Take down the {}: {} back", b->spec().name, b->spec().furniture() ? std::string("into the yard, not the gold") : costText(b->spec())) : titled(b->spec().name), {.size = 18.0f});
    }

    const Rect where = Rect::at({18.0f, 64.0f}, {400.0f, screen.y - 150.0f});
    const auto island = client.world()->islandInCell(land->cellX, land->cellZ);
    Rect r = panel(ui, where, island ? islandName(*client.world(), *island) : "Plans", 31.0f);
    m_covered.push_back({{0.0f, 0.0f}, {where.hi.x + 14.0f, screen.y}});
    constexpr std::array<const char*, static_cast<size_t>(Tool::Count)> kTools{"Build", "Move", "Remove", "Land", "Trees"};
    size_t tool = static_cast<size_t>(m_tool);
    tabs(ui, "tools", r.cutTop(36.0f), kTools, tool);
    if (tool != static_cast<size_t>(m_tool)) m_tool = static_cast<Tool>(tool), m_kind.reset(), m_piece = 0;
    r.cutTop(10.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(6.0f);
    draw.text({foot.lo.x + 4.0f, foot.centre().y}, std::format("{} of {} things", land->pieces.size(), kMaxPieces), {.size = 17.0f, .color = kFaded});
    if (smallButton(ui, "done", foot.cutRight(130.0f).inset(0.0f, 3.0f), "Done")) return close();
    const auto words = [&](const char* text) { draw.text({r.lo.x + 6.0f, r.lo.y + 18.0f}, text, {.size = 19.0f, .color = kInk, .wrap = r.width() - 12.0f}); };
    switch (m_tool) {
    case Tool::Build: palette(ui, client, *land, r); break;
    case Tool::Move: words("Click on something to pick it up, and again where it is to go. A house takes along what is in it.\n\nWhat ships are tied to can't be moved."); break;
    case Tool::TakeDown: words("Click on something to take it down. All of its material goes back to the yard, and furniture waits there for another place."); break;
    case Tool::Land: brushes(ui, client, r); break;
    case Tool::Clear: words("Click on a tree or a rock to have it cleared away. Its timber or stone goes to the yard, and it does not grow again.\n\nOn other islands you need an axe or a pickaxe, and what you get there grows back in a few days."); break;
    case Tool::Count: break;
    }
    stores(ui, client, *land);
    const float middle = 0.5f * (screen.x + where.hi.x);
    const std::string keys = m_tool == Tool::Land ? "Hold click  shape the land     Wheel  size"
                             : m_kind || m_piece ? std::string(m_kind && buildables()[*m_kind].step > 0.0f ? "Hold click  draw a row" : "Click  put it down") + "     Wheel, Q / R  turn it     Esc  let go"
                                                 : std::string("Esc  back to your body");
    prompt(ui, {middle, screen.y - 66.0f}, keys, {.size = 19.0f});
    prompt(ui, {middle, screen.y - 30.0f}, "WASD  fly     Space / Ctrl  up, down     Hold Right click  look around     Shift  faster", {.size = 17.0f, .color = kSoft});
    note(0.2f * screen.y);
}

} // namespace game
