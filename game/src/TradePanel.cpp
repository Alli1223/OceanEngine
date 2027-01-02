#include "TradePanel.hpp"

#include "BookPanel.hpp"
#include "ManifestPanel.hpp"
#include "TacklePanel.hpp"

#include "Wayfinding.hpp"

#include <engine/items/Trade.hpp>
#include <engine/world/IslandName.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <string>

namespace game {

using namespace ocean;

std::optional<uint16_t> TradePanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const AdventureState& a = client.adventure();
    const PlayerState& self = client.predicted();
    const WorldGenerator& world = *client.world();
    const glm::vec3 p = worldPose(self, client.boats()).position;
    const auto island = world.nearestIsland({p.x, p.z}, 100.0f);
    if (!island || !nearTownsperson(self, TownRole::Merchant, client.boats(), *client.simulation())) { // walked away
        m_open = false;
        return std::nullopt;
    }
    if (m_villages.empty() || m_island != island->id() || m_seed != client.config().world.seed) {
        m_island = island->id();
        m_seed = client.config().world.seed;
        m_villages = villagesAround(world, island->square);
    }
    std::optional<uint16_t> order;
    const Ui::Scope scope(ui, "trade");
    Canvas& draw = ui.canvas;
    const Rect where = Rect::around(0.5f * ui.screen() + glm::vec2(0.0f, 8.0f), glm::min(glm::vec2(1040.0f, 690.0f), ui.screen() - glm::vec2(60.0f, 90.0f)));
    Rect r = panel(ui, where, std::format("The merchant at {}", islandName(world, *island)), 11.0f);
    const TextStyle plain{.size = 20.0f, .color = kInk}, quiet{.size = 18.0f, .color = kFaded};

    Rect head = r.cutTop(44.0f);
    const double left = (marketPeriod(a.time) + 1) * kMarketSeconds - a.time;
    goldTag(draw, {head.hi.x - 4.0f, head.centre().y}, a.gold, 25.0f, kInk);
    constexpr std::array<const char*, 5> kPages{"Goods", "Deliveries", "Tackle", "Your finds", "Tools"};
    tabs(ui, "pages", head, kPages, m_page);
    draw.text({head.lo.x + 575.0f, head.centre().y}, std::format("New prices and jobs in {}", clockText(left)), quiet);

