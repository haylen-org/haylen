#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/platform/WebSocketsClient.hpp"

namespace haylen::core {
class FailureList;
class JobSystem;
} // namespace haylen::core

namespace haylen::net {

class WebSocketPeer;
class WebSocketTransport;

// A WebSocket client connection to a `ws://` or `wss://` address, which throws `std::invalid_argument` for an address it cannot read. It connects in the background, and its signals fire on the thread that pumps it, which is the thread that polls the event loop of the job system it was given. After the close event it drops its listeners.
// The socket runs its connection on that event loop and checks certificates against the roots of the system, unless the platform provides `haylen.platform.WebSockets`, such as the browser, whose WebSocket of the page it connects through. Reconnection works the same way on both.
class WebSocket final : public std::enable_shared_from_this<WebSocket> {
  public:
    // Reconnecting waits between a lost connection or a failed attempt and the next attempt.
    enum class State : std::uint8_t {
        Connecting,
        Open,
        Closing,
        Closed,
        Reconnecting,
    };

    // Reconnects when the connection drops or an attempt fails, until the app closes the socket. The first attempt waits the initial delay, every further attempt waits the multiplier times longer up to the maximum delay, and jitter shortens each wait by up to that fraction at random, so many clients never retry in step. The socket gives up and closes after the maximum attempts in a row, or never when it is zero.
    struct Reconnect {
        bool enabled = false;
        float initialDelay = 0.5F;
        float maxDelay = 30.0F;
        float multiplier = 2.0F;
        float jitter = 0.5F;
        int maxAttempts = 0;
    };

    // Returns the current time in seconds, which tests replace to drive the delays. Without one, the socket reads the steady clock.
    using Clock = std::function<double()>;

    // A connection on the event loop refuses a message of the server larger than the maximum size in bytes, at most 2147483647, and closes the connection with status 1009. An attempt that does not open within the connect timeout, above 0 and at most 3600 seconds, fails on every platform, and on the event loop it also bounds the connection, the TLS handshake and the upgrade request. The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access. On the event loop a connection that the platform blocked, such as one that Local Network Protection of Android drops, fails at once with the reason of the platform instead of at its timeout.
    struct Options {
        std::vector<std::string> protocols{};
        std::size_t maxMessageSize = 16U * 1024U * 1024U;
        float connectTimeout = 10.0F;

        // The seconds of silence after which the socket pings the server, or 0 for a socket that waits for the system to notice. A server that leaves the ping without an answer for as long again, at most `kAnswerTime`, counts as lost. A phone that changes its network leaves connections behind that nothing ends for many minutes. The WebSockets of a platform, such as the page of a browser, send no pings, so their connections stay with the platform.
        float keepAlive = 10.0F;
        Reconnect reconnect{};
        std::string failureHint{};
        Clock clock{};
        std::uint64_t seed = 0;

        // The service `haylen.platform.WebSockets` of a platform whose apps open no connection of their own, such as the page of a browser, which the socket connects through. Without it, the socket connects on the event loop of the job system.
        platform::WebSocketsClient platformWebSockets{};
    };

    WebSocket(core::JobSystem& jobSystem, std::string address, Options options = kDefaultOptions);
    ~WebSocket();

    WebSocket(const WebSocket&) = delete;
    WebSocket& operator=(const WebSocket&) = delete;

    // Returns `connecting`, `open`, `closing`, `closed` or `reconnecting`.
    [[nodiscard]] static std::string_view stateName(State value) noexcept;

    // Throws `std::invalid_argument` for delays, a multiplier, a jitter or attempts out of their ranges.
    static void checkReconnect(const Reconnect& settings);

    // The seconds before the attempt of the number, which the random share from 0 to 1 shortens by the jitter.
    [[nodiscard]] static float getWait(const Reconnect& settings, int number, float share) noexcept;

    // Returns the wait before the attempt, which counts from one, before jitter shortens it.
    [[nodiscard]] static float getBackoff(const Reconnect& settings, int number) noexcept;

    void send(std::string_view text);
    void sendBinary(std::span<const std::uint8_t> bytes);

    // Sends a ping frame with a payload of at most 125 bytes, which the server answers with a pong that `ponged` reports. Browsers cannot send ping frames, so a socket that connects through the WebSockets of the platform throws `core::ContractError` with `unsupported`.
    void ping(std::string_view payload = {});

    // Makes the peer of a client of a session over this socket, which a shared pointer holds, so a `WebSocketServer`, or a server of another language that speaks its form, reaches the app as the other players of a match do. Every message of the socket then reaches the peer instead of `received`, and the peer joins the server once its welcome arrives, with the ID of the welcome as its local player, which is 0 before. The peer leaves when the connection ends and keeps the socket alive, and releasing it closes the socket. The client speaks first, so the app may add it whenever the socket carries nothing else. A socket that reconnects brings its peer back: it leaves with each connection that ends and joins again with the next one, as the same player while the server holds its place and as a new one after that. Throws `std::logic_error` for a second peer, and a failure of the code `notOpen` for a socket that closes.
    [[nodiscard]] Peer addPeer();

    // Starts the closing handshake, or ends a wait for the next attempt. The code is 1000 or between 3000 and 4999 and the reason fits in 123 bytes, as browsers require. A socket closed while it connects never opens.
    void close(int code = 1000, std::string_view reason = {});

