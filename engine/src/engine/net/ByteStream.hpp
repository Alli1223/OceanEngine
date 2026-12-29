#pragma once

#include <glm/common.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace ocean {

// Writer and reader have the same functions, so one template describes a message
// both ways: template <class S> void serialize(S& s, Message& m) { s.value(m.x); }
// All supported machines are little-endian.
class ByteWriter {
public:
    static constexpr bool kReading = false;
    template <typename T> void value(const T& v) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        m_data.insert(m_data.end(), p, p + sizeof(T));
    }
    void vec(const glm::vec3& v) {
        value(v.x);
        value(v.y);
        value(v.z);
    }
    void half(float v) { value(glm::packHalf1x16(v)); }
    void halfVec(const glm::vec3& v) {
        for (int i = 0; i < 3; ++i) half(v[i]);
    }
    void angle(float v) { value(static_cast<uint16_t>(std::lround(std::remainder(v, 6.28318531f) / 6.28318531f * 65536.0f))); } // comes back within half a turn of 0
    void quat(const glm::quat& q) {
        for (const float c : {q.w, q.x, q.y, q.z}) value(static_cast<int16_t>(std::lround(glm::clamp(c, -1.0f, 1.0f) * 32767.0f)));
    }
    void text(const std::string& s, size_t limit) {
        const auto n = static_cast<uint8_t>(std::min(s.size(), limit));
        value(n);
        m_data.insert(m_data.end(), s.begin(), s.begin() + n);
    }
    void bytes(std::span<const uint8_t> b) { m_data.insert(m_data.end(), b.begin(), b.end()); }
    std::span<const uint8_t> data() const { return m_data; }
    size_t size() const { return m_data.size(); }

private:
    std::vector<uint8_t> m_data;
};

// Never reads past the end: a short or broken packet yields zeros and ok() == false.
class ByteReader {
public:
    static constexpr bool kReading = true;
    explicit ByteReader(std::span<const uint8_t> data) : m_data(data) {}
    template <typename T> void value(T& v) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        if (m_data.size() < sizeof(T)) {
            m_ok = false;
            v = T{};
            return;
        }
        if constexpr (std::is_same_v<T, bool>) v = m_data[0] != 0;
        else std::memcpy(&v, m_data.data(), sizeof(T));
        if constexpr (std::is_floating_point_v<T>)
            if (!std::isfinite(v)) {
                v = T{};
                m_ok = false;
            }
        m_data = m_data.subspan(sizeof(T));
    }
    void vec(glm::vec3& v) {
        value(v.x);
        value(v.y);
        value(v.z);
    }
    void half(float& v) {
        uint16_t h = 0;
        value(h);
        v = glm::unpackHalf1x16(h);
        if (!std::isfinite(v)) v = 0.0f;
    }
    void halfVec(glm::vec3& v) {
        for (int i = 0; i < 3; ++i) half(v[i]);
    }
    void angle(float& v) {
        int16_t turn = 0;
        value(turn);
        v = static_cast<float>(turn) / 65536.0f * 6.28318531f;
    }
    void quat(glm::quat& q) {
        int16_t c[4]{};
        for (int16_t& v : c) value(v);
        const glm::quat raw{static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2]), static_cast<float>(c[3])};
        const float l = glm::length(raw);
        q = l > 1.0f ? raw / l : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    }
    void text(std::string& s, size_t limit) {
        uint8_t n = 0;
        value(n);
        if (n > limit || n > m_data.size()) {
            m_ok = false;
            s.clear();
            return;
        }
        s.assign(m_data.begin(), m_data.begin() + n);
        m_data = m_data.subspan(n);
    }
    std::span<const uint8_t> rest() const { return m_data; }
    bool ok() const { return m_ok; }
    void fail() { m_ok = false; }

private:
    std::span<const uint8_t> m_data;
    bool m_ok = true;
};

} // namespace ocean
