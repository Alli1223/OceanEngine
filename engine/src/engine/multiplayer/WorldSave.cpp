#include "engine/multiplayer/WorldSave.hpp"

#include "engine/homestead/Town.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/net/ByteStream.hpp"

#include <fcntl.h>
#if defined(_WIN32)
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <cerrno>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace ocean {

namespace {

constexpr std::array<uint8_t, 8> kMagic{'O', 'C', 'E', 'A', 'N', 'S', 'A', 'V'};
constexpr size_t kHeaderSize = kMagic.size() + sizeof(uint32_t) + 2 * sizeof(uint64_t);
constexpr uintmax_t kLargest = 16u << 20; // bytes; a real one has some thousands
constexpr uint8_t kGone = 0xff;           // a kind of thing this version doesn't have
constexpr uint16_t kGoneShip = 0xffff;
constexpr size_t kNameLimit = 255;

uint64_t checksum(std::span<const uint8_t> data) { // FNV-1a
    uint64_t h = 0xcbf29ce484222325u;
    for (const uint8_t b : data) h = (h ^ b) * 0x100000001b3u;
    return h;
}

// Like serializeList() in Protocol.hpp, for lists of any length.
template <class S, class T, class Each> void list(S& s, std::vector<T>& items, const Each& each) {
    auto count = static_cast<uint32_t>(items.size());
    s.value(count);
    if constexpr (S::kReading) {
        items.clear();
        for (uint32_t i = 0; i < count && s.ok(); ++i) each(items.emplace_back());
    } else {
        for (T& item : items) each(item);
    }
}

// By name: numbers change when a row is added to a table.
template <class S, class Table, class Index> void byName(S& s, const Table& table, Index& index, Index gone) {
    std::string name;
    if constexpr (!S::kReading) name = table[index].id;
    s.text(name, kNameLimit);
    if constexpr (S::kReading) {
        const auto it = std::ranges::find(table, name, [](const auto& row) -> const std::string& { return row.id; });
        index = it != table.end() ? static_cast<Index>(it - table.begin()) : gone;
    }
}
template <class S> void thing(S& s, uint8_t& type) { byName(s, itemTypes(), type, kGone); }

template <class S> void position(S& s, glm::vec2& p) {
    s.value(p.x);
    s.value(p.y);
}

// An array of which later versions may have more or fewer.
template <class S, class T, size_t N, class Each> void array(S& s, std::array<T, N>& items, const Each& each) {
    auto count = static_cast<uint8_t>(N);
    s.value(count);
    for (size_t i = 0; i < count; ++i) {
        T spare{};
        each(i < N ? items[i] : spare);
    }
}

template <class S> void ship(S& s, BoatState& b, uint32_t version) {
    s.value(b.id);
    byName(s, boatTypes(), b.type, kGoneShip);
    s.vec(b.position);
    for (float* v : {&b.rotation.w, &b.rotation.x, &b.rotation.y, &b.rotation.z}) s.value(*v);
    s.vec(b.velocity);
    s.vec(b.spin);
    s.value(b.wheel);
    array(s, b.sails, [&](SailState& v) { s.value(v.lowered), s.value(v.angle); });
    s.value(b.cable);
    s.value(b.dropping);
    s.value(b.holding);
    s.vec(b.anchor);
    array(s, b.lines, [&](MooringLine& v) { s.value(v.tied), s.vec(v.post), s.value(v.length); });
    array(s, b.leaks, [&](uint8_t& v) { s.value(v); });
    s.value(b.water);
    s.value(b.pump);
    s.value(b.sore);
    s.value(b.mend);
    s.value(b.bell);
    if (version >= 7) {
        s.value(b.home);
        s.value(b.tow.ship), s.value(b.tow.point), s.value(b.tow.length);
        s.value(b.hang.ship), s.value(b.hang.davit), s.value(b.hang.lowering), s.value(b.hang.turned), s.value(b.hang.out);
    }
    if (version >= 19) s.value(b.design);
    if (version >= 25) s.text(b.owner, kNameLimit);
    if constexpr (S::kReading) {
        const float length = glm::length(b.rotation);
        if (length < 0.9f || length > 1.1f) return s.fail(); // but left as it is: exactly what was saved
    }
}

// Rows of a table that something is known about, by name.
template <class S, class Name, class Each> void rows(S& s, size_t size, const Name& name, const Each& each) {
    auto count = static_cast<uint8_t>(size);
    s.value(count);
    for (size_t i = 0; i < count; ++i) {
        if constexpr (S::kReading) if (!s.ok()) return;
        std::string id;
        if constexpr (!S::kReading) id = name(i);
        s.text(id, kNameLimit);
        size_t row = 0;
        while (row < size && id != name(row)) ++row;
        each(row); // size: no longer in the table
    }
}

template <class S> void tackle(S& s, TackleBox& t) {
    s.value(t.revision);
    rows(s, kRodCount, [](size_t i) { return rodType(static_cast<RodKind>(i)).id; }, [&](size_t i) {
        uint8_t spare = 0;
        s.value(i < kRodCount ? t.rods[i] : spare);
    });
    rows(s, kBobberCount, [](size_t i) { return bobberType(static_cast<BobberKind>(i)).id; }, [&](size_t i) {
        bool owned = i < kBobberCount && t.has(static_cast<BobberKind>(i));
        s.value(owned);
        if (owned && i < kBobberCount) t.bobbers = static_cast<uint16_t>(t.bobbers | 1u << i);
    });
    rows(s, kFishKindCount, [](size_t i) { return fishType(static_cast<FishKind>(i)).id; }, [&](size_t i) {
        CatchRecord spare;
        CatchRecord& r = i < kFishKindCount ? t.book[i] : spare;
        s.value(r.count), s.value(r.best);
    });
    list(s, t.larder, [&](Stowed& v) { s.value(v.chest), thing(s, v.type), s.value(v.worth); });
    if constexpr (S::kReading) std::erase_if(t.larder, [](const Stowed& v) { return v.type == kGone; });
}

template <class S> void forage(S& s, ForageBox& f, uint32_t version) {
    s.value(f.revision);
    rows(s, kFindKindCount, [](size_t i) { return findType(static_cast<FindKind>(i)).id; }, [&](size_t i) {
        uint8_t spare = 0;
        uint16_t none = 0;
        s.value(i < kFindKindCount ? f.basket[i] : spare);
        s.value(i < kFindKindCount ? f.book[i] : none);
    });
    rows(s, bookPages().size(), [](size_t i) { return std::string(bookPages()[i].island); }, [&](size_t i) {
        bool done = i < bookPages().size() && (f.pages >> i & 1);
        s.value(done);
        if (done && i < bookPages().size()) f.pages = static_cast<uint8_t>(f.pages | 1u << i);
    });
    list(s, f.picked, [&](Picked& p) { s.value(p.key), s.value(p.until); });
    if (version >= 9) list(s, f.salvaged, [&](uint32_t& key) { s.value(key); });
}

template <class S> void adventure(S& s, AdventureSave& a, uint32_t version) {
    AdventureState& w = a.state;
    s.value(w.gold);
    list(s, w.store, [&](Stored& v) { thing(s, v.type), s.value(v.count); });
    list(s, a.fitted, [&](FamilyFittings& f) {
        s.text(f.family, kNameLimit);
        list(s, f.fittings, [&](Fitting& v) { s.value(v.id), thing(s, v.type), s.value(v.worth), s.vec(v.position), s.value(v.yaw); });
        if (version >= 19) s.text(f.title, kNameLimit), s.value(f.design), s.value(f.checksum), list(s, f.brought, [&](Pieces& v) { thing(s, v.type), s.value(v.count); });
    });
    if (version >= 19) list(s, a.strays, [&](Pieces& v) { thing(s, v.type), s.value(v.count); });
    list(s, w.items, [&](ItemState& v) { s.value(v.id), thing(s, v.type), s.value(v.boat), s.value(v.worth), s.vec(v.position), s.vec(v.velocity), s.value(v.yaw);
        if (version >= 14) list(s, v.load, [&](Loaded& l) { thing(s, l.type), s.value(l.worth); });
        if constexpr (S::kReading) std::erase_if(v.load, [](const Loaded& l) { return l.type == kGone || !l.spec().loadable(); }), v.load.resize(std::min(v.load.size(), v.spec().wagon ? v.spec().wagon->holds : size_t{0}));
    });
    list(s, w.hunts, [&](Hunt& v) { s.value(v.id), s.value(v.cellX), s.value(v.cellZ), position(s, v.spot), s.value(v.tier); });
    list(s, w.holes, [&](Hole& v) { s.vec(v.position), s.value(v.depth); });
    list(s, w.deliveries, [&](Delivery& v) { s.value(v.id), thing(s, v.type), s.value(v.cellX), s.value(v.cellZ), s.value(v.reward), s.value(v.due), s.value(v.condition); });
    list(s, w.gluts, [&](Glut& v) { s.value(v.cellX), s.value(v.cellZ), thing(s, v.type), s.value(v.count); });
    list(s, w.taken, [&](uint32_t& v) { s.value(v); });
    list(s, a.chart.islands, [&](ChartedIsland& v) {
        s.value(v.cellX), s.value(v.cellZ), s.value(v.known);
        if constexpr (S::kReading) if (v.known < Known::Heard || v.known >= Known::Count) s.fail();
    });
    list(s, a.chart.course, [&](CourseMark& v) {
        position(s, v.at);
        if (version >= 18) s.value(v.port);
    });
    s.value(a.chart.revision);
    list(s, a.visited, [&](uint64_t& v) { s.value(v); });
    for (uint16_t* v : {&a.nextItem, &a.nextHunt, &a.nextEvent, &a.nextDelivery}) s.value(*v);
    s.value(a.revision);
    s.value(a.luck);
    if (version >= 2) {
        if (!a.tackle) a.tackle.emplace();
        tackle(s, *a.tackle);
        s.value(a.nextChest);
    }
    if (version >= 4) list(s, w.standings, [&](Standing& v) { s.value(v.cellX), s.value(v.cellZ), s.value(v.points), s.value(v.festival), s.value(v.thanked); });
    if (version >= 20) s.value(w.stores.of(Provision::Food)), s.value(w.stores.of(Provision::Wood)), s.value(w.stores.fresh);
    if constexpr (S::kReading) {
        const auto gone = [](const auto& v) { return v.type == kGone; };
        std::erase_if(w.store, gone);
        std::erase_if(w.items, gone);
        std::erase_if(w.deliveries, gone);
        std::erase_if(w.gluts, gone);
        for (FamilyFittings& f : a.fitted) std::erase_if(f.fittings, gone), std::erase_if(f.brought, gone);
        std::erase_if(a.strays, gone);
        a.chestsOnDeck = version < 17;
        a.noShelves = version < 20;
        if (version < 14) w.store.push_back({itemType("wagon"), 1}); // a gift to those who sailed before there were any
    }
}

// By name, since version 5. Whatever is not known here any more is left out.
template <class S> void arsenal(S& s, Arsenal& a) {
    struct Named {
        std::string id;
        uint16_t count = 0;
        std::vector<std::string> upgrades;
    };
    std::vector<Named> owned, ammo;
    if constexpr (!S::kReading) {
        for (uint8_t i = 0; i < weapons().size(); ++i) {
            if (!a.owns(i)) continue;
            Named& n = owned.emplace_back(Named{.id = weapons()[i].id});
            const auto fit = upgradesFor(i);
            for (size_t k = 0; k < fit.size(); ++k)
                if (a.weapons[i].upgrades >> k & 1) n.upgrades.push_back(fit[k]->id);
        }
        for (size_t i = 1; i < a.ammo.size(); ++i) ammo.push_back({.id = ammoType(static_cast<Ammo>(i)).id, .count = a.ammo[i]});
    }
    list(s, owned, [&](Named& n) { s.text(n.id, kNameLimit), list(s, n.upgrades, [&](std::string& u) { s.text(u, kNameLimit); }); });
    list(s, ammo, [&](Named& n) { s.text(n.id, kNameLimit), s.value(n.count); });
    if constexpr (S::kReading) {
        a = {};
        for (const Named& n : owned)
            for (uint8_t i = 0; i < weapons().size(); ++i) {
                if (weapons()[i].id != n.id) continue;
                a.weapons[i].owned = true;
                const auto fit = upgradesFor(i);
                for (size_t k = 0; k < fit.size(); ++k)
                    if (std::ranges::find(n.upgrades, fit[k]->id) != n.upgrades.end()) a.weapons[i].upgrades = static_cast<uint8_t>(a.weapons[i].upgrades | 1u << k);
            }
        for (const Named& n : ammo)
            for (size_t i = 1; i < a.ammo.size(); ++i)
                if (ammoType(static_cast<Ammo>(i)).id == n.id) a.ammo[i] = std::min(n.count, kMostAmmo);
    }
}

// By name, since version 8
template <class S> void shipyard(S& s, Shipyard& y) {
    for (size_t part = 0; part < kLookParts; ++part) { // parts are only ever added at the end
        const auto all = choices(static_cast<LookPart>(part));
        rows(s, all.size(), [&](size_t i) { return std::string(all[i].id); }, [&](size_t i) {
            bool owned = i < all.size() && i > 0 && y.has(static_cast<LookPart>(part), i), on = i < all.size() && y.look[part] == i;
            s.value(owned), s.value(on);
            if (i >= all.size()) return;
            if (owned && i > 0) y.owned[part] = static_cast<uint16_t>(y.owned[part] | 1u << i);
            if (on) y.look[part] = static_cast<uint8_t>(i);
        });
    }
    rows(s, kRefitCount, [](size_t i) { return std::string(refitType(static_cast<Refit>(i)).id); }, [&](size_t i) {
        bool done = i < kRefitCount && y.has(static_cast<Refit>(i));
        s.value(done);
        if (done && i < kRefitCount) y.refits = static_cast<uint8_t>(y.refits | 1u << i);
    });
    s.value(y.boats);
    if constexpr (S::kReading) y.boats = std::min(y.boats, kMostExtraBoats);
}

// By name, since version 10
template <class S> void hired(S& s, Hand& h, uint32_t version) {
    s.value(h.id), s.value(h.key), s.text(h.name, kNameLimit);
    std::string temper = temperInfo(h.temper).id, task = crewTask(h.task).id;
    s.text(temper, kNameLimit), s.text(task, kNameLimit);
    serialize(s, h.look);
    s.value(h.mood), s.value(h.hunger), s.value(h.strikes);
    if (version >= 17) s.value(h.tired);
    if constexpr (S::kReading) {
        h.temper = Temper::Sunny, h.task = CrewTask::Relax;
        for (int i = 0; i < static_cast<int>(Temper::Count); ++i)
            if (temper == temperInfo(static_cast<Temper>(i)).id) h.temper = static_cast<Temper>(i);
        for (size_t i = 0; i < kCrewTasks; ++i)
            if (task == crewTask(static_cast<CrewTask>(i)).id) h.task = static_cast<CrewTask>(i);
        if (!isHand(h.id)) s.fail();
    }
    if (version < 11) return;
    auto tasks = static_cast<uint8_t>(kCrewTasks);
    s.value(tasks);
    for (uint8_t i = 0; i < tasks; ++i) {
        uint8_t skill = i < kCrewTasks ? h.practice[i] : uint8_t{0};
        s.value(skill);
        if (i < kCrewTasks) h.practice[i] = skill;
    }
    s.value(h.wish.kind), s.value(h.wish.what), s.value(h.wish.at.x), s.value(h.wish.at.y), s.value(h.wish.until);
    if constexpr (S::kReading)
        if (h.wish.kind >= CrewWish::Kind::Count) h.wish = {};
}
template <class S> void crew(S& s, CrewBook& book, uint32_t version) {
    s.value(book.revision);
    list(s, book.hands, [&](Hand& h) { hired(s, h, version); });
    list(s, book.gone, [&](uint32_t& key) { s.value(key); });
    if (version >= 11) {
        list(s, book.castaways, [&](Castaway& c) { hired(s, c.hand, version), s.value(c.beach.x), s.value(c.beach.y), s.value(c.beach.z), s.value(c.until), s.value(c.angry), s.value(c.price); });
        s.value(book.uniform.style), s.value(book.uniform.dye), s.value(book.owed);
    }
    if constexpr (S::kReading) {
        if (book.hands.size() > kMostHands) book.hands.resize(kMostHands);
        if (book.gone.size() > kMostGone) book.gone.resize(kMostGone);
        if (book.castaways.size() > kMostCastaways) book.castaways.resize(kMostCastaways);
    }
}

template <class S> void settler(S& s, Settler& v, uint32_t version) {
    constexpr int kUsedToBe = 210 - kFirstSettler; // their numbers began further up
    if (version < 21) {
        auto id = static_cast<uint8_t>(v.id + kUsedToBe);
        s.value(id);
        if constexpr (S::kReading) v.id = static_cast<uint8_t>(id - kUsedToBe);
    } else s.value(v.id);
    s.value(v.seed), s.text(v.name, kNameLimit);
    std::string temper = temperInfo(v.temper).id, trade = settlerTrade(v.trade).id;
    s.text(temper, kNameLimit), s.text(trade, kNameLimit);
    s.value(v.home), s.value(v.bed), s.value(v.mood), s.value(v.fed), s.value(v.leaving);
    glm::vec3 at = v.now.way.empty() ? glm::vec3(0.0f) : v.now.way.back(); // Homesteads::save() has them stand still
    s.vec(at);
    if (version >= 21) {
        const Story* who = storyOf(v);
        std::string story(who ? who->id : "");
        s.text(story, kNameLimit), s.value(v.granted);
        if constexpr (S::kReading)
            for (size_t i = 0; i < stories().size(); ++i)
                if (stories()[i].id == story) v.story = static_cast<uint8_t>(i + 1);
    }
    if constexpr (S::kReading) {
        v.now = {.way = {at}};
        for (int i = 0; i < static_cast<int>(Temper::Count); ++i)
            if (temper == temperInfo(static_cast<Temper>(i)).id) v.temper = static_cast<Temper>(i);
        for (size_t i = 0; i < kSettlerTrades; ++i)
            if (trade == settlerTrade(static_cast<SettlerTrade>(i)).id) v.trade = static_cast<SettlerTrade>(i);
        if (!isSettler(v.id)) s.fail();
    }
}
template <class S> void homesteads(S& s, HomesteadSave& m, uint32_t version) {
    list(s, m.lands, [&](Homestead& h) {
        s.value(h.cellX), s.value(h.cellZ), s.value(h.earned), s.value(h.spent);
        list(s, h.stock, [&](StockLine& v) {
            thing(s, v.type), s.value(v.count), s.value(v.rule), s.value(v.level);
            if constexpr (S::kReading) if (v.rule >= StockRule::Count) s.fail();
        });
        list(s, h.pieces, [&](Built& v) { s.value(v.id), byName(s, buildables(), v.kind, kNoBuildable), s.vec(v.position), s.value(v.yaw);
            if (version >= 22) s.value(v.plan);
            if constexpr (S::kReading) if (v.plan && (v.kind == kNoBuildable || !buildables()[v.kind].house || !possible(*buildables()[v.kind].house, {v.plan}))) v.plan = 0;
        });
        if constexpr (S::kReading) {
            std::erase_if(h.stock, [](const StockLine& v) { return v.type == kGone; });
            std::erase_if(h.pieces, [](const Built& v) { return v.kind == kNoBuildable; });
            if (version < 23) { // piers used to be lower: they come up, with the lamps and benches on them
                constexpr float kOldDeck = 1.15f;
                const std::vector<Built> before = h.pieces;
                for (Built& v : h.pieces)
                    if (v.spec().footing == Footing::Deck || (v.spec().footing == Footing::Floor && std::abs(v.position.y - kOldDeck) < 0.12f && std::ranges::any_of(before, [&](const Built& o) { return o.spec().footing == Footing::Deck && away(o.spec(), o.site(), {v.position.x, v.position.z}) < 0.05f; })))
                        v.position.y += kPierDeck - kOldDeck;
            }
        }
        if (version >= 13) {
            list(s, h.plots, [&](Plot& v) { s.value(v.piece), byName(s, crops(), v.crop, kNoCrop), s.value(v.grown), s.value(v.wet), s.value(v.since); });
            if constexpr (S::kReading) std::erase_if(h.plots, [&](const Plot& v) { return v.crop == kNoCrop || !h.find(v.piece); });
        }
        if (version >= 15) {
            list(s, h.jobs, [&](Job& v) { s.value(v.piece), byName(s, recipes(), v.recipe, kNoRecipe), s.value(v.left), s.value(v.begun), s.value(v.done), s.value(v.since); });
            std::vector<std::pair<uint16_t, uint8_t>> sown(h.sown.begin(), h.sown.end());
            list(s, sown, [&](std::pair<uint16_t, uint8_t>& v) { s.value(v.first), byName(s, crops(), v.second, kNoCrop); });
            list(s, h.settlers, [&](Settler& v) { settler(s, v, version); });
            if constexpr (S::kReading) {
                std::erase_if(h.jobs, [&](const Job& v) { return v.recipe == kNoRecipe || !h.find(v.piece) || v.left == 0; });
                std::erase_if(sown, [&](const auto& v) { return v.second == kNoCrop || !h.find(v.first); });
                h.sown = {sown.begin(), sown.end()};
                if (h.jobs.size() > kMostJobs) h.jobs.resize(kMostJobs);
                if (h.settlers.size() > kMostSettlers) s.fail();
            }
        }
        if (version >= 21) {
            std::string stage(stageInfo(h.stage).id);
            s.text(stage, kNameLimit), s.value(h.freely), s.value(h.roundDay), s.value(h.marketDay);
            list(s, h.works, [&](Work& v) { s.value(v.piece), s.value(v.step); for (uint16_t& n : v.brought) s.value(n); });
            list(s, h.sold, [&](Sold& v) { thing(s, v.type), s.value(v.count); });
            if constexpr (S::kReading) std::erase_if(h.sold, [](const Sold& v) { return v.type == kGone; }), std::erase_if(h.works, [&](const Work& v) { return !h.find(v.piece); });
            if constexpr (S::kReading)
                for (uint8_t i = 0; i < static_cast<uint8_t>(TownStage::Count); ++i)
                    if (stageInfo(static_cast<TownStage>(i)).id == stage) h.stage = static_cast<TownStage>(i);
        } else if constexpr (S::kReading) h.stage = TownStage::Count; // Homesteads::restore() finds out
        if (version >= 16) {
            list(s, h.beasts, [&](Beast& v) { s.value(v.id), s.value(v.pen), byName(s, livestock(), v.kind, kNoLivestock), s.value(v.slot), s.value(v.love), s.value(v.seed), s.value(v.grown), s.value(v.fed), s.value(v.since), s.value(v.born); });
            if constexpr (S::kReading) {
                std::erase_if(h.beasts, [&](const Beast& v) { return v.kind == kNoLivestock || !h.find(v.pen) || !penOf(*h.find(v.pen)); });
                if (h.beasts.size() > kMostBeasts) h.beasts.resize(kMostBeasts);
            }
        }
        if (version >= 25) {
            s.text(h.founder, kNameLimit);
            list(s, h.residents, [&](Resident& v) { s.text(v.name, kNameLimit), s.value(v.member), s.value(v.home), s.value(v.given), s.value(v.built); });
            if constexpr (S::kReading) if (h.residents.size() > kMostResidents) h.residents.resize(kMostResidents);
        }
    });
    list(s, m.felled, [&](FelledTree& v) {
        position(s, v.what.at), s.value(v.what.kind), s.value(v.what.scale), s.value(v.what.yaw), s.value(v.back);
        if constexpr (S::kReading) if (static_cast<size_t>(v.what.kind) >= kWorldKindCount) v.what.kind = PropKind::Oak;
    });
    list(s, m.land, [&](std::pair<WorldEdits::TileKey, WorldEdits::Tile>& v) {
        s.value(v.first.x), s.value(v.first.z);
        for (int16_t& p : v.second) s.value(p);
    });
    s.value(m.nextPiece);
    if (version >= 21) { // the bits of the plans are as good as names: they never change
        s.value(m.plans), s.value(m.treasures);
        if constexpr (S::kReading)
            for (Homestead& h : m.lands) h.plans = m.plans;
    }
}
template <class S> void everything(S& s, WorldSave& save, uint32_t version) {
    s.value(save.seed);
    list(s, save.world, [&](uint8_t& v) { s.value(v); });
    s.value(save.time);
    s.value(save.hours);
    list(s, save.boats, [&](BoatState& v) { ship(s, v, version); });
    if (version >= 3) s.value(save.shipChosen);
    adventure(s, save.adventure, version);
    if (version >= 5) arsenal(s, save.adventure.state.arsenal);
    else if constexpr (S::kReading) save.adventure.state.arsenal = Arsenal::first();
    if (version >= 6) {
        s.text(save.name, kNameLimit);
        if (!save.adventure.forage) save.adventure.forage.emplace();
        forage(s, *save.adventure.forage, version);
    }
    if (version >= 8) shipyard(s, save.adventure.state.yard);
    if (version >= 10) crew(s, save.crew, version);
    if (version >= 12) homesteads(s, save.land, version);
    if (version >= 24) {
        list(s, save.packs, [&](std::pair<std::string, Pack>& v) {
            s.text(v.first, kNameLimit);
            v.second.anything = false;
            array(s, v.second.slots, [&](uint8_t& slot) {
                bool full = slot != 0;
                s.value(full);
                uint8_t type = full ? static_cast<uint8_t>(slot - 1u) : uint8_t{0};
                if (full) thing(s, type);
                slot = full && type < itemTypes().size() && itemTypes()[type].packed() ? static_cast<uint8_t>(type + 1u) : uint8_t{0};
            });
        });
        if constexpr (S::kReading)
            if (save.packs.size() > kMaxKeptPacks) save.packs.resize(kMaxKeptPacks);
    } else if constexpr (S::kReading) { // weapons were in a chest that everybody shared; tools, everybody had
        auto& store = save.adventure.state.store;
        for (size_t i = 0; i < weapons().size(); ++i)
            if (save.adventure.state.arsenal.owns(static_cast<uint8_t>(i))) store.push_back({gearItem(Tool::Weapon, static_cast<uint8_t>(i)), 1});
    }
    if (version >= 25) list(s, save.crews, [&](std::pair<std::string, uint16_t>& v) { s.text(v.first, kNameLimit), s.value(v.second); });
    if constexpr (S::kReading) std::erase_if(save.boats, [](const BoatState& b) { return b.type == kGoneShip; });
}

#if defined(_WIN32)
int createFile(const std::filesystem::path& path) { return ::_wopen(path.c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE); }
auto writeSome(int file, std::span<const uint8_t> data) { return ::_write(file, data.data(), static_cast<unsigned>(data.size())); }
bool flushToDisk(int file) { return ::_commit(file) == 0; }
bool closeFile(int file) { return ::_close(file) == 0; }
void flushFolder(const std::filesystem::path&) {} // NTFS keeps names in its journal
#else
int createFile(const std::filesystem::path& path) { return ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644); }
auto writeSome(int file, std::span<const uint8_t> data) { return ::write(file, data.data(), data.size()); }
bool flushToDisk(int file) { return ::fsync(file) == 0; }
bool closeFile(int file) { return ::close(file) == 0; }
void flushFolder(const std::filesystem::path& folder) {
    if (const int f = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); f >= 0) {
        ::fsync(f);
        ::close(f);
    }
}
#endif