    // Delivers the events that arrived since the last call and starts the next attempt once its wait is over, and returns whether it delivered an event or changed the state of the socket. A listener that fails keeps no other listener and no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Hands the system now what waits to be sent, as far as it takes it, instead of in the next turn of the event loop, which is a frame away. The network plugin calls it at the end of every frame.
    void flush();
    void dropListeners() noexcept;

    // Lets go of the connection at once, without waiting for the server, which the owner of the job system does before the job system ends, such as an engine that stops. The socket reports nothing after and never connects again.
    void detach() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }
    [[nodiscard]] const std::string& getUrl() const noexcept {
        return url;
    }
    [[nodiscard]] const std::string& getProtocol() const noexcept {
        return protocol;
    }

    // Counts the attempts since the connection was last open, which is zero while it is open.
    [[nodiscard]] int getAttempt() const noexcept {
        return attempt;
    }

    // The bytes of the messages sent on the current connection that still waited to be written to the network at the last pump, plus the messages sent since, which an app that sends a lot watches to send no faster than the connection carries. It falls only when the socket pumps, as in browsers, so it holds still while the code of a frame reads it.
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept {
        return transport ? bufferedAmount : 0;
    }

    // The seconds between the last ping and the pong that answered its payload, or none before a pong answered a ping.
    [[nodiscard]] std::optional<double> getRoundTrip() const noexcept {
        return roundTrip;
    }

    core::Signal<> opened;
    core::Signal<std::string_view, bool> received;
    core::Signal<const Failure&> failed;

    // Fires with the payload of every pong frame the server sends, which answers a ping or keeps the connection alive on its own.
    core::Signal<std::string_view> ponged;

    // Fires when an open connection ends, before the socket either reconnects or closes, and its listeners already see the reconnecting or closed state.
    core::Signal<int, std::string_view> disconnected;

    // Fires with the attempt number and the wait in seconds every time the socket schedules an attempt.
    core::Signal<int, float> reconnecting;

    // Fires once when the socket is done: the app closed it, reconnection is off or it gave up.
    core::Signal<int, std::string_view> closed;

  private:
    friend class WebSocketPeer;

    struct Inbox;

    static const Options& kDefaultOptions;
    static constexpr float kMaxConnectTimeout = 3600.0F;
    static constexpr std::size_t kMaxPingPayload = 125;

    // The most seconds that a server has to answer the ping of a silent connection, so a player learns of a lost one within 15 seconds unless the app asks for more silence.
    static constexpr float kAnswerTime = 5.0F;

    // What the pings of the socket itself carry, whose pongs no listener hears.
    static constexpr std::string_view kKeepAlivePayload = "haylen-keep-alive";

    // The most seconds that one pump adds to the silence, so the time that a halted app spends asleep tells nothing about the server.
    static constexpr double kMaxSilenceStep = 1.0;
    static constexpr int kAbnormalClosure = 1006;
    static constexpr std::string_view kSeparators = "()<>@,;:\\\"/[]?={}";

    [[nodiscard]] static double getSteadySeconds();
    [[nodiscard]] static bool isToken(std::string_view text) noexcept;

    void connect();
    [[nodiscard]] bool canReconnect() const noexcept;
    void scheduleReconnect(core::FailureList& failures);

    // Ends the current attempt or connection with the code and reason it closed with, and reconnects or closes the socket. Returns whether the socket closed for good.
    bool finishConnection(int code, std::string_view reason, core::FailureList& failures);
    void checkConnectTimeout(core::FailureList& failures);

    // Pings a server that is silent for too long and ends the connection of one that leaves the ping unanswered.
    void checkSilence(bool heard, core::FailureList& failures);

    // Ends the peer and closes the socket, or tells the app why the server broke the form of the messages of its peer and closes it.
    void removePeer();
    void refuse(Failure::Code code, std::string_view sentence);

    std::string url;
    std::vector<std::string> protocols;
    std::size_t maxMessageSize = 0;
    float connectTimeout = 0.0F;
    float keepAlive = 0.0F;
    Reconnect reconnect;
    std::string failureHint;
    platform::WebSocketsClient platformWebSockets;
    core::JobSystem& jobs;
    Clock clock;
    math::Random random;
    std::string protocol;
    State state = State::Connecting;
    std::shared_ptr<Inbox> inbox;
    std::unique_ptr<WebSocketTransport> transport;
    std::unique_ptr<WebSocketPeer> peer;

    // Whether the socket carries the messages of a session, whose framing never reaches the listeners of the app, also after its peer left.
    bool carriedPeer = false;
    double nextAttemptAt = 0.0;
    double attemptStartedAt = 0.0;
    std::optional<std::string> pendingPing;
    double pingSentAt = 0.0;
    std::optional<double> roundTrip;

    // The seconds without a word of the server on the open connection, whether the socket pinged it since, and the time of the last pump.
    double silence = 0.0;
    bool pinged = false;
    double pumpedAt = 0.0;
    std::size_t bufferedAmount = 0;
    int attempt = 0;
    bool connected = false;
    bool closeRequested = false;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebSocket::State> : EnumTable<haylen::net::WebSocket::State> {
    static constexpr std::array<Entry, 5> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closing", Value::Closing}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}}};
};

} // namespace haylen::core
