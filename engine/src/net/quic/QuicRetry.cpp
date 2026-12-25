#include "net/quic/QuicRetry.hpp"

#include <ngtcp2/ngtcp2_crypto.h>

#include "net/quic/QuicConnection.hpp"

namespace haylen::net {

QuicRetry::QuicRetry() {
    QuicConnection::fillRandom(secret);
}

// The server hands out no tokens for later connections, so a token of another kind comes from a server that ran at this address before, and the client counts as one without a token, as QUIC asks.
std::optional<QuicRetry::Reading> QuicRetry::read(const NetworkAddress& address, int port, std::span<const std::byte> datagram) const {
    ngtcp2_pkt_hd header{};
    if (ngtcp2_accept(&header, reinterpret_cast<const std::uint8_t*>(datagram.data()), datagram.size()) != 0) {
        return std::nullopt;
    }

    if (header.tokenlen == 0 || header.token[0] != NGTCP2_CRYPTO_TOKEN_MAGIC_RETRY2) {
        return Reading{};
    }

    ngtcp2_sockaddr_union storage{};
    ngtcp2_addr remote{};
    QuicConnection::writeAddress(address, port, storage, remote);
    Reading reading{.token = Reading::Token::Confirmed};
    if (ngtcp2_crypto_verify_retry_token2(&reading.original, header.token, header.tokenlen, secret.data(), secret.size(), header.version, remote.addr, remote.addrlen, &header.dcid, kTokenTime, QuicConnection::now()) != 0) {
        reading.token = Reading::Token::Refused;
    }

    return reading;
}

// The client sends its next first datagram to the connection ID of the packet, which the token confirms too.
std::vector<std::byte> QuicRetry::write(const NetworkAddress& address, int port, std::span<const std::byte> datagram) const {
    ngtcp2_pkt_hd header{};
    if (ngtcp2_accept(&header, reinterpret_cast<const std::uint8_t*>(datagram.data()), datagram.size()) != 0) {
        return {};
    }

    ngtcp2_cid source{};
    source.datalen = QuicConnection::kServerIdSize;
    QuicConnection::fillRandom({source.data, source.datalen});
    ngtcp2_sockaddr_union storage{};
    ngtcp2_addr remote{};
    QuicConnection::writeAddress(address, port, storage, remote);
    std::array<std::uint8_t, NGTCP2_CRYPTO_MAX_RETRY_TOKENLEN2> token{};
    const ngtcp2_ssize tokenSize = ngtcp2_crypto_generate_retry_token2(token.data(), secret.data(), secret.size(), header.version, remote.addr, remote.addrlen, &source, &header.dcid, QuicConnection::now());
    if (tokenSize < 0) {
        return {};
    }

    std::vector<std::byte> packet(QuicConnection::kMaxPacketSize);
    const ngtcp2_ssize size = ngtcp2_crypto_write_retry(reinterpret_cast<std::uint8_t*>(packet.data()), packet.size(), header.version, &header.scid, &source, &header.dcid, token.data(), static_cast<std::size_t>(tokenSize));
    packet.resize(size > 0 ? static_cast<std::size_t>(size) : 0);
    return packet;
}

} // namespace haylen::net
