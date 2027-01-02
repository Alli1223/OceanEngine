#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/combat/Shots.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/characters/Appearance.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/world/HousePlan.hpp"
#include "engine/net/ByteStream.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/items/Lantern.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/ShipDesign.hpp"
#include "engine/items/Uses.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/VillageLife.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

// Multiplayer protocol, over UDP.
//
//   client -> server  Hello      (repeated until the configuration has arrived)
//   server -> client  Challenge  a token to put into the next Hello (AddressToken.hpp)
//   server -> client  Config     world, sea and clock, in parts
//   client -> server  Input      60 / s, with every input not yet acknowledged
//   server -> client  Snapshot   30 / s, complete state
//   server -> client  Adventure  30 / s, items, maps and gold: complete state too
//   client -> server  Look       what they want to look like: only heard at a barber's, repeated until the snapshots show it
//   client -> server  Ship       which ship it shall be, from whom Snapshot::choosing names; repeated until it is
//   client -> server  Design     a ship of their own that they want to bring, in parts; all of them repeated until it is answered
//   server -> client  Brought    the answer
//   server -> client  Fittings   one ship's furniture, when it has changed and now and then
//   server -> client  Shots      30 / s while any are in the air: what has been fired, and where it ended
//   server -> client  Tackle     rods, bobbers, stowed fish and the book of catches, likewise
//   server -> client  Forage     what has been gathered: the basket, the book, and where nothing is left. Likewise
//   server -> client  Crew       the hired hands: who they are, their tasks and what they say. Likewise, and more often
//   server -> client  Roll       whose ships they are. Likewise
//   server -> client  Homestead  an island of the crew's own: what stands there, and what is in the yard. When something is built, and now and then
//   server -> client  Yard       what changes there all the time: the yard, the fields, the work at the benches, and who lives there. Likewise
//   server -> client  Settler    somebody who lives there, and the errand they are on. Likewise
//   server -> client  Felled     the trees and rocks that are gone. Likewise
//   server -> client  Land       a tile of the ground that somebody has dug up or raised. Likewise
//   server -> client  Part       a piece of any of these that is too big for one packet
//   both              Bye
//
// Nothing needs a reliable channel: lost packets are covered by the next one.
// The world and the sea are pure functions of the configuration and the time, so
// only boats and people are sent.
namespace ocean {

inline constexpr uint32_t kProtocolMagic = 0x4e43'4f7e; // changes with the message layout, and when the same seed gives another world
inline constexpr uint16_t kDefaultPort = 27500;
inline constexpr size_t kMaxPlayers = 16;
inline constexpr size_t kMaxBoats = 24; // tenders and all
inline constexpr size_t kMostPierBoats = 6;
inline constexpr size_t kMaxTraders = 12;
inline constexpr size_t kMaxNameLength = 15;
inline constexpr size_t kConfigPartSize = 1000;
// What goes through everywhere in one piece, VPNs included. Bigger packets are cut up on the way:
// losing any piece loses all, and some routers drop every one of them.
inline constexpr size_t kMaxPacketSize = 1200;
inline constexpr size_t kPartSize = kMaxPacketSize - 17; // without the header, number, part and parts
inline constexpr size_t kMaxParts = 32;
inline constexpr size_t kInputsPerPacket = 36;
inline constexpr size_t kShotsPerPacket = 18;
inline constexpr double kServerStep = 1.0 / 60.0;
inline constexpr int kStepsPerSnapshot = 2;

enum class MessageType : uint8_t { Hello, Config, Input, Snapshot, Bye, Full, Adventure, Fittings, Chart, Challenge, Look, Shots, Tackle, Ship, Part, Forage, Crew, Homestead, Felled, Land, Yard, Settler, Design, Brought, Sketch, Roll };

// Whose ships they are. Seldom changes; who sails on which is in PlayerState::ship.
struct ShipRoll {
    uint32_t revision = 0;
    std::vector<std::pair<uint16_t, std::string>> ships; // BoatState::id and the owner: only those that have one
};

// What somebody is about to build, for the others to see: sent ten times a second while they are at it, and passed on as it
// is. Nothing follows from it, and nothing is repeated that gets lost.
struct BuildSketch {
    enum class Doing : uint8_t { Nothing, Looking, Placing, Moving, TakingDown, Extending, Shaping, Count };
    uint8_t player = 0; // filled in by the server
    Doing doing = Doing::Nothing;
    uint16_t kind = kNoBuildable; // of buildables(): what it is about
    uint8_t plan = 0;             // HousePlan, if that is a house
    bool fits = false;
    glm::vec3 at{0.0f};
    float yaw = 0.0f;
};

// What becomes of a design that somebody has sent.
enum class BringResult : uint8_t { None, Welcome, NoRoom, Unusable, NotHere };
inline constexpr size_t kMaxDesignParts = (kMaxDesignBytes + kPartSize - 1) / kPartSize;
inline constexpr size_t kMaxBrought = 6; // ships that players have brought, in one game

struct MessageHeader {
    uint32_t magic = kProtocolMagic;
    MessageType type = MessageType::Hello;
    uint64_t session = 0; // chosen by the client
};

// Everything that defines the simulated world.
struct SessionConfig {
    WorldParams world;
    SeaSettings sea;
    uint16_t ship = 0;  // the boat type everybody spawns on
    bool fleet = false; // one of every other type at anchor nearby
    // Time of day is a function of the sea clock.
    bool damage = true;  // ships can be holed and sink
    double clockBase = 0.0; // sea time at which it was hoursAtBase
    double hoursAtBase = 9.5;
    float dayLengthMinutes = 24.0f;
    bool clockPaused = false;
    double startTime = 0.0; // of the server's clock; not sent
    int traders = 0;        // ships of the islanders that sail between the villages around the crew; not sent
    bool chooseShip = false; // in a new world the first player picks the ship; until then it is `ship`. Not sent
    bool designing = false;  // to furnish a ship, not to sail: every piece is there for the asking
    bool docked = false;    // the first ship starts alongside the nearest pier, not at anchor; not sent

