#include "PlayerControl.hpp"

#include "Belt.hpp"

#include "FishingHud.hpp"
#include "WeaponHud.hpp"

#include "Wayfinding.hpp"

#include "HudText.hpp"
#include "LookoutHud.hpp"

#include "engine/items/Music.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/WorldColliders.hpp"

#include <engine/homestead/Homesteads.hpp>
#include <engine/boats/Damage.hpp>
#include <engine/boats/Gunnery.hpp>
#include <engine/boats/Stranding.hpp>
#include <GLFW/glfw3.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace game {

using namespace ocean;

namespace {
glm::vec3 direction(float yaw, float pitch) {
    return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
}

// How far back the camera can go before something solid is in the way.
float clearDistance(const GameClient& client, glm::vec3 from, glm::vec3 dir, float wanted, bool pastFurniture = false) {
    constexpr float kMargin = 0.2f;
    auto walk = [&](std::span<const Solid> solids, glm::vec3 a, glm::vec3 d) {
        for (float t = 0.0f; t < wanted; t += 0.1f) {
            const glm::vec3 p = a + d * t;
            for (const Solid& s : solids) {
                const glm::vec2 q = glm::abs(s.toLocal({p.x, p.z}));
                if (q.x < s.half.x + kMargin && q.y < s.half.z + kMargin && std::abs(p.y - s.center.y) < s.half.y + kMargin) {
                    wanted = std::max(t - 0.1f, 0.0f);
                    return;
                }
            }
        }
    };
    for (const BoatState& boat : client.boats()) {
        if (glm::length(boat.position - from) > boatModel(boat.type).halfLength + wanted + 4.0f) continue;
        walk(pastFurniture ? std::span<const Solid>(boat.spec().solids) : boat.solids(), boat.toLocal(from), glm::conjugate(boat.rotation) * dir);
    }
    if (const WorldColliders* colliders = client.colliders()) { // houses above all; thin things don't hide anybody
        std::vector<Solid> solids;
        colliders->gather({from.x, from.z}, wanted + 1.0f, solids);
        std::erase_if(solids, [&](const Solid& s) { return std::min(s.half.x, s.half.z) < 0.079f || std::max({s.half.x, s.half.y, s.half.z}) < 0.7f; });
        walk(solids, from, dir);
        colliders->gatherRoofs({from.x, from.z}, wanted, [&](const HouseType& house, glm::vec3 origin, float yaw) { // under a roof, stay under it
            const float c = std::cos(yaw), s = std::sin(yaw);
            auto local = [&](glm::vec3 p) { const glm::vec3 d = p - origin; return glm::vec3(c * d.x - s * d.z, d.y, s * d.x + c * d.z); };
            auto under = [&](glm::vec3 p) { return std::abs(p.x) < house.half.x && std::abs(p.z) < house.half.y && p.y < roofHeight(house, p.x, p.z) - 0.3f; };
            const glm::vec3 a = local(from);
            if (a.y < house.floor || !under(a)) return;
            for (float t = 0.0f; t < wanted; t += 0.1f) {
                const glm::vec3 p = local(from + dir * t);
                if (std::abs(p.x) > house.half.x || std::abs(p.z) > house.half.y) return; // out of the door
                if (!under(p)) wanted = std::max(t - 0.1f, 0.0f);
            }
        });
    }
    return wanted;
}
} // namespace

float roomBeyond(const GameClient& client, glm::vec3 from, glm::vec3 direction, float wanted, bool pastFurniture) { return clearDistance(client, from, direction, wanted, pastFurniture); }

void UseView::update(const GameClient& client, ViewMode& mode, PlayerControls& controls, float dt) {
    const PlayerState& p = client.predicted();
    if (p.use != m_use) {
        if (!m_use) m_before = mode;
        mode = p.use ? m_liked : m_before;
        m_use = p.use;
        m_left = kTurn;
    }
    const auto show = std::ranges::find(client.adventure().performances, client.id(), &Performance::player);
    const bool performs = show != client.adventure().performances.end();
    if (performs != m_performs && !p.use) { // whoever plays or waves wants to see it
        if (performs) m_inside = mode, mode = ViewMode::ThirdPerson;
        else if (m_inside == ViewMode::FirstPerson) mode = m_inside;
        m_performs = performs;
        const bool stays = performs && (show->tune != Performance::kNone || emotes()[show->emote].seconds == 0.0f);
        if (stays) m_left = kTurn, m_yaw = client.lookYaw() + 2.5f; // from the front
    }
    if (const int8_t before = std::exchange(m_station, p.station); p.station >= 0 && before < 0) { // whoever takes a gun wants to see where it points
        const BoatState* boat = findBoat(client.boats(), p.boat);
        const StationSpec* s = boat ? &boat->spec().stations[static_cast<size_t>(p.station)] : nullptr;
        if (s && s->kind == StationKind::Cannon) m_yaw = s->facing, m_left = kTurn;
    }
    if (m_left <= 0.0f) return;
    m_left -= dt;
    if (glm::length(controls.look) > 0.02f) m_left = 0.0f; // they look round themselves
    float turn = 0.0f, pitch = -0.12f;
    if (m_use) {
        const FurnitureUse& u = uses()[m_use - 1u];
        m_yaw = p.useYaw;
        if (mode == ViewMode::ThirdPerson) { // from the front, or beside what they stand at
            const PlayerPose pose = worldPose(p, client.boats());
            const float round = u.stance == Stance::Lie ? 1.9f : restful(u) && !u.stool ? 2.5f : 1.25f;
            const auto room = [&](float side) { return clearDistance(client, pose.position + glm::vec3(0.0f, useEye(u).y, 0.0f), -direction(pose.yaw - p.yaw + p.useYaw + side * round, -0.3f), 2.7f, true); };
            turn = room(1.0f) + 0.2f >= room(-1.0f) ? round : -round;
            pitch = -0.3f;
        } else pitch = u.stance == Stance::Lie ? 0.25f : u.stool && u.hands != Motion::Admire ? -0.5f : -0.12f;
    }
    const float ease = 1.0f - std::exp(-9.0f * dt);
    controls.look = ease * glm::vec2(std::remainder(m_yaw + turn - client.lookYaw(), 2.0f * glm::pi<float>()), pitch - client.lookPitch());
}

PlayerControls readControls(const Input& input, bool captured, float sensitivity) {
    PlayerControls c;
    if (!captured) return c;
    constexpr float kOrdinary = 0.0023f; // radians per count
    c.look = -input.mouseDelta() * kOrdinary * sensitivity;
    c.move.x = (input.keyDown(GLFW_KEY_D) ? 1.0f : 0.0f) - (input.keyDown(GLFW_KEY_A) ? 1.0f : 0.0f);
    c.move.y = (input.keyDown(GLFW_KEY_W) ? 1.0f : 0.0f) - (input.keyDown(GLFW_KEY_S) ? 1.0f : 0.0f);
    c.jump = input.keyDown(GLFW_KEY_SPACE);
    c.run = input.keyDown(GLFW_KEY_LEFT_SHIFT);
    c.dive = input.keyDown(GLFW_KEY_LEFT_CONTROL);
    c.use = input.keyPressed(GLFW_KEY_F) || input.keyPressed(GLFW_KEY_E);
    c.returnAboard = input.keyPressed(GLFW_KEY_H);
    c.act = input.mouseDown(GLFW_MOUSE_BUTTON_LEFT);
    c.aim = input.mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    return c;
}

