#include "engine/characters/Appearance.hpp"

#include "engine/core/Hash.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <bit>
#include <format>
#include <unordered_map>

namespace ocean {

namespace {

using F = Feature;
using glm::vec3;

const std::vector<vec3> kSkins{{0.624f, 0.400f, 0.296f}, {0.576f, 0.344f, 0.232f}, {0.512f, 0.288f, 0.176f}, {0.448f, 0.240f, 0.140f}, {0.360f, 0.188f, 0.104f}, {0.280f, 0.140f, 0.076f}, {0.250f, 0.125f, 0.072f}, {0.190f, 0.096f, 0.058f}, {0.140f, 0.073f, 0.048f}, {0.098f, 0.054f, 0.039f}};
const std::vector<vec3> kHairs{{0.008f, 0.007f, 0.007f}, {0.022f, 0.013f, 0.009f}, {0.047f, 0.026f, 0.015f}, {0.087f, 0.047f, 0.025f}, {0.144f, 0.082f, 0.042f}, {0.244f, 0.158f, 0.081f}, {0.384f, 0.283f, 0.159f}, {0.215f, 0.073f, 0.034f}, {0.129f, 0.032f, 0.020f}, {0.164f, 0.155f, 0.146f}, {0.401f, 0.389f, 0.365f}, {0.039f, 0.077f, 0.089f}};
const std::vector<vec3> kIrises{{0.085f, 0.036f, 0.014f}, {0.170f, 0.080f, 0.022f}, {0.260f, 0.150f, 0.040f}, {0.090f, 0.180f, 0.060f}, {0.055f, 0.200f, 0.150f}, {0.060f, 0.170f, 0.330f}, {0.160f, 0.300f, 0.420f}, {0.170f, 0.190f, 0.210f}};
// What madder, weld, woad, walnut and the like give; muted, like everything on the islands
const std::vector<vec3> kDyes{{0.428f, 0.378f, 0.298f}, {0.234f, 0.181f, 0.123f}, {0.144f, 0.091f, 0.057f}, {0.064f, 0.040f, 0.028f}, {0.225f, 0.078f, 0.054f}, {0.129f, 0.034f, 0.030f}, {0.296f, 0.143f, 0.061f}, {0.312f, 0.217f, 0.082f}, {0.161f, 0.166f, 0.076f}, {0.063f, 0.100f, 0.055f}, {0.055f, 0.129f, 0.118f}, {0.097f, 0.160f, 0.203f}, {0.033f, 0.060f, 0.107f}, {0.099f, 0.062f, 0.105f}, {0.120f, 0.120f, 0.117f}, {0.018f, 0.018f, 0.020f}};

const std::array<FeatureInfo, kFeatureCount>& table() {
    using K = FeatureInfo::Kind;
    using T = LookTab;
    static const std::array<FeatureInfo, kFeatureCount> all = [] {
        std::array<FeatureInfo, kFeatureCount> a;
        auto choice = [&](F f, const char* name, T tab, std::vector<const char*> of) { a[static_cast<size_t>(f)] = {name, tab, K::Choice, std::move(of), {}}; };
        auto colour = [&](F f, const char* name, T tab, const std::vector<vec3>& of) { a[static_cast<size_t>(f)] = {name, tab, K::Colour, {}, of}; };
        auto amount = [&](F f, const char* name, T tab) { a[static_cast<size_t>(f)] = {name, tab, K::Amount, {}, {}}; };
        colour(F::Skin, "Skin", T::Body, kSkins);
        amount(F::Height, "Height", T::Body);
        amount(F::Weight, "Weight", T::Body);
        amount(F::Shoulders, "Shoulders", T::Body);
        amount(F::Figure, "Figure", T::Body);
        choice(F::Eyes, "Eyes", T::Face, {"Round", "Almond", "Sleepy", "Wide", "Long lashes", "Keen", "Kindly", "Button"});
        colour(F::EyeColour, "Eye colour", T::Face, kIrises);
        choice(F::Brows, "Brows", T::Face, {"Even", "Thick", "Thin", "Arched", "Bushy", "Fierce"});
        choice(F::Nose, "Nose", T::Face, {"Button", "Straight", "Broad", "Hooked", "Long", "Snub"});
        choice(F::Mouth, "Mouth", T::Face, {"Smile", "Level", "Smirk", "Grim", "Full lips"});
        choice(F::Marks, "Marks", T::Face, {"None", "Freckles", "Rosy cheeks", "Scar", "Beauty spot"});
        choice(F::Eyewear, "Eyewear", T::Face, {"None", "Spectacles", "Monocle", "Eye patch"});
        choice(F::Earring, "Earrings", T::Face, {"None", "One", "Two"});
        choice(F::Hair, "Hair", T::Hair, {"Bald", "Cropped", "Side parting", "Tousled", "Swept back", "Curls", "Bowl cut", "Bob", "Long", "Ponytail", "Braid", "Bun", "Locks", "Crest"});
        colour(F::HairColour, "Hair colour", T::Hair, kHairs);
        choice(F::Beard, "Beard", T::Hair, {"None", "Stubble", "Moustache", "Handlebar", "Goatee", "Mutton chops", "Short beard", "Full beard", "Braided beard"});
        choice(F::Hat, "Hat", T::Clothes, {"None", "Tricorn", "Bandana", "Straw hat", "Woolly hat", "Flat cap", "Headscarf", "Sou'wester", "Cook's hat", "Brimmed hat"});
        colour(F::HatDye, "Hat colour", T::Clothes, kDyes);
        choice(F::Neck, "Neck", T::Clothes, {"Nothing", "Kerchief", "Scarf", "Beads", "Cravat"});
        colour(F::NeckDye, "Its colour", T::Clothes, kDyes);
        choice(F::Top, "Shirt", T::Clothes, {"Shirt", "Rolled sleeves", "Striped jersey", "Jumper", "Sleeveless", "Ruffled shirt"});
        colour(F::TopDye, "Shirt colour", T::Clothes, kDyes);
        choice(F::Over, "Over it", T::Clothes, {"Nothing", "Waistcoat", "Short jacket", "Long coat", "Braces", "Apron", "Shawl", "Belt"});
        colour(F::OverDye, "Its colour", T::Clothes, kDyes);
        choice(F::Bottom, "Legs", T::Clothes, {"Trousers", "Breeches", "Wide slops", "Shorts", "Long skirt", "Short skirt", "Patched trousers"});
        colour(F::BottomDye, "Leg colour", T::Clothes, kDyes);
        choice(F::Shoes, "Shoes", T::Clothes, {"Barefoot", "Shoes", "Boots", "Sea boots", "Sandals", "Peg leg"});
        colour(F::ShoeDye, "Shoe colour", T::Clothes, kDyes);
        return a;
    }();
    return all;
}

unsigned bitsFor(size_t count) { return static_cast<unsigned>(std::bit_width(count - 1)); }

} // namespace

const FeatureInfo& featureInfo(Feature f) { return table()[static_cast<size_t>(f)]; }

Appearance Appearance::ordinary() {
    Appearance a;
    for (const F f : {F::Height, F::Weight, F::Shoulders, F::Figure}) a[f] = FeatureInfo::kSteps / 2;
    a[F::Skin] = 2, a[F::Hair] = 3, a[F::HairColour] = 3;
    a[F::TopDye] = 0, a[F::Bottom] = 0, a[F::BottomDye] = 12, a[F::Shoes] = 2, a[F::ShoeDye] = 2, a[F::Over] = 7, a[F::OverDye] = 2, a[F::NeckDye] = 4, a[F::HatDye] = 3;
    return a;
}

Appearance Appearance::random(uint32_t seed) {
    Rng rng(hashCombine(seed, 0x100cu));
    Appearance a = ordinary();
    auto any = [&](F f) { a[f] = static_cast<uint8_t>(rng.rangeInt(0, static_cast<int>(featureInfo(f).count()) - 1)); };
    auto often = [&](F f, float chance) { rng.chance(chance) ? any(f) : void(a[f] = 0); };
    for (const F f : {F::Skin, F::Eyes, F::EyeColour, F::Brows, F::Nose, F::Mouth, F::Hair, F::HairColour, F::HatDye, F::NeckDye, F::Top, F::TopDye, F::Over, F::OverDye, F::Bottom, F::BottomDye, F::ShoeDye}) any(f);
    if (a[F::HairColour] == 11 && rng.chance(0.8f)) a[F::HairColour] = 2; // dyed, now and then
    if (a[F::Skin] > 5 && rng.chance(0.8f)) a[F::HairColour] = static_cast<uint8_t>(rng.rangeInt(0, 2)), a[F::EyeColour] = static_cast<uint8_t>(rng.rangeInt(0, 2));
    often(F::Marks, 0.35f), often(F::Eyewear, 0.12f), often(F::Earring, 0.3f), often(F::Beard, 0.4f), often(F::Hat, 0.55f), often(F::Neck, 0.4f);
    a[F::Shoes] = static_cast<uint8_t>(rng.chance(0.06f) ? 5 : rng.rangeInt(0, 4));
    for (const F f : {F::Height, F::Weight, F::Shoulders, F::Figure}) a[f] = static_cast<uint8_t>((rng.rangeInt(0, 12) + rng.rangeInt(0, 12) + 1) / 2); // most are in the middle
    return a;
}

std::array<uint8_t, kLookBytes> packed(const Appearance& look) {
    std::array<uint8_t, kLookBytes> out{};
    unsigned at = 0;
    for (size_t f = 0; f < kFeatureCount; ++f) {
        const unsigned bits = bitsFor(table()[f].count());
        for (unsigned b = 0; b < bits; ++b, ++at)
            if (look.chosen[f] >> b & 1u) out[at / 8] = static_cast<uint8_t>(out[at / 8] | 1u << (at % 8));
    }
    return out;
}

Appearance unpacked(std::span<const uint8_t> bytes) {
    static const bool fits = [] {
        size_t bits = 0;
        for (const FeatureInfo& f : table()) bits += bitsFor(f.count());
        return bits <= 8 * kLookBytes;
    }();
    Appearance a;
    if (!fits) return a;
    unsigned at = 0;
    for (size_t f = 0; f < kFeatureCount; ++f) {
        const size_t count = table()[f].count();
        unsigned v = 0;
        for (unsigned b = 0; b < bitsFor(count); ++b, ++at)
            if (at / 8 < bytes.size() && (bytes[at / 8] >> (at % 8) & 1u)) v |= 1u << b;
        a.chosen[f] = static_cast<uint8_t>(std::min<size_t>(v, count - 1));
    }
    return a;
}

std::string toText(const Appearance& look) {
    std::string text;
    for (const uint8_t b : packed(look)) text += std::format("{:02x}", b);
    return text;
}
std::optional<Appearance> fromText(std::string_view text) {
    if (text.size() != 2 * kLookBytes) return std::nullopt;
    std::array<uint8_t, kLookBytes> bytes{};
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) return std::nullopt;
        bytes[i / 2] = static_cast<uint8_t>(bytes[i / 2] | v << (i % 2 ? 0 : 4));
    }
    return unpacked(bytes);
}

