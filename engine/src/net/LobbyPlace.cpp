#include "net/LobbyPlace.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "net/LobbyPeer.hpp"

namespace haylen::net {

LobbyPlace::LobbyPlace(std::shared_ptr<LobbyConnection> holder, std::uint32_t value, core::ContractCallback callback) noexcept : connection(std::move(holder)), number(value), events(std::move(callback)) {}

void LobbyPlace::setData(const core::Variant& value) {
    if (state != State::Entered || !isOwner()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "Only the owner of the lobby changes its data.");
    }

    wantedData = LobbyProtocol::checkData(value, "The data of a lobby");
    if (!lost) {
        LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::ReplaceData, .place = number, .data = *wantedData});
        connection->sendWritten();
    }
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
        data = message.data;
        const std::string name = std::to_string(member);
        report({.kind = LobbyClient::EventKind::Entered, .lobby = message.text, .inviteCode = message.code, .member = name, .maxMembers = message.count, .data = message.data});
        return;
    }
    case LobbyProtocol::Kind::Refused:
        end(LobbyProtocol::describe(message.refusal));
        return;
    case LobbyProtocol::Kind::Joined:
    case LobbyProtocol::Kind::Left:
    case LobbyProtocol::Kind::ConnectionChanged:
        hearMember(message);
        return;
    case LobbyProtocol::Kind::OwnerChanged:
        if (std::exchange(owner, message.member) != message.member) {
            report({.kind = LobbyClient::EventKind::OwnerChanged, .member = std::to_string(message.member)});
        }

        return;
    case LobbyProtocol::Kind::DataChanged:
        if (!lost) {
            wantedData.reset();
        }

        if (!lost || message.data != data) {
            data = message.data;
            report({.kind = LobbyClient::EventKind::DataChanged, .data = message.data});
        }

        return;
    case LobbyProtocol::Kind::Resumed:
        told.clear();
        toldStation = message.station;
        return;
    case LobbyProtocol::Kind::Settled:
        settle();
        return;
    default:
        hearPeer(message);
        return;
    }
}

// The server names every member again after a lost connection, and the ones that the place knows already are no news.
void LobbyPlace::hearMember(const LobbyProtocol::Message& message) {
    const std::string name = std::to_string(message.member);
    const auto known = members.find(message.member);
    if (message.kind == LobbyProtocol::Kind::Joined) {
        told.insert(message.member);
        if (known == members.end()) {
            members.emplace(message.member, true);
            report({.kind = LobbyClient::EventKind::Joined, .member = name, .name = message.text, .connected = true});
        }

        return;
    }

    if (known == members.end()) {
        return;
    }

    if (message.kind == LobbyProtocol::Kind::Left) {
        members.erase(known);
        report({.kind = LobbyClient::EventKind::Left, .member = name});
        return;
    }

    if (known->second == message.connected) {
        return;
    }

    known->second = message.connected;
    if (!message.connected && peer != nullptr) {
        peer->loseMember(message.member);
    }

    report({.kind = LobbyClient::EventKind::ConnectionChanged, .member = name, .connected = message.connected});
}

void LobbyPlace::settle() {
    lost = false;
    std::vector<std::uint32_t> gone;
    for (const auto& [other, connected] : members) {
        if (!told.contains(other)) {
            gone.push_back(other);
        }
    }

    for (const std::uint32_t other : gone) {
        members.erase(other);
        report({.kind = LobbyClient::EventKind::Left, .member = std::to_string(other)});
    }

    if (peer != nullptr) {
        // clang-format off
        peer->endUntold([this](std::uint32_t other) {
            const auto known = members.find(other);
            return known != members.end() && !known->second;
        });
        // clang-format on
    }

    // The request for the peer or the one that closed it may be lost, so both start over unless the server and this side know the same one.
    if (toldStation != 0 && (peer == nullptr || !peer->isOpen())) {
        LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::ClosePeer, .place = number});
        connection->sendWritten();
    }

    if (peer != nullptr && !peer->isOpen()) {
        askForPeer();
    }

    if (wantedData && isOwner()) {
        LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::ReplaceData, .place = number, .data = *wantedData});
        connection->sendWritten();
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
            peer->join(message);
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

void LobbyPlace::finish(const Failure& failure) {
    const LobbyClient::EventKind kind = state == State::Entered ? LobbyClient::EventKind::Closed : LobbyClient::EventKind::Failed;
    state = State::Ended;
    lost = false;
    report({.kind = kind, .code = failure.code, .message = failure.message});
}

void LobbyPlace::end(const Failure& failure) {
    if (state == State::Ended) {
        return;
    }

    if (LobbyPeer* const held = std::exchange(peer, nullptr); held != nullptr) {
        held->end();
    }

    finish(failure);
}

void LobbyPlace::detach(const Failure& failure) {
    if (state == State::Ended) {
        return;
    }

    if (LobbyPeer* const held = std::exchange(peer, nullptr); held != nullptr) {
        held->detach();
    }

    finish(failure);
}

void LobbyPlace::loseServer(const Failure& failure) {
    if (state != State::Entered) {
        end(failure);
        return;
    }

    lost = true;
    staleAnswers = 0;
    if (peer != nullptr) {
        peer->loseServer();
    }
}

void LobbyPlace::askForPeer() {
    if (!lost) {
        LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::OpenPeer, .place = number, .ways = peer->getWays(), .role = peer->getRole()});
        connection->sendWritten();
    }
}

void LobbyPlace::setPeer(LobbyPeer* value) {
    if (value == nullptr && peer != nullptr && !peer->isOpen() && !lost) {
        ++staleAnswers;
    }

    peer = value;
}

void LobbyPlace::report(const LobbyClient::Event& event) const {
    connection->report(events, LobbyClient::Event::toC(event).header);
}

} // namespace haylen::net
