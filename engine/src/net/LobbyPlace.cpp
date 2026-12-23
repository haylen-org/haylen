#include "net/LobbyPlace.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "net/LobbyPeer.hpp"

namespace haylen::net {

LobbyPlace::LobbyPlace(std::shared_ptr<LobbyConnection> holder, std::uint32_t value, core::ContractCallback callback) noexcept : connection(std::move(holder)), number(value), events(std::move(callback)) {}

void LobbyPlace::setData(const core::Variant& data) {
    if (state != State::Entered || !isOwner()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "Only the owner of the lobby changes its data.");
    }

    LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::ReplaceData, .place = number, .data = LobbyProtocol::checkData(data, "The data of a lobby")});
    connection->sendWritten();
}

// Removing the place destroys this object, so the connection stays alive in a local until the removal returns.
void LobbyPlace::release() noexcept {
    const std::shared_ptr<LobbyConnection> held = connection;
    held->removePlace(*this);
}

void LobbyPlace::hear(const LobbyProtocol::Message& message) {
    if (state == State::Ended) {
        return;
    }

    switch (message.kind) {
    case LobbyProtocol::Kind::Entered: {
        state = State::Entered;
        id = message.text;
        member = message.member;
        const std::string name = std::to_string(member);
        report({.kind = LobbyClient::EventKind::Entered, .lobby = message.text, .code = message.code, .member = name, .maxMembers = message.count, .data = message.data});
        return;
    }
    case LobbyProtocol::Kind::Refused:
        end(LobbyProtocol::describe(message.refusal));
        return;
    case LobbyProtocol::Kind::Joined:
        report({.kind = LobbyClient::EventKind::Joined, .member = std::to_string(message.member), .name = message.text});
        return;
    case LobbyProtocol::Kind::Left:
        report({.kind = LobbyClient::EventKind::Left, .member = std::to_string(message.member)});
        return;
    case LobbyProtocol::Kind::OwnerChanged:
        owner = message.member;
        report({.kind = LobbyClient::EventKind::OwnerChanged, .member = std::to_string(message.member)});
        return;
    case LobbyProtocol::Kind::DataChanged:
        report({.kind = LobbyClient::EventKind::DataChanged, .data = message.data});
        return;
    default:
        hearPeer(message);
        return;
    }
}

// The answers of the server come in the order of the requests, so the first ones belong to the peers that were released before they came.
void LobbyPlace::hearPeer(const LobbyProtocol::Message& message) {
    const bool own = message.kind == LobbyProtocol::Kind::PeerOpened && message.member == member;
    if (own && staleAnswers > 0) {
        --staleAnswers;
        return;
    }

    if (peer == nullptr) {
        return;
    }

    switch (message.kind) {
    case LobbyProtocol::Kind::PeerOpened:
        if (own) {
            peer->open(message.station);
        } else {
            peer->join(message.station, message.member, message.ways);
        }

        return;
    case LobbyProtocol::Kind::PeerClosed:
        peer->leave(message.station);
        return;
    case LobbyProtocol::Kind::Signal:
        peer->signal(message.station, message.text);
        return;
    default:
        throw std::invalid_argument("The lobby server sent a message that only a player sends.");
    }
}

void LobbyPlace::end(std::string_view reason) {
    if (state == State::Ended) {
        return;
    }

    const LobbyClient::EventKind kind = state == State::Entered ? LobbyClient::EventKind::Closed : LobbyClient::EventKind::Failed;
    state = State::Ended;
    if (LobbyPeer* held = std::exchange(peer, nullptr); held != nullptr) {
        held->end();
    }

    report({.kind = kind, .message = reason});
}

void LobbyPlace::setPeer(LobbyPeer* value) {
    if (value == nullptr && peer != nullptr && !peer->isOpen()) {
        ++staleAnswers;
    }

    peer = value;
}

void LobbyPlace::report(const LobbyClient::Event& event) const {
    connection->report(events, LobbyClient::Event::toC(event).header);
}

} // namespace haylen::net
