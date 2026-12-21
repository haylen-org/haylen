#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace haylen::net {

// The wire forms of HTTP/3 that WebTransport needs, which the engine writes on QUIC itself: the frames of the control stream and of the request streams, the types of the unidirectional streams, the settings of a connection with the ones of every draft of WebTransport that the engine speaks, and the error codes of HTTP/3. Every reader treats its bytes as hostile.
class Http3Wire final {
  public:
    // Bytes that a reader refuses, which close the connection with the error code of HTTP/3 that `getCode` gives. The problem is a value for the code that checks it.
    class Error final : public std::invalid_argument {
      public:
        enum class Problem : std::uint8_t {
            Frame,
            FrameSize,
            Reserved,
            Settings,
            Goaway,
        };

        explicit Error(Problem value);

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

        [[nodiscard]] std::uint64_t getCode() const noexcept;

      private:
        Problem problem;
    };

    // A frame, whose payload stays valid until its reader changes.
    struct Frame {
        std::uint64_t type = 0;
        std::span<const std::byte> payload;
    };

    // The drafts of WebTransport over HTTP/3 that the engine speaks, which a connection picks from what the other side announces.
    enum class Draft : std::uint8_t {
        Draft02,
        Draft07,
        Draft17,
    };

    // The settings of a connection that the engine reads, with the defaults of a peer that leaves one out. A peer of draft 17 announces `webTransportEnabled`, one of draft 07 a number of sessions above 0 and one of draft 02 `enableWebTransport`.
    struct Settings {
        std::uint64_t qpackMaxTableCapacity = 0;
        std::uint64_t qpackBlockedStreams = 0;
        std::optional<std::uint64_t> maxFieldSectionSize;
        bool enableConnectProtocol = false;
        bool datagrams = false;
        bool webTransportEnabled = false;
        std::uint64_t webTransportMaxSessions = 0;
        bool enableWebTransport = false;
        std::uint64_t webTransportMaxStreamsUnidirectional = 0;
        std::uint64_t webTransportMaxStreamsBidirectional = 0;
        std::uint64_t webTransportMaxData = 0;
    };

    // Finds the frames of a stream in the bytes that arrive in pieces of any size, and keeps its memory once it holds the largest frame.
    class FrameReader final {
      public:
        explicit FrameReader(std::uint64_t value) noexcept : maxFrameSize(value) {}

        // Adds the bytes that arrived, which moves the bytes of the frames found before.
        void append(std::span<const std::byte> data);

        // Finds the next whole frame and returns `false` while the stream holds none. Throws `Error` for a frame larger than the largest one or of a type that HTTP/3 reserves.
        [[nodiscard]] bool next(Frame& frame);

      private:
        std::vector<std::byte> bytes;
        std::size_t start = 0;
        std::uint64_t maxFrameSize = 0;
    };

    static constexpr std::uint64_t kDataFrame = 0x00;
    static constexpr std::uint64_t kHeadersFrame = 0x01;
    static constexpr std::uint64_t kSettingsFrame = 0x04;
    static constexpr std::uint64_t kGoawayFrame = 0x07;

    static constexpr std::uint64_t kControlStream = 0x00;
    static constexpr std::uint64_t kQpackEncoderStream = 0x02;
    static constexpr std::uint64_t kQpackDecoderStream = 0x03;

    static constexpr std::uint64_t kQpackMaxTableCapacity = 0x01;
    static constexpr std::uint64_t kMaxFieldSectionSize = 0x06;
    static constexpr std::uint64_t kQpackBlockedStreams = 0x07;
    static constexpr std::uint64_t kEnableConnectProtocol = 0x08;
    static constexpr std::uint64_t kH3Datagram = 0x33;
    static constexpr std::uint64_t kWebTransportEnabled = 0x20B8933B;
    static constexpr std::uint64_t kWebTransportMaxSessions = 0xC671706A;
    static constexpr std::uint64_t kEnableWebTransport = 0x2B603742;
    static constexpr std::uint64_t kWebTransportInitialMaxStreamsUnidirectional = 0x2B64;
    static constexpr std::uint64_t kWebTransportInitialMaxStreamsBidirectional = 0x2B65;
    static constexpr std::uint64_t kWebTransportInitialMaxData = 0x2B61;

    static constexpr std::uint64_t kNoError = 0x100;
    static constexpr std::uint64_t kGeneralProtocolError = 0x101;
    static constexpr std::uint64_t kInternalError = 0x102;
    static constexpr std::uint64_t kStreamCreationError = 0x103;
    static constexpr std::uint64_t kClosedCriticalStream = 0x104;
    static constexpr std::uint64_t kFrameUnexpected = 0x105;
    static constexpr std::uint64_t kFrameError = 0x106;
    static constexpr std::uint64_t kExcessiveLoad = 0x107;
    static constexpr std::uint64_t kIdError = 0x108;
    static constexpr std::uint64_t kSettingsError = 0x109;
    static constexpr std::uint64_t kMissingSettings = 0x10A;
    static constexpr std::uint64_t kRequestRejected = 0x10B;
    static constexpr std::uint64_t kRequestCancelled = 0x10C;
    static constexpr std::uint64_t kMessageError = 0x10E;
    static constexpr std::uint64_t kConnectError = 0x10F;
    static constexpr std::uint64_t kDatagramError = 0x33;

    static void writeFrame(std::vector<std::byte>& output, std::uint64_t type, std::span<const std::byte> payload);

    // Writes the type that starts a unidirectional stream that this side opens.
    static void writeStreamType(std::vector<std::byte>& output, std::uint64_t type);

    // Writes the frame of the settings of the engine: no dynamic table of QPACK, the extended CONNECT, HTTP/3 datagrams and the markers of every draft of WebTransport, with the streams and the data that a session takes at first.
    static void writeSettings(std::vector<std::byte>& output, const Settings& settings);

    // Reads the payload of the frame of the settings of the other side, ignoring the settings it does not know, and throws `Error` for a setting that repeats, one of HTTP/2 or a value that a setting does not take.
    [[nodiscard]] static Settings readSettings(std::span<const std::byte> payload);

    static void writeGoaway(std::vector<std::byte>& output, std::uint64_t id);

    // Reads the stream or push ID of a frame that ends the connection, and throws `Error` for a payload that holds other than one integer.
    [[nodiscard]] static std::uint64_t readGoaway(std::span<const std::byte> payload);

    // The draft that a connection speaks with a peer that announced these settings, the newest that both sides speak, of which draft 17 needs `RESET_STREAM_AT` of QUIC on the connection, or none for a peer without WebTransport, the extended CONNECT or datagrams.
    [[nodiscard]] static std::optional<Draft> chooseDraft(const Settings& peer, bool resetStreamAt) noexcept;

  private:
    [[nodiscard]] static bool isReserved(std::uint64_t type) noexcept;
    [[nodiscard]] static bool readFlag(std::uint64_t value);
    static void writeSetting(std::vector<std::byte>& payload, std::uint64_t id, std::uint64_t value);
};

} // namespace haylen::net