    double hoursAt(double time) const { // total, not wrapped at midnight
        return clock().hoursAt(time);
    }
    DayClock clock() const { return {clockBase, hoursAtBase, dayLengthMinutes, clockPaused}; }
    void setHours(double time, double hours) {
        clockBase = time;
        hoursAtBase = hours;
    }
};
std::vector<uint8_t> encodeConfig(const SessionConfig& config);
bool decodeConfig(std::span<const uint8_t> data, SessionConfig& out);
std::vector<uint8_t> encodeWorld(const WorldParams& world); // the part of it that islands are made from
bool decodeWorld(std::span<const uint8_t> data, WorldParams& out); // false: of a version with other island types
bool sameWorld(const SessionConfig& a, const SessionConfig& b);

struct PlayerSnapshot {
    uint8_t id = 0;
    std::string name;
    PlayerState state;
    Appearance look;
    bool introduced = true; // name, look and PlayerState::ship come along: when they are news, and now and then
};
struct Snapshot {
    double time = 0.0;
    uint32_t configRevision = 0;
    uint32_t acknowledged = 0; // last input processed
    uint8_t you = 0;
    uint8_t choosing = 0; // the player who is picking the ship; 0 = she has been chosen
    bool asked = false;   // you have just come: with whom do you want to sail?
    std::vector<BoatState> boats; // the crew's own first, then the traders
    std::vector<PlayerSnapshot> players; // and the hired hands (isHand)
};

template <class S> void serialize(S& s, MessageHeader& m) {
    s.value(m.magic);
    s.value(m.type);
    s.value(m.session);
}

template <class S> void serialize(S& s, PlayerInput& m) {
    s.value(m.sequence);
    s.value(m.viewTime);
    s.value(m.frame);
    s.value(m.yaw);
    s.value(m.pitch);
    s.value(m.moveX);
    s.value(m.moveY);
    s.value(m.buttons);
    s.value(m.tool);
    s.value(m.weapon);
    s.value(m.turn);
    s.value(m.target);
    if (m.buttons & buttons::Order) s.value(m.mark.x), s.value(m.mark.y), s.value(m.height), s.value(m.angle), s.value(m.extra);
}

// A fraction in one byte: exact enough to see, small enough to send for every gun.
template <class S> void small(S& s, float& v, float low, float high) {
    auto byte = static_cast<uint8_t>(std::lround(std::clamp((v - low) / (high - low), 0.0f, 1.0f) * 255.0f));
    s.value(byte);
    if constexpr (S::kReading) v = low + (high - low) * static_cast<float>(byte) / 255.0f;
}

// The rest of a rowing boat. There can be many of them, so only what she has at the moment.
template <class S> void serializeTender(S& s, BoatState& m) {
    static_assert(kMaxRowers == 2);
    bool towed = m.tow.ship != 0, hung = m.hang.ship != 0;
    uint8_t flags = 0, bit = 1;
    const std::array<bool*, 7> all{&m.lines[0].tied, &m.lines[1].tied, &m.strokes[0].manned, &m.strokes[1].manned, &towed, &hung, &m.hang.lowering};
    for (const bool* b : all) flags = static_cast<uint8_t>(flags | (*b ? bit : 0)), bit = static_cast<uint8_t>(bit << 1);
    s.value(flags);
    for (size_t i = 0; i < all.size(); ++i) *all[i] = flags >> i & 1;
    s.value(m.refit);
    for (size_t i = 0; i < 2; ++i)
        if (m.lines[i].tied) s.vec(m.lines[i].post), s.half(m.lines[i].length);
    for (Stroke& k : m.strokes)
        if (k.manned) small(s, k.port, -1.0f, 1.0f), small(s, k.starboard, -1.0f, 1.0f), s.angle(k.phase);
    if (towed) s.value(m.tow.ship), s.value(m.tow.point), s.half(m.tow.length);
    if (hung) s.value(m.hang.ship), s.value(m.hang.davit), s.value(m.hang.out);
}

template <class S> void serialize(S& s, BoatState& m) {
    s.value(m.id);
    s.value(m.type);
    if (m.type >= boatTypes().size()) {
        m.type = 0;
        if constexpr (S::kReading) s.fail();
    }
    s.vec(m.position);
    s.quat(m.rotation);
    s.halfVec(m.velocity);
    s.halfVec(m.spin);
    if (m.spec().tender) return serializeTender(s, m);
    s.value(m.wheel);
    for (size_t i = 0; i < std::min(kMaxSails, m.spec().sails.size()); ++i) {
        s.value(m.sails[i].lowered);
        s.value(m.sails[i].angle);
    }
    s.value(m.cable);
    s.value(m.dropping);
    s.value(m.holding);
    if (m.holding) s.vec(m.anchor);
    s.value(m.water);
    s.value(m.pump);
    s.value(m.bell);
    for (size_t i = 0; i < std::min(kMaxLeaks, m.spec().leakSites.size()); ++i) s.value(m.leaks[i]);
    for (size_t i = 0; i < std::min(kMaxGuns, m.spec().guns.size()); ++i) {
        const GunSpec& gun = m.spec().guns[i];
        small(s, m.guns[i].load, 0.0f, 1.0f);
        small(s, m.guns[i].traverse, -gun.maxTraverse, gun.maxTraverse);
        small(s, m.guns[i].elevation, gun.lowest, gun.highest);
    }
    for (size_t i = 0; i < std::min(kMaxLines, m.spec().cleats.size()); ++i) {
        s.value(m.lines[i].tied);
        if (!m.lines[i].tied) continue;
        s.vec(m.lines[i].post);
        s.value(m.lines[i].length);
    }
}

// A trader: no leaks, no bell, and all her sails are set alike.
template <class S> void serializeTrader(S& s, BoatState& m) {
    s.value(m.id);
    s.value(m.type);
    s.value(m.trading.task);
    s.value(m.trading.good);
    if constexpr (S::kReading)
        if (!isTrader(m.id) || m.type >= boatTypes().size() || m.trading.task >= TradeTask::Count || m.trading.good > itemTypes().size()) m.type = 0, m.trading = {}, s.fail();
    s.value(m.trading.aboard);
    s.value(m.trading.ashore);
    s.value(m.trading.side);
    s.value(m.trading.cellX);
    s.value(m.trading.cellZ);
    s.vec(m.position);
    s.quat(m.rotation);
    s.halfVec(m.velocity);
    s.halfVec(m.spin);
    s.value(m.wheel);
    s.value(m.sails[0].lowered);
    s.value(m.sails[0].angle);
    if constexpr (S::kReading) {
        const float angle = m.sails[0].angle;
        for (size_t i = 0; i < std::min(kMaxSails, m.spec().sails.size()); ++i) m.sails[i] = {m.sails[0].lowered, std::clamp(angle, -m.spec().sails[i].maxAngle, m.spec().sails[i].maxAngle)};
    }
    s.value(m.cable);
    s.value(m.holding);
    if (m.holding) s.vec(m.anchor);
    for (size_t i = 0; i < std::min(kMaxLines, m.spec().cleats.size()); ++i) {
        s.value(m.lines[i].tied);
        if (!m.lines[i].tied) continue;
        s.vec(m.lines[i].post);
        s.value(m.lines[i].length);
    }
}

template <class S> void serialize(S& s, Appearance& m) {
    std::array<uint8_t, kLookBytes> bytes{};
    if constexpr (!S::kReading) bytes = packed(m);
    for (uint8_t& b : bytes) s.value(b);
    if constexpr (S::kReading) m = unpacked(bytes);
}

// Exactly for the player it is sent to, whose prediction goes on from it; good enough to look at for the others.
template <class S> void serialize(S& s, Pack& m) { // only the places with something in them
    static_assert(kPackSlots <= 31);
    uint32_t full = m.anything ? 1u << 31 : 0u;
    for (size_t i = 0; i < kPackSlots; ++i) full |= m.slots[i] ? 1u << i : 0u;
    s.value(full);
    m.anything = full >> 31;
    for (size_t i = 0; i < kPackSlots; ++i) {
        if (!(full >> i & 1)) {
            m.slots[i] = 0;
            continue;
        }
        s.value(m.slots[i]);
        if (m.slots[i] > itemTypes().size() || (m.slots[i] && !itemTypes()[m.slots[i] - 1u].packed())) m.slots[i] = 0;
    }
}
template <class S> void serialize(S& s, PlayerSnapshot& m, uint8_t you) {
    PlayerState& p = m.state;
    s.value(m.id);
    // Aboard, millimetres in 16 bits reach far enough
    bool close = m.id != you && p.boat && std::max({std::abs(p.position.x), std::abs(p.position.y), std::abs(p.position.z)}) < 32.0f;
    uint8_t flags = 0, bit = 1;
    for (const bool* b : {&m.introduced, &close, &p.grounded, &p.acting, &p.bucketFull, &p.lineOut, &p.aiming, &p.trigger}) flags = static_cast<uint8_t>(flags | (*b ? bit : 0)), bit = static_cast<uint8_t>(bit << 1);
    s.value(flags);
    for (bool* b : {&m.introduced, &close, &p.grounded, &p.acting, &p.bucketFull, &p.lineOut, &p.aiming, &p.trigger}) *b = flags & 1, flags = static_cast<uint8_t>(flags >> 1);
    if (m.introduced) s.text(m.name, kMaxNameLength), serialize(s, m.look);
    const bool exact = m.id == you;
    if (exact || m.introduced) s.value(p.ship);
    const auto number = [&](float& v) { exact ? s.value(v) : s.half(v); };
    s.value(p.boat);
    if (close) {
        for (int i = 0; i < 3; ++i) {
            auto mm = static_cast<int16_t>(std::lround(p.position[i] * 1000.0f));
            s.value(mm);
            if constexpr (S::kReading) p.position[i] = static_cast<float>(mm) / 1000.0f;
        }
    } else s.vec(p.position);
    if (exact) s.vec(p.velocity), s.value(p.yaw), s.value(p.pitch);
    else s.halfVec(p.velocity), s.angle(p.yaw), s.angle(p.pitch);
    s.value(p.mode);
    if (p.mode > PlayerMode::Climb) p.mode = PlayerMode::Walk;
    s.value(p.station);
    s.value(p.ladder);
    s.value(p.carrying);
    s.value(p.tool);
    s.value(p.canful);
    if (p.carrying > itemTypes().size()) p.carrying = 0;
    if (p.tool >= Tool::Count) p.tool = Tool::Hands;
    if (p.tool == Tool::Lantern || p.tool == Tool::Instrument) {
        s.value(p.held);
        if (p.held >= (p.tool == Tool::Lantern ? lanterns().size() : instruments().size())) p.held = 0;
    }
    if (exact) serialize(s, p.pack); // nobody else needs to know
    s.value(p.use);
    if (p.use) number(p.useYaw), s.vec(p.rise);
    if (p.use > uses().size()) p.use = 0;
    s.value(p.rod);
    s.value(p.bobber);
    number(p.charge);
    number(p.fed);
    s.value(p.under);
    number(p.air);
    if (p.rod > kRodCount) p.rod = 0;
    if (p.bobber >= kBobberCount) p.bobber = 0;
    s.value(p.weapon);
    if (p.weapon >= weapons().size()) p.weapon = 0;
    s.value(p.loaded);
    s.value(p.salvo);
    if (p.tool != Tool::Weapon) return;
    s.value(p.handling); // exactly: the client goes on counting from here
    if (p.handling >= Handling::Count) p.handling = Handling::Ready;
    number(p.ready);
    number(p.pull);
}

template <class Count = uint8_t, class S, class T> void serializeList(S& s, std::vector<T>& list, size_t limit) {
    auto count = static_cast<Count>(std::min(list.size(), limit));
    s.value(count);
    if constexpr (S::kReading) {
        if (count > limit) return s.fail();
        list.resize(count);
    }
    for (size_t i = 0; i < count; ++i) serialize(s, list[i]);
}

template <class S> void serialize(S& s, Loaded& m) {
    s.value(m.type);
    s.value(m.worth);
    if constexpr (S::kReading)
        if (m.type >= itemTypes().size() || !m.spec().loadable()) m = {}, s.fail();
}
template <class S> void serialize(S& s, ItemState& m) {
    s.value(m.id);
    s.value(m.type);
    if (m.type >= itemTypes().size()) {
        m.type = 0;
        if constexpr (S::kReading) s.fail();
    }
    s.value(m.holder);
    s.value(m.boat);
    s.value(m.worth);
    s.vec(m.position);
    s.halfVec(m.velocity);
    s.value(m.yaw);
    if (m.spec().wagon) serializeList<uint8_t>(s, m.load, kMostLoad);
    if (m.spec().pet) s.value(m.follows);
}
template <class S> void serialize(S& s, Hunt& m) {
    s.value(m.id);
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.spot.x);
    s.value(m.spot.y);
    s.value(m.tier);
}
template <class S> void serialize(S& s, Hole& m) {
    s.vec(m.position);
    s.value(m.depth);
}
template <class S> void serialize(S& s, AdventureEvent& m) {
    s.value(m.sequence);
    s.value(m.kind);
    s.value(m.player);
    s.value(m.value);
}
template <class S> void serialize(S& s, Stored& m) {
    s.value(m.type);
    s.value(m.count);
    if constexpr (S::kReading) if (m.type >= itemTypes().size()) s.fail();
}
template <class S> void serialize(S& s, Delivery& m) {
    s.value(m.id);
    s.value(m.type);
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.reward);
    s.value(m.due);
    s.value(m.condition);
    if constexpr (S::kReading) if (m.type >= itemTypes().size()) s.fail();
}
template <class S> void serialize(S& s, Glut& m) {
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.type);
    s.value(m.count);
}
template <class S> void serialize(S& s, Standing& m) {
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.points);
    s.value(m.festival);
    s.value(m.thanked);
}
template <class S> void serialize(S& s, uint32_t& m) { s.value(m); }
template <class S> void serialize(S& s, Chat& m) {
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.villager);
    s.value(m.line);
    s.value(m.held);
    s.value(m.until);
}
template <class S> void serialize(S& s, Performance& m) {
    s.value(m.player);
    s.value(m.emote);
    s.value(m.tune);
    s.value(m.since);
    s.value(m.yaw);
    if constexpr (S::kReading)
        if ((m.emote != Performance::kNone && m.emote >= emotes().size()) || (m.tune != Performance::kNone && m.tune >= tunes().size()) || (m.emote == Performance::kNone) == (m.tune == Performance::kNone)) m = {.player = m.player, .emote = 0}, s.fail();
}
template <class S> void serialize(S& s, Sighting& m) {
    s.value(m.id);
    s.value(m.kind);
    s.value(m.player);
    s.value(m.clear);
    s.value(m.position.x);
    s.value(m.position.y);
    s.value(m.until);
    if constexpr (S::kReading) if (m.kind >= SightKind::Count) s.fail();
}
template <class S> void serialize(S& s, Arsenal& m) {
    uint16_t owned = 0;
    for (size_t i = 0; i < kMaxWeapons; ++i) owned = static_cast<uint16_t>(owned | (m.weapons[i].owned ? 1u << i : 0u));
    s.value(owned);
    for (size_t i = 0; i < kMaxWeapons; ++i) {
        m.weapons[i].owned = owned >> i & 1;
        if (m.weapons[i].owned) s.value(m.weapons[i].upgrades);
    }
    for (size_t i = 1; i < m.ammo.size(); ++i) s.value(m.ammo[i]);
}

