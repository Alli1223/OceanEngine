#include "engine/net/UdpSocket.hpp"

#include "engine/core/Log.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace ocean {

namespace {
sockaddr_in toNative(const NetAddress& a) {
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = htonl(a.ip);
    s.sin_port = htons(a.port);
    return s;
}
} // namespace

std::string NetAddress::toString() const {
    return std::format("{}.{}.{}.{}:{}", ip >> 24, (ip >> 16) & 255u, (ip >> 8) & 255u, ip & 255u, port);
}

std::optional<NetAddress> resolveAddress(const std::string& text, uint16_t defaultPort) {
    std::string host = text;
    uint16_t port = defaultPort;
    if (const auto colon = text.rfind(':'); colon != std::string::npos) {
        host = text.substr(0, colon);
        const char *begin = text.data() + colon + 1, *end = text.data() + text.size();
        const auto r = std::from_chars(begin, end, port);
        if (r.ec != std::errc{} || r.ptr != end || port == 0) return std::nullopt;
    }
    if (host.empty()) return std::nullopt;
    addrinfo hints{}, *found = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found) return std::nullopt;
    sockaddr_in s{};
    std::memcpy(&s, found->ai_addr, sizeof(s));
    freeaddrinfo(found);
    return NetAddress{ntohl(s.sin_addr.s_addr), port};
}

UdpSocket::UdpSocket() : m_buffer(65536) {}
UdpSocket::~UdpSocket() {
    if (m_socket >= 0) close(m_socket);
}

bool UdpSocket::bind(uint16_t port) {
    if (m_socket >= 0) close(m_socket);
    m_socket = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (m_socket < 0) return false;
    fcntl(m_socket, F_SETFL, fcntl(m_socket, F_GETFL, 0) | O_NONBLOCK);
    const int size = 1 << 20;
    setsockopt(m_socket, SOL_SOCKET, SO_RCVBUF, &size, sizeof(size));
    sockaddr_in s = toNative({INADDR_ANY, port});
    if (::bind(m_socket, reinterpret_cast<const sockaddr*>(&s), sizeof(s)) != 0) {
        close(m_socket);
        m_socket = -1;
        return false;
    }
    socklen_t length = sizeof(s);
    getsockname(m_socket, reinterpret_cast<sockaddr*>(&s), &length);
    m_port = ntohs(s.sin_port);
    return true;
}

void UdpSocket::sendNow(const NetAddress& to, std::span<const uint8_t> data) {
    const sockaddr_in s = toNative(to);
    // Lost packets are expected and handled by the protocol; a full buffer is just that.
    [[maybe_unused]] const auto sent = sendto(m_socket, data.data(), data.size(), MSG_NOSIGNAL, reinterpret_cast<const sockaddr*>(&s), sizeof(s));
}

void UdpSocket::send(const NetAddress& to, std::span<const uint8_t> data) {
    if (m_socket < 0) return;
    const NetConditions& c = m_conditions;
    std::uniform_real_distribution<float> uniform(0.0f, 1.0f);
    if (c.loss > 0.0f && uniform(m_random) < c.loss) return;
    if (c.latency <= 0.0f && c.jitter <= 0.0f) return sendNow(to, data);
    const auto wait = std::chrono::duration<float>(c.latency + c.jitter * uniform(m_random));
    m_delayed.push_back({Clock::now() + std::chrono::duration_cast<Clock::duration>(wait), to, {data.begin(), data.end()}});
}

void UdpSocket::flushDelayed() {
    const auto now = Clock::now();
    std::erase_if(m_delayed, [&](const Delayed& d) {
        if (d.due > now) return false;
        sendNow(d.to, d.data);
        return true;
    });
}

std::optional<std::pair<NetAddress, std::span<const uint8_t>>> UdpSocket::receive() {
    if (m_socket < 0) return std::nullopt;
    if (!m_delayed.empty()) flushDelayed();
    for (;;) {
        sockaddr_in s{};
        socklen_t length = sizeof(s);
        const ssize_t n = recvfrom(m_socket, m_buffer.data(), m_buffer.size(), 0, reinterpret_cast<sockaddr*>(&s), &length);
        if (n < 0 && (errno == ECONNREFUSED || errno == EINTR)) continue; // nobody listening there (yet)
        if (n < 0) return std::nullopt;
        return std::pair{NetAddress{ntohl(s.sin_addr.s_addr), ntohs(s.sin_port)}, std::span<const uint8_t>(m_buffer.data(), static_cast<size_t>(n))};
    }
}

} // namespace ocean