float heightOf(const Appearance& look) { return 1.0f + 0.075f * look.amount(F::Height); }

Build buildOf(const Appearance& look) {
    const float weight = look.amount(F::Weight), broad = look.amount(F::Shoulders), figure = look.amount(F::Figure);
    Build b;
    b.girth = 1.0f + (weight > 0.0f ? 0.13f : 0.10f) * weight;
    b.belly = 1.0f + 0.30f * std::max(weight, 0.0f);
    b.limbs = 1.0f + 0.16f * weight + 0.10f * broad;
    b.shoulders = 0.020f * broad + 0.010f * std::max(weight, 0.0f) - 0.008f * std::max(figure, 0.0f);
    b.waist = 1.0f - (figure > 0.0f ? 0.13f : 0.04f) * figure;
    b.hips = 1.0f + 0.11f * figure;
    b.head = 1.0f - 0.035f * look.amount(F::Height); // the tall do not have bigger heads
    return b;
}

std::array<glm::vec4, static_cast<size_t>(Paint::Count)> paintsOf(const Appearance& look) {
    std::array<glm::vec4, static_cast<size_t>(Paint::Count)> out;
    auto set = [&](Paint p, vec3 c, float extra = 0.0f) { out[static_cast<size_t>(p)] = {c, extra}; };
    auto of = [&](F f) { return featureInfo(f).colours[look[f]]; };
    set(Paint::Skin, of(F::Skin), static_cast<float>(look[F::Marks]));
    set(Paint::Hair, of(F::HairColour));
    set(Paint::Top, of(F::TopDye)), set(Paint::Over, of(F::OverDye)), set(Paint::Bottom, of(F::BottomDye)), set(Paint::Shoes, of(F::ShoeDye)), set(Paint::Hat, of(F::HatDye)), set(Paint::Neck, of(F::NeckDye));
    set(Paint::White, {0.46f, 0.43f, 0.37f}), set(Paint::Ink, {0.020f, 0.014f, 0.012f}), set(Paint::Leather, {0.120f, 0.060f, 0.030f}), set(Paint::Metal, {0.620f, 0.400f, 0.120f});
    set(Paint::Iris, of(F::EyeColour), static_cast<float>(look[F::Eyes])), set(Paint::Straw, {0.560f, 0.400f, 0.170f}), set(Paint::Mouth, {0.200f, 0.045f, 0.040f}), set(Paint::Glass, {0.300f, 0.380f, 0.400f});
    return out;
}

