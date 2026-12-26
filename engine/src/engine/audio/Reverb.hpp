#pragma once

#include <array>
#include <vector>

namespace ocean {

// Feedback delay network: eight echoes that feed each other. Gives sounds the
// space they are in, and glues them together.
class Reverb {
public:
    // size: 1 = a hall; seconds to fall by 60 dB; damping: Hz above which walls swallow it
    Reverb(float size, float seconds, float damping);
    void set(float seconds, float damping);
    void process(const float* inLeft, const float* inRight, float* outLeft, float* outRight, int n, float gain); // adds

private:
    static constexpr size_t kLines = 8;
    struct Line {
        std::vector<float> buffer;
        size_t at = 0;
        float feedback = 0.0f, low = 0.0f, length = 0.0f, phase = 0.0f, rate = 0.0f;
    };
    struct Allpass {
        std::vector<float> buffer;
        size_t at = 0;
        float process(float x);
    };
    std::array<Line, kLines> m_lines;
    std::array<Allpass, 4> m_diffuse; // two per side
    float m_damping = 0.5f;
};

} // namespace ocean
