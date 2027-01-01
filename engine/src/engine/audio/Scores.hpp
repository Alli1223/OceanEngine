#pragma once

#include <array>
#include <span>

// The notes of the tunes in items/Music.hpp, in the same order. Each is 32 seconds long, in two halves.
namespace ocean {

struct Note {
    float beats;
    int key; // MIDI number, 0 = a rest
};
struct Score {
    float beat = 0.5f; // seconds
    int inBar = 4;     // beats
    std::span<const Note> first, second;                             // the melody; what goes over a half is cut off
    std::span<const std::array<int, 4>> under, louder;               // bass note and chord, for every bar of a half
};
const Score& score(int tune);

enum class Pulse { Rest, Bass, Chord };
Pulse pulse(const Score& s, int beat); // what those who accompany do on it

} // namespace ocean