void followPlayer(FlyCamera& camera, const GameClient& client, const WorldGenerator& world, ViewMode mode, Following& following, float dt) {
    glm::vec3& eyes = following.eyes;
    const PlayerState& self = client.self();
    const PlayerPose pose = worldPose(self, client.boats());
    const glm::vec3 forward = direction(pose.yaw, self.pitch);
    glm::vec3 up{0.0f, 1.0f, 0.0f}, wanted = up * kEyeHeight;
    if (self.use) { // sitting, lying, bathing
        const FurnitureUse& u = uses()[self.use - 1u];
        wanted = glm::angleAxis(self.useYaw, up) * useEye(u);
        if (self.boat && u.kind == Furniture::Hammock && client.sea()) wanted += glm::angleAxis(self.useYaw, up) * glm::vec3(1.9f * std::sin(hammockSwing(self.position, self.useYaw, client.viewTime()).angle), 0.0f, 0.0f);
    }
    for (const Performance& p : client.adventure().performances) // on the ground
        if (p.player == client.id() && p.emote < emotes().size() && emotes()[p.emote].motion == Motion::SitDown) wanted = up * 0.95f;
    if (const BoatState* small = self.boat && self.station >= 0 ? findBoat(client.boats(), self.boat) : nullptr; small && small->spec().tender) wanted = up * 1.15f; // sitting at the oars
    eyes += (wanted - eyes) * (1.0f - std::exp(-9.0f * dt));
    glm::vec3 eye = pose.position + eyes;
    if (const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr) {
        const glm::vec3 mast = boat->rotation * up;
        eye = boat->toWorld(self.position + eyes);
        up = glm::normalize(glm::mix(up, mast, 0.5f)); // part of the roll: enough to feel, not to get seasick
    }
    glm::vec3 ahead = forward;
    const bool armed = self.tool == Tool::Weapon && self.station < 0 && !self.use;
    const float soon = 1.0f - std::exp(-9.0f * dt);
    following.aside += ((armed ? 1.0f : 0.0f) - following.aside) * soon, following.nearer += ((armed && self.aiming ? 1.0f : 0.0f) - following.nearer) * soon;
    if (mode == ViewMode::ThirdPerson) {
        const BoatState* ship = self.station >= 0 ? findBoat(client.boats(), self.boat) : nullptr;
        const float size = ship ? boatModel(ship->type).halfLength : 0.0f;
        float distance = ship ? 2.25f * size : self.use ? 2.7f : 4.5f; // at a station: the whole ship
        distance -= 1.5f * following.aside + 1.1f * following.nearer;
        glm::vec3 pivot = eye + glm::vec3(0.0f, ship ? 0.33f * size : self.use ? 0.05f : 0.35f, 0.0f);
        if (following.aside > 0.01f) { // what they aim at must not be hidden behind their head
            const glm::vec3 right = glm::normalize(glm::cross(forward, up));
            pivot += right * clearDistance(client, pivot, right, 0.55f * following.aside) - up * (0.10f * following.aside);
        }
        if (self.station < 0) distance = clearDistance(client, pivot, -forward, distance, self.use != 0); // close to it, what they use must not push the camera into their head
        ahead = glm::normalize(glm::mix(pivot, eye, following.aside) + forward * kFocus - pivot); // to where a shot crosses the line of sight
        eye = pivot - ahead * distance;
        eye.y = std::max(eye.y, world.height(glm::vec2(eye.x, eye.z)) + 0.4f);
    }
    // Below the surface only with a diver: on deck the hull keeps the sea out, however high the waves around her.
    if (client.sea() && (!self.boat || mode == ViewMode::ThirdPerson)) {
        const float sea = client.sea()->height({eye.x, eye.z});
        if (!self.under) eye.y = std::max(eye.y, sea + (self.boat ? 0.7f : 0.12f));
        else if (mode == ViewMode::ThirdPerson && self.position.y + kEyeHeight < sea - 0.5f) eye.y = std::min(eye.y, sea - 0.25f);
    }
    camera.lookAt(eye, eye + ahead, up);
}

bool crewMinds(const GameClient& client) {
    const PlayerState& self = client.predicted();
    const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    if (!boat || boat != &client.boats().front() || boat->spec().sails.empty() || boat->holding || self.station < 0 || boat->spec().stations[static_cast<size_t>(self.station)].kind != StationKind::Helm) return false;
    return !client.crew().mutiny && std::ranges::any_of(client.crew().hands, [](const Hand& h) { return h.task == CrewTask::Sails || h.task == CrewTask::Navigate; });
}

namespace {
// For the helm: what the sails make of this course.
std::string sailReport(const GameClient& client, const BoatState& boat) {
    if (!client.sea()) return {};
    float out = 0.0f, set = 0.0f, reach = 0.0f;
    for (size_t i = 0; i < boat.spec().sails.size(); ++i) {
        const SailTrim t = sailTrim(boat, i, client.sea()->windDirection());
        const float cloth = boat.sails[i].lowered * boat.spec().sails[i].share;
        out += cloth, set += cloth * t.set, reach += cloth * t.reach;
    }
    if (out < 0.05f) return "Sails furled";
    return reach < 0.05f * out ? "Heading into the wind" : set > 0.85f * out ? "The sails are well trimmed" : "The sails could be trimmed better";
}
} // namespace

namespace {
glm::vec3 tagOver(const GameClient& client, const PlayerSnapshot& p, glm::vec3 feet) {
    if (!p.state.use) return feet + glm::vec3(0.0f, 2.04f * heightOf(p.look), 0.0f);
    const BoatState* boat = p.state.boat ? findBoat(client.boats(), p.state.boat) : nullptr;
    const glm::vec3 eyes = glm::angleAxis(p.state.useYaw, glm::vec3(0.0f, 1.0f, 0.0f)) * useEye(uses()[p.state.use - 1u]) + glm::vec3(0.0f, 0.42f, 0.0f);
    return feet + (boat ? boat->rotation * eyes : eyes);
}
} // namespace