template <class S> void serialize(S& s, Shipyard& m) {
    for (uint8_t& v : m.look) s.value(v);
    for (uint16_t& v : m.owned) s.value(v);
    s.value(m.refits);
    s.value(m.boats);
    if constexpr (S::kReading) if (!m.sound()) m = {}, s.fail();
}

template <class S> void serializeShare(S& s, float& v) { // 0..2 in steps of a 127th
    auto n = static_cast<uint8_t>(std::clamp(std::lround(v * 127.0f), 0l, 255l));
    s.value(n);
    v = static_cast<float>(n) / 127.0f;
}
template <class S> void serialize(S& s, FishingLine& m) {
    s.value(m.player);
    s.value(m.phase);
    s.vec(m.bobber);
    s.halfVec(m.velocity);
    s.value(m.length);
    serializeShare(s, m.tension);
    if constexpr (S::kReading) if (m.phase >= LinePhase::Count) return s.fail();
    if (!m.hasFish()) return;
    serializeShare(s, m.strain);
    serializeShare(s, m.stamina);
    s.value(m.kind);
    s.value(m.weight);
    s.value(m.key);
    s.vec(m.fish);
    if constexpr (S::kReading) if (m.kind >= FishKind::Count) s.fail();
}
template <class S> void serialize(S& s, Stowed& m) {
    s.value(m.chest);
    s.value(m.type);
    s.value(m.worth);
    if constexpr (S::kReading) if (m.type >= itemTypes().size()) s.fail();
}
template <class S> void serialize(S& s, TackleBox& m) {
    s.value(m.revision);
    for (uint8_t& n : m.rods) s.value(n);
    s.value(m.bobbers);
    serializeList(s, m.larder, kMaxStowed);
    for (CatchRecord& r : m.book) s.value(r.count), s.value(r.best);
}
template <class S> void serialize(S& s, Picked& m) { s.value(m.key); }
template <class S> void serialize(S& s, ForageBox& m) {
    s.value(m.revision);
    for (uint8_t& n : m.basket) s.value(n);
    for (uint16_t& n : m.book) s.value(n);
    s.value(m.pages);
    serializeList(s, m.picked, kMaxPicked);
    serializeList<uint16_t>(s, m.salvaged, kMaxSalvaged);
}
template <class S> void serialize(S& s, Hand& m) {
    s.value(m.id);
    s.value(m.key);
    s.text(m.name, kMaxNameLength);
    s.value(m.temper);
    serialize(s, m.look);
    s.value(m.task);
    s.value(m.doing);
    s.value(m.mischief);
    s.value(m.mood);
    s.value(m.hunger);
    s.value(m.tired);
    s.value(m.strikes);
    s.value(m.saying.topic);
    s.value(m.saying.about);
    s.value(m.saying.pick);
    s.value(m.saying.until);
    for (uint8_t& p : m.practice) s.value(p);
    s.value(m.wish.kind);
    s.value(m.wish.what);
    s.value(m.wish.at.x), s.value(m.wish.at.y);
    s.value(m.wish.until);
    if constexpr (S::kReading)
        if (m.wish.kind >= CrewWish::Kind::Count || !isHand(m.id) || m.temper >= Temper::Count || m.task >= CrewTask::Count || m.doing >= CrewDoing::Count || m.mischief >= Mischief::Count || m.saying.topic >= CrewTopic::Count) s.fail();
}
template <class S> void serialize(S& s, Castaway& m) {
    serialize(s, m.hand);
    s.value(m.beach.x), s.value(m.beach.y), s.value(m.beach.z);
    s.value(m.until);
    s.value(m.angry);
    s.value(m.price);
}
template <class S> void serialize(S& s, Built& m) {
    s.value(m.id);
    s.value(m.kind);
    if (m.kind >= buildables().size()) {
        m.kind = 0;
        if constexpr (S::kReading) s.fail();
    }
    s.vec(m.position);
    s.value(m.yaw);
    s.value(m.plan);
    if constexpr (S::kReading) if (m.plan && (!buildables()[m.kind].house || !possible(*buildables()[m.kind].house, {m.plan}))) m.plan = 0, s.fail();
}
template <class S> void serialize(S& s, BuildSketch& m) {
    s.value(m.player), s.value(m.doing), s.value(m.kind), s.value(m.plan), s.value(m.fits), s.vec(m.at), s.value(m.yaw);
    if constexpr (S::kReading)
        if (m.doing >= BuildSketch::Doing::Count || (m.kind != kNoBuildable && m.kind >= buildables().size()) || !(std::abs(m.at.x) + std::abs(m.at.y) + std::abs(m.at.z) < 1e7f) || !(std::abs(m.yaw) < 100.0f)) s.fail();
}
template <class S> void serialize(S& s, Plot& m) {
    s.value(m.piece);
    s.value(m.crop);
    s.value(m.grown);
    s.value(m.wet);
    s.value(m.since);
    if constexpr (S::kReading)
        if (m.crop >= crops().size()) m = {}, s.fail();
}
template <class S> void serialize(S& s, StockLine& m) {
    s.value(m.type);
    s.value(m.count);
    s.value(m.rule);
    s.value(m.level);
    if constexpr (S::kReading)
        if (m.type >= itemTypes().size() || m.rule >= StockRule::Count) m = {}, s.fail();
}
template <class S> void serialize(S& s, Job& m) {
    s.value(m.piece);
    s.value(m.recipe);
    s.value(m.left);
    s.value(m.begun);
    s.value(m.done);
    s.value(m.rate);
    s.value(m.since);
    if constexpr (S::kReading)
        if (m.recipe >= recipes().size()) m = {}, s.fail();
}
// All of it but the pieces and the villagers
template <class S> void serialize(S& s, Beast& m) {
    s.value(m.id);
    s.value(m.pen);
    s.value(m.kind);
    s.value(m.slot);
    s.value(m.love);
    s.value(m.seed);
    s.value(m.grown);
    s.value(m.fed);
    s.value(m.since);
    s.value(m.born);
    s.value(m.calm);
    s.value(m.stood.x);
    s.value(m.stood.y);
    s.value(m.faced);
    if constexpr (S::kReading)
        if (m.kind >= livestock().size()) m = {}, s.fail();
}
template <class S> void serialize(S& s, Work& m) {
    s.value(m.piece), s.value(m.step);
    for (uint16_t& n : m.brought) s.value(n);
}
template <class S> void serialize(S& s, Sold& m) {
    s.value(m.type), s.value(m.count);
    if constexpr (S::kReading)
        if (m.type >= itemTypes().size()) m.type = 0, s.fail();
}
template <class S> void serialize(S& s, Resident& m) {
    s.text(m.name, kMaxNameLength);
    s.value(m.member), s.value(m.home), s.value(m.given), s.value(m.built);
}
template <class S> void serialize(S& s, ShipRoll& m) {
    s.value(m.revision);
    auto count = static_cast<uint8_t>(std::min(m.ships.size(), kMaxBoats));
    s.value(count);
    if constexpr (S::kReading) {
        if (count > kMaxBoats) return s.fail();
        m.ships.resize(count);
    }
    for (size_t i = 0; i < count; ++i) s.value(m.ships[i].first), s.text(m.ships[i].second, kMaxNameLength);
}
template <class S> void serializeYard(S& s, Homestead& m) {
    s.value(m.cellX);
    s.value(m.cellZ);
    s.value(m.revision);
    s.value(m.built);
    s.value(m.earned);
    s.value(m.spent);
    s.value(m.stage);
    s.value(m.freely);
    s.value(m.feast);
    s.value(m.plans);
    s.value(m.roundDay);
    s.value(m.marketDay);
    serializeList(s, m.works, kMostWorks);
    serializeList(s, m.sold, kMaxStockLines);
    if constexpr (S::kReading)
        if (m.stage >= TownStage::Count) m.stage = TownStage::Camp, s.fail();
    serializeList(s, m.stock, kMaxStockLines);
    serializeList<uint16_t>(s, m.plots, kMaxPieces);
    serializeList(s, m.jobs, kMostJobs);
    serializeList(s, m.beasts, kMostBeasts);
    s.text(m.founder, kMaxNameLength);
    serializeList(s, m.residents, kMostResidents);
}
template <class S> void serialize(S& s, Homestead& m) {
    serializeYard(s, m);
    serializeList<uint16_t>(s, m.pieces, kMaxPieces);
}
template <class S> void serialize(S& s, Errand& m) {
    s.value(m.chore);
    s.value(m.start);
    auto corners = static_cast<uint8_t>(std::min(m.way.size(), kMostCorners + 2));
    s.value(corners);
    if constexpr (S::kReading) {
        if (corners == 0 || corners > kMostCorners + 2) return m.way = {glm::vec3(0.0f)}, s.fail();
        m.way.resize(corners);
    }
    for (size_t i = 0; i < corners; ++i) s.vec(m.way[i]);
    s.value(m.pace);
    s.value(m.stay);
    s.value(m.yaw);
    s.vec(m.at);
    s.value(m.use);
    s.value(m.load);
    s.value(m.piece);
    if constexpr (S::kReading)
        if (m.chore >= Chore::Count || !(m.pace > 0.01f) || m.use > uses().size() || m.load > itemTypes().size()) m = {.way = {glm::vec3(0.0f)}}, s.fail();
}
template <class S> void serialize(S& s, Settler& m) {
    s.value(m.id);
    s.value(m.revision);
    s.value(m.seed);
    s.text(m.name, kMaxNameLength);
    s.value(m.temper);
    s.value(m.trade);
    s.value(m.home);
    s.value(m.bed);
    s.value(m.mood);
    s.value(m.fed);
    s.value(m.leaving);
    s.value(m.story);
    s.value(m.granted);
    serialize(s, m.now);
    if constexpr (S::kReading)
        if (!isSettler(m.id) || m.temper >= Temper::Count || m.trade >= SettlerTrade::Count) m.id = 0, m.temper = Temper::Sunny, m.trade = SettlerTrade::Rest, s.fail();
}
template <class S> void serialize(S& s, Felled& m) {
    s.value(m.at.x);
    s.value(m.at.y);
    s.value(m.kind);
    s.half(m.scale);
    s.half(m.yaw);
    if constexpr (S::kReading)
        if (static_cast<size_t>(m.kind) >= kWorldKindCount) m.kind = PropKind::Oak, s.fail();
}
template <class S> void serialize(S& s, CrewBook& m) {
    s.value(m.revision);
    serializeList(s, m.castaways, kMostCastaways);
    s.value(m.uniform.style);
    s.value(m.uniform.dye);
    s.value(m.owed);
    s.value(m.mutiny);
    s.value(m.canvas);
    serializeList(s, m.hands, kMostHands);
    serializeList<uint32_t>(s, m.gone, kMostGone);
}
template <class S> void serialize(S& s, Swarm& m) {
    s.value(m.player);
    s.value(m.left);
}
template <class S> void serialize(S& s, Startled& m) {
    s.value(m.key);
    s.value(m.since);
}
template <class S> void serialize(S& s, AdventureState& m) {
    s.value(m.time);
    s.value(m.gold);
    serialize(s, m.arsenal);
    serialize(s, m.yard);
    serializeList(s, m.items, kMaxItems);
    serializeList(s, m.hunts, kMaxHunts);
    serializeList(s, m.holes, kMaxHoles);
    serializeList(s, m.events, kMaxEvents);
    serializeList(s, m.store, kMaxStored);
    for (uint16_t& units : m.stores.have) s.value(units);
    serializeList(s, m.deliveries, kMaxDeliveries);
    serializeList(s, m.gluts, kMaxGluts);
    serializeList(s, m.taken, kMaxTaken);
    serializeList(s, m.chats, kMaxChats);
    serializeList(s, m.performances, kMaxPerformances);
    serializeList(s, m.sightings, kMaxSightings);
    serializeList(s, m.standings, kMaxStandings);
    serializeList(s, m.lines, kMaxFishingLines);
    serializeList(s, m.strays, kMaxStrays);
    serializeList(s, m.swarms, kMaxSwarms);
    serializeList(s, m.startled, kMaxStartled);
}
template <class S> void serialize(S& s, Fitting& m) { // millimetres, and 65536ths of a turn: see rounded()
    s.value(m.id);
    s.value(m.type);
    if (m.type >= itemTypes().size()) {
        m.type = 0;
        if constexpr (S::kReading) s.fail();
    }
    s.value(m.worth);
    for (int i = 0; i < 3; ++i) {
        const auto along = [&]<class Number>(Number mm) {
            s.value(mm);
            if constexpr (S::kReading) m.position[i] = static_cast<float>(mm) / 1000.0f;
        };
        const auto mm = std::lround(m.position[i] * 1000.0f);
        if (i == 2) along(static_cast<int32_t>(mm)); // some ships are long
        else along(static_cast<int16_t>(mm));
    }
    auto turn = static_cast<uint16_t>(std::lround(m.yaw / 6.28318531f * 65536.0f));
    s.value(turn);
    if constexpr (S::kReading) m = rounded([&] { Fitting f = m; f.yaw = static_cast<float>(turn) / 65536.0f * 6.28318531f; return f; }());
}
template <class S> void serialize(S& s, FittedBoat& m) {
    s.value(m.boat);
    s.value(m.revision);
    s.text(m.title, kMaxDesignName);
    serializeList<uint16_t>(s, m.fittings, kMaxFittings);
}

