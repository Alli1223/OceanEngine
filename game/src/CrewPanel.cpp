#include "CrewPanel.hpp"

#include <engine/crew/Crew.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {

constexpr float kHandRow = 206.0f, kTaskRow = 48.0f, kPurse = 44.0f, kNoticeRow = 92.0f, kFace = 26.0f;

Color onScreen(glm::vec4 linear) {
    const auto channel = [](float v) { return static_cast<uint8_t>(std::lround(255.0f * std::pow(std::clamp(v, 0.0f, 1.0f), 1.0f / 2.2f))); };
    return Color(channel(linear.x), channel(linear.y), channel(linear.z));
}
std::string capital(std::string words) {
    if (!words.empty()) words[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(words[0])));
    return words;
}

// Their head in a round frame, in their own colours. Happy or not: 0..1.
void portrait(Canvas& draw, glm::vec2 at, float r, const Appearance& look, float mood) {
    const auto paints = paintsOf(look);
    const auto of = [&](Paint p) { return onScreen(paints[static_cast<size_t>(p)]); };
    const Rect frame = Rect::around(at, {2.0f * r, 2.0f * r});
    draw.circle(at, r + 3.0f, kDarkWood);
    draw.circle(at, r, Color(150, 186, 190));
    draw.pushClip(frame);
    draw.box(Rect::around(at + glm::vec2(0.0f, 0.98f * r), {1.36f * r, 0.80f * r}), of(Paint::Top), 0.3f * r);
    const glm::vec2 head = at + glm::vec2(0.0f, 0.02f * r);
    const bool hat = look[Feature::Hat] != 0;
    if (look[Feature::Hair] != 0) draw.circle(head - glm::vec2(0.0f, 0.10f * r), 0.56f * r, of(Paint::Hair));
    draw.circle(head + glm::vec2(0.0f, 0.06f * r), 0.47f * r, of(Paint::Skin));
    if (look[Feature::Beard] != 0) draw.box(Rect::around(head + glm::vec2(0.0f, 0.40f * r), {0.62f * r, 0.32f * r}), of(Paint::Hair), 0.15f * r);
    if (hat) {
        draw.box(Rect::around(head - glm::vec2(0.0f, 0.55f * r), {0.80f * r, 0.42f * r}), of(Paint::Hat), 0.18f * r);
        draw.box(Rect::around(head - glm::vec2(0.0f, 0.36f * r), {1.24f * r, 0.13f * r}), of(Paint::Hat), 0.06f * r);
    }
    for (const float side : {-1.0f, 1.0f}) draw.circle(head + glm::vec2(side * 0.18f * r, 0.02f * r), 0.055f * r, kIron);
    const float curve = 0.16f * r * (std::clamp(mood, 0.0f, 1.0f) - 0.45f); // of the mouth
    glm::vec2 last{};
    for (int i = 0; i <= 6; ++i) {
        const float x = static_cast<float>(i) / 3.0f - 1.0f;
        const glm::vec2 p = head + glm::vec2(0.17f * r * x, 0.26f * r + 2.0f * curve * (0.5f - x * x));
        if (i) draw.line(last, p, kIron, 2.0f);
        last = p;
    }
    draw.popClip();
}

void star(Canvas& draw, glm::vec2 at, float r, Color color) {
    std::array<glm::vec2, 10> points;
    for (size_t i = 0; i < points.size(); ++i) {
        const float a = 0.2f * 3.14159265f * static_cast<float>(i);
        points[i] = at + (i % 2 ? 0.45f : 1.0f) * r * glm::vec2(std::sin(a), -std::cos(a));
    }
    draw.polygon(points, color);
}

