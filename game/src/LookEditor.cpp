#include "LookEditor.hpp"

#include <engine/core/Hash.hpp>
#include <engine/render/Camera.hpp>
#include <engine/render/CharacterRenderer.hpp>

#include <GLFW/glfw3.h>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>

namespace game {

using namespace ocean;

namespace {

constexpr std::array<const char*, static_cast<size_t>(LookTab::Count)> kTabs{"Body", "Face", "Hair", "Clothes"};
constexpr float kChoiceRow = 42.0f, kPanel = 560.0f, kMargin = 34.0f;
constexpr float kLabel = 128.0f;

Color shown(glm::vec3 linear) { // about as it looks in daylight
    const glm::vec3 c = glm::pow(glm::clamp(linear * 1.1f, 0.0f, 1.0f), glm::vec3(1.0f / 2.2f)) * 255.0f;
    return {static_cast<int>(c.r), static_cast<int>(c.g), static_cast<int>(c.b)};
}

// A colour of something that is not worn cannot be seen
bool matters(const Appearance& look, Feature f) {
    switch (f) {
    case Feature::HatDye: return look[Feature::Hat] != 0;
    case Feature::NeckDye: return look[Feature::Neck] != 0;
    case Feature::OverDye: return look[Feature::Over] != 0;
    case Feature::ShoeDye: return look[Feature::Shoes] != 0;
    case Feature::HairColour: return look[Feature::Hair] != 0 || look[Feature::Beard] != 0 || look[Feature::Brows] != 0;
    default: return true;
    }
}

} // namespace

void LookEditor::open(const Appearance& look) {
    m_open = true;
    m_look = m_before = look;
    m_tab = 0;
    m_turn = 0.35f, m_close = m_wheel = 0.0f;
    m_draws = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    m_actor = {};
}

void LookEditor::row(Ui& ui, Rect& rows, Feature f) {
    const FeatureInfo& info = featureInfo(f);
    const Ui::Scope scope(ui, static_cast<size_t>(f));
    Canvas& draw = ui.canvas;
    const bool on = matters(m_look, f);
    uint8_t& chosen = m_look[f];
    const size_t count = info.count();

    if (info.kind == FeatureInfo::Kind::Colour) {
        constexpr float kSwatch = 34.0f;
        const size_t perLine = count > 12 ? (count + 1) / 2 : count;
        const auto lines = static_cast<float>((count + perLine - 1) / perLine);
        const Rect all = rows.cutTop(kSwatch * lines + 8.0f);
        const float alpha = on ? 1.0f : 0.35f;
        draw.text({all.lo.x + 4.0f, all.lo.y + 0.5f * kSwatch}, info.name, {.size = 20.0f, .color = fade(kInk, alpha)});
        const float step = std::min(42.0f, (all.width() - kLabel - 8.0f) / static_cast<float>(perLine));
        for (size_t i = 0; i < count; ++i) {
            const glm::vec2 at{all.lo.x + kLabel + step * (static_cast<float>(i % perLine) + 0.5f), all.lo.y + kSwatch * (static_cast<float>(i / perLine) + 0.5f)};
            const Ui::Response r = ui.button(ui.id(std::to_string(i)), Rect::around(at, {step, kSwatch}), on);
            if (r.clicked) chosen = static_cast<uint8_t>(i);
            const float lit = ui.ease(ui.id(std::to_string(i)) ^ 1, chosen == i && on ? 1.0f : 0.0f, 18.0f), radius = 11.5f + 1.5f * r.glow + 1.5f * lit;
            draw.circle(at, radius + 1.8f, fade(kIron, alpha));
            draw.circle(at, radius, fade(shown(info.colours[i]), alpha));
            if (lit > 0.02f) draw.ring(at, radius + 3.0f, fade(kGilt, lit), 3.0f);
            if (r.focused) draw.ring(at, radius + 5.0f, kRed, 2.0f);
        }
        return;
    }
    Rect line = rows.cutTop(kChoiceRow);
    draw.text({line.lo.x + 4.0f, line.centre().y}, info.name, {.size = 20.0f, .color = kInk});
    line.lo.x += kLabel;
    if (info.kind == FeatureInfo::Kind::Amount) {
        float value = static_cast<float>(chosen);
        if (slider(ui, "amount", line.inset(4.0f, 0.0f), value, 0.0f, static_cast<float>(count - 1))) chosen = static_cast<uint8_t>(std::lround(value));
        return;
    }
    const Rect back = line.cutLeft(44.0f).inset(2.0f, 4.0f), next = line.cutRight(44.0f).inset(2.0f, 4.0f);
    const auto n = static_cast<uint8_t>(count);
    if (smallButton(ui, "back", back, "<")) chosen = static_cast<uint8_t>((chosen + n - 1) % n);
    if (smallButton(ui, "next", next, ">")) chosen = static_cast<uint8_t>((chosen + 1) % n);
    if (ui.button(ui.id("name"), line).clicked) chosen = static_cast<uint8_t>((chosen + 1) % n);
    draw.text(line.centre(), info.choices[chosen], {.size = 21.0f, .color = kInk, .align = 0.5f});
}

LookEditor::Result LookEditor::draw(Ui& ui, const char* title) {
    if (!m_open) return Result::Cancelled;
    Result result = Result::Open;
    ui.claimMouse();
    const Ui::Scope scope(ui, "look");
    const glm::vec2 screen = ui.screen();

    // The person can be turned, and looked at more closely
    const Rect beside{{kMargin + kPanel, 0.0f}, screen};
    const Ui::Dragged drag = ui.drag(ui.id("person"), beside);
    if (drag.dragging) m_turn += 0.011f * drag.moved.x;
    if (drag.hovered && ui.wheel() != 0.0f) m_wheel = std::clamp(m_wheel + 0.25f * ui.wheel(), -1.0f, 1.0f);
    prompt(ui, {0.5f * (beside.lo.x + beside.hi.x), screen.y - 46.0f}, "Drag  turn around     Wheel  closer", {.size = 18.0f});

    const float high = std::min(700.0f, screen.y - 110.0f);
    Rect r = panel(ui, Rect::at({kMargin, 0.5f * (screen.y - high) + 12.0f}, {std::min(kPanel, 0.6f * screen.x), high}), title, 21.0f);
    const size_t before = m_tab;
    tabs(ui, "tabs", r.cutTop(38.0f), kTabs, m_tab);
    if (m_tab != before) m_wheel = 0.0f;
    r.cutTop(12.0f);

    Rect foot = r.cutBottom(54.0f);
    r.cutBottom(10.0f);
    Rect chance = r.cutBottom(38.0f);
    r.cutBottom(8.0f);
    if (smallButton(ui, "random", chance.cutLeft(0.5f * chance.width()).inset(4.0f, 0.0f), "Surprise me")) m_look = Appearance::random(hashCombine(++m_draws, 0x5a11u));
    if (smallButton(ui, "before", chance.inset(4.0f, 0.0f), "As before", m_look != m_before)) m_look = m_before;
    if (boardButton(ui, "cancel", foot.cutLeft(0.5f * foot.width()).inset(6.0f, 0.0f), "Cancel", 26.0f)) result = Result::Cancelled;
    if (boardButton(ui, "done", foot.inset(6.0f, 0.0f), "That's me", 26.0f)) result = Result::Done;

    // A first pass over the rows only measures them
    float height = 0.0f;
    for (size_t i = 0; i < kFeatureCount; ++i) {
        const FeatureInfo& info = featureInfo(static_cast<Feature>(i));
        if (static_cast<size_t>(info.tab) == m_tab) height += info.kind != FeatureInfo::Kind::Colour ? kChoiceRow : info.count() > 12 ? 76.0f : 42.0f;
    }
    const Scrolled scrolled(ui, kTabs[m_tab], r, height);
    Rect rows = scrolled.rows;
    for (size_t i = 0; i < kFeatureCount; ++i)
        if (static_cast<size_t>(featureInfo(static_cast<Feature>(i)).tab) == m_tab) row(ui, rows, static_cast<Feature>(i));

    if (ui.keyPressed(GLFW_KEY_ESCAPE)) result = Result::Cancelled;
    return result;
}

void LookEditor::show(FlyCamera& camera, CharacterRenderer& out, const Spot& spot, glm::vec2 screen, float dt) {
    if (!m_open) return;
    if (m_dressed.look != m_look) m_dressed = Dressed(m_look);
    const auto tab = static_cast<LookTab>(m_tab);
    const float wanted = std::clamp((tab == LookTab::Face ? 1.0f : tab == LookTab::Hair ? 0.85f : 0.0f) + m_wheel, 0.0f, 1.0f);
    m_close += (wanted - m_close) * (1.0f - std::exp(-7.0f * dt));

    // How much is seen, and what is in the middle of it
    const float close = glm::smoothstep(0.0f, 1.0f, m_close), high = glm::mix(2.35f, 0.66f, close) * m_dressed.height, middle = glm::mix(0.93f, 1.47f, close) * m_dressed.height;
    const float away = std::min(glm::mix(4.4f, 1.7f, close), std::max(spot.room, 0.8f));
    const glm::vec3 towards{std::sin(spot.facing), 0.0f, std::cos(spot.facing)};
    const glm::vec3 eye = spot.feet + glm::vec3(0.0f, middle + 0.10f * (1.0f - close), 0.0f) + towards * away;
    camera.fovY() = 2.0f * std::atan(0.5f * high / away);
    // They stand in the middle of what the panel leaves free: look past them
    const float aspect = screen.x / std::max(screen.y, 1.0f), free = 0.5f + 0.5f * (kMargin + std::min(kPanel, 0.6f * screen.x)) / screen.x;
    const float aside = std::atan((2.0f * free - 1.0f) * std::tan(0.5f * camera.fovY()) * aspect), look = spot.facing + glm::pi<float>() + aside;
    const float down = -0.10f * (1.0f - close) / away;
    camera.lookAt(eye, eye + glm::vec3(std::sin(look), down, std::cos(look)));

    Act act;
    act.position = spot.feet;
    act.heading = spot.facing + m_turn;
    act.rooted = true;
    act.scale = m_dressed.height;
    act.seed = 5;
    act.idles = false;
    if (std::abs(std::remainder(m_turn, glm::two_pi<float>())) < 1.1f) act.lookAt = eye;
    m_actor.update(act, dt, m_dressed.build);
    out.add(m_actor, m_dressed);
}

} // namespace game
