#pragma once

#include "engine/characters/Motions.hpp"
#include "engine/combat/Shots.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// What people fight with. Everything about a weapon is a row in a table (Weapons.cpp):
//   a weapon:     a row in weapons(), at the end, and a mesh for it (Props.hpp, PropCatalog.cpp),
//   an upgrade:   a row in upgrades(). It multiplies numbers, and fits every weapon of its kind,
//   ammunition:   a name in Ammo and a row in ammoTypes(); what flies is a ShotKind (Shots.hpp),
//   a new way to hold something: a row in holdStyle(), with motions from Motions.cpp.
// The shop, the crew's weapon chest, the save file, the hands, the screen and the sounds all follow
// from the rows. How it works in somebody's hands, stepWeapon(), runs on the client and on the server.
namespace ocean {

struct PlayerInput;
struct PlayerState;

inline constexpr size_t kMaxWeapons = 16, kMaxUpgrades = 8; // they fit in the bits that are sent
inline constexpr uint8_t kNoWeapon = 0xff;

enum class WeaponKind : uint8_t { Blade, Firearm, Bow };
enum class WeaponHold : uint8_t { Sword, Rapier, Greatsword, Pistol, Long, Bow, Count };
enum class Ammo : uint8_t { None, Ball, Scatter, Arrow, Count };

struct AmmoType {
    std::string id;   // in saved worlds: never change it
    std::string name; // "lead balls"
    ShotKind shot = ShotKind::MusketBall;
    uint16_t bundle = 12, price = 10; // how many one gets, and for how much
};
const AmmoType& ammoType(Ammo ammo);
inline constexpr uint16_t kMostAmmo = 240; // of a kind

// What upgrades can change
struct WeaponStats {
    float push = 5.0f;    // m/s it knocks somebody back
    float speed = 90.0f;  // m/s of the shot. A blade: how far it reaches, metres
    float spread = 0.0f;  // radians either way
    float ready = 1.0f;   // seconds to load it, to draw it, or for one swing
};
struct WeaponType {
    std::string id;   // in saved worlds: never change it
    std::string name; // "cutlass"
    std::string words; // for the shop
    WeaponKind kind = WeaponKind::Blade;
    WeaponHold hold = WeaponHold::Sword;
    PropKind mesh = PropKind::Cutlass;
    Ammo ammo = Ammo::None;
    uint8_t pellets = 1;
    uint16_t price = 100;
    WeaponStats stats{};
    float kick = 0.0f;   // how far it throws the view up when it goes off, radians
    float zoom = 1.0f;   // of the field of view, while they aim
    float length = 0.9f; // from the hand to the tip or the muzzle, metres
};
const std::vector<WeaponType>& weapons();

struct UpgradeType {
    std::string id; // in saved worlds: never change it
    std::string name, words;
    WeaponKind kind = WeaponKind::Blade;
    float price = 0.5f; // of the price of the weapon
    WeaponStats times{1.0f, 1.0f, 1.0f, 1.0f};
};
const std::vector<UpgradeType>& upgrades(); // no more than kMaxUpgrades for a kind
std::vector<const UpgradeType*> upgradesFor(uint8_t weapon); // the so manieth is a bit in Arsenal::Entry::upgrades
uint16_t upgradePrice(uint8_t weapon, size_t which);

// The crew's weapon chest: whoever is aboard can take out what is in it.
struct Arsenal {
    struct Entry {
        bool owned = false;
        uint8_t upgrades = 0; // bits
        bool operator==(const Entry&) const = default;
    };
    std::array<Entry, kMaxWeapons> weapons{};
    std::array<uint16_t, static_cast<size_t>(Ammo::Count)> ammo{};

    bool owns(uint8_t weapon) const { return weapon < ocean::weapons().size() && weapons[weapon].owned; }
    uint16_t left(Ammo kind) const { return ammo[static_cast<size_t>(kind)]; }
    bool has(uint8_t weapon) const { // something to fire it with
        const Ammo a = ocean::weapons()[weapon].ammo;
        return a == Ammo::None || left(a) > 0;
    }
    uint8_t next(uint8_t weapon, int steps) const; // through what they own; kNoWeapon if there is nothing
    WeaponStats stats(uint8_t weapon) const;       // with its upgrades
    static Arsenal everything(); // for tests and tools
    static Arsenal first(); // what a new crew has: enough to defend themselves
    bool operator==(const Arsenal&) const = default;
};

// What the hands are doing with it. PlayerState::ready says how far they are, 0..1.
enum class Handling : uint8_t {
    Raising, // has just been taken out
    Ready,
    Loading,
    Drawing, // a bow
    Swinging,
    Recoil,  // it has just gone off
    Count
};
inline constexpr float kFocus = 25.0f;      // metres from the eye: there a shot crosses the line of sight
inline constexpr float kSwingMeets = 0.38f; // how far into a swing the blade gets there

// One step with a weapon in the hands. Whenever it goes off PlayerState::salvo goes up by one: then
// discharge() says what flies.
void stepWeapon(PlayerState& player, const PlayerInput& input, const Arsenal* arsenal, float dt);
float walkingWith(const PlayerState& player); // share of the usual speed
// The same on the client and on the server, down to the spread. Boats: as the shooter saw them at `when`.
std::vector<Shot> discharge(uint8_t shooter, const PlayerState& player, const Arsenal& arsenal, std::span<const BoatState> boats, double when);
// Behind a blade held up against it?
bool parries(const PlayerState& player, std::span<const BoatState> boats, glm::vec3 blow);

// How it is held: motions of the character rig.
struct HoldStyle {
    Motion rest, aim, fire, load;    // aim: also a bow being drawn, and a blade held up as a guard
    std::array<Motion, 3> swings;    // one after the other
    glm::vec3 muzzle{0.0f};          // from the eyes: right, up, ahead
};
const HoldStyle& holdStyle(WeaponHold hold);

} // namespace ocean
