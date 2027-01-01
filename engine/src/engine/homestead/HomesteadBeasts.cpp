#include "engine/homestead/Homesteads.hpp"

#include "engine/items/Adventure.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The animals of an island of one's own: buying, feeding, stroking, milking, and the young ones.
namespace ocean {

namespace {
constexpr double kCalm = 6.0;        // seconds that an animal stands still for somebody
constexpr double kStrokedAgain = 25.0; // until it counts for something again
constexpr uint8_t kFondEnough = 55;  // for young ones
constexpr float kYoungSeconds = 1200.0f; // that they are happy together until there is one
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
} // namespace

uint16_t Homesteads::addBeast(Homestead& h, const Built& pen, uint8_t kind, bool young) {
    const uint8_t slot = freeSlot(h, pen);
    if (slot == 0xff || h.beasts.size() >= kMostBeasts || kind >= livestock().size() || livestock()[kind].pen != pen.spec().id) return 0;
    const double now = m_sim->sea->time();
    uint16_t id = 1;
    while (std::ranges::contains(h.beasts, id, &Beast::id)) ++id;
    Beast b{.id = id, .pen = pen.id, .kind = kind, .slot = slot, .seed = m_dice.next(), .fed = 0.4f * kFedSeconds, .since = now};
    for (int i = 0; i < 40 && std::ranges::any_of(h.beasts, [&](const Beast& o) { return o.name() == b.name(); }); ++i) ++b.seed;
    if (young) b.born = now;
    h.beasts.push_back(b);
    return id;
}

uint16_t Homesteads::keep(int cellX, int cellZ, uint16_t pen, std::string_view kind, float grown, float fed, uint8_t love) {
    Homestead* h = at(cellX, cellZ);
    const Built* piece = h ? h->find(pen) : nullptr;
    const uint16_t id = piece ? addBeast(*h, *piece, livestockIndex(kind), false) : uint16_t{0};
    if (!id) return 0;
    h->beasts.back().grown = grown * h->beasts.back().spec().seconds, h->beasts.back().fed = fed * kFedSeconds, h->beasts.back().love = love;
    changed(*h);
    return id;
}

bool Homesteads::feed(Homestead& h, uint16_t pen) {
    const double now = m_sim->sea->time();
    bool any = false;
    for (Beast& b : h.beasts)
        if (b.pen == pen) b.settle(now), b.fed = kFedSeconds, b.love = static_cast<uint8_t>(std::min(b.love + 2, 100)), any = true;
    return any;
}

// All that is to be had from it, or from all of them if they lay in the same nests. What, and how many
std::pair<uint8_t, int> Homesteads::produceOf(Homestead& h, uint16_t beast) {
    const double now = m_sim->sea->time();
    const auto first = std::ranges::find(h.beasts, beast, &Beast::id);
    if (first == h.beasts.end() || !first->ripeAt(now)) return {0, 0};
    const Beast like = *first;
    const uint8_t type = itemType(like.spec().item);
    int count = 0;
    for (Beast& b : h.beasts) {
        if (b.id != beast && !(like.spec().together && b.pen == like.pen && b.kind == like.kind && b.ripeAt(now))) continue;
        b.settle(now), b.grown = 0.0f, b.love = static_cast<uint8_t>(std::min(b.love + 1, 100));
        count += like.spec().yield;
    }
    return {type, count};
}

void Homesteads::calm(Beast& b, const Built& pen, glm::vec3 who) {
    const double now = m_sim->sea->time();
    const BeastPose pose = beastPose(b, pen, now, m_sim->clock);
    const glm::vec2 d = flat(pose.position - pen.position), to = flat(who - pose.position);
    const float c = std::cos(pen.yaw), s = std::sin(pen.yaw);
    b.stood = {c * d.x - s * d.y, s * d.x + c * d.y};
    b.faced = std::remainder((glm::length(to) > 0.05f ? std::atan2(to.x, to.y) : pose.yaw) - pen.yaw, 6.2831853f);
    b.calm = now + kCalm;
}

bool Homesteads::herd(uint8_t id, PlayerState& p, const PlayerInput& in, Homestead& h) {
    const auto what = static_cast<Order>(in.target >> 8);
    const auto which = static_cast<uint8_t>(in.target & 0xff);
    const double now = m_sim->sea->time();
    const auto near = [&](glm::vec3 at, float reach) { return glm::length(flat(at) - flat(p.position)) < reach && std::abs(at.y - p.position.y) < 2.5f; };
    if (what == Order::Tend) {
        const auto b = std::ranges::find(h.beasts, in.extra, &Beast::id);
        const Built* pen = b != h.beasts.end() ? h.find(b->pen) : nullptr;
        if (!pen || p.carrying || p.use) return true;
        const LivestockType& type = b->spec();
        const bool nests = which == 1 && type.together;
        const BeastPose pose = beastPose(*b, *pen, now, m_sim->clock);
        if (!near(nests ? inPen(*pen, penOf(*pen)->nests) : pose.position, kBeastReach + 1.2f) || (!nests && pose.away)) return true;
        if (which == 1) {
            const uint8_t item = itemType(type.item);
            if (h.stocked(item) + 12 > kMostInYard) return true;
            if (!nests && b->ripeAt(now)) calm(*b, *pen, p.position);
            const auto [kind, count] = produceOf(h, b->id);
            if (!count) return true;
            const bool cart = cartFor(h, *pen);
            if (cart) addStock(h, kind, count);
            else
                for (int i = 0; i < count; ++i) { // at their feet, side by side
                    const float a = p.yaw + 0.75f * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1));
                    const glm::vec2 at = flat(p.position) + 1.0f * glm::vec2(std::sin(a), std::cos(a));
                    if (ItemState* one = m_adventure.spawn(kind, {at.x, m_sim->world->height(at) + 0.5f, at.y})) one->yaw = p.yaw;
                }
            m_adventure.announce(EventKind::Tended, static_cast<uint16_t>(static_cast<uint16_t>(&type - livestock().data()) | count << 8 | (cart ? kIntoTheYard : 0)), id);
            return changed(h), true;
        }
        if (now > b->calm - kCalm + kStrokedAgain) b->settle(now), b->love = static_cast<uint8_t>(std::min(b->love + 7, 100));
        calm(*b, *pen, p.position);
        m_adventure.announce(EventKind::BeastStroked, b->id, id);
        return changed(h), true;
    }
    if (what == Order::SellBeast) {
        const auto b = std::ranges::find(h.beasts, in.extra, &Beast::id);
        const Built* pen = b != h.beasts.end() ? h.find(b->pen) : nullptr;
        if (!pen || !near(pen->position, kPenReach)) return true;
        m_adventure.earn(worthOf(*b, now));
        m_adventure.announce(EventKind::BeastSold, b->kind, id);
        h.beasts.erase(b);
        return changed(h), true;
    }
    const Built* pen = h.find(in.extra);
    const PenType* type = pen ? penOf(*pen) : nullptr;
    if (!type || !near(pen->position, kPenReach)) return true;
    if (what == Order::BuyBeast) {
        if (which >= livestock().size() || livestock()[which].pen != type->id || freeSlot(h, *pen) == 0xff || h.beasts.size() >= kMostBeasts) return true;
        if (!m_adventure.pay(livestock()[which].price)) return m_adventure.announce(EventKind::CannotAfford, 0, id), true;
        const uint16_t beast = addBeast(h, *pen, which, false);
        m_adventure.announce(EventKind::BeastBought, beast, id);
        return changed(h), true;
    }
    // Something to eat: what they carry, or else out of the yard
    if (!hungry(h, pen->id, now)) return true;
    if (which == 1) {
        if (!p.carrying || !near(inPen(*pen, type->trough), kBeastReach + 1.2f) || std::ranges::find(type->eats, itemTypes()[p.carrying - 1u].id) == type->eats.end() || !m_adventure.takeFrom(id, p)) return true;
    } else {
        const auto food = feedFor(h, *type);
        if (!food) return true;
        addStock(h, *food, -1);
    }
    feed(h, pen->id);
    m_adventure.announce(EventKind::PenFed, 0, id);
    return changed(h), true;
}