template <class S> void serialize(S& s, SeaChart& m) {
    s.value(m.revision);
    auto islands = static_cast<uint16_t>(std::min(m.islands.size(), kMaxCharted));
    auto marks = static_cast<uint8_t>(std::min(m.course.size(), kMaxCourse));
    s.value(islands);
    s.value(marks);
    if constexpr (S::kReading) {
        if (islands > kMaxCharted || marks > kMaxCourse) return s.fail();
        m.islands.resize(islands);
        m.course.resize(marks);
    }
    for (size_t i = 0; i < islands; ++i) {
        ChartedIsland& c = m.islands[i];
        s.value(c.cellX);
        s.value(c.cellZ);
        s.value(c.known);
        if constexpr (S::kReading) if (c.known < Known::Heard || c.known >= Known::Count) return s.fail();
    }
    for (size_t i = 0; i < marks; ++i) s.value(m.course[i].at.x), s.value(m.course[i].at.y), s.value(m.course[i].port);
}

template <class S> void serialize(S& s, Shot& m) {
    s.value(m.id);
    s.value(m.kind);
    if (m.kind >= ShotKind::Count) {
        m.kind = ShotKind::RoundShot;
        if constexpr (S::kReading) s.fail();
    }
    s.value(m.shooter);
    s.value(m.salvo);
    s.value(m.pellet);
    s.value(m.boat);
    s.vec(m.from);
    s.vec(m.velocity);
    s.value(m.fired);
    s.value(m.end);
    if (m.end >= ShotEnd::Count) m.end = ShotEnd::Spent;
    if (m.end == ShotEnd::Flying) return;
    s.value(m.flight), s.value(m.struck);
    s.vec(m.lodged);
    for (int i = 0; i < 3; ++i) small(s, m.along[i], -1.0f, 1.0f);
}

