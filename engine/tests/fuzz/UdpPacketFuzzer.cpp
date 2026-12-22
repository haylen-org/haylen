#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <stdexcept>

#include "haylen/net/ConnectToken.hpp"
#include "haylen/net/Peer.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpProtocol.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as every packet of the handshake of a UDP session, as a connect token, as a sealed packet that a connection opens and as the packet of a connection that it reads, the way a server reads what anyone sends to its port. A packet or a token may fail only as bytes that the protocol refuses, and a token or a token of a hello never reaches past the packet.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::UdpProtocol;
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
