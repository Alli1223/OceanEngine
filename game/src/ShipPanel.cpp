#include "ShipPanel.hpp"

#include <engine/boats/Boat.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {
constexpr float kRow = 118.0f, kWide = 520.0f, kEdge = 0.03f;
float panelWidth(glm::vec2 screen) { return std::min(kWide, 0.5f * screen.x); }
}

void ShipPanel::follow(const GameClient* client) {
    const bool open = client && client->playing() && !client->boats().empty() && client->choosing() == client->id() && client->id() != 0;
    if (open && !m_open) {
        m_type = client->boats().front().type;
        m_taken = false;
        m_size = 0.0f;
    }
    m_open = open;
}

void ShipPanel::step(int by) {
    const int n = static_cast<int>(boatTypes().size());
    m_type = static_cast<uint16_t>((m_type + by + n) % n);
}

std::optional<ShipPanel::Wish> ShipPanel::draw(Ui& ui, uint16_t there) {
    if (!m_open) return std::nullopt;
    const auto& ships = boatTypes();
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "ships");
    const float high = std::min(kRow * static_cast<float>(ships.size()) + 172.0f, screen.y - 80.0f);
    Rect r = panel(ui, Rect::at({kEdge * screen.x, 0.5f * (screen.y - high)}, {panelWidth(screen), high}), "Choose your ship", 27.0f);
    Rect foot = r.cutBottom(58.0f);
    r.cutBottom(8.0f);
    {
        const Scrolled list(ui, "list", r, kRow * static_cast<float>(ships.size()));
        Rect rows = list.rows;
        for (size_t i = 0; i < ships.size(); ++i) {
            const Ui::Scope one(ui, i);
            const BoatType& ship = ships[i];
            const Rect row = rows.cutTop(kRow).inset(0.0f, 4.0f);
            const bool chosen = i == m_type, on = ui.mouse() && row.contains(*ui.mouse()) && r.contains(*ui.mouse());
            if (const float lit = ui.ease(ui.id("row"), chosen ? 1.0f : on ? 0.45f : 0.0f, 16.0f); lit > 0.01f) draw.box(row, {190, 124, 44, static_cast<int>(110.0f * lit)}, 6.0f);
            if (ui.button(ui.id("pick"), row).clicked) m_type = static_cast<uint16_t>(i);
            const float x = row.lo.x + 14.0f, wide = row.hi.x - x - 10.0f;
            draw.text({x, row.lo.y + 21.0f}, ship.name, {.size = 26.0f, .color = chosen ? kRed : kInk});
            draw.text({x, row.lo.y + 48.0f}, ship.about, {.size = 18.0f, .color = kInk, .wrap = wide});
            const auto sails = ship.sails.size();
            draw.text({x, row.hi.y - 14.0f}, std::format("{:.0f} m long     {} {}{}     {:.0f} knots", static_cast<double>(2.0f * boatModel(static_cast<uint16_t>(i)).halfLength), sails, sails == 1 ? "sail" : "sails", ship.guns.empty() ? "" : std::format("     {} cannons", ship.guns.size()), static_cast<double>(1.944f * ship.topSpeed)), {.size = 17.0f, .color = kFaded});
        }
    }
    if (boardButton(ui, "take", Rect::at(foot.centre() - glm::vec2(140.0f, 24.0f), {280.0f, 48.0f}), "Take this ship", 26.0f, !m_taken)) m_taken = true;
    if (m_type == there && !m_taken) return std::nullopt;
    return Wish{m_type, m_taken}; // again and again, until the server has done it
}

void ShipPanel::look(FlyCamera& camera, const BoatState& ship, const Island& home, glm::vec2 screen, float dt) {
    if (!m_open) return;
    const float size = boatModel(ship.type).halfLength;
    m_size = m_size == 0.0f ? size : m_size + (size - m_size) * (1.0f - std::exp(-4.0f * dt));
    const float aspect = screen.x / std::max(screen.y, 1.0f), half = std::tan(0.5f * camera.fovY());
    const float covered = kEdge + panelWidth(screen) / screen.x, free = 1.0f - covered; // shares of the width
    const float away = std::max(1.65f * m_size / (half * aspect * free), 1.5f * m_size / half);
    const float out = std::atan2(home.villageDir.x, home.villageDir.y) + 0.5f;
    const glm::vec3 middle{ship.position.x, 0.62f * m_size, ship.position.z}, eye = middle + away * glm::vec3(std::sin(out), 0.16f, std::cos(out));
    const float aside = std::atan(covered * half * aspect), way = out + glm::pi<float>() + aside; // she lies in the middle of what is free
    camera.lookAt(eye, eye + glm::vec3(std::sin(way), -0.13f, std::cos(way)));
}

} // namespace game