template <class S> void serialize(S& s, Snapshot& m) {
    s.value(m.time);
    s.value(m.configRevision);
    s.value(m.acknowledged);
    s.value(m.you);
    s.value(m.choosing);
    s.value(m.asked);
    const auto own = static_cast<size_t>(std::ranges::count_if(m.boats, [](const BoatState& b) { return !isTrader(b.id); }));
    auto ships = static_cast<uint8_t>(std::min(own, kMaxBoats)), traders = static_cast<uint8_t>(std::min(m.boats.size() - own, kMaxTraders));
    s.value(ships);
    s.value(traders);
    if constexpr (S::kReading) {
        if (ships > kMaxBoats || traders > kMaxTraders) return s.fail();
        m.boats.resize(size_t{ships} + traders);
    }
    for (size_t i = 0; i < ships; ++i) serialize(s, m.boats[i]);
    for (size_t i = 0; i < traders; ++i) serializeTrader(s, m.boats[(S::kReading ? size_t{ships} : own) + i]);
    auto players = static_cast<uint8_t>(std::min(m.players.size(), kMaxPlayers + kMostBodies));
    s.value(players);
    if constexpr (S::kReading) {
        if (players > kMaxPlayers + kMostBodies) return s.fail();
        m.players.resize(players);
    }
    for (size_t i = 0; i < players; ++i) serialize(s, m.players[i], m.you);
}

