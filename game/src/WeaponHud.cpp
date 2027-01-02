#include "WeaponHud.hpp"

#include "Icons.hpp"
#include <engine/combat/Weapons.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <ranges>
#include <array>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {

bool inHand(const PlayerState& p) { return p.tool == Tool::Weapon && !p.carrying && !p.use && p.station < 0 && p.mode == PlayerMode::Walk; }

void arc(Canvas& draw, glm::vec2 centre, float radius, float share, float width, Color color) { // clockwise from the top
    const int steps = std::max(static_cast<int>(40.0f * share), 1);
    std::vector<glm::vec2> points;
    for (int i = 0; i <= steps; ++i) {
        const float a = glm::two_pi<float>() * share * static_cast<float>(i) / static_cast<float>(steps);
        points.push_back(centre + radius * glm::vec2(std::sin(a), -std::cos(a)));
    }
    draw.polyline(points, color, width);
}

} // namespace

void WeaponSight::update(const PlayerState* self, float dt) {
    const bool held = self && inHand(*self);
    const WeaponType* type = held ? &weapons()[self->weapon] : nullptr;
    const float wanted = held && self->aiming ? type->zoom : 1.0f;
    m_zoom += (wanted - m_zoom) * (1.0f - std::exp(-12.0f * dt));
    if (const int before = std::exchange(m_salvo, self ? self->salvo : -1); held && before >= 0 && before != m_salvo) {
        m_rising += 22.0f * type->kick;
        m_turning += (m_salvo % 2 ? 5.0f : -5.0f) * type->kick;
    }
    // A spring that comes back without swinging past, in steps small enough for a slow frame
    for (float left = std::min(dt, 0.5f); left > 0.0f; left -= 0.01f) {
        const float h = std::min(left, 0.01f);
        constexpr float kStiff = 11.0f;
        m_rising -= (kStiff * kStiff * m_up + 2.0f * kStiff * m_rising) * h, m_up += m_rising * h;
        m_turning -= (kStiff * kStiff * m_side + 2.0f * kStiff * m_turning) * h, m_side += m_turning * h;
    }
}

void WeaponSight::shake(FlyCamera& camera) const {
    if (std::abs(m_up) + std::abs(m_side) < 1e-5f) return;
    const glm::mat4 view = camera.view();
    const glm::vec3 up{view[0][1], view[1][1], view[2][1]}, right{view[0][0], view[1][0], view[2][0]};
    camera.lookAt(camera.position(), camera.position() + camera.forward() + m_up * up + m_side * right, up);
}

