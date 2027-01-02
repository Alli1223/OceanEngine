#include "JoinPanel.hpp"

#include "Crews.hpp"

#include <engine/boats/Boat.hpp>
#include <engine/world/IslandName.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {
constexpr float kRow = 64.0f, kHead = 38.0f, kWide = 540.0f, kEdge = 0.03f;
float panelWidth(glm::vec2 screen) { return std::min(kWide, 0.5f * screen.x); }

const Homestead* homeOf(const GameClient& client) {
    const auto& all = client.homesteads();
    const auto it = std::ranges::find_if(all, [&](const Homestead& h) { const Resident* r = h.resident(client.name()); return r && r->home; });
    return it == all.end() ? nullptr : &*it;
}

bool nobodys(const GameClient& client, uint16_t ship) { return client.ownerOf(ship).empty() && ship != client.boats().front().id; }

// "Anna, Bo and Cy"
std::string listed(const std::vector<std::string>& names) {
    std::string all;
    for (size_t i = 0; i < names.size(); ++i) all += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    return all;
}

std::string crewOf(const GameClient& client, uint16_t ship) {
    std::vector<std::string> names;
    if (client.self().ship == ship && !client.asked()) names.push_back("you");
    for (const PlayerSnapshot& p : client.others())
        if (player(p.id) && p.state.ship == ship) names.push_back(p.name);
    const std::string& owner = client.ownerOf(ship);
    const bool here = owner.empty() || owner == client.name() || std::ranges::any_of(client.others(), [&](const PlayerSnapshot& p) { return p.name == owner; });
    return (names.empty() ? std::string("Nobody sails on her just now") : "Crew: " + listed(names)) + (here ? "" : ". " + owner + " is not here today");
}
} // namespace

void JoinPanel::follow(const GameClient* client) {
    const bool playing = client && client->playing() && !client->boats().empty();
    const bool asked = playing && client->asked() && client->choosing() == 0;
    if (asked && !m_asked) open();
    if (!playing || (m_asked && !asked)) m_open = false; // they have their answer
    m_asked = asked;
    if (!std::exchange(m_fresh, false) || !playing) return;
    m_designs = savedDesigns(designsFolder());
    m_chosen = Choice{Kind::Ship, client->self().ship};
    m_seen.reset(), m_note.clear();
    m_take = m_sent = false, m_waiting = 0.0f, m_step = 0;
}

void JoinPanel::step(int by) { m_step += by; }

std::vector<JoinPanel::Choice> JoinPanel::choices(const GameClient& client) const {
    std::vector<Choice> all;
    const auto ships = [&](auto&& which) {
        for (const BoatState& b : client.boats())
            if (!b.spec().tender && !isTrader(b.id) && which(b.id)) all.push_back({Kind::Ship, b.id});
    };
    ships([&](uint16_t b) { return client.ownerOf(b) != client.name() && !nobodys(client, b); });
    ships([&](uint16_t b) { return client.ownerOf(b) == client.name(); });
    ships([&](uint16_t b) { return nobodys(client, b); });
    const auto there = [&](auto&& like) { return std::ranges::any_of(client.ships(), [&](const FittedBoat& f) { return (client.ownerOf(f.boat) == client.name() || nobodys(client, f.boat)) && like(f); }); };
    for (size_t i = 0; i < m_designs.size(); ++i)
        if (!there([&](const FittedBoat& f) { return f.title == m_designs[i].design.name; })) all.push_back({Kind::Design, static_cast<uint16_t>(i)});
    for (uint16_t t = 0; t < shipTypes().size(); ++t)
        if (!there([&](const FittedBoat& f) { const BoatState* b = findBoat(client.boats(), f.boat); return b && b->type == t && f.title.empty(); })) all.push_back({Kind::Stock, t});
    if (client.asked() && homeOf(client)) all.push_back({Kind::Home, 0});
    return all;
}