const std::vector<CharacterPart>& characterParts() {
    static const PartList all = [] {
        PartList list;
        addBodies(list), addFaces(list), addHair(list), addHats(list), addClothes(list);
        return list;
    }();
    return all;
}

std::optional<uint16_t> partIndex(std::string_view id) {
    static const std::unordered_map<std::string_view, uint16_t> names = [] {
        std::unordered_map<std::string_view, uint16_t> m;
        for (size_t i = 0; i < characterParts().size(); ++i) m.emplace(characterParts()[i].id, static_cast<uint16_t>(i));
        return m;
    }();
    const auto it = names.find(id);
    return it != names.end() ? std::optional(it->second) : std::nullopt;
}

CharacterMesh buildPart(size_t part, int lod) {
    CharacterMesh mesh;
    PartBuilder b(mesh, lod);
    characterParts()[part].build(b);
    b.finish();
    return mesh;
}

// Which parts a look needs. Names of parts are "kind/choice"; those without a model draw nothing.
void partsOf(const Appearance& a, std::vector<uint16_t>& out) {
    out.clear();
    auto put = [&](std::string_view id) {
        if (const auto i = partIndex(id)) out.push_back(*i);
    };
    auto pick = [&](const char* kind, F f, const char* more = "") { put(std::format("{}/{}{}", kind, a[f], more)); };
    const bool hat = a[F::Hat] != 0, coat = a[F::Over] == 2 || a[F::Over] == 3;
    pick("head", F::Nose), pick("brows", F::Brows), pick("mouth", F::Mouth);
    pick("eyewear", F::Eyewear), pick("earring", F::Earring);
    pick("hair", F::Hair, hat ? "+hat" : ""), pick("beard", F::Beard), pick("hat", F::Hat);
    const bool longSleeves = a[F::Top] == 0 || a[F::Top] == 2 || a[F::Top] == 3 || a[F::Top] == 5 || coat;
    put("hands");
    if (!longSleeves) put(a[F::Top] == 4 ? "arms/bare" : "arms/fore");
    pick("top", F::Top);
    if (!coat && a[F::Top] != 4) pick("sleeves", F::Top);
    const bool skirt = a[F::Bottom] == 4 || a[F::Bottom] == 5;
    pick("over", F::Over, a[F::Over] == 5 && skirt ? "+skirt" : a[F::Over] == 7 && (a[F::Top] == 2 || a[F::Top] == 3) ? "+jumper" : ""), pick("neck", F::Neck);
    const bool boots = a[F::Shoes] == 2 || a[F::Shoes] == 3 || a[F::Shoes] == 5;
    pick("bottom", F::Bottom, boots && (a[F::Bottom] == 0 || a[F::Bottom] == 6) ? "+boots" : "");
    const bool calves = a[F::Bottom] == 1 || a[F::Bottom] == 3 || a[F::Bottom] == 5 || a[F::Bottom] == 2;
    if (a[F::Shoes] == 5) put(calves ? "legs/left" : ""), put("feet/left");
    else if (calves) put(a[F::Bottom] == 1 ? "legs/stockings" : "legs/both");
    if (a[F::Shoes] == 0 || a[F::Shoes] == 4) put("feet");
    pick("shoes", F::Shoes);
}

} // namespace ocean
