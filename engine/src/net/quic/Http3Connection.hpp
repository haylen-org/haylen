#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/quic/Http3Wire.hpp"
#include "net/quic/Qpack.hpp"
#include "net/quic/QuicConnection.hpp"
#include "net/quic/WebTransportWire.hpp"

namespace haylen::net {

// One WebTransport session over HTTP/3 on its own QUIC connection, of a client or of a server, in the draft that both sides speak. Each side first sends its settings on its control stream. The client waits for the settings of the server, opens the session with an extended CONNECT and, once the server answers 200, opens the two bidirectional streams of the session, the first for the ordered bytes and the second for the unordered ones. The server takes one session on the connection and opens it once both streams arrived. The datagrams of the session travel as HTTP/3 datagrams, and a session closes with its capsule. The fields of HTTP/3 travel in QPACK without a dynamic table, so the streams of QPACK carry nothing that the connection reads.
class Http3Connection final : public QuicConnection::Listener {
  public:
    enum class Stream : std::uint8_t {
        Ordered,
        Unordered,
    };

    // What the session tells its owner, on the thread that pumps the connection.
    class Listener {
      public:
        virtual ~Listener() = default;

        // The session is ready and both of its streams opened.
        virtual void sessionOpened() = 0;

        virtual void sessionData(Stream stream, std::span<const std::byte> data) = 0;
        virtual void sessionDatagram(std::span<const std::byte> data) = 0;

        // The session ended without its owner asking, with the reason of the other side or a sentence.
        virtual void sessionClosed(std::string_view reason) = 0;
    };

    // The authority and the path of the request that opens the session of a client, such as "play.example.com:4433" and "/match?room=7".
    struct Request {
        std::string authority;
        std::string path;
    };

    // The largest field section, frame of a control or request stream and capsule that the connection reads.
    static constexpr std::size_t kMaxFieldSectionSize = 16384;
    static constexpr std::uint64_t kMaxFrameSize = 65536;
    static constexpr std::uint64_t kMaxCapsuleSize = 65536;
    // The bytes that a stream of a session holds while the other stream of the session has not arrived yet.
    static constexpr std::size_t kMaxEarlyBytes = QuicConnection::kStreamWindow;

    // Opens the session of a client. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<Http3Connection> connect(const QuicTls& tls, std::string_view serverName, const QuicAddress& address, int port, Request request, Listener& listener);

    // Accepts the connection that the first datagram of a client starts, and answers none for a datagram that starts no connection. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<Http3Connection> accept(const QuicTls& tls, const QuicAddress& address, int port, std::span<const std::byte> datagram, Listener& listener, QuicConnection::Routes& routes);

    Http3Connection(const Http3Connection&) = delete;
    Http3Connection& operator=(const Http3Connection&) = delete;
    ~Http3Connection() override;

    [[nodiscard]] QuicConnection& getQuic() noexcept {
        return *quic;
    }

    // Writes bytes on a stream of the open session.
    void write(Stream stream, std::span<const std::byte> data);

    // Sends one datagram of the open session, which the network may lose.
    void writeDatagram(std::span<const std::byte> data);

    // The most bytes of a datagram of the session, or 0 while the session is not open.
    [[nodiscard]] std::uint64_t getMaxDatagramSize() const noexcept;

    // Closes the session with its capsule, the application error code and the reason, and then its connection, and tells the listener nothing more.
    void close(std::uint32_t code, std::string_view reason);

    void opened() override;
    void streamData(std::int64_t stream, std::span<const std::byte> data, bool finished) override;
    void streamClosed(std::int64_t stream) override;
    void datagramReceived(std::span<const std::byte> data) override;
    void closed(std::string_view reason) override;

  private:
    enum class Role : std::uint8_t {
        Client,
        Server,
    };

    // Where the session stands: the client waits for the settings of the server and then for the answer to its request, the server waits for the request and then for the streams of the session.
    enum class Phase : std::uint8_t {
        Settings,
        Requesting,
        Streams,
        Open,
        Ended,
    };

    // A stream that the other side opened, whose first bytes say what it is: the control stream, a stream that HTTP/3 reads whole, such as the request of a session, a stream of a session, or a stream that the connection skips, such as those of QPACK and of push.
    struct Incoming {
        enum class Kind : std::uint8_t {
            Unknown,
            Control,
            Request,
            Session,
            Skipped,
        };

        Kind kind = Kind::Unknown;
        std::vector<std::byte> early;
        std::optional<Http3Wire::FrameReader> frames;
        bool sawSettings = false;
    };

    // The fields of a request that opens a session and of the answer of a server, which the connection checks by name.
    struct Fields {
        std::string_view method;
        std::string_view protocol;
        std::string_view scheme;
        std::string_view authority;
        std::string_view path;
        std::string_view status;
        bool draft02 = false;
    };

    Http3Connection(Role value, Listener& owner);

    [[nodiscard]] static bool isUnidirectional(std::int64_t stream) noexcept;
    [[nodiscard]] static bool isLocal(std::int64_t stream, Role side) noexcept;
    [[nodiscard]] static Fields readFields(const std::vector<Qpack::Field>& section) noexcept;

    void readIncoming(std::int64_t stream, Incoming& arrival, std::span<const std::byte> data);
    void identify(std::int64_t stream, Incoming& arrival);
    void readControl(Incoming& arrival);
    void readRequest(std::int64_t stream, Http3Wire::FrameReader& frames);
    void readResponse(Http3Wire::FrameReader& frames);
    void readCapsules(std::span<const std::byte> data);
    void answerRequest(std::int64_t stream, std::span<const std::byte> section);
    void sendRequest();
    void openSessionStreams();
    void joinSessionStream(std::int64_t stream, Incoming& arrival, std::uint64_t target);
    void writeFrame(std::int64_t stream, std::uint64_t type, std::span<const std::byte> bytes, bool finish = false);
    void fail(std::uint64_t code, std::string_view reason);
    void end(std::string_view reason);

    Role role;
    Listener& listener;
    std::unique_ptr<QuicConnection> quic;
    Request request;
    Phase phase = Phase::Settings;
    std::optional<Http3Wire::Draft> draft;
    std::int64_t session = -1;
    std::int64_t orderedStream = -1;
    std::int64_t unorderedStream = -1;
    bool peerControl = false;
    std::map<std::int64_t, Incoming> incoming;
    std::optional<Http3Wire::FrameReader> sessionFrames;
    WebTransportWire::CapsuleReader capsules{kMaxCapsuleSize};
    std::vector<Qpack::Field> fields;
    std::vector<std::byte> buffer;
    std::vector<std::byte> payload;
};

} // namespace haylen::net
