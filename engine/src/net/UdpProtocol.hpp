#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/core/ByteWriter.hpp"

namespace haylen::net {

// The packets of a UDP session on the wire, in little-endian order. Every packet starts with its kind: a client asks to join with `Connect`, the server answers with `Accept` or `Refuse`, both sides carry their messages and acknowledgements in `Data`, and `Disconnect` ends a connection. Every packet after the handshake names its connection by an ID that the server picked, so a client keeps its connection when its address changes, such as when a phone moves from Wi-Fi to mobile data. The readers treat the bytes as hostile and answer nothing for a packet that breaks the form.
class UdpProtocol final {
  public:
    UdpProtocol() = delete;

    enum class Kind : std::uint8_t {
        Connect = 1,
        Accept,
        Refuse,
        Data,
        Disconnect,
    };

    enum class Refusal : std::uint8_t {
        // The server holds as many clients as its options allow.
        Full = 1,
        // The client speaks another version of the protocol.
        Version,
        // The connection that the client asks to resume is unknown or its time to resume ran out.
        Unknown,
    };

    // A client asks to join with a token of its own, which the answer of the server repeats, and with the ID of the connection it asks to resume, or 0.
    struct Connect {
        std::uint32_t magic = 0;
        std::uint8_t version = 0;
        std::uint64_t token = 0;
        std::uint64_t resume = 0;
    };

    struct Accept {
        std::uint64_t token = 0;
        std::uint64_t connection = 0;
        std::uint32_t player = 0;
        std::uint32_t server = 0;
        std::uint32_t maxMessageSize = 0;
    };

    struct Refuse {
        std::uint64_t token = 0;
        Refusal reason = Refusal::Full;
    };

    // The bytes that open every packet, "HYUP", and the version of the protocol, which a server of another version refuses.
    static constexpr std::uint32_t kMagic = 0x50555948;
    static constexpr std::uint8_t kVersion = 1;

    // The largest packet that a session sends, which fits in the smallest path of the internet with room for the headers of IP and UDP, so no router splits it.
    static constexpr std::size_t kMaxPacketSize = 1200;

    // The kind, the connection, the sequence, the acknowledged sequence and the bits of the 32 sequences before it.
    static constexpr std::size_t kDataHeaderSize = 17;

    static void writeConnect(core::ByteWriter& writer, std::uint64_t token, std::uint64_t resume);
    static void writeAccept(core::ByteWriter& writer, const Accept& accept);
    static void writeRefuse(core::ByteWriter& writer, const Refuse& refuse);
    static void writeDisconnect(core::ByteWriter& writer, std::uint64_t connection);

    [[nodiscard]] static std::optional<Kind> readKind(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Connect> readConnect(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Accept> readAccept(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Refuse> readRefuse(std::span<const std::byte> packet) noexcept;

    // The connection that a `Data` or a `Disconnect` packet names.
    [[nodiscard]] static std::optional<std::uint64_t> readConnection(std::span<const std::byte> packet) noexcept;
};

} // namespace haylen::net
