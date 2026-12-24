#include "net/webrtc/WebRtcWire.hpp"

#include <chrono>
#include <exception>
#include <format>
#include <utility>
#include <variant>

#include <rtc/candidate.hpp>
#include <rtc/description.hpp>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::net {

const std::array<WebRtcWire::Delivery, WebRtcWire::kChannels> WebRtcWire::kDeliveries{{
    {.channel = Channel::ReliableOrdered},
    {.channel = Channel::ReliableUnordered, .ordered = false},
    {.channel = Channel::Unreliable, .ordered = false, .repeated = false},
}};

void WebRtcWire::Inbox::add(platform::PeerConnectionsClient::EventKind kind, platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) {
    events.push_back({.kind = kind, .channel = channel, .offset = bytes.size(), .size = data.size()});
    bytes.insert(bytes.end(), data.begin(), data.end());
}

void WebRtcWire::Inbox::add(platform::PeerConnectionsClient::EventKind kind, std::string_view text) {
    add(kind, platform::PeerConnectionClient::Channel::ReliableOrdered, std::as_bytes(std::span(text.data(), text.size())));
}

void WebRtcWire::Inbox::clear() noexcept {
    events.clear();
    bytes.clear();
}

WebRtcWire::WebRtcWire(rtc::Configuration value, std::string hint) : configuration(std::move(value)), failureHint(std::move(hint)) {}

// The callbacks reach the wire through a weak reference, since the wire holds the connection that holds them.
void WebRtcWire::open() {
    connection = std::make_unique<rtc::PeerConnection>(configuration);
    // clang-format off
    connection->onLocalDescription([wire = weak_from_this()](const rtc::Description& description) {
        if (const std::shared_ptr<WebRtcWire> self = wire.lock()) {
            self->hearSignal(core::Json{{"description", {{"type", description.typeString()}, {"sdp", std::string(description)}}}}.dump());
        }
    });
    connection->onLocalCandidate([wire = weak_from_this()](const rtc::Candidate& candidate) {
        if (const std::shared_ptr<WebRtcWire> self = wire.lock()) {
            self->hearSignal(core::Json{{"candidate", {{"candidate", candidate.candidate()}, {"sdpMid", candidate.mid()}, {"sdpMLineIndex", 0}}}}.dump());
        }
    });
    connection->onStateChange([wire = weak_from_this()](rtc::PeerConnection::State state) {
        if (const std::shared_ptr<WebRtcWire> self = wire.lock()) {
            self->hearState(state);
        }
    });
    // clang-format on

    for (std::size_t index = 0; index < channels.size(); ++index) {
        channels[index] = makeChannel(index);
    }
}

std::shared_ptr<rtc::DataChannel> WebRtcWire::makeChannel(std::size_t index) {
    const Delivery& delivery = kDeliveries[index];
    rtc::DataChannelInit options;
    options.negotiated = true;
    options.id = static_cast<std::uint16_t>(index);
    options.reliability.unordered = !delivery.ordered;
    if (!delivery.repeated) {
        options.reliability.maxRetransmits = 0;
    }

    std::shared_ptr<rtc::DataChannel> channel = connection->createDataChannel(std::format("haylen-{}", index), std::move(options));
    // clang-format off
    channel->onOpen([wire = weak_from_this()] {
        if (const std::shared_ptr<WebRtcWire> self = wire.lock()) {
            self->hearChannelOpened();
        }
    });
    channel->onClosed([wire = weak_from_this()] {
        if (const std::shared_ptr<WebRtcWire> self = wire.lock()) {
            self->end();
        }
    });
    // clang-format on
    return channel;
}

void WebRtcWire::offer() {
    if (connection) {
        connection->setLocalDescription(rtc::Description::Type::Offer);
    }
}

