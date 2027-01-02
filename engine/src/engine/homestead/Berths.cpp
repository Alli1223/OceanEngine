#include "engine/homestead/Berths.hpp"

#include "engine/traffic/Harbour.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {
constexpr float kAsBuilt = 27.0f;  // metres a very long ship reaches back from the middle of her berth (mooredFurther())
constexpr float kApart = 1.5f;     // between two ships, as for the islanders (TradeFleet.cpp)
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec2 facing(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
uint16_t typeOf(std::string_view id) { return static_cast<uint16_t>(std::ranges::find(boatTypes(), id, &BoatType::id) - boatTypes().begin()); }

struct Section {
    glm::vec2 at, way;
    bool done = false;
};
} // namespace

const BerthClass& berthClass(BerthSize size) {
    static constexpr std::array<BerthClass, static_cast<size_t>(BerthSize::Count)> all{{
        {"Small", "sloop", "sloop", 16.0f, -2.0f, 4},
        {"Medium", "galleon, junk or barge", "galleon", 32.0f, -4.8f, 6},
        {"Large", "clipper or Great Britain", "great-britain", 100.0f, -4.8f, 10}, // her stern lies as far back as that
    }};
    return all[static_cast<size_t>(size)];
}
BerthSize sizeOf(const Berth& b) {
    for (const BerthSize s : {BerthSize::Small, BerthSize::Medium})
        if (b.longest <= berthClass(s).longest) return s;
    return BerthSize::Large;
}
std::optional<BerthSize> berthFor(uint16_t type) {
    if (boatTypes()[type].tender) return std::nullopt;
    for (const BerthSize s : {BerthSize::Small, BerthSize::Medium})
        if (2.0f * boatModel(type).halfLength <= berthClass(s).longest) return s;
    return BerthSize::Large;
}

std::vector<PierRun> pierRuns(const Homestead& h, const Depths& height) {
    std::vector<Section> sections;
    for (const Built& p : h.pieces)
        if (p.spec().footing == Footing::Deck && !p.spec().quay && !p.spec().plan) sections.push_back({flat(p.position), facing(p.yaw)});
    const auto find = [&](glm::vec2 p, glm::vec2 way) {
        return std::ranges::find_if(sections, [&](const Section& s) { return !s.done && glm::length(s.at - p) < 0.35f && std::abs(glm::dot(s.way, way)) > 0.99f; });
    };
    std::vector<PierRun> runs;
    for (size_t k = 0; k < sections.size(); ++k) {
        if (sections[k].done) continue;
        glm::vec2 way = sections[k].way, last = sections[k].at, first = last;
        sections[k].done = true;
        int count = 1;
        for (auto n = find(last + way * kPierSection, way); n != sections.end(); n = find(last + way * kPierSection, way)) n->done = true, last = n->at, ++count;
        for (auto n = find(first - way * kPierSection, way); n != sections.end(); n = find(first - way * kPierSection, way)) n->done = true, first = n->at, ++count;
        // Out to sea; or, where it is as deep at both ends, away from the pier it branches off from
        const auto branches = [&](glm::vec2 end) { return std::ranges::any_of(sections, [&](const Section& s) { return std::abs(glm::dot(s.way, way)) < 0.9f && glm::length(s.at - end) < 1.2f * kPierSection; }); };
        const float near = height(first - way * kPierSection), far = height(last + way * kPierSection);
        if (std::abs(near - far) < 1.5f && branches(first) != branches(last) ? branches(last) : near < far) std::swap(first, last), way = -way;
        runs.push_back({first - way * (0.5f * kPierSection), way, count});
    }
    return runs;
}

bool builtOver(const Homestead& h, glm::vec2 p, float margin) {
    return std::ranges::any_of(h.pieces, [&](const Built& o) {
        const Buildable& b = o.spec();
        if (b.quay) return away(b, o.site(), p) < margin;
        if (b.footing != Footing::Deck || b.plan) return false;
        const glm::vec2 d = p - flat(o.position), way = facing(o.yaw);
        return std::abs(glm::dot(d, way)) < 0.5f * kPierSection + margin && std::abs(glm::dot(d, glm::vec2(-way.y, way.x))) < kPierHalf + margin;
    });
}

