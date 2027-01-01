#include "engine/audio/Scores.hpp"

#include <algorithm>

namespace ocean {

namespace {
using Chord = std::array<int, 4>;
constexpr Chord kD{50, 57, 62, 66}, kG{43, 59, 62, 67}, kA{45, 57, 61, 64}, kDm{50, 57, 62, 65}, kC{48, 55, 60, 64}, kEm{52, 59, 64, 67}, kAm{45, 57, 60, 64}, kD7{50, 57, 60, 66};

// The Fair Wind: our own
constexpr std::array<Note, 30> kVerse{{{.5f, 62}, {.5f, 64}, {1, 66}, {1, 69}, {1, 69}, {.5f, 71}, {.5f, 69}, {1, 66}, {1, 62}, {1, 64},
                                      {1, 67}, {.5f, 66}, {.5f, 64}, {1, 62}, {1, 61}, {2, 64}, {.5f, 62}, {.5f, 64}, {1, 66}, {1, 69},
                                      {1, 74}, {.5f, 73}, {.5f, 71}, {1, 69}, {1, 66}, {1, 67}, {1, 64}, {1, 61}, {1, 64}, {5, 62}}};
constexpr std::array<Note, 27> kChorus{{{2, 74}, {1, 74}, {1, 73}, {1, 71}, {1, 69}, {2, 66}, {1, 67}, {.5f, 69}, {.5f, 71}, {1, 69}, {1, 66}, {2, 64}, {1, 61}, {1, 64},
                                        {2, 74}, {1, 74}, {1, 76}, {1, 78}, {1, 74}, {2, 71}, {.5f, 69}, {.5f, 71}, {.5f, 69}, {.5f, 67}, {1, 66}, {1, 64}, {4, 62}}};
constexpr std::array<Chord, 8> kUnder{kD, kD, kA, kA, kD, kD, kA, kD}, kLoud{kD, kD, kG, kA, kD, kG, kA, kD};

// Drunken Sailor: traditional
constexpr std::array<Note, 36> kSailor{{{1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {1, 62}, {1, 65}, {1, 69},
                                       {1, 67}, {.5f, 67}, {.5f, 67}, {1, 67}, {.5f, 67}, {.5f, 67}, {1, 67}, {1, 60}, {1, 64}, {1, 67},
                                       {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {1, 71}, {1, 72}, {1, 74},
                                       {1, 72}, {1, 69}, {1, 67}, {1, 64}, {2, 62}, {2, 62}}};
constexpr std::array<Note, 26> kHooray{{{2, 69}, {1.5f, 69}, {.5f, 69}, {1, 69}, {1, 62}, {1, 65}, {1, 69}, {2, 67}, {1.5f, 67}, {.5f, 67}, {1, 67}, {1, 60}, {1, 64}, {1, 67},
                                        {2, 69}, {1.5f, 69}, {.5f, 69}, {1, 69}, {1, 71}, {1, 72}, {1, 74}, {1, 72}, {1, 69}, {1, 67}, {1, 64}, {4, 62}}};
constexpr std::array<Chord, 8> kSailors{kDm, kDm, kC, kC, kDm, kDm, kC, kDm};

// The Cat's Breakfast: our own, six to a bar, every part twice
constexpr std::array<Note, 88> kJigA = [] {
    constexpr std::array<Note, 44> part{{{1, 74}, {1, 69}, {1, 66}, {1, 66}, {1, 67}, {1, 69}, {1, 71}, {1, 67}, {1, 67}, {1, 69}, {1, 66}, {1, 62}, {1, 64}, {1, 66}, {1, 67}, {1, 69}, {1, 71}, {1, 73}, {1, 74}, {1, 71}, {1, 69}, {1, 67}, {1, 66}, {1, 64},
                                         {1, 74}, {1, 69}, {1, 66}, {1, 66}, {1, 67}, {1, 69}, {1, 71}, {1, 67}, {1, 67}, {1, 69}, {1, 66}, {1, 62}, {1, 64}, {1, 66}, {1, 67}, {1, 73}, {1, 71}, {1, 73}, {3, 74}, {3, 74}}};
    std::array<Note, 88> all{};
    for (size_t i = 0; i < all.size(); ++i) all[i] = part[i % part.size()];
    return all;
}();
constexpr std::array<Note, 86> kJigB = [] {
    constexpr std::array<Note, 43> part{{{1, 78}, {1, 76}, {1, 74}, {1, 76}, {1, 74}, {1, 71}, {1, 74}, {1, 71}, {1, 69}, {1, 71}, {1, 69}, {1, 66}, {1, 67}, {1, 69}, {1, 71}, {1, 74}, {1, 71}, {1, 67}, {1, 64}, {1, 66}, {1, 69}, {3, 73},
                                         {1, 78}, {1, 76}, {1, 74}, {1, 76}, {1, 74}, {1, 71}, {1, 74}, {1, 71}, {1, 69}, {1, 71}, {1, 69}, {1, 66}, {1, 67}, {1, 71}, {1, 74}, {1, 73}, {1, 69}, {1, 67}, {2, 66}, {1, 64}, {3, 62}}};
    std::array<Note, 86> all{};
    for (size_t i = 0; i < all.size(); ++i) all[i] = part[i % part.size()];
    return all;
}();
constexpr std::array<Chord, 16> kJigsA{kD, kG, kA, kA, kD, kG, kA, kD, kD, kG, kA, kA, kD, kG, kA, kD}, kJigsB{kD, kD, kG, kA, kD, kD, kA, kD, kD, kD, kG, kA, kD, kD, kA, kD};

// Lanterns on the Water: our own, three to a bar
constexpr std::array<Note, 17> kWaltzA{{{2, 71}, {1, 74}, {2, 76}, {1, 71}, {2, 72}, {1, 67}, {3, 69}, {2, 71}, {1, 74}, {2, 79}, {1, 76}, {1, 74}, {1, 72}, {1, 69}, {3, 67}, {0, 0}, {0, 0}}};
constexpr std::array<Note, 19> kWaltzB{{{2, 76}, {1, 72}, {2, 74}, {1, 71}, {1, 72}, {1, 71}, {1, 69}, {3, 74}, {1, 76}, {1, 79}, {1, 76}, {2, 74}, {1, 71}, {1, 69}, {1, 72}, {1, 66}, {3, 67}, {0, 0}, {0, 0}}};
constexpr std::array<Chord, 8> kWaltzesA{kG, kEm, kC, kD7, kG, kEm, kD7, kG}, kWaltzesB{kC, kG, kAm, kD7, kC, kG, kD7, kG};
} // namespace

const Score& score(int tune) {
    static const std::array<Score, 4> all{{
        {0.5f, 4, kVerse, kChorus, kUnder, kLoud},
        {0.5f, 4, kSailor, kHooray, kSailors, kSailors},
        {1.0f / 6.0f, 6, kJigA, kJigB, kJigsA, kJigsB},
        {2.0f / 3.0f, 3, kWaltzA, kWaltzB, kWaltzesA, kWaltzesB},
    }};
    return all[static_cast<size_t>(std::clamp(tune, 0, static_cast<int>(all.size()) - 1))];
}

Pulse pulse(const Score& s, int beat) {
    const int b = beat % s.inBar;
    if (s.inBar == 6) return b % 3 == 0 ? Pulse::Bass : b % 3 == 2 ? Pulse::Chord : Pulse::Rest;
    if (s.inBar == 3) return b == 0 ? Pulse::Bass : Pulse::Chord;
    return b % 2 == 0 ? Pulse::Bass : Pulse::Chord;
}

} // namespace ocean