// Until it is really on the disk, not just on its way there.
bool writeThrough(const std::filesystem::path& path, std::span<const uint8_t> data) {
    const int file = createFile(path);
    if (file < 0) return false;
    bool ok = true;
    while (ok && !data.empty()) {
        const auto n = writeSome(file, data);
        if (n > 0) data = data.subspan(static_cast<size_t>(n));
        else ok = n < 0 && errno == EINTR;
    }
    ok = ok && flushToDisk(file);
    return closeFile(file) && ok;
}

} // namespace

std::vector<uint8_t> encodeWorldSave(const WorldSave& save, uint32_t version) {
    ByteWriter rest;
    WorldSave copy = save;
    everything(rest, copy, version);
    ByteWriter w;
    w.bytes(kMagic);
    w.value(version);
    w.value(static_cast<uint64_t>(rest.size()));
    w.value(checksum(rest.data()));
    w.bytes(rest.data());
    return {w.data().begin(), w.data().end()};
}

LoadResult decodeWorldSave(std::span<const uint8_t> data, WorldSave& out) {
    if (data.size() < kHeaderSize || !std::ranges::equal(data.first(kMagic.size()), kMagic)) return LoadResult::Damaged;
    ByteReader header(data.subspan(kMagic.size()));
    uint32_t version = 0;
    uint64_t length = 0, sum = 0;
    header.value(version);
    header.value(length);
    header.value(sum);
    if (version > kWorldSaveVersion) return LoadResult::OtherVersion;
    if (version == 0 || length != header.rest().size() || sum != checksum(header.rest())) return LoadResult::Damaged;
    ByteReader r(header.rest());
    WorldSave save;
    everything(r, save, version);
    if (!r.ok() || !r.rest().empty()) return LoadResult::Damaged;
    out = std::move(save);
    return LoadResult::Loaded;
}

