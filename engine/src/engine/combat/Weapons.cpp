#include "engine/combat/Weapons.hpp"

#include "engine/core/Hash.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/player/Player.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kRaise = 0.28f, kRecoil = 0.42f, kLoose = 0.30f; // seconds
constexpr float kLeastPull = 0.22f;                               // of a bow, or the arrow stays on the string
constexpr float kParryArc = 0.35f;
} // namespace

const std::vector<WeaponType>& weapons() {
    using enum WeaponKind;
    using H = WeaponHold;
    using P = PropKind;
    static const std::vector<WeaponType> kWeapons{
        {.id = "cutlass", .name = "Cutlass", .words = "Short, broad and quick. Every sailor's friend.", .kind = Blade, .hold = H::Sword, .mesh = P::Cutlass, .price = 60, .stats = {.push = 6.0f, .speed = 2.0f, .ready = 0.44f}, .length = 0.72f},
        {.id = "rapier", .name = "Rapier", .words = "Long and thin. No blade reaches further.", .kind = Blade, .hold = H::Rapier, .mesh = P::Rapier, .price = 140, .stats = {.push = 5.0f, .speed = 2.7f, .ready = 0.38f}, .length = 1.02f},
        {.id = "greatsword", .name = "Greatsword", .words = "Takes both hands. Then somebody flies.", .kind = Blade, .hold = H::Greatsword, .mesh = P::Greatsword, .price = 240, .stats = {.push = 11.0f, .speed = 2.4f, .ready = 0.85f}, .length = 1.18f},
        {.id = "pistol", .name = "Flintlock pistol", .words = "One ball, one hand, one cloud of smoke.", .kind = Firearm, .hold = H::Pistol, .mesh = P::Pistol, .ammo = Ammo::Ball, .price = 120, .stats = {.push = 6.5f, .speed = 95.0f, .spread = 0.016f, .ready = 2.2f}, .kick = 0.045f, .zoom = 0.80f, .length = 0.34f},
        {.id = "musket", .name = "Musket", .words = "Slow to load, but it hits what it is pointed at.", .kind = Firearm, .hold = H::Long, .mesh = P::Musket, .ammo = Ammo::Ball, .price = 260, .stats = {.push = 9.0f, .speed = 150.0f, .spread = 0.006f, .ready = 3.6f}, .kick = 0.065f, .zoom = 0.55f, .length = 0.98f},
        {.id = "blunderbuss", .name = "Blunderbuss", .words = "A handful of shot at once. Best up close.", .kind = Firearm, .hold = H::Long, .mesh = P::Blunderbuss, .ammo = Ammo::Scatter, .pellets = 8, .price = 230, .stats = {.push = 3.4f, .speed = 75.0f, .spread = 0.075f, .ready = 3.0f}, .kick = 0.10f, .zoom = 0.80f, .length = 0.60f},
        {.id = "shortbow", .name = "Short bow", .words = "Light, and quick to draw.", .kind = Bow, .hold = H::Bow, .mesh = P::ShortBow, .ammo = Ammo::Arrow, .price = 90, .stats = {.push = 4.0f, .speed = 34.0f, .spread = 0.008f, .ready = 0.55f}, .zoom = 0.75f},
        {.id = "longbow", .name = "Longbow", .words = "As tall as its archer, and it carries across a bay.", .kind = Bow, .hold = H::Bow, .mesh = P::Longbow, .ammo = Ammo::Arrow, .price = 210, .stats = {.push = 6.0f, .speed = 54.0f, .spread = 0.004f, .ready = 1.05f}, .zoom = 0.62f},
    };
    static_assert(kMaxWeapons <= 16); // PlayerState::loaded
    return kWeapons;
}

const AmmoType& ammoType(Ammo ammo) {
    static const std::array<AmmoType, static_cast<size_t>(Ammo::Count)> kTypes{{
        {.id = "none", .name = "nothing", .bundle = 0, .price = 0},
        {.id = "ball", .name = "lead balls", .shot = ShotKind::MusketBall, .bundle = 12, .price = 10},
        {.id = "scatter", .name = "scattershot", .shot = ShotKind::Pellet, .bundle = 8, .price = 12},
        {.id = "arrow", .name = "arrows", .shot = ShotKind::Arrow, .bundle = 12, .price = 8},
    }};
    return kTypes[std::min(static_cast<size_t>(ammo), kTypes.size() - 1)];
}