// What there is to do, five to a row, and how good they are at each. Returns the one pressed.
std::optional<CrewTask> tasks(Ui& ui, Rect where, const Hand& h, bool guns, bool willing) {
    Canvas& draw = ui.canvas;
    const Ui::Scope scope(ui, "tasks");
    std::optional<CrewTask> pressed;
    constexpr size_t kAcross = 5;
    const float wide = where.width() / static_cast<float>(kAcross);
    for (size_t i = 0; i < kCrewTasks; ++i) {
        const auto task = static_cast<CrewTask>(i);
        const glm::vec2 lo = where.lo + glm::vec2(wide * static_cast<float>(i % kAcross), kTaskRow * static_cast<float>(i / kAcross));
        const Rect cell = Rect::at(lo + glm::vec2(2.0f, 2.0f), {wide - 4.0f, kTaskRow - 5.0f});
        const bool on = h.task == task, able = willing && (task != CrewTask::Gunner || guns);
        const Ui::Response press = ui.button(ui.id(crewTask(task).id), cell, able);
        if (press.clicked && !on) pressed = task;
        draw.surface(cell, {.material = Material::Wood, .fill = on ? kWood : mix(kWood, kPaper, able ? 0.62f : 0.80f), .radius = 5.0f, .border = 1.6f, .edge = on ? kIron : fade(kIron, 0.6f), .seed = static_cast<float>(i), .glow = 0.6f * press.glow});
        const bool rest = task == CrewTask::Relax;
        draw.text(cell.centre() - glm::vec2(0.0f, rest ? 0.0f : 7.0f), crewTask(task).name, {.size = 17.0f, .color = on ? kCream : fade(kInk, able ? 1.0f : 0.45f), .align = 0.5f, .shadow = on ? 0.6f : 0.0f});
        if (rest) continue;
        for (int k = 0; k < 5; ++k) star(draw, {cell.centre().x + 13.0f * static_cast<float>(k - 2), cell.hi.y - 11.0f}, 5.5f, k < h.stars(task) ? (on ? kGold : fade(kGilt, able ? 1.0f : 0.5f)) : fade(kIron, on ? 0.5f : 0.18f));
    }
    return pressed;
}

// Who of the crew they like, and who not
std::string company(const CrewBook& crew, const Hand& h) {
    std::string friends, foes;
    for (const Hand& o : crew.hands) {
        const int on = o.id == h.id ? 0 : bond(h.temper, o.temper);
        if (on == 0) continue;
        std::string& list = on > 0 ? friends : foes;
        list += (list.empty() ? "" : ", ") + o.name;
    }
    if (friends.empty() && foes.empty()) return "Gets on with everybody aboard";
    if (foes.empty()) return "Friends with " + friends;
    return (friends.empty() ? std::string("Can't stand ") : "Friends with " + friends + ", can't stand ") + foes;
}

std::string bestAt(const TemperInfo& who) {
    std::string words;
    for (size_t i = 1; i < kCrewTasks; ++i)
        if (who.knack[i] >= 3) words += (words.empty() ? "" : " and ") + uncapital(crewTask(static_cast<CrewTask>(i)).name);
    return words.empty() ? "Good at a bit of everything" : "Best at: " + words;
}

} // namespace

std::optional<uint16_t> CrewPanel::draw(Ui& ui, const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    return m_view == View::Jobs ? jobs(ui, client) : board(ui, client);
}

