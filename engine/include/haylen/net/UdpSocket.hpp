#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// A UDP socket bound to an address and a port of this machine, which sends datagrams to any host and receives the datagrams that reach its port with the address of their sender. It throws `std::invalid_argument` for options it cannot use, binds in the background on the event loop of the job system it was given, and its signals fire on the thread that pumps it, which is the thread that polls that loop. After the closed event it drops its listeners.
// Browsers open no UDP socket, so in the browser build every socket fails with a sentence that says so and closes.
class UdpSocket final {
  public:
    enum class State : std::uint8_t {
        Binding,
        Open,
        Closed,
    };

    // The socket binds the address of `host`, such as `0.0.0.0` for every network of the machine or `127.0.0.1` for this machine alone, and the port of `port`, where 0 lets the system pick a free one. With `broadcast` it may send to the broadcast address of a network. A `receiveBuffer` asks the system to hold so many bytes of datagrams while nobody reads them, such as during a frame that took long, of which it may give less, and without one the system picks the size. The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access.
    struct Options {
        std::string host = "0.0.0.0";
        int port = 0;
        bool broadcast = false;
        std::optional<std::uint32_t> receiveBuffer{};
        std::string failureHint{};
    };

    // The receive buffer of a socket that serves many players, which holds what 60 of them send in a quarter of a second, the longest that a dedicated server catches up.
    static constexpr std::uint32_t kServerReceiveBuffer = 1024U * 1024U;

    // The largest datagram that UDP over IPv4 carries, which a send refuses to pass.
    static constexpr std::size_t kMaxDatagramSize = 65507;

    explicit UdpSocket(core::JobSystem& jobSystem, Options options = kDefaultOptions);
    ~UdpSocket();

    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // Sends one datagram to a host and a port, by number or by name, which the socket looks up first. A send that fails reports its sentence through `failed` and leaves the socket open, since UDP promises no delivery.
    void send(std::string_view host, int port, std::span<const std::uint8_t> bytes);

    // Ends the socket once the datagrams sent before the call left, such as the last packets of a protocol that tell the other side it ends, and still sends them when the app lets go of the socket right after. A socket closed while it binds never opens.
    void close();

    // Delivers the events that arrived since the last call, and returns whether it delivered an event or changed the state of the socket. A listener that fails keeps no other listener and no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Hands the system now what waits to be sent, as far as it takes it, instead of in the next turn of the event loop, which is a frame away. The network plugin calls it at the end of every frame.
    void flush();
    void dropListeners() noexcept;

    // Lets go of the socket at once, which the owner of the job system does before the job system ends, such as an engine that stops. The socket reports nothing after.
    void detach() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }
    [[nodiscard]] const std::string& getHost() const noexcept {
        return host;
    }

    // The port that the socket bound, which the system picked when the options asked for 0, and 0 until the socket opens.
    [[nodiscard]] int getPort() const noexcept {
        return port;
    }

    // The bytes sent that still waited to be sent at the last pump, plus the bytes sent since. It falls only when the socket pumps, so it holds still while the code of a frame reads it.
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept {
        return bufferedAmount;
    }

    core::Signal<> opened;

    // Fires for every datagram that reached the port, with the address and the port of its sender.
    core::Signal<std::span<const std::uint8_t>, std::string_view, int> received;
    core::Signal<const Failure&> failed;

    // Fires once when the socket is done: the app closed it, or it could not bind or receive.
    core::Signal<> closed;

  private:
    struct Binding;

    static const Options& kDefaultOptions;
    static constexpr int kMaxPort = 65535;
    static constexpr std::uint32_t kMaxReceiveBuffer = 1024U * 1024U * 1024U;

    // The datagrams that one read of the event loop takes at most, and the room of each one, which passes the largest datagram, so no datagram that reaches the port is too large to read.
    static constexpr int kReadBatch = 64;
    static constexpr int kReadSize = 65536;

    // The bound of the bytes that wait to be sent, which only an app that sends far faster than its network carries reaches.
    static constexpr std::size_t kMaxQueuedBytes = 64U * 1024U * 1024U;

    // The bytes that arrived and wait for a pump at most, past which the socket reads no more until it is pumped.
    static constexpr std::size_t kMaxHeldBytes = 4U * 1024U * 1024U;

    static void receive(const std::shared_ptr<Binding>& target);
    static void fail(Binding& target, const std::string& reason, Failure::Code code = Failure::Code::Failed);
    static void finish(Binding& target);

    std::string host;
    int port = 0;
    std::string failureHint;
    State state = State::Binding;
    std::shared_ptr<Binding> binding;
    std::size_t bufferedAmount = 0;
    bool closeRequested = false;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::UdpSocket::State> : EnumTable<haylen::net::UdpSocket::State> {
    static constexpr std::array<Entry, 3> kNames{{{"binding", Value::Binding}, {"open", Value::Open}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
