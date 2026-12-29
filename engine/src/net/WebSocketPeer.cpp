#include "net/WebSocketPeer.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/WebSocketServer.hpp"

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

void WebSocketPeer::hearOpen() noexcept {
    left = false;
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
            readWelcome(message);
        } catch (const std::invalid_argument& error) {
            refuse(std::format("The server at \"{}\" is no server of a session of players. {}", socket->getUrl(), error.what()));
            return;
        }

        joined = true;
        events.add(Peer::EventKind::Joined, serverPlayer, Peer::Channel::ReliableOrdered, {});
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

// A client that never joined hears its server leave too, by the ID 0 while no welcome named the server, so whoever holds the peer alone knows that the connection failed. An attempt that failed before the last one is no news.
void WebSocketPeer::hearEnd(bool last) {
    if (left || (!joined && !last)) {
        return;
    }

    left = true;

    joined = false;
    events.add(Peer::EventKind::Left, serverPlayer, Peer::Channel::ReliableOrdered, {});
}

void WebSocketPeer::readWelcome(std::string_view text) {
    const core::Json root = core::JsonReader::parseSubject(text, kWelcome);
    const core::JsonReader welcome = core::JsonReader::fromSubject(root, std::string(kWelcome));
    welcome.requireObject();

    const core::JsonReader playerKey = welcome.at("player");
    const core::JsonReader serverKey = welcome.at("server");
    const core::JsonReader largestKey = welcome.at("maxMessageSize");
    const auto player = playerKey.readWhole<std::uint32_t>();
    const auto server = serverKey.readWhole<std::uint32_t>();
    const auto largest = largestKey.readWhole<std::uint32_t>();
    if (player == 0) {
        playerKey.fail("the ID of a player above 0");
    }

    if (server == 0 || server == player) {
        serverKey.fail("the ID of a player above 0 other than the one of \"player\"");
    }

    if (largest == 0 || largest > WebSocketServer::kMaxMessageSize) {
        largestKey.fail("a whole number from 1 to 2147483646");
    }

    if (largest + MessageFraming::kPacketHeaderSize > socket->maxMessageSize) {
        largestKey.failBecause(std::format("passes the {} bytes that the WebSocket takes, which its option \"maxMessageSize\" raises.", socket->maxMessageSize));
    }

    localPlayer = player;
    serverPlayer = server;
    maxMessageSize = largest;
}

// The socket tells the app why it closes, and the peer hears its end as the server leaving.
void WebSocketPeer::refuse(std::string_view sentence) {
    hearEnd(true);
    socket->refuse(Failure::Code::BadData, sentence);
}

} // namespace haylen::net
