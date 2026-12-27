#include "CharacterStage.hpp"

#include "engine/render/Camera.hpp"
#include "engine/render/CharacterRenderer.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <optional>

namespace game {

using namespace ocean;

namespace {

std::string plain(std::string_view name) { // lower case, no spaces
    std::string s;
    for (const char c : name)
        if (std::isalnum(static_cast<unsigned char>(c))) s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> parts(1);
    for (const char c : text)
        if (c == ':') parts.emplace_back();
        else parts.back() += c;
    return parts;
}

struct Going {
    const char* name;
    glm::vec3 velocity;
    Stance stance;
};
constexpr std::array<Going, 9> kGoing{{{"walk", {0, 0, 1.5f}, Stance::Foot}, {"stroll", {0, 0, 0.8f}, Stance::Foot}, {"jog", {0, 0, 3.2f}, Stance::Foot}, {"run", {0, 0, 5.4f}, Stance::Foot}, {"back", {0, 0, -1.8f}, Stance::Foot}, {"side", {1.8f, 0, 0}, Stance::Foot}, {"swim", {0, 0, 1.2f}, Stance::Swim}, {"crawl", {0, 0, 2.6f}, Stance::Swim}, {"climb", {0, 1.0f, 0}, Stance::Climb}}};

std::optional<Feature> featureNamed(const std::string& name) {
    static constexpr std::array<const char*, kFeatureCount> kNames{"skin", "height", "weight", "shoulders", "figure", "eyes", "eyecolour", "brows", "nose", "mouth", "marks", "eyewear", "earring", "hair", "haircolour", "beard", "hat", "hatdye", "neck", "neckdye", "top", "topdye", "over", "overdye", "bottom", "bottomdye", "shoes", "shoedye"};
    const auto it = std::ranges::find(kNames, name);
    return it == kNames.end() ? std::nullopt : std::optional(static_cast<Feature>(it - kNames.begin()));
}
std::optional<Motion> motionNamed(const std::string& name) {
    for (int m = 1; m < static_cast<int>(Motion::Count); ++m)
        if (plain(clip(static_cast<Motion>(m)).name) == name) return static_cast<Motion>(m);
    return std::nullopt;
}

} // namespace

bool CharacterStage::valid(const std::string& what) {
    const std::string name = split(what).front();
    return name == "looks" || featureNamed(name) || motionNamed(name) || std::ranges::any_of(kGoing, [&](const Going& g) { return g.name == name; });
}

CharacterStage::CharacterStage(const std::string& what) {
    const auto words = split(what);
    auto number = [&](size_t i, float otherwise) {
        float v = otherwise;
        if (i < words.size()) std::from_chars(words[i].data(), words[i].data() + words[i].size(), v);
        return v;
    };
    m_turn = number(1, 0.0f);
    m_live = words.back() == "live";
    const auto first = static_cast<int>(number(2, 0.0f));
    constexpr int kRow = 8;
    if (const auto feature = featureNamed(words[0]); feature || words[0] == "looks") {
        for (int i = 0; i < kRow; ++i) {
            Appearance a = Appearance::random(static_cast<uint32_t>(first + i + 1));
            if (feature) {
                const size_t count = featureInfo(*feature).count();
                if (static_cast<size_t>(first + i) >= count) break;
                a = Appearance::ordinary();
                if (*feature == Feature::HatDye) a[Feature::Hat] = 1;
                if (*feature == Feature::OverDye) a[Feature::Over] = 3;
                if (*feature == Feature::Top) a[Feature::Over] = 0, a[Feature::TopDye] = 11;
                if (*feature == Feature::NeckDye) a[Feature::Neck] = 2;
                a[*feature] = static_cast<uint8_t>(first + i);
            }
            m_figures.push_back({{}, {}, Dressed(a)});
            m_figures.back().act.idles = false;
        }
        if (feature && (featureInfo(*feature).tab == LookTab::Face || featureInfo(*feature).tab == LookTab::Hair || *feature == Feature::Hat || *feature == Feature::HatDye || *feature == Feature::Neck)) m_high = 0.82f, m_middle = 1.43f, m_spacing = 0.44f;
        for (Figure& f : m_figures)
            for (int k = 0; k < 40; ++k) f.actor.update(f.act, 1.0f / 60.0f, f.look.build);
        if (feature && featureInfo(*feature).tab == LookTab::Clothes && m_high > 1.0f) m_high = 1.8f;
        return;
    }
    Act act;
    act.idles = false;
    float step = 0.0f;
    if (const auto going = std::ranges::find_if(kGoing, [&](const Going& g) { return g.name == words[0]; }); going != kGoing.end()) {
        act.velocity = going->velocity, act.stance = going->stance;
        step = going->stance == Stance::Foot ? 2.0f / stepsPerSecond(glm::length(going->velocity)) / kRow : going->stance == Stance::Swim ? 0.2f : 0.18f;
        m_spacing = going->stance == Stance::Swim ? 0.9f : 0.95f;
    } else {
        const Motion m = *motionNamed(words[0]);
        using enum Motion;
        if (m == Sit) act.stance = Stance::Sit;
        else if (m == Dangle) act.stance = Stance::Dangle;
        else if (m == Lie) act.stance = Stance::Lie;
        else if (m == Soak) act.stance = Stance::Soak;
        else if (m == Privy || m == PlayPiano || m == Chess) act.stance = Stance::Sit, act.hands = m;
        else if (m == Ladder) act.stance = Stance::Climb;
        else if (m == Tread) act.stance = Stance::Swim;
        else if (m == Rise || m == Fall) act.stance = Stance::Air, act.velocity.y = m == Rise ? 3.0f : -4.0f;
        else if (m != Stand) act.hands = m;
        step = clip(m).length / kRow;
    }
    step = number(3, step);
    for (int i = 0; i < kRow; ++i) {
        m_figures.push_back({act, {}, Dressed(Appearance::random(static_cast<uint32_t>(first + 3)))});
        Figure& f = m_figures.back();
        const float until = 1.6f + step * static_cast<float>(i);
        for (float t = 0.0f; t < until; t += 1.0f / 120.0f) f.actor.update(f.act, 1.0f / 120.0f, f.look.build);
    }
}

void CharacterStage::draw(CharacterRenderer& out, const FlyCamera& camera, float dt) {
    const glm::vec3 ahead = camera.forward(), side = glm::normalize(glm::cross(ahead, glm::vec3(0, 1, 0)));
    const float away = 0.5f * m_high / std::tan(0.5f * camera.fovY()), facing = std::atan2(-ahead.x, -ahead.z);
    const glm::vec3 middle = camera.position() + ahead * away - glm::vec3(0.0f, m_middle, 0.0f);
    for (size_t i = 0; i < m_figures.size(); ++i) {
        Figure& f = m_figures[i];
        // Standing in a row; the actor itself is somewhere else, so it is moved and turned as a whole
        const glm::vec3 at = middle + side * m_spacing * 0.78f * (static_cast<float>(i) - 0.5f * static_cast<float>(m_figures.size() - 1));
        const glm::quat turn = glm::angleAxis(facing + glm::radians(m_turn), glm::vec3(0, 1, 0));
        f.actor.place(f.act.position, glm::quat(1, 0, 0, 0), f.act.scale);
        if (m_live) f.actor.update(f.act, dt, f.look.build);
        const glm::quat own = f.actor.rotation();
        f.actor.place(at, turn * own, f.look.height);
        out.add(f.actor, f.look);
    }
}

} // namespace game