// The world as both sides simulate it.
class JobSystem;
class WorldColliders;
struct SimulationWorld {
    SimulationWorld(const SessionConfig& config, JobSystem& jobs);
    ~SimulationWorld();
    // Loads what is needed around p in the background, or right now.
    void prefetch(glm::vec3 p, bool wait = false);

    void configure(const SessionConfig& config); // the same world, other weather or another time of day

    JobSystem& jobs;
    std::shared_ptr<const WorldGenerator> world;
    std::unique_ptr<SeaSurface> sea;
    DayClock clock;
    std::unique_ptr<WorldColliders> colliders;
    std::unique_ptr<ForageMap> forage;
    std::vector<uint32_t> picked;    // FindSpot::key of what is gone for now, from the ForageBox
    std::vector<uint32_t> salvaged;  // SunkenSite::key of the chests that have been brought up, likewise
    std::vector<Startled> startled;  // creatures that hide, from the AdventureState
    std::vector<Homestead> homesteads; // islands of the crew's own
    std::vector<Festival> festivals; // from the AdventureState, for everybody who asks where villagers are

    const Festival* festivalAt(const Island& island) const; // the latest, or the next
    bool celebrating(const Island& island, double time) const;
    VillagerPose pose(const Island& island, const VillageLife& life, size_t who, double time) const;
};

// Recent past of the boats, to see them as they were at any moment in between.
class BoatHistory {
public:
    void push(double time, std::vector<BoatState> boats);
    // Smoothly interpolated; slightly extrapolated past the newest entry.
    std::vector<BoatState> at(double time) const;
    bool empty() const { return m_frames.empty(); }
    double newest() const { return m_frames.empty() ? 0.0 : m_frames.back().time; }
    void clear() { m_frames.clear(); }

private:
    struct Frame {
        double time;
        std::vector<BoatState> boats;
    };
    std::deque<Frame> m_frames;
};
inline constexpr double kHistorySeconds = 2.0;

} // namespace ocean
