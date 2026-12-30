#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"
#include "net/NetworkAddress.hpp"
#include "net/quic/Http3Connection.hpp"
#include "net/quic/QuicTls.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// The WebTransport client of the platforms that open UDP sockets, which the plugin `haylen.net.quic` provides as `haylen.platform.WebTransports`. Each session runs on a QUIC connection of its own over a UDP socket of its own, in the newest draft of WebTransport over HTTP/3 that its server speaks. The plugin pumps the client at the start of every frame, which reads what arrived, runs the timers of QUIC, sends what waits and then reports the events of each connection, so a listener that releases its connection never ends it inside a call of QUIC, and flushes it at the end of every frame, so what the frame wrote leaves in the same frame.
class QuicWebTransports final : public platform::WebTransportsProvider {
  public:
    // The seconds between two reports of the round trip of a session.
    static constexpr std::chrono::seconds kMeasureInterval{1};

    QuicWebTransports();
    ~QuicWebTransports() override;

    QuicWebTransports(const QuicWebTransports&) = delete;
    QuicWebTransports& operator=(const QuicWebTransports&) = delete;

    // Takes the job system whose event loop the sockets run on, once the engine started. The failure hint ends the sentence of every failure of a socket, such as what the project of the app lacks for network access.
    void attach(core::JobSystem& jobSystem, std::string hint);

    // The session connects after the call returns, so an address or a hash that it cannot use reports the failure and the end of the session through its events.
    [[nodiscard]] platform::WebTransportConnectionClient open(const platform::WebTransportsClient::Request& request, HaylenCallback events) override;

    // Reads, sends and reports what every connection has, ends the connections that were released once their close left, and returns whether a connection reported an event. A listener that fails keeps no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Sends what the connections wrote since the last pump.
    void flush();

    // Lets go of every connection at once, which the plugin does when the engine stops, before the job system of the sockets ends.
    void detach() noexcept;

  private:
    // One session, which reports its events through the callback of the one who opened it and ends once that one releases it and its close left.
    class Connection final : public platform::WebTransportConnectionProvider, public Http3Connection::Listener {
      public:
        Connection(QuicWebTransports& owner, HaylenCallback events);
        ~Connection() override;

        Connection(const Connection&) = delete;
        Connection& operator=(const Connection&) = delete;

        void start(const platform::WebTransportsClient::Request& request);
        bool pump();
        void flush();
        void detach() noexcept;

        [[nodiscard]] bool isFinished() const noexcept {
            return finished;
        }

        [[nodiscard]] std::int64_t openStream(const platform::WebTransportConnectionClient::StreamOptions& options) override;
        void write(std::int64_t stream, std::span<const std::byte> data) override;
        void finishStream(std::int64_t stream) override;
        void resetStream(std::int64_t stream, std::uint32_t errorCode) override;
        void sendDatagram(std::span<const std::byte> data) override;
        [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override;
        void close(std::uint32_t errorCode, std::string_view reason) noexcept override;
        void release() noexcept override;

        void sessionOpened() override;
        void streamOpened(std::int64_t stream, bool bidirectional) override;
        void streamData(std::int64_t stream, std::span<const std::byte> data) override;
        void streamFinished(std::int64_t stream) override;
        void streamReset(std::int64_t stream, std::uint32_t code) override;
        void streamStopped(std::int64_t stream, std::uint32_t code) override;
        void sessionDatagram(std::span<const std::byte> data) override;
        void sessionClosed(std::uint32_t code, std::string_view reason) override;
        void sessionFailed(std::string_view reason) override;

      private:
        enum class State : std::uint8_t {
            Resolving,
            Binding,
            Connecting,
            Open,
            Ended,
        };

        // The server of an address, its name or address for TLS, its port and the request that opens the session.
        struct Target {
            std::string host;
            int port = 0;
            Http3Connection::Request request;
        };

        // An event that waits for the end of the calls of QUIC, whose bytes and text lie in the bytes of its events.
        struct Pending {
            platform::WebTransportsClient::EventKind kind{};
            std::int64_t stream = -1;
            bool bidirectional = false;
            std::uint32_t closeCode = 0;
            std::uint32_t maxDatagramSize = 0;
            double roundTrip = 0.0;
            std::size_t offset = 0;
            std::size_t size = 0;
            // Whether the stream of the event was given up while the event waited.
            bool dropped = false;
        };

        struct Events {
            std::vector<Pending> list{};
            std::vector<std::byte> bytes{};
        };

        static constexpr int kDefaultPort = 443;
        static constexpr int kMaxPort = 65535;

        [[nodiscard]] static Target readUrl(std::string_view url);
        [[nodiscard]] static int readPort(std::string_view text, std::string_view url);

        void resolve();
        void hearResolved(bool found, const std::vector<std::string>& addresses);
        void bind(const NetworkAddress& address);
        void connect();
        void receive(std::span<const std::uint8_t> bytes, std::string_view host, int port);
        void send(std::string_view host, int port, std::span<const std::byte> packet);
        void checkTrust();
        void measure();

        // Whether the session is open. Throws `std::logic_error` for one that has not opened yet, while the calls of one that ended do nothing, since its close already waits for its listener.
        [[nodiscard]] bool canWrite() const;
        void add(const Pending& event, std::span<const std::byte> data);
        void fail(std::string_view reason);
        bool deliver();

        QuicWebTransports& transports;
        core::ContractCallback listener;
        core::LifetimeSource lifetime;

        // Why the socket failed last, which ends the session once the socket ends.
        std::string socketFailure = "The UDP socket of the WebTransport session closed.";
        State state = State::Resolving;
        Target target;
        NetworkAddress address;
        float keepAlive = 0.0F;
        std::unique_ptr<QuicTls> tls;
        std::unique_ptr<UdpSocket> socket;
        std::unique_ptr<Http3Connection> http;
        std::chrono::steady_clock::time_point nextMeasure;
        Events waiting;
        Events delivering;
        bool silenced = false;
        bool released = false;
        bool finished = false;
    };

    core::JobSystem* jobs = nullptr;
    std::string failureHint;
    std::vector<std::unique_ptr<Connection>> connections;
};

} // namespace haylen::net
