#include "engine/audio/Mixer.hpp"

#include "engine/audio/Synth.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace ocean {

using synth::kPi;
using synth::kRate;

namespace {
float openness(float cutoff) { return 1.0f - std::exp(-2.0f * kPi * std::clamp(cutoff, 40.0f, 22000.0f) / kRate); }
// Third order through four neighbours: keeps the high notes when the pitch is shifted.
inline float between(const int16_t* s, float t) {
    const float a = s[-1], b = s[0], c = s[1], d = s[2];
    return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
}
} // namespace

VoiceId Mixer::play(Sound id, int variant, const VoiceState& state) {
    const SoundData* data = m_bank.get(id, variant);
    if (!data) return 0;
    std::scoped_lock lock(m_mutex);
    const VoiceId voice = m_next++;
    m_commands.push_back({Command::Kind::Play, voice, data, soundDef(id).group, state});
    return voice;
}
void Mixer::set(VoiceId voice, const VoiceState& state) {
    if (!voice) return;
    std::scoped_lock lock(m_mutex);
    m_commands.push_back({Command::Kind::Set, voice, nullptr, SoundGroup::Sea, state});
}
void Mixer::stop(VoiceId voice) {
    if (!voice) return;
    std::scoped_lock lock(m_mutex);
    m_commands.push_back({Command::Kind::Stop, voice, nullptr, SoundGroup::Sea, {}});
}
void Mixer::stopAll() {
    std::scoped_lock lock(m_mutex);
    m_commands.push_back({Command::Kind::StopAll, 0, nullptr, SoundGroup::Sea, {}});
}
void Mixer::configure(const MixerSettings& settings, const Acoustics& acoustics) {
    std::scoped_lock lock(m_mutex);
    m_settings = settings;
    m_acoustics = acoustics;
}

void Mixer::apply(const Command& c) {
    if (c.kind == Command::Kind::StopAll) {
        for (Voice& v : m_voices) v.stopping = true;
        return;
    }
    if (c.kind == Command::Kind::Play) {
        // A free place, or else that of the quietest voice
        Voice* best = &m_voices.front();
        float least = 1e9f;
        for (Voice& v : m_voices) {
            const float loud = !v.id ? -1.0f : v.fresh ? v.state.gain * v.data->scale : v.fade * std::max(v.ears[0].gain, v.ears[1].gain);
            if (loud < least) least = loud, best = &v;
        }
        *best = Voice{.id = c.voice, .data = c.data, .group = c.group, .state = c.state, .pitch = c.state.pitch};
        if (c.data->loop) best->at = c.state.from >= 0.0f ? std::fmod(static_cast<double>(c.state.from) * 48000.0, static_cast<double>(c.data->length)) : static_cast<double>(hash32(c.voice) % static_cast<uint32_t>(c.data->length));
        else best->fade = 1.0f;
        return;
    }
    for (Voice& v : m_voices)
        if (v.id == c.voice) {
            if (c.kind == Command::Kind::Stop) v.stopping = true;
            else v.state = c.state;
            return;
        }
}