namespace {
// What F does with a thing or a person, and more about it. Sometimes a name comes first.
std::string loadText(const ItemState& wagon) { // "Timber x4, stone x2: 6 of 12"
    if (wagon.load.empty()) return "It is empty";
    std::map<uint8_t, int> all;
    for (const Loaded& l : wagon.load) ++all[l.type];
    std::string text;
    for (const auto& [type, count] : all) {
        std::string name = itemTypes()[type].name;
        for (const char* article : {"a bundle of ", "a pile of ", "a load of ", "a crate of ", "a chest of ", "the ", "a ", "an "})
            if (name.starts_with(article)) {
                name = name.substr(std::string_view(article).size());
                break;
            }
        text += std::format("{}{} x{}", text.empty() ? "" : ", ", name, count);
    }
    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    return text + std::format(": {} of {}", wagon.load.size(), wagon.spec().wagon->holds);
}
std::vector<std::string> describeAll(const GameClient& client, const Interaction& what) {
    const PlayerState& self = client.predicted();
    std::vector<std::string> lines;
    const auto held = std::ranges::find(client.adventure().items, client.id(), &ItemState::holder);
    const ItemState* item = client.item(what.target);
    const glm::vec3 here = worldPose(self, client.boats()).position;
    const auto person = townspersonFor(what.target, here, *client.simulation());
    const std::string name = person ? townspersonName(*person) : "the trader";
    if (item && item->spec().wagon && what.kind == Interaction::Kind::PickUp) return {std::format("F  take the wagon by its handle     {}", loadText(*item))};
    switch (what.kind) {
    case Interaction::Kind::Load: lines = {std::format("F  put {} into the wagon     {} of {}", held != client.adventure().items.end() ? itemName(held->type, 0) : "it", item ? item->load.size() : 0, item && item->spec().wagon ? item->spec().wagon->holds : 0)}; break;
    case Interaction::Kind::LoadUp:
        if (held != client.adventure().items.end()) lines = {std::format("F  load up what lies here: {}", std::min(aroundWagon(*held, client.adventure().items).size(), held->spec().wagon->holds - held->load.size())), loadText(*held)};
        break;
    case Interaction::Kind::TakeFrom:
        if (item && !item->load.empty()) lines = {std::format("F  take {} out of the wagon", itemName(item->load.back().type, item->load.back().worth))};
        break;
    case Interaction::Kind::PickUp: lines = {std::format("F  pick up {}", item ? itemName(item->type, item->worth) : client.fitting(what.target) && client.fitting(what.target)->spec().isFish() ? itemName(client.fitting(what.target)->type, client.fitting(what.target)->worth) : client.fitting(what.target) ? client.fitting(what.target)->spec().name : "it")}; break;
    case Interaction::Kind::Place: {
        const auto where = client.placement();
        const ItemType& type = itemTypes()[self.carrying ? self.carrying - 1u : 0u];
        const bool fits = where && where->fits;
        const std::string turn = type.mount() == Mount::Wall ? "" : "     Wheel, Q / R  turn it";
        if (type.furniture()) lines = {fits ? "F  put it here" : type.mount() == Mount::Wall ? "It needs a free piece of wall" : type.mount() == Mount::Ceiling ? "It needs a free piece of ceiling" : "It does not fit here", "X  into the ship's store" + turn};
        else lines = {fits ? "F  stow it here     Click  throw it" : "F  let it down     Click  throw it", turn.empty() ? turn : turn.substr(5)};
        break;
    }
    case Interaction::Kind::Browse: lines = {name, person && person->role == TownRole::Merchant ? std::string("F  goods and deliveries") : person && person->role == TownRole::Barber ? std::string("F  a new look") : person && person->role == TownRole::Weaponsmith ? std::string("F  weapons, upgrades and ammunition") : person && person->role == TownRole::HarbourMaster ? std::string("F  rowing boats, and a new look for the ship") : std::format("F  see what {} sells", name)}; break;
    case Interaction::Kind::Chart: lines = {client.chart().course.empty() ? "F  look at the chart" : std::format("F  look at the chart     The next mark is {} away", distanceText(glm::length(client.chart().course.front().at - glm::vec2(here.x, here.z))))}; break;
    case Interaction::Kind::Talk:
    case Interaction::Kind::Give:
        if (const auto met = villagerFor(what.target, here, *client.simulation(), client.adventure().chats)) {
            const Villager& v = met->villager();
            lines = {std::format("{}, {}", v.name, v.job().name), "F  talk"};
            if (what.kind == Interaction::Kind::Talk || held == client.adventure().items.end()) break;
            for (const Wish& w : wishesAt(*client.world(), met->island, *met->life, client.adventure().time, client.adventure().taken, client.adventure().standings))
                if (w.villager == met->who && w.type == held->type) lines.back() = std::format("F  give them {} for {} gold", held->spec().name, w.pays);
        }
        break;
    case Interaction::Kind::Deliver:
        if (held != client.adventure().items.end())
            if (const auto job = std::ranges::find(client.adventure().deliveries, held->worth, &Delivery::id); job != client.adventure().deliveries.end()) lines = {name, std::format("F  hand over {} for {} gold", held->spec().name, payment(*job, client.adventure().time))};
        break;
    case Interaction::Kind::Use:
        lines = {std::format("F  {}", uses()[what.target & 0xffu].verb)};
        if (const auto ship = std::ranges::find(client.ships(), self.boat, &FittedBoat::boat); uses()[what.target & 0xffu].stance == Stance::Lie && self.boat && ship != client.ships().end()) {
            const BoatState* boat = findBoat(client.boats(), self.boat);
            float nearest = 1.3f;
            for (const Hand& h : client.crew().hands)
                if (const auto own = boat ? bedOf(boat->spec(), ship->fittings, h.id) : std::nullopt)
                    if (const auto bed = std::ranges::find(ship->fittings, own->fitting, &Fitting::id); bed != ship->fittings.end())
                        if (const float away = glm::length(boat->toWorld(bed->position) - what.at); away < nearest) {
                            nearest = away;
                            lines = {h.name + (cabinOf(boat->spec(), h.id) ? "'s bed" : "'s bunk"), std::format("F  {}", uses()[what.target & 0xffu].verb)};
                        }
        }
        break;
    case Interaction::Kind::Salvage: lines = {"F  take the chest", "It floats if you let go of it"}; break;
    case Interaction::Kind::Read: lines = {"F  open the bottle"}; break;
    case Interaction::Kind::Gather: {
        const auto find = client.find(what.target);
        if (!find) break;
        const FindType& type = findType(find->kind);
        if (std::ranges::find(client.adventure().swarms, client.id(), &Swarm::player) != client.adventure().swarms.end()) lines = {"Not with all these bees around!"};
        else if (!find->hive) lines = {std::format("F  {} {}{}", type.page.empty() ? "gather" : "pick up", type.name, client.forage().found(find->kind) ? "" : "     New!")};
        else if (beesAsleep(*client.simulation(), {here.x, here.z})) lines = {"F  take honeycombs", "The bees are asleep: there is time for three"};
        else lines = {"F  snatch a honeycomb", "The bees are awake, and will not like it. They sleep at night, and stay in when it rains"};
        break;
    }
    case Interaction::Kind::Rack: lines = {self.rod ? "F  put the rod back     B  change it, or the bobber" : "F  take a fishing rod"}; break;
    case Interaction::Kind::OpenChest: lines = {"F  see what fish are in it"}; break;
    case Interaction::Kind::CrewBoard: lines = {"F  the crew: who does what"}; break;
    case Interaction::Kind::Manifest: lines = {"F  the manifest: food, wood and cargo"}; break;
    case Interaction::Kind::Shelve:
        if (held != client.adventure().items.end()) {
            const Worth worth = provisionsIn(held->type, held->worth);
            lines = {std::format("F  put it with the ship's stores: {} {}     Click  throw it", worth.units, provisionInfo(worth.kind).units)};
        }
        break;
    case Interaction::Kind::Office: lines = {"F  the office book: order a wagon, or have the building made larger"}; break;
    case Interaction::Kind::Plans: lines = {"F  look at the plans: build, and shape the land"}; break;
    case Interaction::Kind::StockBoard: lines = {"Stock board", "F  what is in the yard, and what traders may have"}; break;
    case Interaction::Kind::Yard:
        if (held != client.adventure().items.end() && held->spec().wagon) lines = {"F  unload the wagon into the yard     Click  let go of it", loadText(*held)};
        else lines = {"F  put it in the yard     Click  throw it"};
        break;
    case Interaction::Kind::Sow: lines = {"F  sow something in this field"}; break;
    case Interaction::Kind::Beast:
    case Interaction::Kind::Tend:
        if (const Homestead* land = client.homestead())
            if (const Beast* b = land->beast(what.target)) {
                if (what.kind == Interaction::Kind::Tend) lines = {b->spec().together ? std::string("F  gather the eggs") : std::format("F  {} {}", b->spec().verb, b->name())};
                else lines = {std::format("{}, {}{}", b->name(), b->young(client.viewTime()) ? "a young " : "a ", b->spec().name) + (b->fedAt(client.viewTime()) <= 0.0f ? "     Hungry" : ""), "F  stroke it"};
            }
        break;
    case Interaction::Kind::Pen:
        if (const Homestead* land = client.homestead())
            if (const Built* pen = land->find(what.target)) lines = {capital(pen->spec().name), beastsIn(*land, pen->id).empty() ? "F  buy animals for it" : hungry(*land, pen->id, client.viewTime()) ? "F  feed them, buy and sell" : "F  see how they are"};
        break;
    case Interaction::Kind::Feed: lines = {std::format("F  give them {}     Click  throw it", held != client.adventure().items.end() ? itemName(held->type, 0) : "it")}; break;
    case Interaction::Kind::Pet:
        if (item && item->spec().pet) lines = {std::format("{}, {}", itemName(item->type, item->worth), item->spec().name), "F  stroke"};
        break;
    case Interaction::Kind::CallPet:
        if (item) lines = {item->follows == client.id() ? std::format("F  tell {} to stay here", itemName(item->type, item->worth)) : std::format("F  call {} to come along", itemName(item->type, item->worth))};
        break;
    case Interaction::Kind::Craft: {
        const FurnitureUse& use = uses()[what.target & 0xffu];
        const auto bench = benchFor(use);
        lines = {bench ? capital(benchInfo(*bench).name) : std::string("Workshop"), "F  make something"};
        break;
    }
    case Interaction::Kind::Settler:
        if (const Homestead* land = client.homestead())
            if (const Settler* s = land->settler(static_cast<uint8_t>(what.target))) lines = {std::format("{}, {}", s->name, settlerDoing(*s, client.viewTime())), "F  a word with them"};
        break;
    case Interaction::Kind::Harvest:
        if (const Homestead* land = client.homestead())
            if (const Plot* plot = land->plot(what.target)) lines = {std::format("F  harvest the {}", plot->spec().name)};
        break;
    case Interaction::Kind::JobBoard: lines = {"Job board", "F  see who is looking for a ship"}; break;
    case Interaction::Kind::Hand:
        if (const Hand* hand = client.crew().find(static_cast<uint8_t>(what.target))) lines = {std::format("{}, {}", hand->name, doingWords(hand->doing)), "F  a word with them"};
        for (const Castaway& c : client.crew().castaways)
            if (c.hand.id == what.target) lines = {std::format("{}, {}", c.hand.name, doingWords(c.hand.doing)), "F  a word with them"};
        break;
    case Interaction::Kind::Stow: lines = {std::format("F  put {} away     Click  throw it", held != client.adventure().items.end() ? itemName(held->type, held->worth) : "it")}; break;
    case Interaction::Kind::Cook: lines = {std::format("F  cook {}", held != client.adventure().items.end() ? itemName(held->type, held->worth) : "it"), "Click  throw it"}; break;
    case Interaction::Kind::PutDown:
        if (held != client.adventure().items.end() && held->spec().wagon) lines = {std::format("F  let go of the wagon{}", !self.boat ? "" : held->load.empty() ? "     X  fold it away into the ship's store" : "     X  unload it into the ship's store"), loadText(*held)};
        else if (held != client.adventure().items.end() && held->spec().pet) lines = {std::format("F  set {} down", itemName(held->type, held->worth))};
        else lines = {"F  put it down     Click  throw it"};
        break;
    case Interaction::Kind::AskForMap: lines = {name, std::format("F  ask {} about treasure", name)}; break;
    case Interaction::Kind::Sell:
        if (held != client.adventure().items.end() && held->spec().isFish()) {
            if (const auto island = client.world()->nearestIsland({here.x, here.z}, 100.0f)) lines = {name, std::format("F  sell {} for {} gold", itemName(held->type, held->worth), fishOffer(*held, *island, client.adventure().gluts, client.adventure().standings))};
            break;
        }
        if (held != client.adventure().items.end() && held->spec().goods()) {
            if (const auto island = client.world()->nearestIsland({here.x, here.z}, 100.0f)) lines = {name, std::format("F  sell {} for {} gold", held->spec().name, quote(*client.world(), *island, held->type, client.adventure().time, client.adventure().gluts, client.adventure().standings).sell)};
            break;
        }
        if (held != client.adventure().items.end() && held->spec().wagon) {
            if (const auto island = client.world()->nearestIsland({here.x, here.z}, 100.0f)) lines = {name, std::format("F  sell the goods in the wagon for {} gold", loadOffer(*held, *client.simulation(), *island, client.adventure().gluts, client.adventure().standings))};
            break;
        }
        lines = {name, std::format("F  sell the chest for {} gold", held != client.adventure().items.end() ? salePrice(*held) : 0)}; break;
    }
    if ((what.kind == Interaction::Kind::PutDown || what.kind == Interaction::Kind::Place || what.kind == Interaction::Kind::Yard) && held != client.adventure().items.end() && held->spec().meal > 0.0f) lines.push_back("Z  eat it, with everybody around you");
    return lines;
}
// Nobody throws a fiddle: a click plays it
std::vector<std::string> describe(const GameClient& client, const Interaction& what) {
    std::vector<std::string> lines = describeAll(client, what);
    if (instrumentOf(client.predicted().carrying) < 0) return lines;
    const bool plays = std::ranges::any_of(client.adventure().performances, [&](const Performance& p) { return p.player == client.id() && p.tune != Performance::kNone; });
    constexpr std::string_view kThrow = "Click  throw it";
    for (std::string& line : lines)
        if (const size_t at = line.find(kThrow); at != std::string::npos) line.replace(at, kThrow.size(), plays ? "Click  stop     T  another tune" : "Click  play     T  choose a tune");
    return lines;
}
// The same for the ship's gear
std::vector<std::string> describe(const GameClient& client, Gear gear) {
    const PlayerState& self = client.predicted();
    const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    switch (gear) {
    case Gear::Any: break;
    case Gear::Tender:
        if (const auto small = reachableTender(self, client.boats(), true)) {
            using Kind = TenderAction::Kind;
            const char* what = small->kind == Kind::Tie ? "make the rowing boat fast to the ship" : small->kind == Kind::CastOff ? "cast off the rowing boat" : small->kind == Kind::Lower ? "lower the rowing boat" : small->kind == Kind::ClimbDown ? "climb down into the rowing boat" : small->kind == Kind::Bring ? "bring the rowing boat to the ladder" : "hoist the rowing boat";
            return {std::format("F  {}", what)};
        }
        break;
    case Gear::Rope: return {"F  cast off the rowing boat"};
    case Gear::Mooring:
        if (const auto rope = reachableMooring(self, client.boats(), *client.colliders(), true)) return {rope->castOff ? "F  cast off the line" : boat ? "F  throw a line to the pier" : "F  make a line fast to the bollard"};
        break;
    case Gear::Rigging:
        if (const int rigging = boat ? reachableRigging(self, *boat) : -1; rigging >= 0) {
            if (self.position.y > boat->spec().ladders[static_cast<size_t>(rigging)].top - 0.5f) return {"F  climb down", "G  call out what you see"};
            return {"F  climb to the crow's nest"};
        }
        break;
    case Gear::Bell: return {"F  ring the bell"};
    case Gear::Station:
        if (const int s = boat ? reachableStation(self, *boat) : -1; s >= 0) {
            const StationKind kind = boat->spec().stations[static_cast<size_t>(s)].kind;
            const char* what = kind == StationKind::Helm ? "take the helm" : kind == StationKind::Sail ? "handle the sail" : kind == StationKind::Pump ? "man the pump" : kind == StationKind::Cannon ? "man the gun" : kind == StationKind::Oars ? "take the oars" : "man the capstan (anchor)";
            return {client.stationTaken(self.boat, s) ? "Somebody is already on it" : std::format("F  {}", what)};
        }
        break;
    }
    return {};
}
std::vector<std::string> describe(const GameClient& client, const Option& option) { return option.what ? describe(client, *option.what) : describe(client, option.gear); }

// How the field in front of them is doing, and what the watering can is good for just now
void farmPrompts(const GameClient& client, std::vector<std::string>& lines) {
    const PlayerState& self = client.predicted();
    const bool can = self.tool == Tool::WateringCan;
    if (self.boat || self.carrying || self.use || self.mode != PlayerMode::Walk) return;
    const Homestead* land = client.homestead();
    if (!land) {
        if (can && lines.empty()) lines = {"The watering can is for the fields of an island of your own"};
        return;
    }
    if (can && self.canful < kCanful && waterInReach(*land, self.position, self.yaw)) {
        lines.insert(lines.begin(), self.acting ? "Filling it..." : "Hold click  fill the watering can");
        return;
    }
    const Built* field = fieldInReach(*land, self.position, self.yaw);
    const Plot* plot = field ? land->plot(field->id) : nullptr;
    const double now = client.simulation() ? client.simulation()->sea->time() : client.viewTime();
    if (!plot || plot->ripeAt(now)) {
        if (can && lines.empty()) lines = {self.canful ? std::format("Water for {} {}", self.canful, self.canful == 1 ? "field" : "fields") : std::string("It is empty: fill it at a rain barrel or a well")};
        return;
    }
    const float wet = plot->wetAt(now), left = plot->spec().seconds * (1.0f - plot->grownAt(now));
    std::string name = plot->spec().name;
    name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    const auto minutes = [](float s) { return s < 60.0f ? std::string("less than a minute") : s < 90.0f ? std::string("a minute") : std::format("{:.0f} minutes", static_cast<double>(s) / 60.0); };
    const std::string state = wet <= 0.0f ? std::format("{}, {:.0f} % grown: too dry to grow", name, std::floor(100.0 * static_cast<double>(plot->grownAt(now)))) : wet >= left ? std::format("{}: ripe in {}", name, minutes(left)) : std::format("{}: {} to go, wet for {}", name, minutes(left), minutes(wet));
    std::string how;
    if (client.sea() && field && client.sea()->weather({field->position.x, field->position.z}).z > kWateringRain) how = "The rain waters them";
    else if (wet <= 0.85f * kWetSeconds) how = !can ? (wet < left ? takePrompt(self.pack, Tool::WateringCan, "take the watering can", "You need a watering can") : "") : self.canful == 0 ? "The can is empty: fill it at a rain barrel or a well" : self.acting ? "Watering..." : "Hold click  water them";
    if (lines.empty()) lines = {state};
    else lines.push_back(state);
    if (!how.empty()) lines.push_back(how);
}

// On land, along the bottom of the screen
std::string whereabouts(const GameClient& client) {
    std::string text = "H  back to the ship";
    const PlayerState& self = client.predicted();
    if (!client.world() || self.mode != PlayerMode::Walk) return text;
    const glm::vec2 here{self.position.x, self.position.z};
    if (const auto island = client.world()->nearestIsland(here, 40.0f); island && claimable(*client.world(), *island) && !homesteadAt(client.homesteads(), island->cellX, island->cellZ))
        text += client.homesteads().size() < kMaxHomesteads ? std::format("     B  make this island yours, for {} gold", claimPrice(*island)) : "";
    return text;
}

// One line for the list: "Nan Pettigrew: goods and deliveries"
std::string inShort(const std::vector<std::string>& lines) {
    std::string name;
    for (const std::string& line : lines) {
        if (!line.starts_with("F  ")) {
            if (name.empty()) name = line;
            continue;
        }
        const std::string does = line.substr(3, line.find("   ", 3) - 3);
        return name.empty() || does.contains(name) ? does : name + ": " + does;
    }
    return name;
}

// Several things in one place: a list to scroll through, over the line where one alone would be. Returns where it ends.
float optionList(Ui& ui, const GameClient& client, const GameClient::Options& options, float bottom) {
    constexpr float kRow = 34.0f, kPad = 9.0f, kSize = 21.0f;
    constexpr size_t kMost = 5; // on show at once
    Canvas& draw = ui.canvas;
    std::vector<std::string> rows;
    float wide = 250.0f;
    for (const Option& o : options.list) {
        std::string row = inShort(describe(client, o));
        if (!row.empty()) row[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(row[0])));
        wide = std::max(wide, draw.measure(row, {.size = kSize}).x);
        rows.push_back(std::move(row));
    }
    const size_t shown = std::min(rows.size(), kMost), first = std::min(options.chosen - std::min(options.chosen, shown / 2), rows.size() - shown);
    const float x = 0.5f * ui.screen().x, half = 0.5f * wide + 44.0f, high = kRow * static_cast<float>(shown) + 2.0f * kPad;
    const Rect box{{x - half, bottom - high}, {x + half, bottom}};
    draw.shadow(box, 9.0f, 18.0f, 0.5f, {0.0f, 5.0f});
    draw.box(box, {26, 15, 8, 205}, 9.0f, 1.5f, fade(kBrass, 0.75f));
    for (size_t k = 0; k < shown; ++k) {
        const size_t i = first + k;
        const Rect row = Rect::at({box.lo.x + 6.0f, box.lo.y + kPad + kRow * static_cast<float>(k)}, {2.0f * half - 12.0f, kRow});
        const bool on = i == options.chosen;
        if (on) {
            draw.box(row.inset(1.5f), fade(kBrass, 0.36f), 6.0f, 1.2f, fade(kGold, 0.8f));
            draw.triangle({row.lo.x + 21.0f, row.centre().y}, {row.lo.x + 12.0f, row.centre().y - 6.0f}, {row.lo.x + 12.0f, row.centre().y + 6.0f}, kGold);
        }
        draw.text({row.lo.x + 32.0f, row.centre().y}, rows[i], {.size = kSize, .color = on ? kCream : kSoft, .shadow = 0.8f});
    }
    const float edge = box.hi.x - 17.0f; // there is more above, or below
    if (first > 0) draw.triangle({edge, box.lo.y + 9.0f}, {edge - 6.0f, box.lo.y + 17.0f}, {edge + 6.0f, box.lo.y + 17.0f}, kGold);
    if (first + shown < rows.size()) draw.triangle({edge, box.hi.y - 9.0f}, {edge - 6.0f, box.hi.y - 17.0f}, {edge + 6.0f, box.hi.y - 17.0f}, kGold);
    prompt(ui, {x, bottom + 23.0f}, "Wheel  choose     F  do it", {.size = 19.0f, .color = kCream});
    return bottom + 23.0f;
}
} // namespace