// One of the crew: how they are, their tasks, and what else there is to say to them
std::optional<uint16_t> CrewPanel::hand(Ui& ui, const GameClient& client, Rect row, const Hand& h, bool atSea) {
    Canvas& draw = ui.canvas;
    const Ui::Scope scope(ui, static_cast<int>(h.id));
    std::optional<uint16_t> order;
    const auto slot = static_cast<uint8_t>(h.id - kFirstHand);
    const bool trouble = h.mischief != Mischief::None, plank = h.doing == CrewDoing::Plank;
    row = row.inset(4.0f, 8.0f);
    Rect head = row.cutTop(2.0f * kFace + 10.0f);
    portrait(draw, {head.lo.x + kFace + 6.0f, head.centre().y}, kFace, h.look, 0.01f * static_cast<float>(h.mood));
    head.cutLeft(2.0f * kFace + 24.0f);
    // What they think about it, and the last word on it
    Rect side = head.cutRight(312.0f);
    const float line = head.lo.y + 16.0f;
    draw.text({head.lo.x, line}, h.name, {.size = 25.0f, .color = kInk});
    draw.text({head.lo.x + draw.measure(h.name, {.size = 25.0f}).x + 12.0f, line + 1.0f}, uncapital(h.character().name), {.size = 18.0f, .color = kFaded});
    std::string doing = capital(doingWords(h.doing));
    if (trouble) {
        constexpr std::array<const char*, static_cast<size_t>(Mischief::Count)> kDeeds{"", "Asleep instead of working!", "Ringing the bell for fun!", "At the crew's food!", "Shouting that there is a monster!"};
        doing = kDeeds[static_cast<size_t>(h.mischief)];
    }
    draw.text({head.lo.x, line + 25.0f}, doing, {.size = 18.0f, .color = trouble ? kRed : kFaded});
    Rect gauges = side.cutLeft(118.0f);
    const auto share = [&](float y, const char* name, float full, Color color) {
        draw.text({gauges.lo.x + 34.0f, y}, name, {.size = 15.0f, .color = kFaded, .align = 1.0f});
        gauge(draw, {gauges.lo.x + 78.0f, y}, 34.0f, 0.0f, full, color);
    };
    share(line, "mood", 0.01f * static_cast<float>(h.mood), h.mood < 35 ? kRed : Color(72, 128, 60));
    share(line + 25.0f, "food", 1.0f - 0.01f * static_cast<float>(h.hunger), h.hunger > 60 ? kRed : Color(178, 124, 40));
    const bool mutiny = client.crew().mutiny;
    if (!plank) {
        Rect top = side.cutTop(29.0f);
        if (smallButton(ui, "praise", top.cutLeft(0.5f * top.width() - 2.0f), "Praise")) order = orderFor(Order::PraiseHand, slot);
        top.cutLeft(4.0f);
        if (smallButton(ui, "scold", top, "Tell off", trouble || h.strikes > 0)) order = orderFor(Order::ScoldHand, slot);
        side.cutTop(4.0f);
        if (h.strikes > 0) {
            if (smallButton(ui, "plank", side.cutTop(29.0f), "Walk the plank", atSea)) order = orderFor(Order::PlankHand, slot);
        } else draw.text(side.cutTop(29.0f).centre(), mutiny ? "In mutiny!" : "Behaves well", {.size = 16.0f, .color = mutiny ? kRed : kFaded, .align = 0.5f});
    }
    const Rect more = row.cutTop(24.0f);
    const std::string wish = h.wish.kind == CrewWish::Kind::None ? "" : capital(wishWords(h.wish, *client.world()));
    draw.text({more.lo.x + 6.0f, more.centre().y}, wish.empty() ? company(client.crew(), h) : wish, {.size = 17.0f, .color = wish.empty() ? kFaded : kGilt});
    if (!plank) {
        const BoatState* ship = client.boats().empty() ? nullptr : &client.boats().front();
        if (const auto task = tasks(ui, row, h, ship && !ship->spec().guns.empty(), !mutiny)) order = orderFor(Order::AssignHand, assignment(h.id, *task));
    }
    return order;
}

// What they are owed, or want before they give the ship back; and what they all wear
std::optional<uint16_t> CrewPanel::purse(Ui& ui, const GameClient& client, Rect row) {
    Canvas& draw = ui.canvas;
    const Ui::Scope scope(ui, "purse");
    const CrewBook& crew = client.crew();
    const uint32_t gold = client.adventure().gold, due = crew.mutiny ? demands(crew) : crew.owed;
    std::optional<uint16_t> order;
    const float y = row.centre().y;
    if (crew.mutiny) {
        const Rect pay = Rect::around({row.hi.x - 72.0f, y}, {136.0f, 32.0f});
        draw.text({row.lo.x + 6.0f, y}, "The crew has taken the ship! Pay them, or win them round.", {.size = 19.0f, .color = kRed});
        if (smallButton(ui, "pay", pay, std::format("Pay {}", due), gold >= due, true)) order = orderFor(Order::ShareOut, 0);
        return order;
    }
    draw.text({row.lo.x + 6.0f, y}, "Their share", {.size = 18.0f, .color = kFaded});
    const Rect pay = Rect::around({row.lo.x + 172.0f, y}, {136.0f, 32.0f});
    if (due == 0) draw.text(pay.centre(), "is paid", {.size = 18.0f, .color = kFaded, .align = 0.5f});
    else if (smallButton(ui, "pay", pay, std::format("Pay {}", due), gold >= due, true)) order = orderFor(Order::ShareOut, 0);
    // Clothes: another cut, another colour
    const auto styles = uniforms();
    const auto wear = [&](size_t style, size_t dye) { order = orderFor(Order::ChooseUniform, uniformOf({static_cast<uint8_t>(style), static_cast<uint8_t>(dye)})); };
    const Rect cut = Rect::around({row.hi.x - 122.0f, y}, {236.0f, 32.0f});
    Rect all = cut;
    const Rect dye = all.cutRight(48.0f);
    all.cutRight(4.0f);
    if (smallButton(ui, "cut", all, styles[crew.uniform.style % styles.size()])) wear((crew.uniform.style + 1u) % styles.size(), crew.uniform.dye);
    if (crew.uniform.style) {
        if (smallButton(ui, "dye", dye, "")) wear(crew.uniform.style, (crew.uniform.dye + 1u) % 16u);
        Appearance sample{};
        sample[Feature::TopDye] = crew.uniform.dye;
        draw.circle(dye.centre(), 10.0f, kIron);
        draw.circle(dye.centre(), 8.0f, onScreen(paintsOf(sample)[static_cast<size_t>(Paint::Top)]));
    }
    return order;
}

