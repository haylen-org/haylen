#include "haylen/net/WebSocket.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <mutex>
#include <random>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "net/FailureHint.hpp"
#include "net/WebSocketPeer.hpp"
#include "net/WebSocketProtocol.hpp"
#include "net/WebSocketTransport.hpp"

namespace haylen::net {

// The transport adds its events to `events`, and the socket swaps them into `delivering`, which it keeps between pumps, so neither list allocates again once both have grown.
struct WebSocket::Inbox {
    std::mutex mutex;
    std::vector<WebSocketTransport::Event> events;
    std::vector<WebSocketTransport::Event> delivering;
};

const WebSocket::Options& WebSocket::kDefaultOptions = *new const Options();

std::string_view WebSocket::stateName(State value) noexcept {
    return core::EnumNames<State>::name(value);
}

float WebSocket::getBackoff(const Reconnect& settings, int number) noexcept {
    const double grown = static_cast<double>(settings.initialDelay) * std::pow(static_cast<double>(settings.multiplier), std::max(number - 1, 0));
    return static_cast<float>(std::min(grown, static_cast<double>(settings.maxDelay)));
}

void WebSocket::checkReconnect(const Reconnect& settings) {
    const bool finite = std::isfinite(settings.initialDelay) && std::isfinite(settings.maxDelay) && std::isfinite(settings.multiplier) && std::isfinite(settings.jitter);
    if (!finite || settings.initialDelay < 0.0F || settings.maxDelay < settings.initialDelay || settings.multiplier < 1.0F || settings.jitter < 0.0F || settings.jitter > 1.0F || settings.maxAttempts < 0) {
        throw std::invalid_argument("WebSocket reconnection needs finite delays from zero up with the maximum at least the initial one, a finite multiplier of at least 1, a jitter between 0 and 1 and a maximum of attempts of at least 0.");
    }
}

float WebSocket::getWait(const Reconnect& settings, int number, float share) noexcept {
    return getBackoff(settings, number) * (1.0F - settings.jitter * share);
}

double WebSocket::getSteadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// A subprotocol is a token of HTTP, so it never breaks the header that offers it.
bool WebSocket::isToken(std::string_view text) noexcept {
    const auto visible = [](char character) { return character > ' ' && character < '\x7F' && kSeparators.find(character) == std::string_view::npos; };
    return !text.empty() && std::ranges::all_of(text, visible);
}

WebSocket::WebSocket(core::JobSystem& jobSystem, std::string address, Options options) : url(std::move(address)), protocols(std::move(options.protocols)), maxMessageSize(options.maxMessageSize), connectTimeout(options.connectTimeout), keepAlive(options.keepAlive), reconnect(options.reconnect), failureHint(std::move(options.failureHint)), platformWebSockets(options.platformWebSockets), jobs(jobSystem), clock(options.clock ? std::move(options.clock) : Clock(&getSteadySeconds)), random(options.seed != 0 ? options.seed : std::random_device{}()), inbox(std::make_shared<Inbox>()) {
    std::ignore = WebSocketProtocol::parseAddress(url);

    for (auto offered = protocols.begin(); offered != protocols.end(); ++offered) {
        if (!isToken(*offered)) {
            throw std::invalid_argument("The WebSocket subprotocol \"" + *offered + "\" is not a token, which is one or more visible ASCII characters other than ( ) < > @ , ; : \\ \" / [ ] ? = { }.");
        }

        if (std::find(protocols.begin(), offered, *offered) != offered) {
            throw std::invalid_argument("The WebSocket subprotocol \"" + *offered + "\" is listed twice.");
        }
    }

    if (maxMessageSize == 0 || !std::in_range<int>(maxMessageSize)) {
        throw std::invalid_argument("A WebSocket needs a maximum message size between 1 and 2147483647 bytes.");
    }

    if (!(connectTimeout > 0.0F && connectTimeout <= kMaxConnectTimeout)) {
        throw std::invalid_argument("A WebSocket needs a connect timeout above 0 and at most 3600 seconds.");
    }

    if (!(keepAlive >= 0.0F && keepAlive <= kMaxConnectTimeout)) {
        throw std::invalid_argument("A WebSocket needs a keep-alive from 0 to 3600 seconds.");
    }

    checkReconnect(reconnect);
    connect();
}

WebSocket::~WebSocket() = default;

void WebSocket::connect() {
    state = State::Connecting;
    attemptStartedAt = clock();
    bufferedAmount = 0;
    // clang-format off
    transport = WebSocketTransport::open(jobs.getScheduler(), platformWebSockets, url, protocols, maxMessageSize, connectTimeout, [delivery = inbox](WebSocketTransport::Event event) {
        const std::scoped_lock lock(delivery->mutex);
        delivery->events.push_back(std::move(event));
    });
    // clang-format on
}

void WebSocket::send(std::string_view text) {
    if (state != State::Open) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebSocket to \"" + url + "\" is not open.");
    }

    transport->send(std::string(text), false);
    bufferedAmount += text.size();
}

