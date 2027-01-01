#include "ManifestPanel.hpp"

#include <engine/crew/Crew.hpp>
#include <engine/items/Stores.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <string>
#include <vector>

namespace game {

using namespace ocean;

namespace {

constexpr float kMealMinutes = 7.0f; // that one meal lasts one of the crew

Color colorOf(Provision kind, float share) { return share <= 0.2f ? kRed : kind == Provision::Food ? Color(178, 124, 40) : Color(122, 82, 48); }

std::string lasting(Provision kind, uint16_t units, size_t hands) {
    if (kind == Provision::Wood) return units ? "Each hole takes one to three" : "Scraps will do for a hole, but slowly";
    if (units == 0) return hands ? "The crew has to live on fish" : "Merchants sell it, or catch some fish";
    if (hands == 0) return "For you, and for a crew";
    const int minutes = static_cast<int>(kMealMinutes * static_cast<float>(units) / static_cast<float>(hands));
    return std::format("About {} minutes for a crew of {}", std::max(minutes, 1), hands);
}

struct Line {
    std::string name, more;
    uint8_t use = 0xff; // the type, if it could be put with the stores
};
struct Part {
    const char* title;
    std::vector<Line> lines;
};

std::string times(const std::string& name, int count) { return count > 1 ? std::format("{}   x{}", name, count) : name; }

// All there is aboard, but for what she is furnished with
std::vector<Part> cargo(const GameClient& client, const BoatState& ship) {
    const AdventureState& a = client.adventure();
    Part hold{"In the hold", {}}, deck{"Lying about", {}}, fish{"Fish", {}}, spare{"Furniture not in use", {}};
    for (const Stored& s : a.store) {
        const ItemType& type = itemTypes()[s.type];
        const Worth worth = provisionsIn(s.type);
        const std::string more = worth.units ? std::format("Good for {} {}", worth.units, provisionInfo(worth.kind).units) : type.goods() ? "Merchandise" : "";
        (type.furniture() ? spare : hold).lines.push_back({times(itemTitle(type), s.count), more, worth.units ? s.type : uint8_t{0xff}});
    }
    std::map<uint8_t, int> loose;
    const auto count = [&](uint8_t type) { if (!itemTypes()[type].furniture() && !itemTypes()[type].pet) ++loose[type]; };
    for (const ItemState& i : a.items)
        if (i.boat == ship.id) {
            count(i.type);
            for (const Loaded& l : i.load) count(l.type);
        }
    if (const auto fitted = std::ranges::find(client.ships(), ship.id, &FittedBoat::boat); fitted != client.ships().end())
        for (const Fitting& f : fitted->fittings) count(f.type);
    for (const auto& [type, n] : loose) deck.lines.push_back({times(itemTitle(itemTypes()[type]), n), itemTypes()[type].treasure ? "Treasure" : itemTypes()[type].parcel ? "To be delivered" : ""});
    int raw = 0, done = 0;
    for (const Stowed& f : client.tackle().larder) ++(fishDone(f.worth) == Doneness::Raw ? raw : done);
    if (done) fish.lines.push_back({times("Cooked fish", done), "In the ice box: the crew eats these first"});
    if (raw) fish.lines.push_back({times("Raw fish", raw), "Waiting for somebody to cook them"});
    std::vector<Part> all;
    for (Part* part : {&hold, &deck, &fish, &spare})
        if (!part->lines.empty()) all.push_back(std::move(*part));
    return all;
}

} // namespace

std::optional<uint16_t> ManifestPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const PlayerState& self = client.predicted();
    const BoatState* ship = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    const auto at = client.interaction();
    const bool shelf = at && (at->kind == Interaction::Kind::Manifest || at->kind == Interaction::Kind::Shelve);
    if (!ship || client.boats().empty() || (!shelf && !atManifest(self, client.boats()))) return close(), std::nullopt; // walked away
    const AdventureState& a = client.adventure();
    const BoatType& home = client.boats().front().spec();
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "manifest");
    const float high = std::min(700.0f, screen.y - 130.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 14.0f}, {std::min(680.0f, 0.62f * screen.x), high}), "The manifest", 37.0f);
    Rect foot = r.cutBottom(42.0f);
    r.cutBottom(6.0f);
    std::optional<uint16_t> order;
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close");
    foot.cutRight(8.0f);
    if (smallButton(ui, "eat", foot.cutRight(150.0f).inset(0.0f, 3.0f), "Eat something", a.stores.of(Provision::Food) > 0 && !self.carrying && !self.use)) order = orderFor(Order::EatStores, 0);
    draw.text({foot.lo.x, foot.centre().y}, "Merchants sell more of both.", {.size = 17.0f, .color = kFaded});

    Rect both = r.cutTop(112.0f);
    for (const Provision kind : {Provision::Food, Provision::Wood}) {
        const ProvisionInfo& info = provisionInfo(kind);
        const uint16_t have = a.stores.of(kind), room = home.stockpile.of(static_cast<size_t>(kind));
        const float share = a.stores.share(kind, home);
        Rect half = (kind == Provision::Food ? both.cutLeft(0.5f * both.width()) : both).inset(8.0f, 4.0f);
        draw.text({half.lo.x, half.lo.y + 18.0f}, info.name, {.size = 27.0f, .color = kInk, .face = Face::Title});
        draw.text({half.hi.x, half.lo.y + 19.0f}, std::format("{} of {} {}", have, room, info.units), {.size = 21.0f, .color = share <= 0.2f ? kRed : kInk, .align = 1.0f});
        gauge(draw, {half.centre().x, half.lo.y + 48.0f}, 0.5f * half.width() - 2.0f, 0.0f, share, colorOf(kind, share));
        draw.text({half.lo.x, half.lo.y + 78.0f}, lasting(kind, have, client.crew().hands.size()), {.size = 17.0f, .color = kFaded});
    }
    rule(draw, r.lo.x, r.hi.x, r.cutTop(10.0f).centre().y);

    const std::vector<Part> parts = cargo(client, *ship);
    if (parts.empty()) {
        draw.text(r.centre() - glm::vec2(0.0f, 12.0f), "No cargo aboard.", {.size = 22.0f, .color = kInk, .align = 0.5f});
        draw.text(r.centre() + glm::vec2(0.0f, 16.0f), "X stows what you carry in the hold.", {.size = 18.0f, .color = kFaded, .align = 0.5f});
    } else {
        constexpr float kHead = 38.0f, kRow = 34.0f;
        float length = 0.0f;
        for (const Part& part : parts) length += kHead + kRow * static_cast<float>(part.lines.size());
        const Scrolled list(ui, "cargo", r, length);
        Rect rows = list.rows;
        int n = 0;
        for (const Part& part : parts) {
            draw.text({rows.lo.x + 4.0f, rows.cutTop(kHead).centre().y + 3.0f}, part.title, {.size = 22.0f, .color = kGilt, .face = Face::Title});
            for (size_t i = 0; i < part.lines.size(); ++i) {
                const Line& line = part.lines[i];
                const Ui::Scope one(ui, n++);
                Rect row = rows.cutTop(kRow);
                if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
                if (line.use != 0xff) {
                    const Provision kind = provisionsIn(line.use).kind;
                    const bool fits = a.stores.of(kind) < home.stockpile.of(static_cast<size_t>(kind));
                    if (smallButton(ui, "use", row.cutRight(144.0f).inset(4.0f, 2.0f), "To the stores", fits)) order = orderFor(Order::UseAsStores, line.use);
                }
                draw.text({row.lo.x + 12.0f, row.centre().y}, line.name, {.size = 19.0f, .color = kInk});
                draw.text({row.lo.x + 0.46f * list.rows.width(), row.centre().y}, line.more, {.size = 17.0f, .color = kFaded});
            }
        }
    }
    if (shut) close();
    return order;
}