const std::vector<UpgradeType>& upgrades() {
    using enum WeaponKind;
    static const std::vector<UpgradeType> kUpgrades{
        {.id = "edge", .name = "Whetted edge", .words = "Hits harder", .kind = Blade, .price = 0.5f, .times = {.push = 1.35f, .speed = 1.0f, .spread = 1.0f, .ready = 1.0f}},
        {.id = "hilt", .name = "Balanced hilt", .words = "Swings faster", .kind = Blade, .price = 0.6f, .times = {.push = 1.0f, .speed = 1.0f, .spread = 1.0f, .ready = 0.75f}},
        {.id = "lock", .name = "Oiled lock", .words = "Loads faster", .kind = Firearm, .price = 0.5f, .times = {.push = 1.0f, .speed = 1.0f, .spread = 1.0f, .ready = 0.68f}},
        {.id = "rifling", .name = "Rifled barrel", .words = "Shoots straighter and faster", .kind = Firearm, .price = 0.7f, .times = {.push = 1.0f, .speed = 1.2f, .spread = 0.45f, .ready = 1.0f}},
        {.id = "powder", .name = "Finer powder", .words = "Hits harder", .kind = Firearm, .price = 0.4f, .times = {.push = 1.35f, .speed = 1.0f, .spread = 1.0f, .ready = 1.0f}},
        {.id = "string", .name = "Waxed string", .words = "Draws faster", .kind = Bow, .price = 0.5f, .times = {.push = 1.0f, .speed = 1.0f, .spread = 1.0f, .ready = 0.68f}},
        {.id = "limbs", .name = "Horn limbs", .words = "Shoots further and hits harder", .kind = Bow, .price = 0.7f, .times = {.push = 1.3f, .speed = 1.25f, .spread = 1.0f, .ready = 1.0f}},
    };
    return kUpgrades;
}

std::vector<const UpgradeType*> upgradesFor(uint8_t weapon) {
    std::vector<const UpgradeType*> fit;
    if (weapon < weapons().size())
        for (const UpgradeType& u : upgrades())
            if (u.kind == weapons()[weapon].kind && fit.size() < kMaxUpgrades) fit.push_back(&u);
    return fit;
}

uint16_t upgradePrice(uint8_t weapon, size_t which) {
    const auto fit = upgradesFor(weapon);
    return which < fit.size() ? static_cast<uint16_t>(5.0f * std::round(fit[which]->price * static_cast<float>(weapons()[weapon].price) / 5.0f)) : uint16_t{0};
}

const HoldStyle& holdStyle(WeaponHold hold) {
    using enum Motion;
    static const std::array<HoldStyle, static_cast<size_t>(WeaponHold::Count)> kStyles{{
        {.rest = SwordRest, .aim = SwordGuard, .fire = SwordRest, .load = SwordRest, .swings = {SwordCut, SwordBackCut, SwordChop}, .muzzle = {0.0f, -0.18f, 0.25f}},
        {.rest = RapierRest, .aim = SwordGuard, .fire = RapierRest, .load = RapierRest, .swings = {RapierThrust, SwordCut, RapierThrust}, .muzzle = {0.0f, -0.18f, 0.25f}},
        {.rest = GreatswordRest, .aim = GreatswordGuard, .fire = GreatswordRest, .load = GreatswordRest, .swings = {GreatswordSweep, GreatswordChop, GreatswordSweep}, .muzzle = {0.0f, -0.18f, 0.25f}},
        {.rest = PistolRest, .aim = PistolAim, .fire = PistolFire, .load = PistolLoad, .swings = {PistolRest, PistolRest, PistolRest}, .muzzle = {0.15f, -0.12f, 0.70f}},
        {.rest = MusketRest, .aim = MusketAim, .fire = MusketFire, .load = MusketLoad, .swings = {MusketRest, MusketRest, MusketRest}, .muzzle = {0.09f, -0.10f, 0.80f}},
        {.rest = BowRest, .aim = BowDraw, .fire = BowLoose, .load = BowRest, .swings = {BowRest, BowRest, BowRest}, .muzzle = {0.05f, -0.08f, 0.55f}},
    }};
    return kStyles[std::min(static_cast<size_t>(hold), kStyles.size() - 1)];
}