void WebSocket::sendBinary(std::span<const std::uint8_t> bytes) {
    if (state != State::Open) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebSocket to \"" + url + "\" is not open.");
    }

    transport->send(std::string(bytes.begin(), bytes.end()), true);
    bufferedAmount += bytes.size();
}

void WebSocket::ping(std::string_view payload) {
    if (payload.size() > kMaxPingPayload) {
        throw Failure::makeError(Failure::Code::TooLarge, "A WebSocket ping carries at most 125 bytes.");
    }

    if (state != State::Open) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebSocket to \"" + url + "\" is not open.");
    }

    transport->ping(std::string(payload));
    pendingPing = std::string(payload);
    pingSentAt = clock();
}

void WebSocket::close(int code, std::string_view reason) {
    if (code != 1000 && (code < 3000 || code > 4999)) {
        throw std::invalid_argument("A WebSocket closes with code 1000 or a code between 3000 and 4999.");
    }

    if (reason.size() > 123) {
        throw Failure::makeError(Failure::Code::TooLarge, "A WebSocket close reason fits in 123 bytes.");
    }

    if (state == State::Closing || state == State::Closed) {
        return;
    }

    closeRequested = true;
    state = State::Closing;

    // Without a connection, such as while the socket waits for its next attempt, it closes on the next pump.
    if (!transport) {
        const std::scoped_lock lock(inbox->mutex);
        inbox->events.push_back({.kind = WebSocketTransport::Event::Kind::Closed, .text = std::string(reason), .code = code});
        return;
    }

    transport->close(code, std::string(reason));
}

Peer WebSocket::addPeer() {
    if (state == State::Closing || state == State::Closed) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebSocket to \"" + url + "\" closes, so it carries no peer.");
    }

    if (peer) {
        throw std::logic_error("The WebSocket to \"" + url + "\" carries one peer, which it already has.");
    }

    carriedPeer = true;
    peer = std::make_unique<WebSocketPeer>(shared_from_this());
    if (state == State::Open) {
        peer->hearOpen();
    }

    return Peer(peer->getClient());
}

// Removing the peer destroys it, which the peer leaves to the end of its own release.
void WebSocket::removePeer() {
    if (state != State::Closing && state != State::Closed) {
        close();
    }

    peer.reset();
}

void WebSocket::refuse(Failure::Code code, std::string_view sentence) {
    core::FailureList failures;
    failures.add(failed.emitCollecting(Failure{.code = code, .message = sentence}));
    close();
    failures.raise();
}

void WebSocket::flush() {
    if (transport) {
        transport->flush();
    }
}

bool WebSocket::canReconnect() const noexcept {
    return reconnect.enabled && !closeRequested && (reconnect.maxAttempts == 0 || attempt < reconnect.maxAttempts);
}

void WebSocket::scheduleReconnect(core::FailureList& failures) {
    ++attempt;
    const float delay = getWait(reconnect, attempt, random.nextFloat());
    nextAttemptAt = clock() + static_cast<double>(delay);
    failures.add(reconnecting.emitCollecting(attempt, delay));
}

bool WebSocket::pump() {
    const State before = state;
    core::FailureList failures;
    if (state == State::Reconnecting && clock() >= nextAttemptAt) {
        connect();
    }

    // An attempt that ran out of time fails before what its transport reported meanwhile is delivered, so the failure names the timeout even when the transport gave up on the same deadline.
    checkConnectTimeout(failures);

    std::vector<WebSocketTransport::Event>& events = inbox->delivering;
    {
        const std::scoped_lock lock(inbox->mutex);
        events.swap(inbox->events);
    }

    if (transport) {
        transport->resume();
    }

    bool finished = false;
    for (std::size_t index = 0; index < events.size() && !finished; ++index) {
        const WebSocketTransport::Event& event = events[index];
        switch (event.kind) {
        case WebSocketTransport::Event::Kind::Opened:
            // A socket that the app closed while it was connecting never opens, as in browsers, and its transport ends the connection.
            if (closeRequested) {
                break;
            }

            protocol = event.text;
            attempt = 0;
            connected = true;
            pendingPing.reset();
            state = State::Open;
            if (peer) {
                failures.attempt([&] { peer->hearOpen(); });
            }

            failures.add(opened.emitCollecting());
            break;
        case WebSocketTransport::Event::Kind::Received:
            if (peer) {
                failures.attempt([&] { peer->hear(event.text, event.binary); });
            } else if (!carriedPeer) {
                failures.add(received.emitCollecting(event.text, event.binary));
            }

            break;
        case WebSocketTransport::Event::Kind::Ponged:
            if (pendingPing == event.text) {
                roundTrip = clock() - pingSentAt;
                pendingPing.reset();
            }

            if (event.text != kKeepAlivePayload) {
                failures.add(ponged.emitCollecting(event.text));
            }

            break;
        case WebSocketTransport::Event::Kind::Failed:
            failures.add(failed.emitCollecting(Failure{.code = event.failure, .message = FailureHint::append(event.text, failureHint)}));
            break;
        case WebSocketTransport::Event::Kind::Closed:
            finished = finishConnection(event.code, event.text, failures);
            break;
        }
    }

    // The end of a lost connection takes a fresh inbox, so nothing reads the events after it.
    const bool heard = !events.empty();
    events.clear();
    checkSilence(heard, failures);

    // The bytes that the transport wrote leave the count only here, so a frame sees the count fall between its pumps and never while its code runs.
    if (transport) {
        bufferedAmount = transport->getBufferedAmount();
    }

    failures.raise();
    return heard || state != before;
}