bool Mixer::mix(Voice& v, int n) {
    const auto count = static_cast<float>(n);
    // --- Where it is heard: louder, sooner and brighter on its own side
    const glm::vec3 p = v.state.position;
    const float distance = glm::length(p), near = std::min(distance / 0.6f, 1.0f); // all around when it is right here
    const float side = distance > 1e-4f ? p.x / distance * near : 0.0f, behind = distance > 1e-4f ? std::max(-p.z / distance, 0.0f) * near : 0.0f;
    const float angle = 0.25f * kPi * (1.0f + 0.66f * side), group = m_groups[static_cast<size_t>(v.group)];
    const float cutoff = v.state.cutoff * (1.0f - 0.35f * behind);
    std::array<Ear, 2> target;
    target[0].gain = std::cos(angle) * 1.4142f, target[1].gain = std::sin(angle) * 1.4142f;
    target[0].delay = std::max(side, 0.0f) * 26.0f, target[1].delay = std::max(-side, 0.0f) * 26.0f;
    target[0].open = openness(std::min(cutoff, 20000.0f * std::exp(-1.3f * std::max(side, 0.0f))));
    target[1].open = openness(std::min(cutoff, 20000.0f * std::exp(-1.3f * std::max(-side, 0.0f))));
    for (size_t e = 0; e < 2; ++e) {
        target[e].gain *= v.state.gain * v.data->scale;
        if (v.fresh) v.ears[e].gain = target[e].gain, v.ears[e].delay = target[e].delay, v.ears[e].open = target[e].open;
    }
    if (v.fresh) v.reverb = v.state.reverb;
    v.fresh = false;
    const float blend = 1.0f - std::exp(-count / (0.045f * kRate));
    const float pitch0 = v.pitch, pitchStep = (v.state.pitch - v.pitch) * blend / count;
    const float goal = v.stopping ? 0.0f : 1.0f, fadeRate = count / ((v.data->loop ? 0.6f : 0.12f) * kRate);
    const float fade0 = v.fade, fade1 = std::clamp(goal, fade0 - fadeRate, fade0 + fadeRate);
    const float reverb1 = v.reverb + (v.state.reverb - v.reverb) * blend;

    const SoundData& d = *v.data;
    const auto length = static_cast<double>(d.length);
    double end = v.at;
    for (size_t e = 0; e < 2; ++e) {
        Ear& ear = v.ears[e];
        const int16_t* samples = (e == 1 && !d.right.empty() ? d.right : d.left).data() + SoundData::kGuard;
        const float gain1 = ear.gain + (target[e].gain - ear.gain) * blend, delay1 = ear.delay + (target[e].delay - ear.delay) * blend, open1 = ear.open + (target[e].open - ear.open) * blend;
        float gain = ear.gain * fade0 * group, open = ear.open, delay = ear.delay, pitch = pitch0, send = v.reverb;
        const float gainStep = (gain1 * fade1 * group - gain) / count, openStep = (open1 - open) / count, delayStep = (delay1 - delay) / count, sendStep = (reverb1 - send) / count;
        double at = v.at;
        for (int i = 0; i < n; ++i) {
            const double from = at - static_cast<double>(delay);
            const auto whole = static_cast<int64_t>(std::floor(from));
            float x = 0.0f;
            if (whole < static_cast<int64_t>(d.length)) x = between(samples + whole, static_cast<float>(from - static_cast<double>(whole)));
            ear.low1 += (x * gain - ear.low1) * open;
            ear.low2 += (ear.low1 - ear.low2) * open;
            const float y = ear.low2;
            m_dry[e][static_cast<size_t>(i)] += y;
            m_send[e][static_cast<size_t>(i)] += y * send;
            gain += gainStep, open += openStep, delay += delayStep, pitch += pitchStep, send += sendStep;
            at += static_cast<double>(pitch);
            if (d.loop && at >= length) at -= length;
        }
        ear.gain = gain1, ear.delay = delay1, ear.open = open1;
        ear.low1 += 1e-18f, ear.low2 += 1e-18f; // keeps the numbers from becoming too small to be quick
        end = at;
    }
    v.at = end;
    v.pitch += pitchStep * count;
    v.fade = fade1;
    v.reverb = reverb1;
    if (v.stopping && v.fade <= 0.0f) return false;
    return d.loop || v.at < length + 40.0;
}

