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

// One WebTransport session over HTTP/3 on its own QUIC connection, of a client or of a server, in the draft that both sides speak. Each side first sends its settings on its control stream. The client waits for the settings of the server, opens the session with an extended CONNECT, and the session is open once the server answers 200. The server takes one session on the connection and opens it with its answer. Each side then opens any number of streams of the session, bidirectional or of its bytes alone, whose IDs are those of QUIC. The datagrams of the session travel as HTTP/3 datagrams, and a session closes with its capsule. The fields of HTTP/3 travel in QPACK without a dynamic table, so the streams of QPACK carry nothing that the connection reads.
class Http3Connection final : public QuicConnection::Listener {
  public:
    // What the session tells its owner, on the thread that pumps the connection.
    class Listener {
      public:
        virtual ~Listener() = default;

        // The session is ready, so both sides open streams.
        virtual void sessionOpened() = 0;

        // The other side opened a stream, which this side writes on too when it is bidirectional.
        virtual void streamOpened(std::int64_t stream, bool bidirectional) = 0;
        virtual void streamData(std::int64_t stream, std::span<const std::byte> data) = 0;

        // The other side ended its writing on a stream, whose bytes all arrived.
        virtual void streamFinished(std::int64_t stream) = 0;

        // The other side gave up its writing on a stream, or reads a stream no longer, with its application error code.
        virtual void streamReset(std::int64_t stream, std::uint32_t code) = 0;
        virtual void streamStopped(std::int64_t stream, std::uint32_t code) = 0;

        virtual void sessionDatagram(std::span<const std::byte> data) = 0;

        // The other side closed the open session, with its application error code, or 0, and its reason or a sentence.
        virtual void sessionClosed(std::uint32_t code, std::string_view reason) = 0;

        // The session did not open, or its connection was lost, with the sentence that says why. Nothing follows it.
        virtual void sessionFailed(std::string_view reason) = 0;
    };

    // The authority, the path and the headers of the request that opens the session of a client, such as `play.example.com:4433` and `/match?room=7`.
    struct Request {
        std::string authority;
        std::string path;
        std::vector<Qpack::Field> headers;
    };

    // The largest field section, frame of a control or request stream and capsule that the connection reads.
    static constexpr std::size_t kMaxFieldSectionSize = 16384;
    static constexpr std::uint64_t kMaxFrameSize = 65536;
    static constexpr std::uint64_t kMaxCapsuleSize = 65536;
    // The bytes that the streams of the session hold together while the session has not opened yet, since a stream of the other side may arrive before its answer or its request.
    static constexpr std::size_t kMaxEarlyBytes = QuicConnection::kStreamWindow;

    // Opens the session of a client. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<Http3Connection> connect(const QuicTls& tls, std::string_view serverName, const NetworkAddress& address, int port, Request request, Listener& listener);

    // Accepts the connection that the first datagram of a client starts, and answers none for a datagram that starts no connection. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<Http3Connection> accept(const QuicTls& tls, const NetworkAddress& address, int port, std::span<const std::byte> datagram, Listener& listener, QuicConnection::Routes& routes, const ngtcp2_cid* confirmed = nullptr);

    Http3Connection(const Http3Connection&) = delete;
    Http3Connection& operator=(const Http3Connection&) = delete;
    ~Http3Connection() override;

    [[nodiscard]] QuicConnection& getQuic() noexcept {
        return *quic;
    }

    // Opens a stream of the open session, and answers -1 while the other side allows no more.
    [[nodiscard]] std::int64_t openStream(bool bidirectional);

    // Writes bytes on a stream of the open session, ends the writing on one after its bytes, or gives up both of its directions. The bytes for a stream whose writing ended, such as one that the other side stopped, are dropped.
    void write(std::int64_t stream, std::span<const std::byte> data);
    void finish(std::int64_t stream);
    void reset(std::int64_t stream, std::uint32_t code);

    // Sends one datagram of the open session, which the network may lose.
    void writeDatagram(std::span<const std::byte> data);

    // The most bytes of a datagram of the session, or 0 while the session is not open.
    [[nodiscard]] std::uint64_t getMaxDatagramSize() const noexcept;

    // Closes the session with its capsule, the application error code and the reason, and then its connection, and tells the listener nothing more.
    void close(std::uint32_t code, std::string_view reason);

    void opened() override;
    void streamData(std::int64_t stream, std::span<const std::byte> data, bool finished) override;
    void streamReset(std::int64_t stream, std::uint64_t code) override;
    void streamStopped(std::int64_t stream, std::uint64_t code) override;
    void streamClosed(std::int64_t stream) override;
    void datagramReceived(std::span<const std::byte> data) override;
    void closed(std::string_view reason) override;

  private:
    enum class Role : std::uint8_t {
        Client,
        Server,
    };

    // Where the session stands: the client waits for the settings of the server and then for the answer to its request, and the server waits for the request.
    enum class Phase : std::uint8_t {
        Settings,
        Requesting,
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
        // What a stream of a session says before the session opens: its session, its end, the error code of its reset and whether it closed.
        std::uint64_t target = 0;
        bool finished = false;
        bool closed = false;
        std::optional<std::uint64_t> resetCode;
    };

    // The directions of a stream of the open session that still carry bytes.
    struct SessionStream {
        bool readable = false;
        bool writable = false;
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
    void openSession();
    void holdSessionStream(std::int64_t stream, Incoming& arrival, std::uint64_t target);
    void joinSessionStream(std::int64_t stream, Incoming& arrival);
    void hearSessionStream(std::int64_t stream, SessionStream& directions, std::span<const std::byte> data, bool finished);
    void checkOpen() const;
    void writeFrame(std::int64_t stream, std::uint64_t type, std::span<const std::byte> bytes, bool finish = false);
    void fail(std::uint64_t code, std::string_view reason);
    void end(std::uint32_t code, std::string_view reason);
    void lose(std::string_view reason);

    Role role;
    Listener& listener;
    std::unique_ptr<QuicConnection> quic;
    Request request;
    Phase phase = Phase::Settings;
    std::optional<Http3Wire::Draft> draft;
    std::int64_t session = -1;
    bool peerControl = false;
    std::map<std::int64_t, Incoming> incoming;
    std::map<std::int64_t, SessionStream> streams;
    std::size_t earlyBytes = 0;
    std::optional<Http3Wire::FrameReader> sessionFrames;
    WebTransportWire::CapsuleReader capsules{kMaxCapsuleSize};
    std::vector<Qpack::Field> fields;
    std::vector<std::byte> buffer;
    std::vector<std::byte> payload;
};

} // namespace haylen::net
