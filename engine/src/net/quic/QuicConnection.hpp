#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ngtcp2/ngtcp2.h>
#include <ngtcp2/ngtcp2_crypto.h>

#include "haylen/core/FunctionRef.hpp"
#include "net/NetworkAddress.hpp"
#include "net/quic/QuicTls.hpp"

namespace haylen::net {

// One QUIC connection of a client or of a server over ngtcp2, which reads the datagrams that its owner hands it and writes its packets through the function that its owner gives, such as the send of a UDP socket, so a server shares one socket among its connections. It runs on the thread that pumps its owner, measures time with the steady clock and keeps the bytes of its streams until the other side acknowledged them. It tells its listener what happened while it reads and while its timers expire, and its owner never destroys it inside a call of the listener.
class QuicConnection final {
  public:
    // What the connection tells its owner.
    class Listener {
      public:
        virtual ~Listener() = default;

        // The handshake completed, so the streams and the datagrams carry bytes.
        virtual void opened() = 0;

        // Bytes of a stream arrived in order, with the end of the stream once `finished`.
        virtual void streamData(std::int64_t stream, std::span<const std::byte> data, bool finished) = 0;

        // The other side gave up its writing on a stream with an error code, so the bytes that did not arrive yet never do.
        virtual void streamReset(std::int64_t stream, std::uint64_t code) = 0;

        // The other side reads a stream no longer, with an error code, so the bytes that wait for it are dropped.
        virtual void streamStopped(std::int64_t stream, std::uint64_t code) = 0;

        // The stream closed in both directions.
        virtual void streamClosed(std::int64_t stream) = 0;

        virtual void datagramReceived(std::span<const std::byte> data) = 0;

        // The connection ended without its owner asking, because the other side closed it, it stayed silent past its idle time or it failed, with the reason of the other side or a sentence.
        virtual void closed(std::string_view reason) = 0;
    };

    // The connection IDs that a server routes the datagrams of a connection by, which the connection adds and removes as it issues and retires them.
    class Routes {
      public:
        virtual ~Routes() = default;

        virtual void addRoute(std::span<const std::uint8_t> id, QuicConnection& connection) = 0;
        virtual void removeRoute(std::span<const std::uint8_t> id) = 0;
    };

    // Sends one packet to the host and the port of the other side.
    using Send = core::FunctionRef<void(std::string_view host, int port, std::span<const std::byte> packet)>;

    // The largest UDP payload that the connection sends, which every path of IPv4 and IPv6 carries, so no packet is cut and the room of a datagram stays the same.
    static constexpr std::size_t kMaxPacketSize = 1200;
    // The bytes that each stream and the whole connection take before the reader consumed them, and the streams that the other side may open.
    static constexpr std::uint64_t kStreamWindow = 1024U * 1024U;
    static constexpr std::uint64_t kConnectionWindow = 16U * 1024U * 1024U;
    static constexpr std::uint64_t kMaxStreams = 100;
    // The largest DATAGRAM frame that the connection takes.
    static constexpr std::uint64_t kMaxDatagramFrame = 65535;
    // The datagrams that wait for room in the congestion window, past which the oldest one is lost, as a datagram of the network would be.
    static constexpr std::size_t kMaxQueuedDatagrams = 256;
    // The packets that one flush writes at most, so a connection with much to send leaves the rest to the next frame.
    static constexpr int kMaxPacketsPerFlush = 256;

    // The length of the connection IDs that a server issues, which it reads the destination of a short header with.
    static constexpr std::size_t kServerIdSize = 18;

    // Opens a connection to the server at the address and the port, whose certificate names the server name. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<QuicConnection> connect(const QuicTls& tls, std::string_view serverName, const NetworkAddress& address, int port, Listener& listener);

    // Accepts the connection that the first datagram of a client starts, and answers none for a datagram that starts no connection. A client that confirmed its address through a Retry packet comes with the connection ID that it picked at first, which the token of the packet kept. Throws `std::runtime_error` when the TLS or QUIC cannot start.
    [[nodiscard]] static std::unique_ptr<QuicConnection> accept(const QuicTls& tls, const NetworkAddress& address, int port, std::span<const std::byte> datagram, Listener& listener, Routes& routes, const ngtcp2_cid* confirmed = nullptr);