LoadResult readWorldSave(const std::filesystem::path& path, WorldSave& out) {
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found) return LoadResult::Missing;
    if (error || status.type() != std::filesystem::file_type::regular) return LoadResult::Unreadable;
    const auto size = std::filesystem::file_size(path, error);
    if (error) return LoadResult::Unreadable;
    if (size > kLargest) return LoadResult::Damaged;
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (!file || (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size)))) return LoadResult::Unreadable;
    return decodeWorldSave(data, out);
}

bool writeWorldSave(const std::filesystem::path& path, std::span<const uint8_t> data) {
    WorldSave check;
    return decodeWorldSave(data, check) == LoadResult::Loaded && writeFile(path, data); // a good old file is worth more
}

bool writeFile(const std::filesystem::path& path, std::span<const uint8_t> data) {
    if (path.empty()) return false;
    const std::filesystem::path folder = path.has_parent_path() ? path.parent_path() : ".";
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    std::filesystem::path fresh = path;
    fresh += ".new";
    if (!writeThrough(fresh, data)) return false;
    std::filesystem::rename(fresh, path, error);
    if (error) return false;
    flushFolder(folder); // the new name, too
    return true;
}

std::optional<std::filesystem::path> keepCopy(const std::filesystem::path& path, const std::string& why) {
    for (int n = 1; n < 1000; ++n) {
        std::filesystem::path name = path;
        name += "." + why + (n > 1 ? "-" + std::to_string(n) : "");
        std::error_code error;
        std::filesystem::create_hard_link(path, name, error);
        if (!error) return name;
        if (error == std::errc::file_exists) continue;
        if (std::filesystem::copy_file(path, name, std::filesystem::copy_options::none, error) && !error) return name; // no links on this disk
        if (error != std::errc::file_exists) return std::nullopt;
    }
    return std::nullopt;
}

} // namespace ocean
