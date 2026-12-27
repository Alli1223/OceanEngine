#pragma once

#include "engine/net/UdpSocket.hpp"

#include <bit>
#include <cstdint>
#include <initializer_list>
#include <random>

namespace ocean {

// Proof that somebody receives packets at the address they claim to send from. The
// sender of a UDP packet can be forged, so nothing bigger than the question may be
// sent to an address, nor anything remembered about it, before it has returned its token.
// A keyed hash (SipHash-2-4): the server need not store what it has handed out.
class AddressToken {
public:
    AddressToken() {
        std::random_device random;
        for (uint64_t& k : m_key) k = static_cast<uint64_t>(random()) << 32 | random();
    }
    uint64_t of(const NetAddress& address, uint64_t session) const {
        uint64_t a = m_key[0] ^ 0x736f6d6570736575u, b = m_key[1] ^ 0x646f72616e646f6du, c = m_key[0] ^ 0x6c7967656e657261u, d = m_key[1] ^ 0x7465646279746573u;
        const auto rounds = [&](int n) {
            while (n-- > 0) {
                a += b, b = std::rotl(b, 13) ^ a, a = std::rotl(a, 32);
                c += d, d = std::rotl(d, 16) ^ c;
                a += d, d = std::rotl(d, 21) ^ a;
                c += b, b = std::rotl(b, 17) ^ c, c = std::rotl(c, 32);
            }
        };
        const uint64_t length = uint64_t{16} << 56;
        for (const uint64_t word : {static_cast<uint64_t>(address.ip) << 16 | address.port, session, length}) {
            d ^= word;
            rounds(2);
            a ^= word;
        }
        c ^= 0xff;
        rounds(4);
        return a ^ b ^ c ^ d;
    }

private:
    uint64_t m_key[2]{};
};

} // namespace ocean