    // Reads the version and the destination connection ID of a datagram, which a server routes it by, and answers whether the datagram holds them.
    [[nodiscard]] static bool readDestination(std::span<const std::byte> datagram, std::span<const std::uint8_t>& id);

    // The steady clock, an address and random bytes in the form that ngtcp2 takes, which the Retry packets of a server need too. The random bytes throw `std::runtime_error` when the system hands out none.
    [[nodiscard]] static ngtcp2_tstamp now() noexcept;
    static void writeAddress(const NetworkAddress& address, int port, ngtcp2_sockaddr_union& storage, ngtcp2_addr& target);
    static void fillRandom(std::span<std::uint8_t> bytes);

    QuicConnection(const QuicConnection&) = delete;
    QuicConnection& operator=(const QuicConnection&) = delete;
    ~QuicConnection();

    // Reads a datagram that the other side sent from the address and the port.
    void receive(const NetworkAddress& address, int port, std::span<const std::byte> datagram);

    // The work that the handshake of a client waits for to know whether the system trusts the certificate of the server, for a worker to run once, or none. The owner calls `resumeHandshake` after it, unless the connection is gone by then.
    [[nodiscard]] std::function<void()> takeTrustWork();
    void resumeHandshake();

    // Asks the other side for a sign of life after the seconds without a packet, so a connection in which nobody has anything to say lasts past its idle time, or never with 0.
    void setKeepAlive(float seconds) noexcept;

    // Runs the timers that expired, such as those that send again what the network lost, and writes every packet that waits, until the congestion window is full.
    void flush(Send send);

    // Opens a stream of this side, and answers -1 while the other side allows no more.
    [[nodiscard]] std::int64_t openStream(bool bidirectional);

    // Queues the bytes of a stream, with its end once `finish`.
    void writeStream(std::int64_t stream, std::span<const std::byte> data, bool finish = false);

    // Ends both directions of a stream with an application error code, which drops the bytes that wait for it.
    void resetStream(std::int64_t stream, std::uint64_t code);

    void writeDatagram(std::span<const std::byte> data);

    // The bytes written on the streams that have not left once yet.
    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept;

    // Ends the connection with an application error code and a reason, which the next flush sends, and tells the listener nothing more.
    void close(std::uint64_t code, std::string_view reason);

    [[nodiscard]] bool isOpen() const noexcept {
        return state == State::Open;
    }

    [[nodiscard]] bool isClosed() const noexcept {
        return state == State::Closed;
    }

    // Whether the client is known to receive at its address, since it came back with the token of a Retry packet or completed the handshake.
    [[nodiscard]] bool hasConfirmedAddress() const noexcept {
        return addressConfirmed;
    }

    // The numeric address that the packets go to.
    [[nodiscard]] const std::string& getRemoteHost() const noexcept {
        return remoteHost;
    }

    // The most bytes that one datagram of the other side takes, or 0 while the connection opens or when it takes none.
    [[nodiscard]] std::uint64_t getMaxDatagramSize() const noexcept;

    // The smoothed round trip in seconds and the share of the packets sent that the network lost.
    [[nodiscard]] double getRoundTrip() const noexcept;
    [[nodiscard]] float getLoss() const noexcept;

  private:
    enum class State : std::uint8_t {
        Handshaking,
        Open,
        Closing,
        Closed,
    };

    // The bytes that one block of a stream of this side holds.
    static constexpr std::size_t kBlockSize = 4096;
    using Block = std::array<std::byte, kBlockSize>;

    // The `size` bytes of a stream of this side from the `offset` of the first one, of which the first `sent` left once. QUIC reads the bytes of a packet that the network lost from where they were written, so they stay in blocks that never move until the other side acknowledged them, and an acknowledged block then takes later bytes.
    struct Outgoing {
        std::vector<std::unique_ptr<Block>> blocks;
        std::uint64_t offset = 0;
        std::size_t size = 0;
        std::size_t sent = 0;
        bool finish = false;
        bool finishSent = false;

        [[nodiscard]] bool isWaiting() const noexcept {
            return sent < size || (finish && !finishSent);
        }
    };

    // What an attempt to write a packet came to: nothing waits for one, a packet left, or the congestion window is full or the connection failed.
    enum class Step : std::uint8_t {
        Idle,
        Sent,
        Stopped,
    };