void Mixer::render(float* stereo, int frames) {
    const auto began = std::chrono::steady_clock::now();
    if (std::unique_lock lock(m_mutex, std::try_to_lock); lock) { // busy? then the news comes with the next block
        m_taken.swap(m_commands);
        m_now = m_settings;
        m_around = m_acoustics;
    }
    for (const Command& c : m_taken) apply(c);
    m_taken.clear();

    int active = 0;
    for (int done = 0; done < frames; done += kBlock) {
        const int n = std::min(kBlock, frames - done);
        const float ease = 1.0f - std::exp(-static_cast<float>(n) / (0.08f * kRate));
        for (size_t g = 0; g < kSoundGroupCount; ++g) m_groups[g] += (m_now.groups[g] - m_groups[g]) * ease;
        for (auto* pair : {&m_dry, &m_send})
            for (auto& side : *pair) side.fill(0.0f);
        active = 0;
        for (Voice& v : m_voices) {
            if (!v.id) continue;
            if (mix(v, n)) ++active;
            else v = {};
        }
        m_roomGain += (m_around.room * m_now.reverb - m_roomGain) * ease;
        m_openGain += ((1.0f - m_around.room) * m_around.open * m_now.reverb - m_openGain) * ease;
        m_room.process(m_send[0].data(), m_send[1].data(), m_dry[0].data(), m_dry[1].data(), n, 0.55f * m_roomGain);
        m_outdoors.process(m_send[0].data(), m_send[1].data(), m_dry[0].data(), m_dry[1].data(), n, 0.5f * m_openGain);
        master(stereo + 2 * done, n);
    }
    m_active.store(active, std::memory_order_relaxed);
    const float took = std::chrono::duration<float>(std::chrono::steady_clock::now() - began).count();
    m_load.store(std::lerp(m_load.load(std::memory_order_relaxed), took * kRate / static_cast<float>(std::max(frames, 1)), 0.05f), std::memory_order_relaxed);
}

void Mixer::master(float* stereo, int n) {
    const float wanted = m_now.muted ? 0.0f : m_now.volume * m_now.volume; // a slider that feels even
    const float ease = 1.0f - std::exp(-1.0f / (0.05f * kRate));
    const float attack = 1.0f - std::exp(-1.0f / (0.02f * kRate)), release = 1.0f - std::exp(-1.0f / (0.35f * kRate));
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        std::array<float, 2> x{m_dry[0][static_cast<size_t>(i)], m_dry[1][static_cast<size_t>(i)]};
        for (size_t e = 0; e < 2; ++e) { // 20 Hz high-pass
            const float y = x[e] - m_dcIn[e] + 0.9974f * m_dcOut[e];
            m_dcIn[e] = x[e];
            m_dcOut[e] = y;
            x[e] = y;
        }
        // Compressor, 2:1 above -20 dB: a thunderclap makes the rain step back a little
        const float power = 0.5f * (x[0] * x[0] + x[1] * x[1]);
        m_power += (power - m_power) * (power > m_power ? attack : release);
        if (i % 16 == 0) m_duck = m_power > 0.01f ? std::pow(0.01f / m_power, 0.25f) : 1.0f;
        m_volume += (wanted - m_volume) * ease;
        // 2.9 leaves the calm sea at a comfortable level at the default volume.
        for (float& v : x) v *= m_duck * m_volume * 2.9f;
        // Limiter: the loudest sample of the next 2 ms decides
        const float loud = std::max(std::abs(x[0]), std::abs(x[1]));
        const float need = loud > 0.89f ? 0.89f / loud : 1.0f;
        if (need <= m_hold || m_holdFor <= 0) m_hold = need, m_holdFor = kLookAhead + 32;
        --m_holdFor;
        m_limit += (m_hold - m_limit) * (m_hold < m_limit ? 0.06f : 0.00012f);
        for (size_t e = 0; e < 2; ++e) {
            float& slot = m_delay[e][static_cast<size_t>(m_delayAt)];
            const float y = slot * m_limit;
            slot = x[e];
            const float over = std::abs(y) - 0.9f; // should never be needed
            const float out = over > 0.0f ? std::copysign(0.9f + 0.09f * std::tanh(over / 0.09f), y) : y;
            stereo[2 * i + static_cast<int>(e)] = out;
            peak = std::max(peak, std::abs(out));
        }
        m_delayAt = (m_delayAt + 1) % kLookAhead;
    }
    m_level.store(std::max(peak, m_level.load(std::memory_order_relaxed) * 0.985f), std::memory_order_relaxed);
}

} // namespace ocean