    Rect foot = r.cutBottom(44.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 3.0f), "Close")) m_open = false;
    { // What they think of the crew here: a heart for every step
        const Standing* standing = standingWith(a.standings, *island);
        const int points = standing ? standing->points : 0;
        const Regard regard = regardFor(points);
        constexpr int kSteps = static_cast<int>(Regard::Count) - 1;
        const float y = foot.centre().y;
        for (int i = 0; i < kSteps; ++i) heart(draw, {foot.lo.x + 10.0f + 23.0f * static_cast<float>(i), y}, 9.0f, i < static_cast<int>(regard) ? kRed : fade(kInk, 0.22f));
        std::string text = std::format("You are {} here", regardInfo(regard).saying);
        if (regard > Regard::Stranger) text += std::format(": {} % off, and {} % more for what you bring", discountFor(regard), premiumFor(regard));
        else text += ". They remember who brings them things";
        const double hours = client.simulation()->clock.hoursAt(a.time);
        if (standing && standing->festival != kNoFestival && hours < 24.0 * standing->festival + static_cast<double>(kFestivalUntil)) text += std::format(".  Festival {}!", festivalText(*standing, hours));
        draw.text({foot.lo.x + 14.0f + 23.0f * kSteps, y}, text, quiet);
    }

    const auto stripe = [&](const Rect& row, size_t i) {
        if (i % 2 == 0) draw.box(row, fade(kInk, 0.07f), 4.0f);
    };
    if (m_page == 0) {
        struct Ware {
            uint8_t type;
            Quote price;
            const Island* best = nullptr;
            uint16_t most = 0;
        };
        std::vector<Ware> wares;
        for (const bool sold : {true, false}) // what they have first
            for (size_t t = 0; t < itemTypes().size(); ++t) {
                Ware w{static_cast<uint8_t>(t), quote(world, *island, static_cast<uint8_t>(t), a.time, a.gluts, a.standings)};
                if ((w.price.sell == 0 && w.price.buy == 0) || (w.price.buy > 0) != sold) continue;
                for (const Island& v : m_villages) {
                    if (v.id() == m_island) continue;
                    if (const uint16_t pays = quote(world, v, w.type, a.time, a.gluts, a.standings).sell; pays > w.most) w.most = pays, w.best = &v;
                }
                wares.push_back(w);
            }
        if (const auto more = ManifestPanel::shop(ui, client, r.cutTop(ManifestPanel::kShopHeight))) order = more;
        searchField(ui, "search", r, m_search);
        std::erase_if(wares, [&](const Ware& w) { return !matches(m_search, {itemTypes()[w.type].name}); });
        // Columns: name, what they pay, best price elsewhere, button
        const float pays = r.lo.x + 0.34f * r.width(), elsewhere = r.lo.x + 0.40f * r.width();
        const float top = r.cutTop(32.0f).centre().y;
        draw.text({r.lo.x + 10.0f, top}, "Goods", quiet);
        draw.text({pays, top}, "They pay", {.size = quiet.size, .color = quiet.color, .align = 1.0f});
        draw.text({elsewhere, top}, "Best price elsewhere", quiet);
        constexpr float kRow = 40.0f;
        const Scrolled list(ui, "goods", r, kRow * static_cast<float>(wares.size()));
        Rect rows = list.rows;
        for (size_t i = 0; i < wares.size(); ++i) {
            const Ware& w = wares[i];
            Rect row = rows.cutTop(kRow);
            stripe(row, i);
            const float y = row.centre().y;
            draw.text({row.lo.x + 10.0f, y}, itemTitle(itemTypes()[w.type]), plain);
            if (w.price.sell > 0) goldTag(draw, {pays, y}, w.price.sell, plain.size, kInk);
            if (w.best) {
                const glm::vec2 way = w.best->square - island->square;
                const bool worth = w.price.buy > 0 && w.most > w.price.buy;
                draw.text({elsewhere, y}, std::format("{}  {}, {} {}", w.most, islandName(world, *w.best), distanceText(glm::length(way)), compassPoint(bearing(way))), {.size = 18.0f, .color = worth ? kGilt : kFaded});
            }
            const Ui::Scope item(ui, w.type);
            if (w.price.buy > 0 && smallButton(ui, "buy", row.cutRight(118.0f).inset(4.0f), std::format("Buy {}", w.price.buy), a.gold >= w.price.buy, true)) order = orderFor(Order::BuyGoods, w.type);
        }
    } else if (m_page == 2) {
        order = TacklePanel::shop(ui, client, r);
    } else if (m_page == 4) {
        gear.draw(ui, client, r, true);
    } else if (m_page == 3) {
        order = BookPanel::shop(ui, client, r, *island);
    } else {
        const auto offers = offersAt(world, *island, a.time, a.taken, a.standings);
        constexpr float kHead = 44.0f, kRow = 64.0f;
        const float high = kHead + kRow * static_cast<float>(std::max<size_t>(offers.size(), 1)) + (a.deliveries.empty() ? 0.0f : kHead + 12.0f + kRow * static_cast<float>(a.deliveries.size()));
        const Scrolled list(ui, "jobs", r, high);
        Rect rows = list.rows;
        const auto heading = [&](const char* text) { draw.text({rows.lo.x + 6.0f, rows.cutTop(kHead).centre().y}, text, {.size = 27.0f, .color = kInk, .face = Face::Title}); };
        // One job with a button. `more`: what else there is to say, behind the way there
        const auto job = [&](size_t i, uint8_t type, int16_t x, int16_t z, const std::string& more, const char* button, bool enabled) {
            const Ui::Scope one(ui, i);
            const Island to = world.islandInCell(x, z).value_or(Island{});
            const glm::vec2 way = to.square - island->square;
            Rect row = rows.cutTop(kRow);
            stripe(row, i);
            const std::string there = to.id() == m_island ? std::string("Here!") : std::format("{} to the {}", distanceText(glm::length(way)), compassPoint(bearing(way)));
            draw.text({row.lo.x + 10.0f, row.lo.y + 20.0f}, std::format("{} to {}", itemTitle(itemTypes()[type]), islandName(world, to)), {.size = 21.0f, .color = kInk});
            draw.text({row.lo.x + 26.0f, row.lo.y + 45.0f}, there + ".  " + more, quiet);
            return smallButton(ui, button, row.cutRight(122.0f).inset(4.0f, 13.0f), button, enabled);
        };
        heading("Wanted: a ship to take");
        if (offers.empty()) draw.text({rows.lo.x + 10.0f, rows.cutTop(kRow).centre().y}, "Nothing at the moment. Come back later.", quiet);
        for (const Offer& o : offers)
            if (job(o.index, o.type, o.cellX, o.cellZ, std::format("{} gold if it is there in {}{}", o.reward, clockText(static_cast<double>(o.seconds)), itemTypes()[o.type].fragile ? ".  Fragile!" : "") + (itemTypes()[o.type].special ? ".  Only for friends" : ""), "Take it", a.deliveries.size() < kMaxDeliveries))
                order = orderFor(Order::TakeJob, jobNumber(marketPeriod(a.time), o.index));
        if (!a.deliveries.empty()) {
            const Rect gap = rows.cutTop(12.0f);
            rule(draw, gap.lo.x, gap.hi.x, gap.centre().y);
            heading("What the crew has taken on");
            const Ui::Scope taken(ui, "taken");
            for (size_t i = 0; i < a.deliveries.size(); ++i) {
                const Delivery& d = a.deliveries[i];
                if (job(i, d.type, d.cellX, d.cellZ, jobText(d, a.time), "Give up", true)) order = orderFor(Order::GiveUpJob, static_cast<uint8_t>(i));
            }
        }
    }
    return order;
}

} // namespace game