void drawHud(Ui& ui, const GameClient& client, const FlyCamera& camera, bool captured, bool panelOpen) {
    Canvas& draw = ui.canvas;
    const glm::vec2 size = ui.screen();
    const Color white = kCream, soft = kSoft;
    const glm::vec2 centre{size.x * 0.5f, size.y * 0.5f};

    if (client.status() != GameClient::Status::Playing || !client.playing()) {
        const char* text = client.status() == GameClient::Status::Full   ? "This ship has a full crew"
                           : client.status() == GameClient::Status::Lost ? "Connection lost, trying again..."
                                                                         : "Going aboard...";
        draw.text(centre, text, {.size = 44.0f, .color = kCream, .face = Face::Title, .align = 0.5f, .outline = 2.0f, .outlineColor = kIron, .shadow = 0.6f});
        return;
    }

    // Name tags
    const glm::mat4 viewProj = camera.projection(size.x / size.y) * camera.view();
    for (const PlayerSnapshot& p : client.others()) {
        const PlayerPose pose = worldPose(p.state, client.boats());
        const float distance = glm::length(pose.position - camera.position());
        const glm::vec4 clip = viewProj * glm::vec4(tagOver(client, p, pose.position), 1.0f);
        if (clip.w < 0.3f || distance > 120.0f) continue;
        const glm::vec2 at{(clip.x / clip.w * 0.5f + 0.5f) * size.x, (clip.y / clip.w * 0.5f + 0.5f) * size.y};
        draw.text(at, p.name, {.size = 19.0f, .color = {255, 246, 224, static_cast<int>(230.0f * glm::clamp(1.2f - distance / 120.0f, 0.2f, 1.0f))}, .align = 0.5f, .outline = 1.5f, .outlineColor = kIron});
    }

    const PlayerState& self = client.predicted();
    const BoatState* boat = self.boat ? findBoat(client.boats(), self.boat) : nullptr;
    std::vector<std::string> lines;
    if (boat && self.mode == PlayerMode::Climb && boat->spec().ladders[self.ladder % boat->spec().ladders.size()].rigging) {
        lines = {"W  climb     S  down     Space  let go"};
    } else if (boat && self.station >= 0) {
        const StationSpec& station = boat->spec().stations[static_cast<size_t>(self.station)];
        const float bar = 150.0f, y = size.y - 150.0f - kBeltRoom;
        auto gauge = [&](float from, float to, float at) { // -1..1 along a bar
            game::gauge(draw, {centre.x, at}, bar, 0.5f + 0.5f * from, 0.5f + 0.5f * to, {226, 164, 66});
        };
        switch (station.kind) {
        case StationKind::Helm:
            if (const std::string sails = sailReport(client, *boat); !sails.empty()) prompt(ui, {centre.x, y - 32.0f}, sails, {.size = 18.0f, .color = soft});
            gauge(0.0f, boat->wheel, y);
            draw.line({centre.x, y - 9}, {centre.x, y + 9}, white, 2.5f);
            lines = {std::abs(boat->wheel) < 0.04f ? "Rudder amidships" : boat->wheel > 0.0f ? "Turning to starboard" : "Turning to port", "A / D  turn the wheel     F  let go"};
            if (crewMinds(client)) {
                const CrewBook& crew = client.crew();
                const float wanted = static_cast<float>(crew.canvas) / static_cast<float>(kSailSteps);
                const bool there = std::ranges::all_of(std::span(boat->sails).first(boat->spec().sails.size()), [&](const SailState& s) { return std::abs(s.lowered - wanted) < 0.08f; });
                lines[0] += std::format("    {}{}", capital(sailWords(crew.canvas)), there ? "" : ": the crew is at it");
                lines.push_back("W  more sail     S  less sail");
            }
            break;
        case StationKind::Sail: {
            const SailState& sail = boat->sails[station.index];
            gauge(-1.0f, sail.lowered * 2.0f - 1.0f, y);
            // The yard from above, and where the wind would like it
            const float most = boat->spec().sails[station.index].maxAngle;
            const char* spar = boat->spec().sails[station.index].boom > 0.0f ? "sail" : "yard";
            const glm::vec2 wind = client.sea() ? client.sea()->windDirection() : glm::vec2(0.0f, 1.0f);
            const SailTrim trim = sailTrim(*boat, station.index, wind);
            const bool set = trim.set > 0.85f && sail.lowered > 0.05f;
            const float best = bestSailAngle(*boat, station.index, wind), row = y - 28.0f;
            const auto along = [&](float angle) { return centre.x - bar * angle / most; }; // port is to the left
            gauge(0.0f, 0.0f, row);
            if (trim.reach > 0.05f) draw.box({{std::max(along(best) - 13.0f, centre.x - bar), row - 4}, {std::min(along(best) + 13.0f, centre.x + bar), row + 4}}, Color(120, 175, 110, 230), 4.0f);
            draw.circle({along(sail.angle), row}, 9.5f, kIron);
            draw.circle({along(sail.angle), row}, 7.5f, set ? Color(255, 222, 140, 250) : white);
            lines = {sail.lowered <= 0.05f ? std::string("The sail is furled")
                     : trim.reach <= 0.05f ? "Too close to the wind to fill it"
                     : set ? "Well trimmed: she draws her best"
                     : std::format("Turn the {} to {}", spar, best > sail.angle ? "port (A)" : "starboard (D)"),
                     std::format("S  lower   W  raise     A / D  turn the {}     F  let go", spar)};
            break;
        }
        case StationKind::Pump:
            gauge(-1.0f, 2.0f * std::min(boat->water, 1.0f) - 1.0f, y);
            lines = {boat->water > 0.0f ? std::format("Water in the hull {:.0f} %", std::ceil(static_cast<double>(std::min(boat->water, 1.0f)) * 100.0)) : "She is dry", "Hold W  work the pump     F  let go"};
            break;
        case StationKind::Cannon: {
            const GunSpec& spec = boat->spec().guns[station.index];
            const GunState& gun = boat->guns[station.index];
            const bool ready = gun.load >= 1.0f;
            gauge(-1.0f, 2.0f * gun.load - 1.0f, y);
            // Where it points: left and right in its port, and how high
            const float row = y - 28.0f, side = gun.traverse * spec.side / spec.maxTraverse;
            gauge(0.0f, 0.0f, row);
            draw.line({centre.x, row - 7}, {centre.x, row + 7}, white, 2.0f);
            draw.circle({centre.x + bar * side, row}, 9.5f, kIron);
            draw.circle({centre.x + bar * side, row}, 7.5f, ready ? Color(255, 222, 140, 250) : white);
            prompt(ui, {centre.x, row - 32.0f}, std::format("{} {:.0f}\u00b0     Carries about {:.0f} m", gun.elevation < -0.005f ? "Lowered" : "Raised", std::abs(static_cast<double>(glm::degrees(gun.elevation))), 5.0 * std::round(static_cast<double>(gunRange(*boat, station.index)) / 5.0)), {.size = 18.0f, .color = soft});
            lines = {ready ? "Click  fire!" : self.acting ? std::format("{}...", loadingStep(gun.load)) : "Hold click  load the gun", "A / D  train it     W / S  raise and lower     F  let go"};
            break;
        }
        case StationKind::Oars: lines = {"W  row     S  back     A / D  turn", "F  let go of the oars"}; break;
        case StationKind::Anchor:
            lines = {boat->cable <= 0.0f ? "Anchor up" : boat->dropping ? "Anchor away!" : std::format("{}, {:.0f} m of cable out", boat->holding ? "At anchor" : "Anchor hanging", static_cast<double>(boat->cable)),
                     boat->cable <= 0.0f ? "S  drop the anchor     F  let go" : "W  raise the anchor     F  let go"};
            break;
        }
    } else if (boat && !self.use) {
        const size_t tied = linesTied(*boat);
        const bool pier = client.pierWithinReach();
        const float speed = glm::dot(boat->velocity, boat->rotation * glm::vec3(0, 0, 1));
        std::string state;
        if (tied > 0) state = std::format("Moored with {} line{}{}", tied, tied == 1 ? "" : "s", boat->holding ? ", and at anchor: raise it to come alongside" : "");
        else if (pier) state = boat->holding ? "At anchor     Throw a line to the pier from a cleat on the rail" : "Throw a line to the pier from a cleat on the rail";
        else if (boat->holding && speed < 1.0f) state = "At anchor";
        if (boat->spec().tender) {
            const BoatState* ship = findBoat(client.boats(), boat->tow.ship ? boat->tow.ship : boat->hang.ship);
            state = !ship ? std::string("The rope is in the bow     H  back to the ship") : boat->hang.ship ? std::format("Hanging in the davits of the {}", ship->spec().name) : std::format("On a rope from the {}     It is made fast in the bow", ship->spec().name);
        }
        if (isTrader(boat->id)) state = std::format("{}     H  back to your ship", traderReport(client, *boat)[1]);
        if (state.empty() && self.station < 0 && std::ranges::any_of(client.crew().hands, [](const Hand& h) { return h.task == CrewTask::Gunner && h.doing == CrewDoing::GunsReady; })) state = "K  fire a broadside, where you look";
        if (!state.empty() && !panelOpen) prompt(ui, {centre.x, size.y - 34.0f - kBeltRoom}, state, {.size = 17.0f, .color = soft});
    } else if (self.mode == PlayerMode::Swim) {
        const float lungs = client.adventure().yard.has(Refit::Helmets) ? kHelmetLungs : kLungs, left = std::clamp(self.air / lungs, 0.0f, 1.0f);
        if (left < 0.985f) {
            const float y = size.y - 172.0f - kBeltRoom;
            game::gauge(draw, {centre.x, y}, 130.0f, 0.0f, left, left < 0.25f ? Color(200, 70, 50) : Color(110, 186, 205));
            prompt(ui, {centre.x, y - 26.0f}, self.air <= 0.0f ? "No breath left!" : left < 0.25f ? "Up, quickly!" : "Breath", {.size = 18.0f, .color = soft});
        }
        if (self.under) lines = {"Swim where you look     Space  up     Left Ctrl  down"};
        else lines = {"Swim to a ladder on the ship's side to climb aboard     H  back to the ship", "Left Ctrl  dive"};
    } else if (!boat) {
        if (!panelOpen) prompt(ui, {centre.x, size.y - 34.0f - kBeltRoom}, whereabouts(client), {.size = 17.0f, .color = soft});
    }
    // Things and people come before the ship's gear when they are what is looked at
    const GameClient::Options options = client.options();
    const Option* option = options.list.empty() ? nullptr : &options.list[options.chosen];
    if (option && self.station < 0 && !self.use) {
        lines = describe(client, *option);
    } else if (self.tool == Tool::Shovel && !self.boat && self.mode == PlayerMode::Walk && lines.empty()) {
        lines = {self.acting ? "Digging..." : "Hold click to dig"};
    }
    else if (chops(self.tool) && !self.boat && self.mode == PlayerMode::Walk && !self.carrying && lines.empty() && client.simulation()) {
        const bool axe = self.tool == Tool::Axe;
        const auto what = workInReach(self, *client.simulation());
        lines = {what ? self.acting ? (axe ? "Chopping..." : "Breaking it up...") : (axe ? "Hold click  fell this tree" : "Hold click  break up this rock") : (axe ? "The axe is for trees: walk up to one" : "The pickaxe is for rocks: walk up to one")};
    }
    const std::vector<std::string> offered = lines;
    farmPrompts(client, lines);
    if (client.world()) {
        if (pushable(self, client.boats(), *client.world())) lines.push_back("Hold R  push the ship back out to sea");
        else if (boat && self.station >= 0 && !boat->spec().tender && boat->spec().stations[static_cast<size_t>(self.station)].kind == StationKind::Helm && stranded(*boat, *client.world(), 0.0f))
            lines.push_back("She has run aground. Climb down and push her off from beside her");
    }
    if (self.tool == Tool::Bucket && boat && self.station < 0 && !self.use && self.mode != PlayerMode::Climb) {
        if (self.bucketFull) lines = {overboard(self, *boat) ? "Click  throw it overboard" : "Carry it to the rail to throw it overboard"};
        else if (canScoop(self, *boat)) lines = {"Click  fill the bucket"};
        else if (lines.empty()) lines = {boat->water > 0.0f ? "The water is further down" : "There is nothing to bail"};
    }
    if (self.tool == Tool::Spyglass && self.station < 0 && self.mode == PlayerMode::Walk && !self.carrying) {
        if (self.acting) lines = {"Wheel  closer or wider     G  call out what you see"};
        else if (lines.empty()) lines = {"Hold click  look through the spyglass", "G  call out what you see"};
    }
    const int planks = client.adventure().stores.of(Provision::Wood);
    if (boat && boat->water < 1.0f && !self.carrying && leakInReach(self, *boat) >= 0)
        lines = self.tool == Tool::Hammer ? std::vector<std::string>{self.acting ? (planks ? "Nailing planks over it..." : "Nailing scraps over it...") : "Hold click  nail planks over the hole", planks ? std::format("{} planks left aboard", planks) : std::string("No planks left aboard: with scraps it takes longer")} : std::vector<std::string>{takePrompt(self.pack, Tool::Hammer, "take the hammer to close the hole", "You need a hammer to close the hole")};
    if (boat && boat->water > 0.0f && !(self.station >= 0 && boat->spec().stations[static_cast<size_t>(self.station)].kind == StationKind::Pump)) { // how she is doing, wherever they are on her
        const float share = std::min(boat->water, 1.0f), half = 110.0f, y = 72.0f;
        const bool bad = share > 0.6f;
        gauge(draw, {centre.x, y}, half, 0.0f, share, bad ? Color(210, 62, 34) : Color(66, 150, 178));
        const int holes = openLeaks(*boat);
        prompt(ui, {centre.x, y + 28.0f},
               boat->water >= 1.0f ? "Going down! Swim clear, then H" : std::format("Water in the hull {:.0f} %{}", std::ceil(static_cast<double>(share) * 100.0), holes == 0 ? "" : holes == 1 ? "     1 hole" : std::format("     {} holes", holes)), {.size = 18.0f, .color = bad ? Color(255, 160, 130) : kCream});
    }
    if (self.tool == Tool::Instrument && !self.carrying && !self.use && self.station < 0 && self.mode == PlayerMode::Walk) {
        const bool plays = std::ranges::any_of(client.adventure().performances, [&](const Performance& p) { return p.player == client.id() && p.tune != Performance::kNone; });
        lines.push_back(plays ? "Click  stop     T  another tune" : "Click  play     T  choose a tune");
    }
    if (self.tool == Tool::Lantern && self.mode == PlayerMode::Walk && !self.acting && lines.empty()) lines = {"Hold click  lift it higher"};
    if (self.tool == Tool::Hammer && boat && self.station < 0 && lines.empty()) lines = {"Look at a piece of furniture to move it", "B  open the ship's store"};
    else if (self.tool == Tool::Hammer && !boat && lines.empty()) lines = {"The hammer is for moving furniture aboard"};
    if (!self.boat && !self.carrying && self.mode == PlayerMode::Walk && (lines.empty() || self.tool == Tool::Net) && client.simulation()) { // something quick nearby
        const SimulationWorld& sim = *client.simulation();
        std::vector<FindSpot> spots;
        sim.forage->near(sim, {self.position.x, self.position.z}, 7.0f, spots);
        const FindSpot* nearest = nullptr;
        float least = 5.0f;
        bool away = false;
        for (const FindSpot& s : spots) {
            if (!findType(s.kind).net || !present(sim, s)) continue;
            const FindNow now = findNow(sim, s, client.adventure().time);
            const glm::vec3 to = now.position - self.position - glm::vec3(0.0f, kEyeHeight, 0.0f);
            const float far = glm::length(to), ahead = (to.x * std::sin(self.yaw) + to.z * std::cos(self.yaw)) / std::max(std::hypot(to.x, to.z), 0.1f);
            if (far < least && ahead > 0.5f) least = far, nearest = &s, away = now.away;
        }
        if (nearest) {
            std::string name = client.forage().found(nearest->kind) ? findType(nearest->kind).name : nearest->pool ? "Something new is in the water!" : "Something new!";
            name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
            const std::string how = away ? "It is hiding: wait a moment" : self.tool == Tool::Net ? "Click  swing the net     Walk up to it, running scares it" : takePrompt(self.pack, Tool::Net, "take the net", "A net would catch it");
            if (self.tool == Tool::Net && !lines.empty()) lines.push_back(how);
            else lines = {name, how};
        } else if (self.tool == Tool::Net && lines.empty()) lines = {"Click  swing the net"};
    }
    if (self.use) lines = {std::format("F  {}", restful(uses()[self.use - 1u]) ? uses()[self.use - 1u].leave : "stop"), "V  through your own eyes, or from outside"};
    if (std::ranges::find(client.adventure().swarms, client.id(), &Swarm::player) != client.adventure().swarms.end()) lines = {"Bees! Run, or jump into the sea"};
    fishingPrompts(client, lines);
    weaponPrompts(client, lines);
    if (panelOpen) lines.clear(); // its keys do nothing now
    if (self.tool == Tool::Map && self.station < 0 && client.adventure().hunts.size() + client.adventure().deliveries.size() > 0) lines.clear(); // the map is in front, with prompts of its own
    if (options.list.size() > 1 && !lines.empty() && lines.size() >= offered.size() && std::equal(offered.begin(), offered.end(), lines.begin())) { // unless something more urgent is to be said
        const float below = optionList(ui, client, options, size.y - 112.0f - kBeltRoom - 39.0f * static_cast<float>(lines.size() - offered.size()));
        for (size_t i = offered.size(); i < lines.size(); ++i) prompt(ui, {centre.x, below + 39.0f * static_cast<float>(i - offered.size() + 1)}, lines[i], {.size = 19.0f, .color = soft});
        lines.clear();
    }
    for (size_t i = 0; i < lines.size(); ++i) prompt(ui, {centre.x, size.y - 112.0f - kBeltRoom + 39.0f * static_cast<float>(i)}, lines[i], {.size = i == 0 ? 23.0f : 19.0f, .color = i == 0 ? white : soft});
    if (!captured) prompt(ui, {centre.x, 28.0f}, "Click  play     Tab  free the mouse     V  outside view     C  fly (no-clip)     Esc  menu", {.size = 18.0f});
    else {
        draw.circle(centre, 3.2f, {30, 18, 10, 90});
        draw.circle(centre, 2.0f, {255, 246, 224, 190});
    }
}

void drawFlightHud(Ui& ui, const FlyCamera& camera, bool captured) {
    const glm::vec2 size = ui.screen();
    const std::string text = captured ? std::format("No-clip, {:.0f} m/s     WASD  fly     Space / Ctrl  up / down     Shift  faster     Wheel  speed     C  back to your body", static_cast<double>(camera.speed()))
                                      : std::string("No-clip     Click to fly     C  back to your body");
    prompt(ui, {size.x * 0.5f, size.y - 34.0f}, text, {.size = 18.0f, .color = kSoft});
}

} // namespace game
