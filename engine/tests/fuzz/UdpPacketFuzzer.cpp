#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "haylen/net/ConnectToken.hpp"
#include "haylen/net/Peer.hpp"
#include "net/DirectExchange.hpp"
#include "net/NetworkEndpoint.hpp"
#include "net/StunMessage.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpProtocol.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as every packet of the handshake of a UDP session, as a connect token, as a sealed packet that a connection opens and as the packet of a connection that it reads, the way a server reads what anyone sends to its port, and as the messages of STUN, the probe and the signal of a direct connection. A packet, a token or a signal may fail only as bytes that the protocol refuses, a token or a token of a hello never reaches past the packet, and no signal makes a player send to an address of its own network.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::UdpProtocol;
    constexpr std::size_t kTransactionOffset = 8;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(data, size));
    static_cast<void>(UdpProtocol::readKind(bytes));
    const std::optional<UdpProtocol::Hello> hello = UdpProtocol::readHello(bytes);
    if (hello && hello->token.size() > UdpProtocol::kMaxTokenSize) {
        std::abort();
    }

    static_cast<void>(UdpProtocol::readChallenge(bytes));
    static_cast<void>(UdpProtocol::readAccept(bytes));
    static_cast<void>(UdpProtocol::readRefuse(bytes));
    static_cast<void>(UdpProtocol::readWelcome(bytes));
    static_cast<void>(UdpProtocol::readProbe(bytes));

    // The answer names the transaction of the input, so the reader goes past it to the attributes.
    static_cast<void>(haylen::net::StunMessage::readRequest(bytes));
    haylen::net::StunMessage::Transaction transaction{};
    if (size >= kTransactionOffset + transaction.size()) {
        std::copy_n(data + kTransactionOffset, transaction.size(), transaction.begin());
        static_cast<void>(haylen::net::StunMessage::readAnswer(bytes, transaction));
    }

    haylen::net::DirectExchange exchange({.maxMessageSize = 1024, .timeout = 5.0, .maxPacketsPerSecond = 1000.0});
    exchange.setPlayer(1, false);
    exchange.setServers({});
    exchange.signal(2, std::string_view(reinterpret_cast<const char*>(data), size));
    for (int step = 0; step < 4; ++step) {
        // clang-format off
        exchange.update(step, [](const haylen::net::NetworkEndpoint& endpoint, std::span<const std::byte>) {
            if (endpoint.address.isPrivate()) {
                std::abort();
            }
        });
        // clang-format on
    }

    const haylen::net::ConnectToken::Key tokenKey{};
    const std::optional<haylen::net::ConnectToken::Claims> claims = haylen::net::ConnectToken::verify(bytes, tokenKey);
    if (claims && claims->data.size() > haylen::net::ConnectToken::kMaxDataSize) {
        std::abort();
    }

    // The cipher opens what carries the tag of its keys alone, so the connection reads the input as it is, as the server reads the packet that a cipher opened.
    haylen::net::UdpCipher cipher(UdpProtocol::Key{}, UdpProtocol::Key{});
    if (const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(bytes)) {
        static_cast<void>(cipher.open(*header, bytes));
    }

    haylen::net::UdpConnection connection(1, haylen::net::UdpConnection::kMaxMessageSize, 0.0);
    try {
        // clang-format off
        connection.read(bytes, 0.0, [](haylen::net::Peer::Channel, std::span<const std::byte> message) {
            if (message.size() > haylen::net::UdpConnection::kMaxMessageSize) {
                std::abort();
            }
        });
        // clang-format on
    } catch (const std::invalid_argument&) {}
    return 0;
}