// A transport reports nothing after closing, so the next attempt opens a fresh one, and the disconnect listeners already see the state that follows.
bool WebSocket::finishConnection(int code, std::string_view reason, core::FailureList& failures) {
    transport.reset();
    state = canReconnect() ? State::Reconnecting : State::Closed;
    if (peer) {
        peer->hearEnd(state == State::Closed);
    }

    if (std::exchange(connected, false)) {
        failures.add(disconnected.emitCollecting(code, reason));
    }

    // A disconnect listener that closed the socket ends it on the next pump, with its own code.
    if (state == State::Closing) {
        return false;
    }

    if (state == State::Reconnecting) {
        scheduleReconnect(failures);
        return false;
    }

    failures.add(closed.emitCollecting(code, reason));
    dropListeners();
    return true;
}

// An attempt that does not open in time ends like a failed one, which on the web also covers browsers that wait minutes for a server that never answers.
void WebSocket::checkConnectTimeout(core::FailureList& failures) {
    if (state != State::Connecting || !transport || clock() - attemptStartedAt < static_cast<double>(connectTimeout)) {
        return;
    }

    // The abandoned transport may still deliver into the inbox it was given, which a fresh inbox leaves behind.
    inbox = std::make_shared<Inbox>();
    transport.reset();
    const std::string sentence = FailureHint::append(std::format("The WebSocket connection to \"{}\" did not open within {:g} seconds.", url, connectTimeout), failureHint);
    failures.add(failed.emitCollecting(Failure{.code = Failure::Code::Timeout, .message = sentence}));
    static_cast<void>(finishConnection(kAbnormalClosure, {}, failures));
}

void WebSocket::checkSilence(bool heard, core::FailureList& failures) {
    const double now = clock();
    const double passed = std::min(now - std::exchange(pumpedAt, now), kMaxSilenceStep);
    if (state != State::Open || !transport || heard) {
        silence = 0.0;
        pinged = false;
        return;
    }

    if (keepAlive == 0.0F || platformWebSockets.isPresent()) {
        return;
    }

    silence += passed;
    if (!pinged && silence >= static_cast<double>(keepAlive)) {
        transport->ping(std::string(kKeepAlivePayload));
        pinged = true;
        silence = 0.0;
        return;
    }

    const float answerTime = std::min(keepAlive, kAnswerTime);
    if (!pinged || silence < static_cast<double>(answerTime)) {
        return;
    }

    // The abandoned transport may still deliver into the inbox it was given, which a fresh inbox leaves behind.
    inbox = std::make_shared<Inbox>();
    transport->abandon();
    transport.reset();
    const std::string sentence = FailureHint::append(std::format("The server of the WebSocket \"{}\" did not answer for {:g} seconds, so the connection counts as lost.", url, keepAlive + answerTime), failureHint);
    failures.add(failed.emitCollecting(Failure{.code = Failure::Code::Timeout, .message = sentence}));
    static_cast<void>(finishConnection(kAbnormalClosure, {}, failures));
}

// A closing state keeps the socket from connecting again, and the events that the transport delivered go with it.
void WebSocket::detach() noexcept {
    if (state != State::Closed) {
        state = State::Closing;
    }

    closeRequested = true;
    transport.reset();
    const std::scoped_lock lock(inbox->mutex);
    inbox->events.clear();
}

void WebSocket::dropListeners() noexcept {
    opened.clear();
    received.clear();
    failed.clear();
    ponged.clear();
    disconnected.clear();
    reconnecting.clear();
    closed.clear();
}

} // namespace haylen::net
