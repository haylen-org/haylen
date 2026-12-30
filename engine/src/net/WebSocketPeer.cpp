#include "net/WebSocketPeer.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "net/SessionGreeting.hpp"

namespace haylen::net {

WebSocketPeer::WebSocketPeer(std::shared_ptr<WebSocket> owner) noexcept : socket(std::move(owner)) {}

std::uint32_t WebSocketPeer::getLocalPlayer() noexcept {
    return localPlayer;
}

PeerClient::Role WebSocketPeer::getRole() noexcept {
    return PeerClient::Role::Client;
}

std::uint64_t WebSocketPeer::getMaxMessageSize(PeerClient::Channel) noexcept {
    return maxMessageSize;
}

void WebSocketPeer::checkServer(std::uint32_t player) const {
    if (!joined || player != serverPlayer) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", localPlayer, player));
    }
}

void WebSocketPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    checkServer(player);
    if (data.size() > maxMessageSize) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), maxMessageSize, core::EnumNames<Peer::Channel>::name(channel)));
    }

    packet.clear();
    MessageFraming::writePacket(packet, channel, data);
    socket->sendBinary(std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    sentBytes += data.size();
}

void WebSocketPeer::receive(HaylenSink sink) noexcept {
    events.read(sink);
}

// The round trip is the one of the last ping of the socket, which browsers cannot send.
PeerClient::Stats WebSocketPeer::getStats(std::uint32_t player) {
    checkServer(player);
    return PeerClient::Stats{.roundTrip = socket->getRoundTrip().value_or(0.0), .loss = 0.0F, .sentBytes = sentBytes, .receivedBytes = receivedBytes};
}

void WebSocketPeer::disconnect(std::uint32_t player) {
    checkServer(player);
    hearEnd(true);
    socket->close();
}

// Removing the peer destroys this object, so the socket stays alive in a local until the removal returns.
void WebSocketPeer::release() noexcept {
    const std::shared_ptr<WebSocket> held = socket;
    held->removePeer();
}

void WebSocketPeer::hearOpen() {
    left = false;
    socket->send(SessionGreeting::write(SessionGreeting::Hello{.player = localPlayer, .key = key}));
}

// The first message of a server is its welcome in text, and every later one a binary message of a channel.
void WebSocketPeer::hear(std::string_view message, bool binary) {
    if (left) {
        return;
    }

    if (!joined) {
        if (binary) {
            refuse(std::format("The server at \"{}\" is no server of a session of players, since it sent a message of a channel before its welcome.", socket->getUrl()));
            return;
        }

        try {
            join(message);
        } catch (const std::invalid_argument& error) {
            refuse(std::format("The server at \"{}\" is no server of a session of players. {}", socket->getUrl(), error.what()));
            return;
        }

        return;
    }

    if (!binary) {
        refuse(std::format("The server at \"{}\" sent a text message after its welcome, while a session carries binary messages alone.", socket->getUrl()));
        return;
    }

    MessageFraming::Message read;
    try {
        read = MessageFraming::readPacket(std::as_bytes(std::span(message.data(), message.size())), maxMessageSize);
    } catch (const MessageFraming::Error& error) {
        refuse(error.what());
        return;
    }

    receivedBytes += read.data.size();
    events.add(Peer::EventKind::Received, serverPlayer, read.channel, read.data);
}

// A client that never joined hears its server leave too, by the ID 0 while no welcome named the server, so whoever holds the peer alone knows that the connection failed. An attempt that failed before the last one is no news, and the last one tells a client that waited to return that its server is gone for good.
void WebSocketPeer::hearEnd(bool last) {
    const bool isNews = left ? mayReturn && last : joined || last;
    if (!isNews) {
        return;
    }

    left = true;
    joined = false;
    mayReturn = !last && !key.empty();
    events.addLeave(serverPlayer, mayReturn);
}

// A server that does not know the player any more, such as one that started again, welcomes it as a new one.
void WebSocketPeer::join(std::string_view text) {
    SessionGreeting::Welcome welcome = SessionGreeting::readWelcome(text, std::min<std::uint64_t>(socket->maxMessageSize - MessageFraming::kPacketHeaderSize, WebSocketServer::kMaxMessageSize));
    if (!key.empty() && !welcome.returned) {
        core::Log::info("The server at \"{}\" no longer holds the place of the player {}, since its window to resume ended or the server started again, so it joined as the new player {}.", socket->getUrl(), localPlayer, welcome.player);
    }

    localPlayer = welcome.player;
    serverPlayer = welcome.server;
    maxMessageSize = welcome.maxMessageSize;
    key = std::move(welcome.key);
    joined = true;
    socket->send(SessionGreeting::kReady);
    events.addJoin(serverPlayer, {}, welcome.returned);
}

// The socket tells the app why it closes, and the peer hears its end as the server leaving.
void WebSocketPeer::refuse(std::string_view sentence) {
    hearEnd(true);
    socket->refuse(Failure::Code::BadData, sentence);
}

} // namespace haylen::net
