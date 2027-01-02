#pragma once

#include "engine/core/NonCopyable.hpp"

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace ocean {

struct NetAddress {
    uint32_t ip = 0; // host byte order
    uint16_t port = 0;
    auto operator<=>(const NetAddress&) const = default;
    std::string toString() const;
};
// "host", "host:port" or "1.2.3.4:port". Blocks for the name lookup.
std::optional<NetAddress> resolveAddress(const std::string& text, uint16_t defaultPort);

// Artificially bad connection, for testing. Applies to sent packets.
struct NetConditions {
    float latency = 0.0f, jitter = 0.0f; // seconds, one way
    float loss = 0.0f;                   // 0..1
};

// Non-blocking IPv4 UDP socket.
class UdpSocket : NonMovable {
public:
    UdpSocket();
    ~UdpSocket();

    bool bind(uint16_t port); // 0 = any free port
    uint16_t port() const { return m_port; }
    void setConditions(const NetConditions& conditions) { m_conditions = conditions; }

    void send(const NetAddress& to, std::span<const uint8_t> data);
    // Next waiting packet; empty when there is none. The data is valid until the next call.
    std::optional<std::pair<NetAddress, std::span<const uint8_t>>> receive();
    // Sleeps until a packet is there to receive, at most this long. Not while delayed packets wait to be sent.
    void wait(std::chrono::milliseconds atMost) const;

private:
    using Clock = std::chrono::steady_clock;
    struct Delayed {
        Clock::time_point due;
        NetAddress to;
        std::vector<uint8_t> data;
    };
    void sendNow(const NetAddress& to, std::span<const uint8_t> data);
    void flushDelayed();

    std::intptr_t m_socket = -1; // a file descriptor, or a SOCKET on Windows
    uint16_t m_port = 0;
    std::vector<uint8_t> m_buffer;
    NetConditions m_conditions;
    std::deque<Delayed> m_delayed;
    std::minstd_rand m_random{std::random_device{}()};
};

} // namespace ocean