// An offer of the other side gets the answer of this side. The browser marks the end of its candidates with an empty one, which names no way to it.
void WebRtcWire::signal(std::string_view text) {
    if (!connection) {
        return;
    }

    const core::Json document = core::JsonReader::parseSubject(text, kSignal);
    const core::JsonReader root = core::JsonReader::fromSubject(document, std::string(kSignal));
    if (const std::optional<core::JsonReader> candidate = root.find("candidate")) {
        const std::string way = candidate->at("candidate").readText();
        if (!way.empty()) {
            connection->addRemoteCandidate(rtc::Candidate(way));
        }

        return;
    }

    const core::JsonReader description = root.at("description");
    const rtc::Description remote(description.at("sdp").readText(), description.at("type").readText());
    connection->setRemoteDescription(remote);
    if (remote.type() == rtc::Description::Type::Offer) {
        connection->setLocalDescription(rtc::Description::Type::Answer);
    }
}

// The connection reports nothing more once its callbacks are gone, and the messages that nobody reads anymore let go of the thread of the library that waits for room in the queue of a channel.
void WebRtcWire::close() {
    if (!connection) {
        return;
    }

    connection->resetCallbacks();
    for (std::shared_ptr<rtc::DataChannel>& channel : channels) {
        if (!channel) {
            continue;
        }

        channel->resetCallbacks();
        channel->close();
        while (channel->receive()) {}

        channel.reset();
    }

    connection->close();
    connection.reset();
}

void WebRtcWire::send(platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) {
    const std::shared_ptr<rtc::DataChannel>& target = channels[static_cast<std::size_t>(channel)];
    try {
        static_cast<void>(target->send(data.data(), data.size()));
    } catch (const std::exception&) {
        if (target->isOpen()) {
            fail(std::format("The WebRTC connection could not send a message of {} bytes to the other player, who takes messages of up to {} bytes.", data.size(), target->maxMessageSize()));
        }
    }
}

std::optional<double> WebRtcWire::getRoundTrip() const {
    const std::optional<std::chrono::milliseconds> measured = connection->rtt();
    return measured ? std::optional(std::chrono::duration<double>(*measured).count()) : std::nullopt;
}

// The messages of an open connection arrived before an end that was known before they are read, so the end follows them and nothing follows the end, even while the channels of a connection that failed are still open.
void WebRtcWire::take(Inbox& target) {
    if (finished) {
        return;
    }

    bool open = false;
    {
        const std::scoped_lock lock(reporting);
        std::swap(waiting, target);
        open = openChannels == channels.size();
        finished = ended;
    }

    if (open) {
        takeMessages(target);
    }

    if (finished) {
        if (!failure.empty()) {
            target.add(EventKind::Failed, failure);
        }

        target.add(EventKind::Closed);
    }
}

void WebRtcWire::takeMessages(Inbox& target) {
    for (std::size_t index = 0; index < channels.size(); ++index) {
        while (const std::optional<rtc::message_variant> message = channels[index]->receive()) {
            // clang-format off
            const std::span<const std::byte> data = std::visit([](const auto& content) {
                return std::as_bytes(std::span(content.data(), content.size()));
            }, *message);
            // clang-format on
            target.add(EventKind::Received, kDeliveries[index].channel, data);
        }
    }
}

void WebRtcWire::fail(std::string_view reason) {
    end(std::string(reason));
}

void WebRtcWire::end(std::string reason) {
    const std::scoped_lock lock(reporting);
    if (!std::exchange(ended, true)) {
        failure = std::move(reason);
    }
}

// The connection opened once every channel opened.
void WebRtcWire::hearChannelOpened() {
    const std::scoped_lock lock(reporting);
    ++openChannels;
    if (openChannels == channels.size()) {
        waiting.add(EventKind::Opened);
    }
}

bool WebRtcWire::hasOpened() {
    const std::scoped_lock lock(reporting);
    return openChannels == channels.size();
}

void WebRtcWire::hearSignal(std::string text) {
    const std::scoped_lock lock(reporting);
    waiting.add(EventKind::Signal, text);
}

void WebRtcWire::hearState(rtc::PeerConnection::State state) {
    if (state == rtc::PeerConnection::State::Failed) {
        if (hasOpened()) {
            end("The WebRTC connection heard nothing of the other player any more, such as after a loss of the network.");
            return;
        }

        const std::string sentence = "The WebRTC connection found no way to the other player, such as through a TURN server.";
        end(failureHint.empty() ? sentence : sentence + " " + failureHint);
        return;
    }

    if (state == rtc::PeerConnection::State::Closed) {
        end();
    }
}

} // namespace haylen::net
