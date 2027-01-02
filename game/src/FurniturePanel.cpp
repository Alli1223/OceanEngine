#include "FurniturePanel.hpp"

#include <engine/world/Furniture.hpp>


#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {
constexpr std::array<const char*, static_cast<size_t>(Area::Count)> kAreas{"Kitchen", "Head", "Living", "Bedroom", "Decoration", "Cargo"};

} // namespace

std::optional<uint16_t> FurniturePanel::draw(Ui& ui, const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    const AdventureState& a = client.adventure();
    const bool shop = m_view == View::Shop, free = !shop && client.config().designing; // free: all there is, for nothing
    const PlayerState& self = client.predicted();
    if (shop ? !nearTownsperson(self, TownRole::FurnitureSeller, client.boats(), *client.simulation()) : !self.boat) { // walked away
        m_view = View::Closed;
        m_shown.reset();
        return std::nullopt;
    }
    std::optional<uint16_t> order;
    const Ui::Scope scope(ui, shop ? "shop" : "store");
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const float high = std::min(700.0f, screen.y - 150.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 22.0f}, {std::min(630.0f, 0.55f * screen.x), high}), shop || free ? "Furniture" : "The ship's store", shop ? 13.0f : 17.0f);
    const TextStyle quiet{.size = 18.0f, .color = kFaded};

    const Rect head = r.cutTop(36.0f);
    draw.text({head.lo.x, head.centre().y}, shop ? "What you buy goes to the ship's store." : free ? "All of it is yours. Take a piece, then choose a place for it." : "Take something out, then choose a place for it.", quiet);
    if (!free) goldTag(draw, {head.hi.x - 4.0f, head.centre().y}, a.gold, 24.0f, kInk);
    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_view = View::Closed;
    if (shop || free) {
        r.cutTop(4.0f);
        tabs(ui, "areas", r.cutTop(36.0f), kAreas, m_area);
        r.cutTop(8.0f);
    }

    struct Piece {
        uint8_t type;
        int owned;
    };
    std::vector<Piece> pieces;
    for (size_t t = 0; t < itemTypes().size(); ++t) {
        const ItemType& type = itemTypes()[t];
        if (!type.furniture() && (shop || free || !type.kept())) continue;
        const auto id = static_cast<uint8_t>(t);
        const FurniturePiece& piece = kPieces[static_cast<size_t>(std::max<int>(type.piece, 0))];
        const auto stored = std::ranges::find(a.store, id, &Stored::type);
        const int owned = stored != a.store.end() ? stored->count : 0;
        if (!free && (shop ? piece.price == 0 && owned == 0 : owned == 0)) continue;
        if (m_search.empty() && (shop || free) && static_cast<size_t>(piece.area) != m_area) continue;
        if (!matches(m_search, {type.name, type.furniture() ? kAreas[static_cast<size_t>(piece.area)] : ""})) continue;
        pieces.push_back({id, owned});
    }
    if (!shop && !free && pieces.empty() && m_search.empty()) {
        draw.text({r.lo.x, r.lo.y + 30.0f}, "It is empty. Buy furniture from the seller in a village square, or put away something from the ship: take the hammer, pick it up and press X. Goods in your arms go into the hold with X as well.", {.size = 20.0f, .color = kInk, .wrap = r.width()});
        return order;
    }
    constexpr float kRow = 42.0f;
    const Scrolled list(ui, shop || free ? kAreas[m_area] : "list", r, kRow * static_cast<float>(pieces.size()));
    Rect rows = list.rows;
    for (const auto& [id, owned] : pieces) {
        const Ui::Scope item(ui, id);
        const FurniturePiece& piece = kPieces[static_cast<size_t>(std::max<int>(itemTypes()[id].piece, 0))];
        Rect row = rows.cutTop(kRow);
        if (!itemTypes()[id].furniture()) {
            if (m_shown == id) m_shown.reset();
        } else if (!m_shown || (ui.mouse() && row.contains(*ui.mouse()) && r.contains(*ui.mouse()))) m_shown = id;
        if (const float lit = ui.ease(ui.id("row"), m_shown == id ? 1.0f : 0.0f, 18.0f); lit > 0.01f) draw.box(row.inset(0.0f, 1.0f), {190, 124, 44, static_cast<int>(105.0f * lit)}, 5.0f);
        const float y = row.centre().y;
        const TextStyle plain{.size = 20.0f, .color = kInk};
        const std::string title = itemTitle(itemTypes()[id]);
        draw.text({row.lo.x + 10.0f, y}, title, plain);
        if (owned > 0 && !free) draw.text({row.lo.x + 22.0f + draw.measure(title, plain).x, y}, shop ? std::format("(have {})", owned) : std::format("x{}", owned), quiet);
        if (shop) {
            if (const Rect button = row.cutRight(112.0f).inset(4.0f); piece.price > 0 && smallButton(ui, "buy", button, std::format("Buy {}", piece.price), a.gold >= piece.price, true)) order = orderFor(Order::Buy, id);
            if (owned > 0 && furnitureReturn(id) > 0 && smallButton(ui, "sell", row.cutRight(112.0f).inset(4.0f), std::format("Sell {}", furnitureReturn(id)), true, true)) order = orderFor(Order::SellBack, id);
        } else if (smallButton(ui, "take", row.cutRight(112.0f).inset(4.0f), "Take out", itemTypes()[id].packed() ? !self.pack.full() : self.carrying == 0)) {
            order = orderFor(Order::TakeOut, id);
            if (!itemTypes()[id].packed()) m_view = View::Closed; // that needs a place now
        }
    }
    if (!isOpen()) m_shown.reset();
    return order;
}

} // namespace game
