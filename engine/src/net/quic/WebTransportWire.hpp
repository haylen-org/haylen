#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace haylen::net {

// The wire forms of WebTransport over HTTP/3, which the engine writes on top of HTTP/3 itself: the headers that open the streams of a session, the HTTP/3 datagrams of RFC 9297, whose quarter stream ID names the session, the capsules of the stream of the session, which close and drain it, and the application error codes of a session within the error codes of HTTP/3. A session is the stream ID of the request that opened it, a bidirectional stream that the client opened. Every reader treats its bytes as hostile.
class WebTransportWire final {
  public:
    // Bytes that a reader refuses. The problem is a value for the code that checks it, and the session closes.
    class Error final : public std::invalid_argument {
      public:
        enum class Problem : std::uint8_t {
            Session,
            Datagram,
            CapsuleSize,
            Close,
        };

        Error(Problem value, std::uint64_t size, std::uint64_t maxSize);

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

      private:
        [[nodiscard]] static std::string describe(Problem value, std::uint64_t size, std::uint64_t maxSize);

        Problem problem;
    };

    enum class StreamKind : std::uint8_t {
        Unidirectional,
        Bidirectional,
    };

    // What the first bytes of a stream that the other side opened say: a stream of a WebTransport session with the bytes its header took, or a stream that HTTP/3 reads whole.
    struct StreamHeader {
        bool webTransport = false;
        std::uint64_t session = 0;
        std::size_t size = 0;
    };

    // A datagram, whose payload stays valid as long as the bytes it was read from.
    struct Datagram {
        std::uint64_t session = 0;
        std::span<const std::byte> payload;
    };

    // A capsule, whose payload stays valid until its reader changes.
    struct Capsule {
        std::uint64_t type = 0;
        std::span<const std::byte> payload;
    };

    // Why a session closed: the application error code and a reason of UTF-8 text.
    struct Close {
        std::uint32_t code = 0;
        std::string reason;
    };

    // Finds the capsules of the stream of a session in the bytes that arrive in pieces of any size, and keeps its memory once it holds the largest capsule.
    class CapsuleReader final {
      public:
        explicit CapsuleReader(std::uint64_t value) noexcept : maxCapsuleSize(value) {}

        // Adds the bytes that arrived, which moves the bytes of the capsules found before.
        void append(std::span<const std::byte> data);

        // Finds the next whole capsule and returns `false` while the stream holds none. Throws `Error` for a capsule larger than the largest one.
        [[nodiscard]] bool next(Capsule& capsule);

      private:
        std::vector<std::byte> bytes;
        std::size_t start = 0;
        std::uint64_t maxCapsuleSize = 0;
    };

    static constexpr std::uint64_t kUnidirectionalStreamType = 0x54;
    static constexpr std::uint64_t kBidirectionalSignal = 0x41;
    static constexpr std::uint64_t kDatagramCapsule = 0x00;
    static constexpr std::uint64_t kCloseSessionCapsule = 0x2843;
    static constexpr std::uint64_t kDrainSessionCapsule = 0x78AE;
    static constexpr std::size_t kMaxCloseReason = 1024;
    // The error codes of HTTP/3 that carry the application error codes of WebTransport, in which every 31st code is left for greasing.
    static constexpr std::uint64_t kFirstApplicationError = 0x52E4A40FA8DB;
    static constexpr std::uint64_t kLastApplicationError = 0x52E5AC983162;

    // Writes the header of a stream of a session: its type on a unidirectional stream, or its signal on a bidirectional one, and the session.
    static void writeStreamHeader(std::vector<std::byte>& output, StreamKind kind, std::uint64_t session);

    // Reads the header at the start of a stream that the other side opened, and returns `false` while its bytes have not all arrived. Throws `Error` for a session that no client request can be.
    [[nodiscard]] static bool readStreamHeader(std::span<const std::byte> bytes, StreamKind kind, StreamHeader& header);

    static void writeDatagram(std::vector<std::byte>& output, std::uint64_t session, std::span<const std::byte> payload);

    // Throws `Error` for a datagram without a whole quarter stream ID or with one that no stream can have.
    [[nodiscard]] static Datagram readDatagram(std::span<const std::byte> datagram);

    static void writeCapsule(std::vector<std::byte>& output, std::uint64_t type, std::span<const std::byte> payload);

    // Writes the capsule that closes a session, with the reason cut to its first 1024 bytes at the start of a UTF-8 character.
    static void writeClose(std::vector<std::byte>& output, const Close& close);

    // Reads the payload of the capsule that closes a session, and throws `Error` for one without its code or with a longer reason.
    [[nodiscard]] static Close readClose(std::span<const std::byte> payload);

    [[nodiscard]] static std::uint64_t toHttp3Error(std::uint32_t code) noexcept;

    // The application error code that an error code of HTTP/3 carries, or none for a code outside the range of WebTransport or one left for greasing.
    [[nodiscard]] static std::optional<std::uint32_t> fromHttp3Error(std::uint64_t code) noexcept;

  private:
    [[nodiscard]] static bool isSession(std::uint64_t session) noexcept;
};

} // namespace haylen::net
