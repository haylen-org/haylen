#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"

namespace haylen::net {

// The packets of a UDP session on the wire, in little-endian order. Every packet starts with its kind. A client asks to join with `Hello`, which fills the largest packet, so no answer of the server is larger than the request that caused it. The server answers a `Hello` without a valid cookie with a `Challenge` that holds one, which proves that the client receives at its address before the server keeps anything of it, and a `Hello` with the cookie with `Accept` or `Refuse`. Both sides then carry their messages and acknowledgements in sealed `Data` packets, and a sealed `Disconnect` ends a connection. Two players that reach each other without a server agree their keys through their signals instead, and find the way between them with sealed `Probe` packets. Every packet after the handshake names its connection by an ID that the server picked, so a client keeps its connection when its address changes. The readers treat the bytes as hostile and answer nothing for a packet that breaks the form.
class UdpProtocol final {
  public:
    UdpProtocol() = delete;

    enum class Kind : std::uint8_t {
        Hello = 1,
        Challenge,
        Accept,
        Refuse,
        Data,
        Disconnect,
        Probe,
    };

    enum class Refusal : std::uint8_t {
        // The server holds as many clients as its options allow.
        Full = 1,
        // The client speaks another version of the protocol.
        Version,
        // The connection that the client asks to resume is unknown, its time to resume ran out or its proof is wrong.
        Unknown,
        // The server takes clients with a connect token alone, and the client brought none.
        NoToken,
        // The token does not carry the signature of the backend of the server or breaks its form.
        BadToken,
        // The token expired.
        ExpiredToken,
        // The token names another server.
        OtherServer,
        // A client joined with the token before.
        UsedToken,
        // The client agreed its keys with a static key of the server, and the server has none.
        NoServerKey,
    };

    using Key = std::array<std::uint8_t, 32>;
    using Cookie = std::array<std::uint8_t, 32>;
    using Proof = std::array<std::uint8_t, 16>;

    // A client that agreed its keys with the static key of the server, which it knew before, sets this flag.
    static constexpr std::uint8_t kStaticKeyFlag = 0x01;

    // A client asks to join with its ephemeral key, the cookie of the server or zeros, the connection it asks to resume with the proof that it held it, or 0, and its connect token, which may be empty.
    struct Hello {
        std::uint8_t version = 0;
        Key ephemeral{};
        std::uint8_t flags = 0;
        Cookie cookie{};
        std::uint64_t resume = 0;
        Proof proof{};
        std::span<const std::byte> token{};
    };

    struct Challenge {
        Key ephemeral{};
        Cookie cookie{};
    };

    // The sealed part of an accept, which the client opens with the keys that it agreed with the server.
    struct Welcome {
        std::uint64_t connection = 0;
        std::uint32_t player = 0;
        std::uint32_t server = 0;
        std::uint32_t maxMessageSize = 0;
    };

    // The part of a probe after its connection: the number that the sender gives the path it goes on, from 1 up, and the number of the last probe that the sender heard on that path, or 0 before the first.
    struct Probe {
        std::uint8_t path = 0;
        std::uint8_t heard = 0;
    };

    struct Accept {
        Key ephemeral{};
        Key serverEphemeral{};
        std::span<const std::byte> sealed;
    };

    struct Refuse {
        Key ephemeral{};
        Refusal reason = Refusal::Full;
    };

    // The header of a sealed packet: its kind, its connection and the counter of its nonce.
    struct Sealed {
        Kind kind = Kind::Data;
        std::uint64_t connection = 0;
        std::uint64_t counter = 0;
    };

    // The bytes that open every hello, `HYUP`, and the version of the protocol, which a server of another version refuses.
    static constexpr std::uint32_t kMagic = 0x50555948;
    static constexpr std::uint8_t kVersion = 1;

    // The largest packet that a session sends, which fits in the smallest path of the internet with room for the headers of IP and UDP, so no router splits it.
    static constexpr std::size_t kMaxPacketSize = 1200;

    // The kind, the magic, the version, the ephemeral key, the flags, the cookie, the connection to resume, its proof and the size of the token, after which the token and zeros fill the packet.
    static constexpr std::size_t kHelloHeaderSize = 97;
    static constexpr std::size_t kMaxTokenSize = kMaxPacketSize - kHelloHeaderSize;

    // The kind, the connection and the counter in front of a sealed packet, and the tag of its seal after it.
    static constexpr std::size_t kSealedHeaderSize = 17;
    static constexpr std::size_t kTagSize = 16;
    static constexpr std::size_t kWelcomeSize = 20;

    // The sizes of the answers of the handshake, which are all smaller than the hello that causes them.
    static constexpr std::size_t kChallengeSize = 65;
    static constexpr std::size_t kAcceptSize = 65 + kWelcomeSize + kTagSize;
    static constexpr std::size_t kRefuseSize = 34;

    // The part of a connection packet that a seal leaves room for: its kind and its connection make the header of the sealed packet, and the counter and the tag join them.
    static constexpr std::size_t kConnectionHeaderSize = 9;
    static constexpr std::size_t kMaxConnectionPacketSize = kMaxPacketSize - (kSealedHeaderSize - kConnectionHeaderSize) - kTagSize;

    // The kind, the connection, the sequence, the acknowledged sequence and the bits of the 32 sequences before it, which open every packet of a connection.
    static constexpr std::size_t kDataHeaderSize = 17;

    static void writeHello(core::ByteWriter& writer, const Hello& hello);
    static void writeChallenge(core::ByteWriter& writer, const Challenge& challenge);
    static void writeAccept(core::ByteWriter& writer, const Accept& accept);
    static void writeRefuse(core::ByteWriter& writer, const Refuse& refuse);
    static void writeWelcome(core::ByteWriter& writer, const Welcome& welcome);

    // Writes the whole connection packet of a probe, which the cipher of the connection seals.
    static void writeProbe(core::ByteWriter& writer, std::uint64_t connection, const Probe& probe);
    static void writeSealedHeader(core::ByteWriter& writer, const Sealed& sealed);

    [[nodiscard]] static std::optional<Kind> readKind(std::span<const std::byte> packet) noexcept;

    // Answers the version and the ephemeral key of a hello of any version, which every version opens with, and the rest only for this version and a hello that fills the largest packet.
    [[nodiscard]] static std::optional<Hello> readHello(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Challenge> readChallenge(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Accept> readAccept(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Refuse> readRefuse(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Welcome> readWelcome(std::span<const std::byte> bytes) noexcept;
    [[nodiscard]] static std::optional<Probe> readProbe(std::span<const std::byte> packet) noexcept;
    [[nodiscard]] static std::optional<Sealed> readSealedHeader(std::span<const std::byte> packet) noexcept;

  private:
    static void writeArray(core::ByteWriter& writer, std::span<const std::uint8_t> bytes);
    static void readArray(core::ByteReader& reader, std::span<std::uint8_t> output);
};

} // namespace haylen::net