// Somebody on a beach who has been made to walk the plank
std::optional<uint16_t> CrewPanel::castaway(Ui& ui, const GameClient& client) {
    const PlayerState& self = client.predicted();
    const CrewBook& crew = client.crew();
    const auto c = std::ranges::find(crew.castaways, m_who, [](const Castaway& o) { return o.hand.id; });
    if (c == crew.castaways.end() || self.boat || glm::length(self.position - c->beach) > 9.0f) return close(), std::nullopt;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "castaway");
    const float high = 250.0f;
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 14.0f}, {std::min(620.0f, 0.6f * screen.x), high}), "A word with " + c->hand.name, 61.0f);
    Rect foot = r.cutBottom(40.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 2.0f), "Leave them");
    foot.cutRight(10.0f);
    Rect head = r.cutTop(2.0f * kFace + 14.0f);
    portrait(draw, {head.lo.x + kFace + 6.0f, head.centre().y}, kFace, c->hand.look, c->angry ? 0.0f : 0.35f);
    head.cutLeft(2.0f * kFace + 24.0f);
    draw.text({head.lo.x, head.lo.y + 18.0f}, c->hand.name, {.size = 25.0f, .color = kInk});
    draw.text({head.lo.x, head.lo.y + 43.0f}, c->angry ? "Soaked, sandy and furious" : "Soaked, sandy and sorry", {.size = 18.0f, .color = c->angry ? kRed : kFaded});
    draw.text({r.lo.x + 4.0f, r.lo.y + 16.0f}, c->angry ? "Left here, they find their way to a harbour, and tell everybody there about you: hands will cost more." : "Left here, they find their way to a harbour, and look for a ship again.", {.size = 18.0f, .color = kFaded, .wrap = r.width() - 8.0f});
    std::optional<uint16_t> order;
    const bool full = crew.hands.size() >= kMostHands;
    const uint32_t price = c->angry ? c->price : 0u;
    if (smallButton(ui, "back", foot.cutRight(236.0f).inset(0.0f, 2.0f), full ? "No bunk left" : price ? std::format("Take them back {}", price) : "Take them back", !full && client.adventure().gold >= price, price > 0)) order = orderFor(Order::TakeBack, static_cast<uint8_t>(c->hand.id - kFirstHand));
    if (shut || order) close();
    return order;
}