std::optional<uint16_t> ManifestPanel::shop(Ui& ui, const GameClient& client, Rect row) {
    if (client.boats().empty()) return std::nullopt;
    const AdventureState& a = client.adventure();
    const BoatType& home = client.boats().front().spec();
    const Ui::Scope scope(ui, "provisions");
    Canvas& draw = ui.canvas;
    std::optional<uint16_t> order;
    draw.box(row.inset(0.0f, 3.0f), fade(kGilt, 0.13f), 5.0f);
    draw.text({row.lo.x + 10.0f, row.centre().y}, "For the ship", {.size = 20.0f, .color = kInk});
    row.cutLeft(130.0f);
    for (const Provision kind : {Provision::Food, Provision::Wood}) {
        const ProvisionInfo& info = provisionInfo(kind);
        Rect half = (kind == Provision::Food ? row.cutLeft(0.5f * row.width()) : row).inset(6.0f, 9.0f);
        const uint16_t have = a.stores.of(kind), room = home.stockpile.of(static_cast<size_t>(kind));
        const auto units = static_cast<uint16_t>(std::min<int>(info.lot, std::max(room - have, 0)));
        const uint16_t price = lotPrice(kind, units);
        const Rect button = half.cutRight(172.0f);
        draw.text({half.lo.x + 4.0f, half.centre().y}, std::format("{}  {} of {}", info.name, have, room), {.size = 19.0f, .color = a.stores.share(kind, home) <= 0.2f ? kRed : kInk});
        if (units == 0) draw.text(button.centre(), "Full", {.size = 18.0f, .color = kFaded, .align = 0.5f});
        else if (smallButton(ui, info.id, button, std::format("{} {} for {}", units, units == 1 ? info.unit : info.units, price), a.gold >= price, true)) order = orderFor(Order::BuyStores, static_cast<uint8_t>(kind));
    }
    return order;
}

} // namespace game