// --- The chest

uint8_t Arsenal::next(uint8_t weapon, int steps) const {
    const auto count = static_cast<int>(ocean::weapons().size());
    const int way = steps < 0 ? -1 : 1;
    int at = weapon < count ? weapon : 0, left = std::abs(steps);
    if (!owns(static_cast<uint8_t>(at))) left = std::max(left, 1);
    for (int tries = 0; left > 0 && tries < 4 * count; ++tries) {
        at = (at + way + count) % count;
        if (owns(static_cast<uint8_t>(at))) --left;
    }
    return owns(static_cast<uint8_t>(at)) ? static_cast<uint8_t>(at) : kNoWeapon;
}

WeaponStats Arsenal::stats(uint8_t weapon) const {
    WeaponStats s = ocean::weapons()[weapon].stats;
    const auto fit = upgradesFor(weapon);
    for (size_t i = 0; i < fit.size(); ++i)
        if (weapons[weapon].upgrades >> i & 1) s.push *= fit[i]->times.push, s.speed *= fit[i]->times.speed, s.spread *= fit[i]->times.spread, s.ready *= fit[i]->times.ready;
    return s;
}

Arsenal Arsenal::everything() {
    Arsenal a;
    for (uint8_t i = 0; i < ocean::weapons().size(); ++i) a.weapons[i] = {.owned = true, .upgrades = static_cast<uint8_t>((1u << upgradesFor(i).size()) - 1u)};
    a.ammo.fill(kMostAmmo);
    a.ammo[0] = 0;
    return a;
}

Arsenal Arsenal::first() {
    Arsenal a;
    a.weapons[0].owned = true;
    return a;
}

// --- In somebody's hands

void stepWeapon(PlayerState& p, const PlayerInput& in, const Arsenal* arsenal, float dt) {
    if (p.tool == Tool::Weapon) { // what they ask for, or something else they own
        const uint8_t wanted = !arsenal ? kNoWeapon : arsenal->owns(in.weapon) ? in.weapon : arsenal->next(0, 0);
        if (wanted == kNoWeapon) p.tool = Tool::Hands;
        else if (wanted != p.weapon) p.weapon = wanted, p.handling = Handling::Raising, p.ready = 0.0f;
    }
    const bool act = (in.buttons & buttons::Act) != 0, pressed = act && !p.trigger;
    p.trigger = act;
    if (p.tool != Tool::Weapon || p.station >= 0 || p.use || p.mode != PlayerMode::Walk) {
        p.handling = Handling::Raising, p.ready = 0.0f, p.aiming = false;
        return;
    }
    const WeaponType& type = weapons()[p.weapon];
    const WeaponStats stats = arsenal->stats(p.weapon);
    const auto bit = static_cast<uint16_t>(1u << p.weapon);
    p.aiming = (in.buttons & buttons::Aim) != 0 && p.handling != Handling::Loading;
    auto begin = [&](Handling h) { p.handling = h, p.ready = 0.0f; };
    auto runs = [&](float seconds) { // true once it is over
        p.ready = std::min(p.ready + dt / seconds, 1.0f);
        return p.ready >= 1.0f;
    };
    auto goOff = [&] { p.salvo = static_cast<uint8_t>(p.salvo % 255 + 1); };
    switch (p.handling) {
    case Handling::Raising:
        if (runs(kRaise)) begin(Handling::Ready);
        break;
    case Handling::Recoil:
        if (runs(type.kind == WeaponKind::Bow ? kLoose : kRecoil)) begin(Handling::Ready);
        break;
    case Handling::Loading:
        if (!arsenal->has(p.weapon)) begin(Handling::Ready);
        else if (runs(stats.ready)) p.loaded |= bit, begin(Handling::Ready);
        break;
    case Handling::Swinging: {
        const float before = p.ready;
        const bool over = runs(stats.ready);
        if (before < kSwingMeets && p.ready >= kSwingMeets) goOff();
        if (over) begin(Handling::Ready);
        break;
    }
    case Handling::Drawing:
        if (!arsenal->has(p.weapon)) begin(Handling::Ready);
        else if (act) runs(stats.ready);
        else if (p.ready < kLeastPull) begin(Handling::Ready);
        else {
            p.pull = p.ready;
            goOff();
            begin(Handling::Recoil);
        }
        break;
    case Handling::Ready:
    case Handling::Count:
        p.handling = Handling::Ready;
        if (type.kind == WeaponKind::Blade) {
            if (act && !p.aiming) begin(Handling::Swinging);
        } else if (!arsenal->has(p.weapon)) break;
        else if (type.kind == WeaponKind::Bow) {
            if (act) begin(Handling::Drawing);
        } else if (!(p.loaded & bit)) begin(Handling::Loading); // without being told
        else if (pressed) {
            p.loaded = static_cast<uint16_t>(p.loaded & ~bit);
            goOff();
            begin(Handling::Recoil);
        }
        break;
    }
}

