#include "engine/net/UdpSocket.hpp"

#include "engine/core/Log.hpp"

#include <cerrno>
#include <charconv>
#include <cstring>
#include <format>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace ocean {

namespace {
sockaddr_in toNative(const NetAddress& a) {
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = htonl(a.ip);
    s.sin_port = htons(a.port);
    return s;
}

// Where Windows sockets differ from POSIX.
#if defined(_WIN32)
using Socket = SOCKET;
constexpr int kSendFlags = 0;
void startSockets() {
    static const bool started = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    if (!started) log::error("Network: Windows sockets do not start");
}
void closeSocket(std::intptr_t s) { closesocket(static_cast<Socket>(s)); }
Socket openSocket() {
    startSockets();
    const Socket s = socket(AF_INET, SOCK_DGRAM, 0);
    u_long nonBlocking = 1;
    if (s != INVALID_SOCKET) ioctlsocket(s, FIONBIO, &nonBlocking);
    return s;
}
int pollSocket(Socket s, int ms) {
    WSAPOLLFD p{.fd = s, .events = POLLRDNORM, .revents = 0};
    return WSAPoll(&p, 1, ms);
}
// An earlier packet found nobody listening there (yet).
bool isPassingError() { return WSAGetLastError() == WSAECONNRESET || WSAGetLastError() == WSAENETRESET; }
#else
using Socket = int;
constexpr int kSendFlags = MSG_NOSIGNAL;
void startSockets() {}
void closeSocket(std::intptr_t s) { close(static_cast<Socket>(s)); }
Socket openSocket() {
    const Socket s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s >= 0) fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    return s;
}
int pollSocket(Socket s, int ms) {
    pollfd p{.fd = s, .events = POLLIN, .revents = 0};
    return poll(&p, 1, ms);
}
// An earlier packet found nobody listening there (yet), or a signal came.
bool isPassingError() { return errno == ECONNREFUSED || errno == EINTR; }
#endif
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
    startSockets();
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
    if (m_socket >= 0) closeSocket(m_socket);
}

bool UdpSocket::bind(uint16_t port) {
    if (m_socket >= 0) closeSocket(m_socket);
    const Socket opened = openSocket();
    m_socket = static_cast<std::intptr_t>(opened);
    if (m_socket < 0) return false;
    const int size = 1 << 20;
    setsockopt(opened, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&size), sizeof(size));
    sockaddr_in s = toNative({INADDR_ANY, port});
    if (::bind(opened, reinterpret_cast<const sockaddr*>(&s), sizeof(s)) != 0) {
        closeSocket(m_socket);
        m_socket = -1;
        return false;
    }
    socklen_t length = sizeof(s);
    getsockname(opened, reinterpret_cast<sockaddr*>(&s), &length);
    m_port = ntohs(s.sin_port);
    return true;
}

void UdpSocket::sendNow(const NetAddress& to, std::span<const uint8_t> data) {
    const sockaddr_in s = toNative(to);
    // Lost packets are expected and handled by the protocol; a full buffer is just that.
    [[maybe_unused]] const auto sent = sendto(static_cast<Socket>(m_socket), reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), kSendFlags, reinterpret_cast<const sockaddr*>(&s), sizeof(s));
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

void UdpSocket::wait(std::chrono::milliseconds atMost) const {
    if (m_socket < 0 || !m_delayed.empty()) return;
    pollSocket(static_cast<Socket>(m_socket), static_cast<int>(atMost.count())); // waking early does no harm
}

std::optional<std::pair<NetAddress, std::span<const uint8_t>>> UdpSocket::receive() {
    if (m_socket < 0) return std::nullopt;
    if (!m_delayed.empty()) flushDelayed();
    for (;;) {
        sockaddr_in s{};
        socklen_t length = sizeof(s);
        const auto n = recvfrom(static_cast<Socket>(m_socket), reinterpret_cast<char*>(m_buffer.data()), static_cast<int>(m_buffer.size()), 0, reinterpret_cast<sockaddr*>(&s), &length);
        if (n < 0 && isPassingError()) continue;
        if (n < 0) return std::nullopt;
        return std::pair{NetAddress{ntohl(s.sin_addr.s_addr), ntohs(s.sin_port)}, std::span<const uint8_t>(m_buffer.data(), static_cast<size_t>(n))};
    }
}

} // namespace ocean
