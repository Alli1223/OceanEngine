#include "engine/homestead/Homesteads.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

// Who lives in which of the towns, and what everybody has done for it.
namespace ocean {

namespace {
Resident* entry(Homestead& h, const std::string& name) { // a new one if need be
    if (name.empty()) return nullptr;
    const auto it = std::ranges::find(h.residents, name, &Resident::name);
    if (it != h.residents.end()) return &*it;
    if (h.residents.size() >= kMostResidents) { // the helper who has done least is forgotten first
        const auto least = std::ranges::min_element(h.residents, {}, [](const Resident& r) { return std::pair(r.member, r.given); });
        if (least->member) return nullptr;
        h.residents.erase(least);
    }
    return &h.residents.emplace_back(Resident{.name = name});
}
} // namespace

const BoatState* shipToUnload(uint16_t own, std::span<const BoatState> boats, glm::vec2 yard) {
    const auto near = [&](const BoatState& b) { return glm::length(glm::vec2(b.position.x, b.position.z) - yard) < kUnloadReach; };
    if (const BoatState* ship = own ? findBoat(boats, own) : nullptr; ship && near(*ship)) return ship;
    return !boats.empty() && near(boats.front()) ? &boats.front() : nullptr;
}

bool Homesteads::join(Homestead& h, const std::string& name) {
    Resident* r = entry(h, name);
    if (!r) return false;
    for (Homestead& o : m_lands) // one has one home
        for (Resident& other : o.residents)
            if (&o != &h && other.name == name && other.home) other.home = false, changed(o);
    r->member = r->home = true;
    return changed(h), true;
}

void Homesteads::leave(Homestead& h, const std::string& name) {
    const auto r = std::ranges::find(h.residents, name, &Resident::name);
    if (r == h.residents.end()) return;
    r->member = r->home = false; // what they have done for it is not forgotten
    if (h.founder == name) {
        const auto next = std::ranges::find(h.residents, true, &Resident::member);
        h.founder = next != h.residents.end() ? next->name : "";
    }
    changed(h);
}

const Homestead* Homesteads::homeOf(const std::string& name) const {
    for (const Homestead& h : m_lands)
        if (const Resident* r = h.resident(name); r && r->home) return &h;
    return nullptr;
}

void Homesteads::foundBy(const std::string& name) {
    for (Homestead& h : m_lands)
        if (h.founder.empty() && join(h, name)) h.founder = name;
}

void Homesteads::credit(Homestead& h, uint8_t player, uint32_t worth, int pieces) {
    Resident* r = nameOf && (worth || pieces) ? entry(h, nameOf(player)) : nullptr;
    if (!r) return;
    r->given += worth;
    r->built = static_cast<uint16_t>(std::min(r->built + pieces, 0xffff));
    changed(h);
}

} // namespace ocean
