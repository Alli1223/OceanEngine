#include "engine/characters/Outfits.hpp"

#include "engine/core/Hash.hpp"

#include <initializer_list>

namespace ocean {

using F = Feature;

Appearance dress(Outfit outfit, uint32_t seed) {
    Rng rng(hashCombine(seed, 0x0d5eu));
    Appearance a = Appearance::random(hashCombine(seed, 0x0d5fu));
    auto one = [&](F f, std::initializer_list<int> of) { a[f] = static_cast<uint8_t>(of.begin()[rng.rangeInt(0, static_cast<int>(of.size()) - 1)]); };
    // Numbers as in the table of Appearance.cpp. Earthy colours, and a brighter one now and then
    enum Dye { Linen, Sand, Tan, Umber, Madder, Wine, Rust, Weld, Olive, Moss, Teal, Sky, Woad, Plum, Grey, Black };
    const auto cloth = {Linen, Sand, Tan, Olive, Moss, Teal, Sky, Woad, Rust, Madder, Grey, Weld};
    auto dye = [&](F f, std::initializer_list<Dye> of) { a[f] = static_cast<uint8_t>(of.begin()[rng.rangeInt(0, static_cast<int>(of.size()) - 1)]); };
    const auto dark = {Umber, Tan, Woad, Moss, Grey, Olive, Plum};
    a[F::Earring] = rng.chance(0.15f) ? 1 : 0, a[F::Eyewear] = 0;
    if (a[F::HairColour] == 11) a[F::HairColour] = 3;
    dye(F::TopDye, {Linen, Linen, Sand, Sky, Weld, Rust}), dye(F::OverDye, cloth), dye(F::BottomDye, dark), dye(F::ShoeDye, {Tan, Umber, Umber, Black}), dye(F::NeckDye, cloth), dye(F::HatDye, dark);
    const auto shortHair = {1, 2, 3, 4, 5, 6, 0}, longHair = {7, 8, 9, 10, 11, 12, 5};
    auto grey = [&] { one(F::HairColour, {9, 10, 10}); };
    switch (outfit) {
    case Outfit::Farmer:
        one(F::Hair, {1, 2, 3, 5, 9, 10}), one(F::Beard, {0, 0, 1, 2, 6}), one(F::Hat, {3, 3, 3, 0}), one(F::Top, {1, 1, 0}), one(F::Over, {4, 4, 1}), one(F::Bottom, {0, 6, 1}), one(F::Shoes, {2, 2, 1}), one(F::Neck, {0, 1, 1});
        break;
    case Outfit::Matron:
        one(F::Hair, longHair), a[F::Beard] = 0, one(F::Hat, {0, 6, 6, 2}), one(F::Top, {0, 1, 5}), one(F::Over, {5, 5, 1}), one(F::Bottom, {4, 4, 5}), one(F::Shoes, {1, 1, 4}), one(F::Neck, {0, 3, 1});
        break;
    case Outfit::Elder:
        one(F::Hair, {0, 0, 1, 2, 4}), one(F::Beard, {5, 6, 7, 7, 8}), grey(), one(F::Hat, {5, 5, 0, 4}), one(F::Top, {0, 3}), one(F::Over, {1, 1, 4, 2}), one(F::Bottom, {0, 1}), a[F::Shoes] = 1, one(F::Neck, {0, 2, 4});
        if (rng.chance(0.4f)) a[F::Eyewear] = 1;
        break;
    case Outfit::Granny:
        one(F::Hair, {11, 11, 7, 10}), a[F::Beard] = 0, grey(), one(F::Hat, {0, 0, 6}), one(F::Top, {0, 3}), a[F::Over] = 6, a[F::Bottom] = 4, a[F::Shoes] = 1, a[F::Neck] = 0;
        if (rng.chance(0.6f)) a[F::Eyewear] = 1;
        break;
    case Outfit::Fisher:
        one(F::Hair, {1, 3, 4, 5, 9, 12}), one(F::Beard, {0, 1, 5, 6, 7}), one(F::Hat, {7, 7, 4}), a[F::HatDye] = Weld, one(F::Top, {3, 2, 3}), dye(F::TopDye, {Woad, Linen, Sky, Teal}), one(F::Over, {0, 4, 2}), a[F::OverDye] = Weld, one(F::Bottom, {0, 6}), a[F::Shoes] = 3, one(F::Neck, {0, 2});
        if (a[F::Over] == 4) a[F::BottomDye] = Weld;
        break;
    case Outfit::Cook:
        one(F::Hair, {1, 2, 6, 9, 10, 11}), one(F::Beard, {0, 0, 2, 3}), a[F::Hat] = 8, one(F::Top, {1, 0}), a[F::TopDye] = Linen, a[F::Over] = 5, dye(F::OverDye, {Linen, Sand}), one(F::Bottom, {0, 4}), a[F::Shoes] = 1, one(F::Neck, {1, 0}), dye(F::NeckDye, {Madder, Sky, Weld});
        break;
    case Outfit::Weaver:
        one(F::Hair, longHair), a[F::Beard] = 0, one(F::Hat, {0, 0, 2}), one(F::Top, {5, 0, 1}), one(F::Over, {1, 6, 1}), dye(F::OverDye, {Madder, Teal, Weld, Plum}), one(F::Bottom, {4, 5, 5}), dye(F::BottomDye, {Woad, Plum, Moss, Rust}), one(F::Shoes, {1, 4, 2}), one(F::Neck, {3, 3, 2});
        break;
    case Outfit::Boy:
        one(F::Hair, {3, 3, 6, 5}), a[F::Beard] = 0, one(F::Hat, {5, 5, 0, 3}), one(F::Top, {1, 2}), one(F::Over, {4, 4, 0}), one(F::Bottom, {3, 3, 1}), one(F::Shoes, {0, 1, 4}), one(F::Neck, {0, 1}), a[F::Earring] = 0;
        break;
    case Outfit::Girl:
        one(F::Hair, {9, 10, 7, 5}), a[F::Beard] = 0, one(F::Hat, {0, 0, 3}), one(F::Top, {1, 0}), one(F::Over, {5, 0, 5}), dye(F::OverDye, {Linen, Sky, Weld}), a[F::Bottom] = 5, dye(F::BottomDye, {Madder, Teal, Woad, Rust}), one(F::Shoes, {1, 0, 4}), a[F::Neck] = 0, a[F::Earring] = 0;
        break;
    case Outfit::Smith:
        one(F::Hair, {0, 1, 9, 13}), one(F::Beard, {5, 6, 7, 0}), one(F::Hat, {0, 2}), one(F::Top, {4, 1}), a[F::Over] = 5, dye(F::OverDye, {Umber, Tan}), a[F::Bottom] = 0, a[F::Shoes] = 2, a[F::Neck] = 0, a[F::Shoulders] = static_cast<uint8_t>(rng.rangeInt(9, 12));
        break;
    case Outfit::Watch:
        one(F::Hair, shortHair), one(F::Beard, {0, 5, 6, 2}), one(F::Hat, {1, 9}), dye(F::HatDye, {Black, Woad}), a[F::Top] = 0, a[F::Over] = 3, dye(F::OverDye, {Woad, Umber, Moss}), a[F::Bottom] = 0, a[F::Shoes] = 2, one(F::Neck, {2, 4});
        break;
    case Outfit::Trader: // old maps and treasure
        one(F::Hair, {8, 9, 12, 4}), one(F::Beard, {4, 7, 8, 3}), one(F::Hat, {1, 9}), dye(F::HatDye, {Umber, Black, Wine}), a[F::Top] = 5, a[F::Over] = 3, dye(F::OverDye, {Wine, Plum, Teal}), a[F::Bottom] = 1, a[F::Shoes] = 2, a[F::Neck] = 4, one(F::Eyewear, {0, 2, 3}), one(F::Earring, {1, 2});
        break;
    case Outfit::Merchant:
        one(F::Hair, {2, 4, 11, 10}), one(F::Beard, {0, 2, 3, 6}), one(F::Hat, {9, 5, 0}), a[F::Top] = 5, one(F::Over, {1, 2}), dye(F::OverDye, {Teal, Weld, Madder, Woad}), one(F::Bottom, {1, 4}), a[F::Shoes] = 1, one(F::Neck, {4, 3});
        break;
    case Outfit::Joiner: // makes furniture
        one(F::Hair, {1, 3, 9, 11}), one(F::Beard, {0, 1, 5, 6}), one(F::Hat, {0, 5, 2}), a[F::Top] = 1, a[F::Over] = 5, dye(F::OverDye, {Tan, Sand, Umber}), one(F::Bottom, {0, 6}), a[F::Shoes] = 2, one(F::Neck, {0, 1}), one(F::Eyewear, {0, 1});
        break;
    case Outfit::Barber: // whose own hair is the best advertisement
        one(F::Hair, {2, 4, 11, 13, 5}), one(F::Beard, {3, 3, 0, 4}), a[F::Hat] = 0, one(F::Top, {1, 5}), a[F::TopDye] = Linen, a[F::Over] = 1, dye(F::OverDye, {Madder, Teal, Woad}), a[F::Bottom] = 0, a[F::Shoes] = 1, a[F::Neck] = 4, dye(F::NeckDye, {Madder, Woad});
        break;
    case Outfit::Harbour: // a long blue coat and a hat to go with it
        one(F::Hair, {1, 2, 9, 11}), one(F::Beard, {2, 3, 5, 6}), one(F::Hat, {1, 5}), dye(F::HatDye, {Woad}), a[F::Top] = 5, a[F::TopDye] = Linen, a[F::Over] = 2, dye(F::OverDye, {Woad}), a[F::Bottom] = 1, a[F::Shoes] = 1;
        break;
    case Outfit::Count: break;
    }
    return a;
}

} // namespace ocean