std::optional<uint16_t> CrewPanel::board(Ui& ui, const GameClient& client) {
    const PlayerState& self = client.predicted();
    const CrewBook& crew = client.crew();
    const BoatState* ship = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    const Hand* one = m_view == View::One ? crew.find(m_who) : nullptr;
    if (m_view == View::One && isCastaway(m_who)) return castaway(ui, client);
    if (m_view == View::One) {
        const auto body = std::ranges::find(client.others(), m_who, &PlayerSnapshot::id);
        if (!one || body == client.others().end() || body->state.boat != self.boat || glm::length(body->state.position - self.position) > 7.0f) return close(), std::nullopt; // gone about their work
    } else if (!atCrewBoard(self, client.boats())) return close(), std::nullopt;
    const bool atSea = ship && outAtSea(*ship, *client.world());
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "crew");
    const float high = one ? 410.0f : std::min(820.0f, screen.y - 110.0f), wide = std::min(760.0f, 0.70f * screen.x);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 14.0f}, {wide, high}), one ? "A word with " + one->name : std::string("The crew"), 47.0f);
    Rect foot = r.cutBottom(40.0f);
    r.cutBottom(6.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 2.0f), "Close");
    std::optional<uint16_t> order;
    std::string note;
    if (one) {
        order = hand(ui, client, r.cutTop(kHandRow), *one, atSea);
        rule(draw, r.lo.x, r.hi.x, r.cutTop(8.0f).centre().y);
        draw.text({r.lo.x + 4.0f, r.lo.y + 16.0f}, one->character().about, {.size = 18.0f, .color = kFaded, .wrap = r.width() - 8.0f});
        note = crewTask(one->task).about;
    } else if (crew.hands.empty()) {
        draw.text(r.centre() - glm::vec2(0.0f, 14.0f), "Nobody has signed on yet.", {.size = 23.0f, .color = kInk, .align = 0.5f});
        draw.text(r.centre() + glm::vec2(0.0f, 16.0f), "Large harbours have a job board on the quay.", {.size = 19.0f, .color = kFaded, .align = 0.5f});
    } else {
        if (const auto deal = purse(ui, client, r.cutTop(kPurse))) order = deal;
        rule(draw, r.lo.x, r.hi.x, r.cutTop(4.0f).centre().y);
        const Scrolled list(ui, "hands", r, kHandRow * static_cast<float>(crew.hands.size()));
        Rect rows = list.rows;
        for (const Hand& h : crew.hands) {
            const Rect row = rows.cutTop(kHandRow);
            if (const auto wish = hand(ui, client, row, h, atSea)) order = wish;
            rule(draw, row.lo.x, row.hi.x, row.hi.y - 1.0f);
        }
        const auto on = [&](CrewTask t) { return std::ranges::any_of(crew.hands, [&](const Hand& h) { return h.task == t; }); };
        if (crew.mutiny) note = "Praise and good food help as well.";
        else if (on(CrewTask::Navigate) && client.chart().course.empty()) note = "Put a mark on the chart, and the navigator will sail there.";
        else if (on(CrewTask::Gunner)) note = "K fires a broadside: look where it should go.";
        else if (!on(CrewTask::Galley)) note = "Somebody ought to fish and cook: nobody works well hungry.";
        else if (std::ranges::any_of(crew.hands, [](const Hand& h) { return h.strikes > 0; }) && !atSea) note = "The plank is only for out at sea.";
        else note = "Hands off the helm, and the navigator takes it.";
    }
    draw.text({foot.lo.x, foot.centre().y}, note, {.size = 17.0f, .color = kFaded, .wrap = foot.width() - 12.0f});
    if (shut) close();
    return order;
}

