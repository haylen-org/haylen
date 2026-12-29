#include "net/webrtc/WebRtcConnection.hpp"

#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include <rtc/configuration.hpp>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::net {

WebRtcConnection::WebRtcConnection(core::SerialQueue& queue, HaylenCallback events) : steps(queue), listener(events) {}

WebRtcConnection::~WebRtcConnection() = default;

void WebRtcConnection::start(std::string_view configuration, std::string hint) {
    rtc::Configuration read;
    std::string refusal;
    try {
        read = readConfiguration(configuration);
    } catch (const std::exception& error) {
        refusal = core::ExceptionText::describe(error);
    }

    wire = std::make_shared<WebRtcWire>(std::move(read), std::move(hint));
    if (!refusal.empty()) {
        wire->fail(refusal);
        return;
    }

    run(&WebRtcWire::open);
}

// Reads the `RTCConfiguration` of a browser, whose servers each hold a list of addresses with one name and password. The library reaches a TURN server over UDP alone, so the addresses over TCP and TLS, which a browser takes too, stay out.
rtc::Configuration WebRtcConnection::readConfiguration(std::string_view text) {
    constexpr std::string_view kSubject = "configuration of the WebRTC connection";
    const core::Json document = core::JsonReader::parseSubject(text, kSubject);
    const std::optional<core::JsonReader> servers = core::JsonReader::fromSubject(document, std::string(kSubject)).find("iceServers");
    const std::size_t count = servers ? servers->size() : 0;

    rtc::Configuration configuration;
    configuration.disableAutoNegotiation = true;
    bool relayed = false;
    bool reachable = false;
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = servers->item(index);
        const core::JsonReader addresses = entry.at("urls");
        for (std::size_t place = 0; place < addresses.size(); ++place) {
            rtc::IceServer server = readServer(addresses.item(place).readText());
            const bool relay = server.type == rtc::IceServer::Type::Turn;
            const bool overUdp = !relay || server.relayType == rtc::IceServer::RelayType::TurnUdp;
            relayed = relayed || relay;
            reachable = reachable || (relay && overUdp);
            if (!overUdp) {
                continue;
            }

            server.username = entry.readText("username", server.username);
            server.password = entry.readText("credential", server.password);
            configuration.iceServers.push_back(std::move(server));
        }
    }

    if (relayed && !reachable) {
        core::Log::warning("The WebRTC session names TURN servers over TCP or TLS alone, which only browsers reach, so this player connects without them. Add an address of the server over UDP, such as \"turn:turn.example.com:3478\", to its \"urls\".");
    }

    return configuration;
}

rtc::IceServer WebRtcConnection::readServer(const std::string& address) {
    try {
        return rtc::IceServer(address);
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument(std::format("The WebRTC session cannot read \"{}\" as the address of a STUN or TURN server, such as \"stun:stun.example.com:3478\" or \"turn:turn.example.com:3478\".", address));
    }
}

// Runs a step of the wire after the steps before it, and a step that fails fails the connection.
void WebRtcConnection::run(std::function<void(WebRtcWire&)> step) {
    // clang-format off
    static_cast<void>(steps.post([target = wire, work = std::move(step)] {
        try {
            work(*target);
        } catch (const std::exception& error) {
            core::Log::debug("A step of a WebRTC connection failed: {}", core::ExceptionText::describe(error));
            target->fail("The WebRTC connection could not negotiate with the other player. Hand the session every signal of that player once, as it came and in its order.");
        }
    }));
    // clang-format on
}

void WebRtcConnection::offer() {
    run(&WebRtcWire::offer);
}

void WebRtcConnection::signal(std::string_view text) {
    run([held = std::string(text)](WebRtcWire& target) { target.signal(held); });
}

void WebRtcConnection::send(platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) {
    if (open) {
        wire->send(channel, data);
    }
}

// The next pump closes the connection and lets it go, since its listener may release it while it hears an event.
void WebRtcConnection::release() noexcept {
    released = true;
    open = false;
}

void WebRtcConnection::close() {
    open = false;
    run(&WebRtcWire::close);
}

bool WebRtcConnection::pump() {
    if (released) {
        return false;
    }

    inbox.clear();
    wire->take(inbox);
    core::FailureList failures;
    for (std::size_t index = 0; index < inbox.events.size() && !released; ++index) {
        failures.attempt([&] { report(inbox.events[index]); });
    }

    failures.attempt([this] { measure(); });
    failures.raise();
    return !inbox.events.empty();
}

void WebRtcConnection::report(const WebRtcWire::Event& event) {
    using EventKind = platform::PeerConnectionsClient::EventKind;
    const std::span<const std::byte> data = std::span(inbox.bytes).subspan(event.offset, event.size);
    platform::PeerConnectionsClient::Event reported{.kind = event.kind, .channel = event.channel};
    if (event.kind == EventKind::Received) {
        reported.data = data;
    } else if (event.kind == EventKind::Failed) {
        reported.code = "failed";
        reported.message = std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
    } else {
        reported.text = std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
    }

    if (event.kind == EventKind::Opened) {
        open = true;
        nextMeasure = std::chrono::steady_clock::now() + kMeasureInterval;
    } else if (event.kind == EventKind::Closed) {
        open = false;
    }

    const HaylenPlatformPeerConnectionsEvent arguments = platform::PeerConnectionsClient::Event::toC(reported);
    listener.invoke(arguments.header);
}

void WebRtcConnection::measure() {
    const auto now = std::chrono::steady_clock::now();
    if (!open || now < nextMeasure) {
        return;
    }

    nextMeasure = now + kMeasureInterval;
    if (const std::optional<double> roundTrip = wire->getRoundTrip()) {
        const platform::PeerConnectionsClient::Event reported{.kind = platform::PeerConnectionsClient::EventKind::Measured, .roundTrip = *roundTrip};
        const HaylenPlatformPeerConnectionsEvent arguments = platform::PeerConnectionsClient::Event::toC(reported);
        listener.invoke(arguments.header);
    }
}

} // namespace haylen::net
