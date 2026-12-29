#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/platform/SocketsClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class SocketTransport;

// A TCP connection to a host and a port, with TLS when its options ask for it, which throws `std::invalid_argument` for a host, a port or options it cannot use. It connects in the background on the event loop of the job system it was given, or through the service `haylen.platform.Sockets` that its options name, and its signals fire on the thread that pumps it, which is the thread that polls that loop. After the closed event it drops its listeners.
// Browsers open no TCP connection, so in the browser build every socket fails with a sentence that says so and closes.
class Socket final {
  public:
    enum class State : std::uint8_t {
        Connecting,
        Open,
        Closed,
    };

    // A plain connection carries the bytes as they are. With TLS the socket encrypts the connection and checks the certificate of the server against the roots of the system and its name against the host, which only a test against a server of its own skips with TLS without verification.
    enum class Security : std::uint8_t {
        Plain,
        Tls,
        TlsUnverified,
    };

    // An attempt that does not open within the connect timeout, above 0 and at most 3600 seconds, fails, and the timeout bounds the lookup of the host, the connection and the TLS handshake together. Without delay the socket sends small writes at once instead of gathering them. The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access. The platform sockets are the service of a platform whose apps open no connection of their own, such as a console, which the socket connects through when it is present.
    struct Options {
        Security security = Security::Plain;
        float connectTimeout = 10.0F;
        bool noDelay = false;
        std::string failureHint{};
        platform::SocketsClient platformSockets{};
    };

    Socket(core::JobSystem& jobSystem, std::string host, int port, Options options = kDefaultOptions);
    ~Socket();

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    void send(std::span<const std::uint8_t> bytes);

    // Ends the sending side once the bytes sent before are written, so the server reads the end of the stream, while the socket goes on receiving until the server ends its side.
    void shutdownSend();

    // Ends the connection at once, without waiting for the bytes that were not written yet. A socket closed while it connects never opens.
    void close();

    // Delivers the events that arrived since the last call, and returns whether it delivered an event or changed the state of the socket. A listener that fails keeps no other listener and no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Hands the system now what waits to be sent, as far as it takes it, instead of in the next turn of the event loop, which is a frame away. The network plugin calls it at the end of every frame.
    void flush();
    void dropListeners() noexcept;

    // Lets go of the connection at once, which the owner of the job system does before the job system ends, such as an engine that stops. The socket reports nothing after.
    void detach() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }
    [[nodiscard]] const std::string& getHost() const noexcept {
        return host;
    }
    [[nodiscard]] int getPort() const noexcept {
        return port;
    }

    // The bytes sent that still waited to be written to the network at the last pump, plus the bytes sent since. It falls only when the socket pumps, so it holds still while the code of a frame reads it.
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept {
        return bufferedAmount;
    }

    core::Signal<> opened;
    core::Signal<std::span<const std::uint8_t>> received;
    core::Signal<const Failure&> failed;

    // Fires when the server ends its sending side, after the last bytes it sent, while the socket can still send until it closes.
    core::Signal<> ended;

    // Fires once when the socket is done: the app closed it, both sides ended or the connection failed.
    core::Signal<> closed;

  private:
    struct Inbox;

    static const Options& kDefaultOptions;
    static constexpr float kMaxConnectTimeout = 3600.0F;
    static constexpr int kMaxPort = 65535;

    void requireOpen() const;

    std::string host;
    int port = 0;
    std::string failureHint;
    State state = State::Connecting;
    std::shared_ptr<Inbox> inbox;
    std::unique_ptr<SocketTransport> transport;
    std::size_t bufferedAmount = 0;
    bool closeRequested = false;
    bool sendEnded = false;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::Socket::State> : EnumTable<haylen::net::Socket::State> {
    static constexpr std::array<Entry, 3> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::net::Socket::Security> : EnumTable<haylen::net::Socket::Security> {
    static constexpr std::array<Entry, 3> kNames{{{"plain", Value::Plain}, {"tls", Value::Tls}, {"tlsUnverified", Value::TlsUnverified}}};
};

} // namespace haylen::core
