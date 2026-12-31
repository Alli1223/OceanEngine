#include "SeedPanel.hpp"

#include "BuildMode.hpp"

#include <engine/homestead/Homestead.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

std::optional<LandOrder> SeedPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const PlayerState& self = client.predicted();
    const Built* here = land && !self.boat ? fieldInReach(*land, self.position, self.yaw) : nullptr;
    if (!here || here->id != m_field || land->plot(m_field)) return close(), std::nullopt; // walked away, or somebody was quicker
    const Ui::Scope scope(ui, "seeds");
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const uint32_t gold = client.adventure().gold;
    const auto empty = static_cast<uint32_t>(fallow(*land, self.position, kSowReach).size());
    const uint32_t fields = m_all ? std::max(empty, 1u) : 1u;

    constexpr float kRow = 58.0f;
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(820.0f, 660.0f), ui.screen() - glm::vec2(60.0f, 90.0f))), "What shall grow here?", 36.0f);
    Rect head = r.cutTop(40.0f);
    goldTag(draw, {head.hi.x - 4.0f, head.centre().y}, gold, 24.0f, kInk);
    draw.text({head.lo.x + 4.0f, head.centre().y}, "Things grow while the soil is wet. Dry, they wait for you.", {.size = 18.5f, .color = kFaded});
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(6.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    if (empty > 1) {
        if (smallButton(ui, "one", foot.cutLeft(150.0f).inset(2.0f, 3.0f), "This field", m_all)) m_all = false;
        if (smallButton(ui, "all", foot.cutLeft(230.0f).inset(2.0f, 3.0f), std::format("All {} empty ones here", empty), !m_all)) m_all = true;
        draw.text({foot.lo.x + 12.0f, foot.centre().y}, m_all ? std::format("Sowing {} fields", empty) : std::string("Sowing one field"), {.size = 18.0f, .color = kFaded});
    }
    const Scrolled list(ui, "crops", r, kRow * static_cast<float>(crops().size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < crops().size(); ++i) {
        const CropType& crop = crops()[i];
        const Ui::Scope one(ui, i);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        std::string name = crop.name;
        name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        const uint32_t price = crop.seed * fields;
        const Rect button = row.cutRight(150.0f).inset(4.0f, 9.0f);
        if (smallButton(ui, "sow", button, std::format("Sow  {} gold", price), gold >= price)) {
            order = LandOrder{.order = orderFor(Order::Sow, static_cast<uint8_t>(i)), .extra = m_all ? uint16_t{0} : m_field};
            m_open = false;
        }
        draw.text({row.lo.x + 12.0f, row.lo.y + 19.0f}, name, {.size = 22.0f, .color = kInk});
        draw.text({row.lo.x + 12.0f, row.lo.y + 42.0f}, crop.about, {.size = 17.0f, .color = kFaded});
        const float x = row.lo.x + 0.56f * row.width();
        const int waterings = static_cast<int>(std::ceil(crop.seconds / kWetSeconds));
        const ItemType& item = itemTypes()[itemType(crop.item)];
        draw.text({x, row.lo.y + 19.0f}, std::format("{:.0f} minutes, water {}", static_cast<double>(crop.seconds) / 60.0, waterings == 1 ? "once" : waterings == 2 ? "twice" : std::format("{} times", waterings)), {.size = 18.0f, .color = kInk});
        draw.text({x, row.lo.y + 42.0f}, std::format("{} for about {} gold", crop.yield, crop.yield * traderPays(static_cast<uint8_t>(&item - itemTypes().data()))), {.size = 17.0f, .color = kFaded});
    }
    return order;
}

} // namespace game