std::optional<JoinPanel::Wish> JoinPanel::draw(Ui& ui, const GameClient& client) {
    if (!m_open) return std::nullopt;
    const std::vector<Choice> all = choices(client);
    if (all.empty()) return std::nullopt;
    auto at = std::ranges::find(all, m_chosen.value_or(all.front()));
    if (at == all.end()) at = all.begin();
    const auto n = static_cast<int>(all.size());
    const size_t now = static_cast<size_t>(((static_cast<int>(at - all.begin()) + std::exchange(m_step, 0)) % n + n) % n);
    m_chosen = all[now];
    m_waiting = std::max(m_waiting - ui.dt(), 0.0f);
    if (m_sent && !client.bringing()) {
        m_sent = false, m_waiting = 0.0f;
        if (client.brought() == BringResult::Welcome) m_open = false;
        else m_note = client.brought() == BringResult::NoRoom ? "There is no room here for another ship." : "She cannot be brought here.";
    }

    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "join");
    const auto free = [&](const Choice& c) { return c.kind == Kind::Ship && nobodys(client, c.which); };
    const auto group = [&](const Choice& c) { return c.kind == Kind::Home ? 2 : c.kind == Kind::Ship && client.ownerOf(c.which) != client.name() && !free(c) ? 0 : 1; };
    float content = kRow * static_cast<float>(all.size());
    for (size_t i = 0; i < all.size(); ++i) content += i == 0 || group(all[i]) != group(all[i - 1]) ? kHead : 0.0f;
    const float high = std::min(content + 196.0f, screen.y - 80.0f);
    Rect r = panel(ui, Rect::at({kEdge * screen.x, 0.5f * (screen.y - high)}, {panelWidth(screen), high}), m_asked ? "With whom do you sail?" : "Ships and crews", 53.0f);
    const Rect foot = r.cutBottom(56.0f);
    const Rect says = r.cutBottom(34.0f);
    r.cutBottom(4.0f);
    draw.text({says.lo.x + 6.0f, says.centre().y}, m_note.empty() ? "All share gold and goods. To change later: Esc, Ships and crews." : m_note, {.size = 16.0f, .color = m_note.empty() ? kFaded : kRed});
    {
        const Scrolled list(ui, "list", r, content);
        Rect rows = list.rows;
        for (size_t i = 0; i < all.size(); ++i) {
            const Choice& c = all[i];
            if (i == 0 || group(c) != group(all[i - 1])) {
                constexpr std::array<const char*, 3> kHeads{"Join somebody's crew", "Sail your own ship", "Start ashore"};
                const Rect head = rows.cutTop(kHead);
                draw.text({head.lo.x + 6.0f, head.centre().y + 2.0f}, kHeads[static_cast<size_t>(group(c))], {.size = 22.0f, .color = kGilt});
                game::rule(draw, head.lo.x, head.hi.x, head.hi.y - 2.0f);
            }
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kRow).inset(0.0f, 2.0f);
            const bool chosen = i == now, on = ui.mouse() && row.contains(*ui.mouse()) && r.contains(*ui.mouse());
            if (const float lit = ui.ease(ui.id("row"), chosen ? 1.0f : on ? 0.45f : 0.0f, 16.0f); lit > 0.01f) draw.box(row, {190, 124, 44, static_cast<int>(110.0f * lit)}, 6.0f);
            if (ui.button(ui.id("pick"), row).clicked) m_chosen = c, m_note.clear();
            std::string title, more;
            switch (c.kind) {
            case Kind::Ship: {
                title = capital(shipTitle(client, c.which)), more = free(c) ? "She lies here and belongs to nobody: she can be yours" : crewOf(client, c.which);
                if (const std::string& owner = client.ownerOf(c.which); !owner.empty() && owner != client.name() && !title.starts_with(owner)) title += ", of " + owner;
                break;
            }
            case Kind::Design: title = m_designs[c.which].design.name, more = std::format("Your own design: {}. She drops anchor near the first ship", shipTypes()[m_designs[c.which].design.type].name); break;
            case Kind::Stock: title = shipTypes()[c.which].name, more = std::format("New from the yard: {:.0f} m long, {} {}{}", static_cast<double>(2.0f * boatModel(c.which).halfLength), shipTypes()[c.which].sails.size(), shipTypes()[c.which].sails.size() == 1 ? "sail" : "sails", shipTypes()[c.which].guns.empty() ? "" : std::format(", {} guns", shipTypes()[c.which].guns.size())); break;
            case Kind::Home:
                if (const Homestead* home = homeOf(client)) {
                    const auto island = client.world()->islandInCell(home->cellX, home->cellZ);
                    title = "At home", more = capital(townTitle(client, *home)) + (island ? " on " + islandName(*client.world(), *island) : "");
                }
                break;
            }
            draw.text({row.lo.x + 14.0f, row.lo.y + 20.0f}, title, {.size = 23.0f, .color = chosen ? kRed : kInk});
            draw.text({row.lo.x + 14.0f, row.lo.y + 44.0f}, more, {.size = 16.5f, .color = kFaded});
        }
    }
    const Choice& c = *m_chosen;
    const bool mine = c.kind == Kind::Ship && client.self().ship == c.which && !client.asked();
    const char* label = c.kind == Kind::Home ? "Start at home" : c.kind == Kind::Stock ? "Sail her" : c.kind == Kind::Design ? "Bring her" : free(c) ? "Take her" : mine || client.ownerOf(c.which) == client.name() ? "Go aboard" : "Join this crew";
    const bool ready = m_waiting <= 0.0f;
    const Rect button = Rect::at(foot.centre() - glm::vec2(m_asked ? 130.0f : 200.0f, 23.0f), {260.0f, 46.0f});
    const bool go = boardButton(ui, "take", button, label, 25.0f, ready) || (std::exchange(m_take, false) && ready);
    if (!m_asked && smallButton(ui, "close", Rect::at({button.hi.x + 20.0f, foot.centre().y - 18.0f}, {110.0f, 36.0f}), "Not now")) m_open = false;
    if (!go) return std::nullopt;
    m_waiting = 2.0f, m_note.clear();
    Wish wish;
    switch (c.kind) {
    case Kind::Ship: wish.order = {.order = orderFor(Order::SailWith, 0), .extra = c.which}; break;
    case Kind::Stock: wish.order = {.order = orderFor(Order::SailOwn, static_cast<uint8_t>(c.which))}; break;
    case Kind::Home: wish.order = {.order = orderFor(Order::StartAtHome, 0)}; break;
    case Kind::Design: wish.design = &m_designs[c.which].design, m_sent = true, m_waiting = 20.0f; break;
    }
    if (!m_asked && c.kind != Kind::Design) m_open = false;
    return wish;
}