void drawWeaponHud(Ui& ui, const GameClient& client, const FlyCamera& camera) {
    if (!client.playing() || !inHand(client.predicted())) return;
    const PlayerState& self = client.predicted();
    const Arsenal& own = client.adventure().arsenal;
    if (!own.owns(self.weapon)) return;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen(), centre = 0.5f * screen;
    const WeaponType& type = weapons()[self.weapon];
    const WeaponStats stats = own.stats(self.weapon);
    const bool blade = type.kind == WeaponKind::Blade;

    // The sights: as wide as it scatters
    if (!blade) {
        const float moving = std::min(glm::length(glm::vec2(self.velocity.x, self.velocity.z)) / 3.0f, 1.5f);
        const float spread = stats.spread * (self.aiming ? 0.5f : 1.0f) * (1.0f + 0.6f * moving);
        const bool ready = type.kind == WeaponKind::Bow ? own.has(self.weapon) : (self.loaded >> self.weapon & 1) != 0;
        const float r = ui.ease(ui.id("spread"), std::max(0.5f * screen.y * std::tan(spread) / std::tan(0.5f * camera.fovY()), 7.0f), 14.0f);
        for (const glm::vec2 way : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) {
            draw.line(centre + r * way, centre + (r + 11.0f) * way, fade(kIron, 0.6f), 4.0f);
            draw.line(centre + (r + 1.0f) * way, centre + (r + 10.0f) * way, ready ? kCream : fade(kCream, 0.4f), 2.0f);
        }
        const float share = self.handling == Handling::Loading || self.handling == Handling::Drawing ? self.ready : 0.0f;
        if (share > 0.0f) {
            const float round = r + 19.0f;
            const Color color = share >= 1.0f ? kGold : self.handling == Handling::Loading ? Color(226, 164, 66) : ocean::ui::mix(Color(120, 175, 110), Color(226, 164, 66), share);
            draw.ring(centre, round, fade(kIron, 0.45f), 5.0f);
            arc(draw, centre, round, share, 3.4f, color);
        }
    }
    // Somebody was hit
    for (const Shot& s : client.shots()) {
        if (s.shooter != client.id() || s.salvo == 0 || s.end != ShotEnd::Person) continue;
        const float age = static_cast<float>(client.viewTime() - s.over());
        if (age < 0.0f || age > 0.3f) continue;
        const float r = 7.0f + 26.0f * age, alpha = 1.0f - age / 0.3f;
        for (const glm::vec2 way : {glm::vec2(1, 1), glm::vec2(-1, 1), glm::vec2(1, -1), glm::vec2(-1, -1)}) draw.line(centre + r * way, centre + (r + 9.0f) * way, fade({255, 120, 80}, alpha), 3.0f);
    }

    // What it is, and what there is left for it: on a board beside the belt
    const std::string left = type.ammo == Ammo::None ? "" : own.has(self.weapon) ? std::format("{} {}", own.left(type.ammo), ammoType(type.ammo).name) : std::format("No {} left!", ammoType(type.ammo).name);
    const TextStyle name{.size = 20.0f, .color = kCream}, rest{.size = 17.0f, .color = own.has(self.weapon) ? kGold : Color(255, 140, 110)};
    const float width = 62.0f + std::max(draw.measure(type.name, name).x, left.empty() ? 0.0f : draw.measure(left, rest).x) + 18.0f;
    const Rect sign = Rect::at({20.0f, screen.y - 72.0f}, {width, 54.0f});
    draw.shadow(sign, 8.0f, 8.0f, 0.45f);
    draw.surface(sign, {.material = Material::Wood, .fill = kDarkWood, .radius = 8.0f, .border = 1.8f, .edge = kIron, .seed = 9.0f, .alpha = 0.92f});
    weaponIcon(draw, type.hold, {sign.lo.x + 30.0f, sign.centre().y}, 18.0f);
    const float x = sign.lo.x + 60.0f, y = sign.centre().y;
    draw.text({x, left.empty() ? y : y - 11.0f}, type.name, name);
    if (!left.empty()) draw.text({x, y + 12.0f}, left, rest);
}

void weaponPrompts(const GameClient& client, std::vector<std::string>& lines) {
    const PlayerState& self = client.predicted();
    if (!inHand(self) || !lines.empty()) return;
    const Arsenal& own = client.adventure().arsenal;
    if (!own.owns(self.weapon)) return;
    const WeaponType& type = weapons()[self.weapon];
    if (type.kind == WeaponKind::Blade) lines = {"Click  strike     Right click  hold it up against blows"};
    else if (!own.has(self.weapon)) lines = {std::format("A weaponsmith in a village sells {}", ammoType(type.ammo).name)};
    else if (type.kind == WeaponKind::Bow) lines = {self.handling == Handling::Drawing ? self.ready >= 1.0f ? "Let go!" : "Let go to loose the arrow" : "Hold click  draw the bow     Right click  aim"};
    else if (self.handling == Handling::Loading) lines = {"Loading..."};
    else lines = {"Click  fire     Right click  aim"};
    if (std::ranges::count_if(std::views::iota(size_t{0}, kBeltSlots), [&](size_t i) { const ItemType* t = self.pack.at(i); return t && t->gear == Tool::Weapon; }) > 1) lines.push_back("Q / R  another weapon");
}

} // namespace game