    // The type and the length of a DATAGRAM frame, and what a packet adds around it: a short header with the longest connection ID and packet number, and the tag of its encryption.
    static constexpr std::uint64_t kDatagramFrameOverhead = 3;
    static constexpr std::uint64_t kPacketOverhead = 1 + NGTCP2_MAX_CIDLEN + 4 + 16 + kDatagramFrameOverhead;

    QuicConnection(Listener& value, Routes* serverRoutes);

    [[nodiscard]] static ngtcp2_callbacks makeCallbacks(bool client);
    static void writeParameters(ngtcp2_transport_params& parameters);
    static void writeSettings(ngtcp2_settings& settings);

    void setPath(const NetworkAddress& address, int port);
    void start(const QuicTls& tls, std::string_view serverName, ngtcp2_conn* value);
    void addRoute(std::span<const std::uint8_t> id);
    void writePackets(Send send);
    [[nodiscard]] Step writeStreamPacket(Send send, ngtcp2_tstamp time);
    [[nodiscard]] Step writeDatagramPacket(Send send, ngtcp2_tstamp time);
    [[nodiscard]] Step writeControlPacket(Send send, ngtcp2_tstamp time);
    [[nodiscard]] Step finishPacket(Send send, ngtcp2_ssize written);
    void writeClose(Send send);
    void dropDatagram() noexcept;
    void deliver(Send send, std::span<const std::byte> bytes);
    void fail(int error);
    void end(std::string_view reason);

    static ngtcp2_conn* getConnection(ngtcp2_crypto_conn_ref* reference);
    static void random(std::uint8_t* destination, std::size_t size, const ngtcp2_rand_ctx* context);
    static int newConnectionId(ngtcp2_conn* conn, ngtcp2_cid* id, ngtcp2_stateless_reset_token* token, std::size_t size, void* user);
    static int removeConnectionId(ngtcp2_conn* conn, const ngtcp2_cid* id, void* user);
    static int handshakeCompleted(ngtcp2_conn* conn, void* user);
    static int receiveStreamData(ngtcp2_conn* conn, std::uint32_t flags, std::int64_t stream, std::uint64_t offset, const std::uint8_t* data, std::size_t size, void* user, void* streamUser);
    static int acknowledgeStreamData(ngtcp2_conn* conn, std::int64_t stream, std::uint64_t offset, std::uint64_t size, void* user, void* streamUser);
    static int closeStream(ngtcp2_conn* conn, std::uint32_t flags, std::int64_t stream, std::uint64_t received, std::uint64_t sent, void* user, void* streamUser);
    static int stopStreamBy(ngtcp2_conn* conn, std::int64_t stream, std::uint64_t code, void* user, void* streamUser);
    static int resetStreamBy(ngtcp2_conn* conn, std::int64_t stream, std::uint64_t finalSize, std::uint64_t code, void* user, void* streamUser);
    static int receiveDatagram(ngtcp2_conn* conn, std::uint32_t flags, const std::uint8_t* data, std::size_t size, void* user);

    Listener& listener;
    Routes* routes = nullptr;
    bool addressConfirmed = false;
    std::unique_ptr<ngtcp2_conn, decltype(&ngtcp2_conn_del)> connection{nullptr, &ngtcp2_conn_del};
    ngtcp2_crypto_conn_ref reference{};
    // Outlives the session, which asks it.
    varn::tls::TrustCheck trust;
    QuicTls::Session session{nullptr, nullptr};
    ngtcp2_path_storage path{};
    ngtcp2_ccerr closing{};
    State state = State::Handshaking;
    std::map<std::int64_t, Outgoing> outgoing;
    // The stream that wrote the last packet, after which the next one takes its turn.
    std::int64_t lastStream = -1;
    // Whether the next packet goes to a datagram, which a full congestion window keeps for the next flush.
    bool datagramTurn = false;
    // The datagrams that wait for room, in a ring whose buffers keep their memory.
    std::vector<std::vector<std::byte>> datagrams;
    std::size_t firstDatagram = 0;
    std::size_t datagramCount = 0;
    std::vector<std::byte> packet;
    std::string remoteHost;
    NetworkAddress remoteAddress;
    int remotePort = 0;
    std::string closingReason;
    bool reportsClose = true;
    // A close of the open connection first sends what its streams hold, such as the capsule that closes a session.
    bool flushesBeforeClose = false;
    std::vector<std::vector<std::uint8_t>> issuedIds;
};

} // namespace haylen::net