void JoinPanel::look(FlyCamera& camera, GameClient& client, glm::vec2 screen, float dt) {
    if (!m_open || !m_chosen || client.boats().empty() || !client.world()) return;
    const Homestead* home = m_chosen->kind == Kind::Home ? homeOf(client) : nullptr;
    const BoatState* ship = m_chosen->kind == Kind::Ship ? findBoat(client.boats(), m_chosen->which) : nullptr;
    if (!ship) ship = &client.boats().front(); // a new one will lie near her
    const float size = home ? 26.0f : boatModel(ship->type).halfLength;
    const glm::vec3 middle = home && !home->pieces.empty() ? home->pieces.front().position + glm::vec3(0.0f, 4.0f, 0.0f) : glm::vec3(ship->position.x, 0.62f * size, ship->position.z);
    const Choice seen = home ? *m_chosen : Choice{Kind::Ship, ship->id};
    const float soon = m_seen == seen ? 1.0f - std::exp(-5.0f * dt) : 1.0f; // from one to the next at once
    m_seen = seen;
    m_size += (size - m_size) * soon, m_middle += (middle - m_middle) * soon;
    const float aspect = screen.x / std::max(screen.y, 1.0f), half = std::tan(0.5f * camera.fovY());
    const float covered = kEdge + panelWidth(screen) / screen.x, free = 1.0f - covered;
    const float away = std::max(1.65f * m_size / (half * aspect * free), 1.5f * m_size / half);
    // From the side on which there is most water, so that no hill is in between
    float out = 0.0f, lowest = 1e9f;
    const float abeam = home ? home->pieces.front().yaw : ship->heading() + 1.2f;
    for (int i = 0; i < 8; ++i) {
        const float a = abeam + 0.785398f * static_cast<float>(i);
        float top = 0.02f * static_cast<float>(i);
        for (const float share : {0.35f, 0.7f, 1.0f}) top = std::max(top, client.world()->height(glm::vec2(m_middle.x + share * away * std::sin(a), m_middle.z + share * away * std::cos(a))));
        if (top < lowest - 0.5f) lowest = top, out = a;
    }
    glm::vec3 eye = m_middle + away * glm::vec3(std::sin(out), home ? 0.4f : 0.16f, std::cos(out));
    eye.y = std::max(eye.y, client.world()->height(glm::vec2(eye.x, eye.z)) + 4.0f);
    client.lookAround(eye);
    const float aside = std::atan(covered * half * aspect), way = out + glm::pi<float>() + aside;
    const float down = (m_middle.y - eye.y) / away;
    camera.lookAt(eye, eye + glm::vec3(std::sin(way), down, std::cos(way)));
}

} // namespace game