float walkingWith(const PlayerState& p) {
    if (p.tool != Tool::Weapon) return 1.0f;
    return p.aiming || p.handling == Handling::Drawing ? 0.5f : p.handling == Handling::Loading ? 0.75f : 1.0f;
}

std::vector<Shot> discharge(uint8_t shooter, const PlayerState& p, const Arsenal& arsenal, std::span<const BoatState> boats, double when) {
    const WeaponType& type = weapons()[p.weapon];
    const WeaponStats stats = arsenal.stats(p.weapon);
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    const float yaw = worldPose(p, boats).yaw, level = std::cos(p.pitch);
    const glm::vec3 look{level * std::sin(yaw), std::sin(p.pitch), level * std::cos(yaw)}, right{-std::cos(yaw), 0.0f, std::sin(yaw)}, up = glm::cross(right, look);
    const glm::vec3 eyes = p.position + glm::vec3(0.0f, kEyeHeight, 0.0f), eye = boat ? boat->toWorld(eyes) : eyes;
    const glm::vec3 muzzle = holdStyle(type.hold).muzzle, from = eye + right * muzzle.x + up * muzzle.y + look * muzzle.z;
    const bool blade = type.kind == WeaponKind::Blade;
    const ShotKind kind = blade ? ShotKind::Cut : ammoType(type.ammo).shot;
    const glm::vec3 carried = boat ? boat->velocityAt(from) : glm::vec3(0.0f);
    const float moving = std::min(glm::length(glm::vec2(p.velocity.x, p.velocity.z)) / 3.0f, 1.5f);
    const float spread = stats.spread * (p.aiming ? 0.5f : 1.0f) * (1.0f + 0.6f * moving);
    const float pull = type.kind == WeaponKind::Bow ? p.pull : 1.0f;
    const float speed = blade ? stats.speed / kCutSeconds : stats.speed * (0.35f + 0.65f * pull);
    std::vector<Shot> shots;
    for (uint8_t i = 0; i < type.pellets; ++i) {
        Rng rng(hashCombine(hashCombine(shooter * 7919u + p.salvo, i + 1u), p.weapon + 1u));
        const float a = rng.range(0.0f, 6.2832f), wide = spread * std::sqrt(rng.uniform());
        const glm::vec3 way = glm::normalize(glm::normalize(eye + look * kFocus - from) + wide * (std::cos(a) * right + std::sin(a) * up));
        shots.push_back({.kind = kind, .shooter = shooter, .salvo = p.salvo, .pellet = i, .boat = p.boat, .from = from, .velocity = way * speed + carried, .fired = when, .push = stats.push * (0.4f + 0.6f * pull)});
    }
    return shots;
}

bool parries(const PlayerState& p, std::span<const BoatState> boats, glm::vec3 blow) {
    if (p.tool != Tool::Weapon || !p.aiming || weapons()[p.weapon].kind != WeaponKind::Blade) return false;
    const float yaw = worldPose(p, boats).yaw;
    const glm::vec2 from{-blow.x, -blow.z};
    const float l = glm::length(from);
    return l > 1e-3f && glm::dot(from / l, glm::vec2(std::sin(yaw), std::cos(yaw))) > kParryArc;
}

} // namespace ocean