std::vector<Berth> berthsAt(const Homestead& h, std::span<const PierRun> runs, const Depths& height) {
    std::vector<Berth> ships, small;
    for (const PierRun& run : runs) {
        const glm::vec2 across{-run.way.y, run.way.x};
        for (const float side : {1.0f, -1.0f}) {
            const auto on = [&](float s, float off) { return run.root + run.way * s + across * (side * (kPierHalf + off)); };
            const auto free = [&](float s, std::initializer_list<float> offs, float depth) {
                return std::ranges::all_of(offs, [&](float off) { const glm::vec2 p = on(s, off); return height(p) <= depth && !builtOver(h, p, 1.0f); });
            };
            // From the far end inwards, `length` sections at a time that are all free and not taken
            std::vector<char> taken(static_cast<size_t>(run.count), 0);
            const auto search = [&](BerthSize size, std::initializer_list<float> offs, int gap, auto&& found) {
                const BerthClass& c = berthClass(size);
                for (int end = run.count; end >= c.sections;) {
                    int deep = 0;
                    while (deep < c.sections && !taken[static_cast<size_t>(end - 1 - deep)] && free(kPierSection * (static_cast<float>(end - 1 - deep) + 0.5f), offs, c.depth)) ++deep;
                    if (deep < c.sections) {
                        end -= deep + 1;
                        continue;
                    }
                    const float middle = kPierSection * (static_cast<float>(end) - 0.5f * static_cast<float>(c.sections));
                    const float reach = 0.5f * c.longest - 0.5f; // she is a little longer than that, and may not touch a pier that lies across there
                    if (std::ranges::any_of(offs, [&](float off) { return builtOver(h, on(middle + reach, off), 0.3f) || builtOver(h, on(middle - reach, off), 0.3f); })) {
                        --end;
                        continue;
                    }
                    const glm::vec2 edge = on(middle, 0.0f);
                    found(Berth{{edge.x, kPierDeck, edge.y}, across * side, run.way, kPierSection * static_cast<float>(run.count) - middle, 0.0f, false, c.longest}, middle);
                    for (int i = std::max(end - c.sections - 2, 0); i < std::min(end + 2, run.count); ++i) taken[static_cast<size_t>(i)] = 1; // and a little room between two ships
                    end -= c.sections + gap;
                }
            };
            search(BerthSize::Medium, {1.5f, 5.0f, 10.0f}, 3, [&](Berth b, float middle) {
                bool large = true; // she reaches far out past the end of the pier
                const BerthClass& c = berthClass(BerthSize::Large);
                for (float s = middle - kAsBuilt; large && s <= middle - kAsBuilt + c.longest; s += 4.0f) large = free(s, {1.5f, 8.0f, 15.5f}, c.depth);
                if (large) b.longest = c.longest;
                ships.push_back(b);
            });
            search(BerthSize::Small, {1.5f, 5.0f}, 2, [&](const Berth& b, float) { small.push_back(b); });
        }
    }
    ships.insert(ships.end(), small.begin(), small.end());
    return ships;
}

std::vector<Moorage> moorages(std::span<const Berth> berths) {
    std::vector<Moorage> all;
    std::vector<Outline> hulls;
    const auto lies = [](const Berth& b, BerthSize size) {
        const uint16_t type = typeOf(berthClass(size).example);
        const BerthPlace p = placeAt(b, type);
        return std::pair(outline(p.at + b.sea * mooredFurther(type, b), p.heading, type), p.at + b.sea * mooredFurther(type, b));
    };
    const auto clear = [&](const Outline& hull, size_t but) {
        for (size_t i = 0; i < hulls.size(); ++i)
            if (i != but && gap(hulls[i], hull) < kApart) return false;
        return true;
    };
    // Ships of a usual size first, those that are in the way of the fewest others before the rest...
    std::vector<size_t> usual;
    for (size_t i = 0; i < berths.size(); ++i)
        if (sizeOf(berths[i]) != BerthSize::Small) usual.push_back(i);
    std::vector<int> inTheWay(berths.size(), 0);
    for (const size_t i : usual)
        for (const size_t k : usual) inTheWay[i] += i != k && gap(lies(berths[i], BerthSize::Medium).first, lies(berths[k], BerthSize::Medium).first) < kApart;
    std::ranges::stable_sort(usual, {}, [&](size_t i) { return inTheWay[i]; });
    std::vector<char> taken(berths.size(), 0);
    const auto moor = [&](size_t i, BerthSize size) {
        const auto [hull, middle] = lies(berths[i], size);
        if (taken[i] || !clear(hull, hulls.size())) return;
        hulls.push_back(hull), all.push_back({berths[i], size, sizeOf(berths[i]), middle}), taken[i] = 1;
    };
    for (const size_t i : usual) moor(i, BerthSize::Medium);
    for (size_t i = 0; i < all.size(); ++i) // ...then a larger one, where that takes none from any of them...
        if (all[i].alone == BerthSize::Large)
            if (const auto [hull, middle] = lies(all[i].berth, BerthSize::Large); clear(hull, i)) hulls[i] = hull, all[i].size = BerthSize::Large, all[i].middle = middle;
    for (size_t i = 0; i < berths.size(); ++i) moor(i, BerthSize::Small); // ...and sloops in what is left
    return all;
}

std::array<int, static_cast<size_t>(BerthSize::Count)> countSizes(std::span<const Moorage> all) {
    std::array<int, static_cast<size_t>(BerthSize::Count)> n{};
    for (const Moorage& m : all) ++n[static_cast<size_t>(m.size)];
    return n;
}

} // namespace ocean
