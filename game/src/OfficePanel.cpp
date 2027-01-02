#include "OfficePanel.hpp"

#include "BuildMode.hpp"

#include <engine/homestead/Office.hpp>
#include <engine/world/HouseType.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <format>

namespace game {

using namespace ocean;

namespace {
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
std::string titled(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
} // namespace

std::optional<LandOrder> OfficePanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const Homestead* land = client.homestead();
    const PlayerState& self = client.predicted();
    if (!land || land->pieces.size() < 3 || self.boat || glm::length(flat(self.position) - flat(planTable(land->pieces[0]))) > 4.5f) return close(), std::nullopt; // walked away
    const Ui::Scope scope(ui, "office");
    Rect r = panel(ui, Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(900.0f, 620.0f), ui.screen() - glm::vec2(60.0f, 90.0f))), titled(land->pieces[0].spec().name), 41.0f);
    Rect head = r.cutTop(44.0f);
    goldTag(ui.canvas, {head.hi.x - 4.0f, head.centre().y}, client.adventure().gold, 25.0f, kInk);
    constexpr std::array<const char*, 3> kPages{"Wagons", "This building", "Tools and things"};
    tabs(ui, "pages", head, kPages, m_page);
    r.cutTop(8.0f);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    ui.canvas.text({foot.lo.x + 4.0f, foot.centre().y}, m_page == 2 ? "What you buy goes into your bag (I). Used things fetch half of their price." : m_page == 0 ? "What is ordered here waits in front of the yard." : "Of one size, furniture stays where it is. For another it is put into the yard.", {.size = 17.5f, .color = kFaded});
    if (m_page == 2) return gear.draw(ui, client, r, false), std::nullopt;
    return m_page == 0 ? wagons(ui, client, r) : building(ui, client, *land, r);
}

std::optional<LandOrder> OfficePanel::wagons(Ui& ui, const GameClient& client, Rect r) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    std::vector<uint8_t> all;
    for (const auto& [id, type] : wagonTypes()) all.push_back(itemType(id));
    std::ranges::sort(all, {}, [](uint8_t t) { return itemTypes()[t].wagon->price; });
    constexpr float kRow = 82.0f;
    const Scrolled list(ui, "wagons", r, kRow * static_cast<float>(all.size()));
    Rect rows = list.rows;
    for (size_t i = 0; i < all.size(); ++i) {
        const ItemType& t = itemTypes()[all[i]];
        const Ui::Scope one(ui, all[i]);
        Rect row = rows.cutTop(kRow);
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        draw.text({row.lo.x + 12.0f, row.lo.y + 25.0f}, itemTitle(t), {.size = 24.0f, .color = kInk});
        draw.text({row.lo.x + 12.0f, row.lo.y + 56.0f}, t.wagon->about, {.size = 17.5f, .color = kFaded});
        const float speed = 100.0f * t.carrySpeed;
        draw.text({row.lo.x + 0.42f * row.width(), row.lo.y + 25.0f}, std::format("Holds {}{}", t.wagon->holds, speed > 99.0f ? "" : std::format(", {:.0f} % of walking pace", static_cast<double>(speed))), {.size = 18.0f, .color = kInk});
        if (smallButton(ui, "buy", row.cutRight(150.0f).inset(4.0f, 20.0f), std::format("Buy {}", t.wagon->price), client.adventure().gold >= t.wagon->price, true)) order = LandOrder{.order = orderFor(Order::BuyWagon, all[i])};
    }
    return order;
}

std::optional<LandOrder> OfficePanel::building(Ui& ui, const GameClient& client, const Homestead& land, Rect r) {
    Canvas& draw = ui.canvas;
    std::optional<LandOrder> order;
    const auto island = client.world()->islandInCell(land.cellX, land.cellZ);
    const Office* now = officeOf(land.pieces[0].kind);
    if (!island || !now) return order;
    if (!m_size) m_size = static_cast<size_t>(now->size);
    tabs(ui, "sizes", r.cutTop(38.0f), kOfficeSizes, *m_size);
    constexpr std::array<const char*, 3> kAbout{"One room, a stove and a porch.", "Two floors, a hearth and a wide porch. Upstairs is empty.", "Two great floors, a hearth and a veranda, and room for whatever you like."};
    draw.text({r.lo.x + 8.0f, r.cutTop(40.0f).centre().y}, kAbout[*m_size], {.size = 19.0f, .color = kInk});
    constexpr float kRow = 82.0f;
    size_t shown = 0;
    const Scrolled list(ui, "styles", r, kRow * 4.0f);
    Rect rows = list.rows;
    for (size_t i = 0; i < offices().size(); ++i) {
        const Office& o = offices()[i];
        if (static_cast<size_t>(o.size) != *m_size) continue;
        const Ui::Scope one(ui, i);
        Rect row = rows.cutTop(kRow);
        if (shown++ % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
        draw.text({row.lo.x + 12.0f, row.lo.y + 25.0f}, std::string(o.style), {.size = 24.0f, .color = kInk});
        draw.text({row.lo.x + 0.34f * row.width(), row.lo.y + 25.0f}, titled(std::string(o.house)), {.size = 19.0f, .color = kFaded});
        if (o.kind == now->kind) {
            draw.text({row.hi.x - 16.0f, row.centre().y}, "Stands here", {.size = 19.0f, .color = kFaded, .align = 1.0f});
            continue;
        }
        const Rebuilding plan = rebuilding(land, *client.world(), *island, o);
        const Obstacle price = affordable(land, client.adventure().gold, plan.price);
        std::string text;
        for (const ocean::Material& m : plan.price.materials) text += std::format("{} {}, ", m.count, m.item);
        text += std::format("{} gold", plan.price.gold);
        const Built* blocked = plan.blocked ? land.find(plan.blocked) : nullptr;
        if (plan.obstacle != Obstacle::None) text = blocked ? std::format("The {} is in the way: move it first", blocked->spec().name) : obstacleText(plan.obstacle);
        else if (price != Obstacle::None) text += std::format(". {}", obstacleText(price));
        const bool can = plan.obstacle == Obstacle::None && price == Obstacle::None;
        draw.text({row.lo.x + 12.0f, row.lo.y + 56.0f}, text, {.size = 17.5f, .color = can ? kFaded : kRed});
        if (smallButton(ui, "build", row.cutRight(150.0f).inset(4.0f, 20.0f), o.size > now->size ? "Enlarge" : "Rebuild", can, true)) order = LandOrder{.order = orderFor(Order::RebuildOffice, static_cast<uint8_t>(i))}, m_open = false;
    }
    return order;
}

} // namespace game