std::optional<uint16_t> CrewPanel::jobs(Ui& ui, const GameClient& client) {
    const auto harbour = atJobBoard(client.predicted(), client.boats(), *client.simulation());
    if (!harbour) return close(), std::nullopt; // walked away
    const CrewBook& crew = client.crew();
    const uint32_t gold = client.adventure().gold;
    Canvas& draw = ui.canvas;
    const glm::vec2 screen = ui.screen();
    const Ui::Scope scope(ui, "jobs");
    const float high = std::min(560.0f, screen.y - 130.0f);
    Rect r = panel(ui, Rect::at({0.03f * screen.x, 0.5f * (screen.y - high) - 18.0f}, {std::min(720.0f, 0.66f * screen.x), high}), "Job board", 53.0f);
    Rect foot = r.cutBottom(42.0f);
    r.cutBottom(6.0f);
    const bool shut = smallButton(ui, "close", foot.cutRight(120.0f).inset(0.0f, 2.0f), "Close");
    goldTag(draw, {foot.hi.x - 12.0f, foot.centre().y}, gold, 24.0f, kInk);
    draw.text({foot.lo.x, foot.centre().y}, m_page == 0 ? "Others come by tomorrow." : std::format("{} of {} bunks are taken.", crew.hands.size(), kMostHands), {.size = 18.0f, .color = kFaded});
    constexpr std::array<const char*, 2> kPages{"Looking for a ship", "Your crew"};
    tabs(ui, "pages", r.cutTop(36.0f), kPages, m_page);
    r.cutTop(8.0f);
    std::optional<uint16_t> order;
    const auto notice = [&](const Rect& row, const std::string& name, const TemperInfo& who, const Appearance& look, float mood, bool faded) {
        portrait(draw, {row.lo.x + kFace + 8.0f, row.centre().y}, kFace, look, mood);
        const float x = row.lo.x + 2.0f * kFace + 28.0f, y = row.lo.y + 20.0f;
        draw.text({x, y}, name, {.size = 25.0f, .color = faded ? kFaded : kInk});
        draw.text({x + draw.measure(name, {.size = 25.0f}).x + 12.0f, y + 1.0f}, uncapital(who.name) + ".  " + bestAt(who), {.size = 18.0f, .color = kGilt});
        draw.text({x, y + 33.0f}, who.about, {.size = 17.0f, .color = kFaded, .wrap = row.hi.x - 142.0f - x});
        rule(draw, row.lo.x, row.hi.x, row.hi.y - 1.0f);
    };
    if (m_page == 0) {
        const auto all = onTheBoard(*harbour, dayOf(*client.simulation(), client.viewTime()), crew, client.viewTime());
        const Scrolled list(ui, "applicants", r, kNoticeRow * static_cast<float>(all.size()));
        Rect rows = list.rows;
        for (size_t i = 0; i < all.size(); ++i) {
            const Applicant& a = all[i];
            const Ui::Scope one(ui, i);
            const Rect row = rows.cutTop(kNoticeRow);
            const bool free = available(a, crew);
            const auto known = std::ranges::find(crew.castaways, a.key, [](const Castaway& c) { return c.hand.key; });
            TemperInfo who = temperInfo(a.temper);
            if (known != crew.castaways.end()) who.about = known->angry ? "Tells everybody that you made them walk the plank. Would come back, for more gold." : "You made them walk the plank. They would like to come back all the same.";
            notice(row, a.name, who, a.look, known != crew.castaways.end() && known->angry ? 0.0f : temperInfo(a.temper).cheer, !free);
            const Rect button = Rect::around({row.hi.x - 66.0f, row.centre().y}, {124.0f, 36.0f});
            if (!free) draw.text(button.centre(), std::ranges::any_of(crew.hands, [&](const Hand& h) { return h.key == a.key; }) ? "Signed on" : "Not again", {.size = 18.0f, .color = kFaded, .align = 0.5f});
            else if (crew.hands.size() >= kMostHands) draw.text(button.centre(), "No bunk left", {.size = 18.0f, .color = kFaded, .align = 0.5f});
            else if (smallButton(ui, "hire", button, std::format("Hire {}", a.price), gold >= a.price, true)) order = orderFor(Order::HireHand, static_cast<uint8_t>(i));
        }
    } else if (crew.hands.empty()) {
        draw.text(r.centre(), "Nobody has signed on yet.", {.size = 22.0f, .color = kFaded, .align = 0.5f});
    } else {
        const Scrolled list(ui, "crew", r, kNoticeRow * static_cast<float>(crew.hands.size()));
        Rect rows = list.rows;
        for (const Hand& h : crew.hands) {
            const Ui::Scope one(ui, static_cast<int>(h.id));
            const Rect row = rows.cutTop(kNoticeRow);
            notice(row, h.name, h.character(), h.look, 0.01f * static_cast<float>(h.mood), false);
            if (smallButton(ui, "dismiss", Rect::around({row.hi.x - 66.0f, row.centre().y}, {124.0f, 36.0f}), "Let go")) order = orderFor(Order::DismissHand, static_cast<uint8_t>(h.id - kFirstHand));
        }
    }
    if (shut) close();
    return order;
}

} // namespace game