std::vector<Beast>* Homesteads::beasts(int cellX, int cellZ) {
    const auto it = std::ranges::find_if(m_lands, [&](const Homestead& h) { return h.cellX == cellX && h.cellZ == cellZ; });
    return it == m_lands.end() ? nullptr : &it->beasts;
}

// Two that are well looked after, and room for a third
bool Homesteads::multiply(Homestead& h, float dt) {
    const double now = m_sim->sea->time();
    for (const Built& pen : h.pieces) {
        if (!penOf(pen) || freeSlot(h, pen) == 0xff) continue;
        for (uint8_t kind = 0; kind < livestock().size(); ++kind) {
            if (livestock()[kind].pen != penOf(pen)->id) continue;
            const auto happy = std::ranges::count_if(h.beasts, [&](const Beast& b) { return b.pen == pen.id && b.kind == kind && !b.young(now) && b.love >= kFondEnough && b.fedAt(now) > 0.0f; });
            if (happy < 2) continue;
            float& together = m_courting[{pen.id, kind}];
            if ((together += dt) < kYoungSeconds) continue;
            together = 0.0f;
            if (const uint16_t id = addBeast(h, pen, kind, true)) return m_adventure.announce(EventKind::BeastBorn, id), true;
        }
    }
    return false;
}

} // namespace ocean
