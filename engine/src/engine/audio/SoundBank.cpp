#include "engine/audio/SoundBank.hpp"

#include "engine/core/JobSystem.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace ocean {

using synth::Samples;

float loudness(const synth::Clip& clip, bool loop) {
    // K-weighting: the ear hears little of the lowest notes and most around 2-4 kHz
    const size_t n = clip.left.size(), window = synth::frames(0.1f);
    std::vector<float> power(n / window + 1, 0.0f);
    for (const Samples* side : {&clip.left, &clip.right}) {
        if (side->empty()) continue;
        synth::Filter rumble(60.0f, 0.5f), shelf(1500.0f, 0.7f);
        for (size_t i = 0; i < n; ++i) {
            const float x = rumble.high((*side)[i]), y = x + 0.58f * shelf.high(x);
            power[i / window] += y * y;
        }
    }
    float mean = 0.0f, most = 0.0f;
    for (const float p : power) mean += p, most = std::max(most, p / static_cast<float>(window));
    mean /= static_cast<float>(std::max<size_t>(n, 1));
    if (clip.right.empty()) mean *= 2.0f, most *= 2.0f; // comes out of both speakers
    return 10.0f * std::log10(std::max(loop ? mean : most, 1e-12f)) - 0.7f;
}

namespace {
void clean(Samples& s, bool loop) { // nothing below hearing: it only eats headroom
    synth::Filter f(32.0f, 0.7f);
    if (loop) // settle on the end of the loop first, so that there is no seam
        for (size_t i = s.size() - std::min(s.size(), synth::frames(1.0f)); i < s.size(); ++i) f.high(s[i]);
    for (float& x : s) x = f.high(x);
}
std::vector<int16_t> pack(const Samples& in, float scale, bool loop) {
    constexpr size_t kGuard = SoundData::kGuard;
    std::vector<int16_t> out(in.size() + 2 * kGuard, 0);
    for (size_t i = 0; i < in.size(); ++i) out[i + kGuard] = static_cast<int16_t>(std::lround(std::clamp(in[i] / scale, -1.0f, 1.0f) * 32767.0f));
    if (loop)
        for (size_t i = 0; i < kGuard; ++i) {
            out[i] = out[in.size() + i];
            out[in.size() + kGuard + i] = out[kGuard + i];
        }
    return out;
}
SoundData finish(const SoundDef& def, synth::Clip clip) {
    float peak = 1e-6f;
    for (Samples* side : {&clip.left, &clip.right}) {
        if (side->empty()) continue;
        clean(*side, def.loop);
        if (!def.loop) synth::fadeOut(*side, 0.01f);
        for (const float x : *side) peak = std::max(peak, std::abs(x));
    }
    SoundData d;
    d.length = clip.left.size();
    d.loop = def.loop;
    d.left = pack(clip.left, peak, def.loop);
    if (!clip.right.empty()) d.right = pack(clip.right, peak, def.loop);
    d.scale = peak / 32767.0f * std::pow(10.0f, (def.loudness - loudness(clip, def.loop)) / 20.0f);
    return d;
}
} // namespace

SoundBank::SoundBank() {
    const unsigned threads = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u);
    for (size_t i = 0; i < kSoundCount; ++i) m_left += soundDef(static_cast<Sound>(i)).variants;
    m_jobs = std::make_unique<JobSystem>(threads);
    for (size_t i = 0; i < kSoundCount; ++i) {
        const SoundDef& def = soundDef(static_cast<Sound>(i));
        for (int v = 0; v < def.variants; ++v)
            m_jobs->submit([this, &def, v] {
                const size_t at = slot(def.id, v);
                Rng rng(hashCombine(0x50d0u + static_cast<uint32_t>(def.id), static_cast<uint32_t>(v)));
                m_data[at] = finish(def, def.make(rng, v));
                m_ready[at].store(&m_data[at], std::memory_order_release);
                --m_left;
            });
    }
}
SoundBank::~SoundBank() = default;

void SoundBank::wait() const {
    while (!ready()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
}

size_t SoundBank::bytes() const {
    size_t n = 0;
    for (const auto& p : m_ready)
        if (const SoundData* d = p.load(std::memory_order_acquire)) n += (d->left.size() + d->right.size()) * sizeof(int16_t);
    return n;
}

} // namespace ocean
