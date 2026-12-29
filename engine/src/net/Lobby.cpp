#include "haylen/net/Lobby.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::net {

std::shared_ptr<Lobby> Lobby::host(MatchmakerClient matchmaker, const Options& options, const core::Lifetime& lifetime, const core::Lifetime& holder) {
    std::shared_ptr<Lobby> lobby(new Lobby());
    const MatchmakerClient::LobbyOptions settings{.maxMembers = options.maxMembers, .visibility = options.visibility, .data = options.data};
    lobby->client = matchmaker.hostLobby(makeEvents(lobby), settings);
    lobby->follow(lifetime, holder);
    return lobby;
}

std::shared_ptr<Lobby> Lobby::join(MatchmakerClient matchmaker, std::string_view lobby, const core::Lifetime& lifetime, const core::Lifetime& holder) {
    std::shared_ptr<Lobby> joined(new Lobby());
    joined->client = matchmaker.joinLobby(lobby, makeEvents(joined));
    joined->follow(lifetime, holder);
    return joined;
}

Lobby::~Lobby() {
    close();
}

void Lobby::replaceData(const core::Variant& value) const {
    if (state != State::Entered) {
        throw Failure::makeError(Failure::Code::NotOpen, "The player is not in the lobby, which has not entered yet, failed or closed.");
    }

    client.setData(value);
}

void Lobby::receive(core::FunctionRef<void(const Event&)> visitor) {
    reading.clear();
    std::swap(reading, events);
    for (const Event& event : reading) {
        visitor(event);
    }
}

void Lobby::close() noexcept {
    if (!client.isPresent()) {
        return;
    }

    std::exchange(client, {}).release();
    if (state == State::Entering || state == State::Entered) {
        state = State::Closed;
    }
}

void Lobby::follow(const core::Lifetime& lifetime, const core::Lifetime& holder) {
    // clang-format off
    ending = core::ScopedConnection(lifetime.onEnd([this] {
        apply({.kind = EventKind::Closed, .code = Failure::Code::NotOpen, .message = "The matchmaker of the lobby left the app."});
        close();
    }));
    // clang-format on
    holderEnding = core::ScopedConnection(holder.onEnd([this] { close(); }));
}

// The callback reaches the lobby only while it lives, so a matchmaker that reports after the lobby was destroyed changes nothing.
HaylenCallback Lobby::makeEvents(const std::shared_ptr<Lobby>& lobby) {
    // clang-format off
    std::function<void(const LobbyClient::Event&)> report = [living = std::weak_ptr<Lobby>(lobby)](const LobbyClient::Event& event) {
        if (const std::shared_ptr<Lobby> target = living.lock()) {
            target->apply(event);
        }
    };
    // clang-format on
    return core::ContractCallback::make(std::move(report));
}

// A lobby that failed or closed reports nothing more, so what its matchmaker sends after that is dropped.
void Lobby::apply(const LobbyClient::Event& event) {
    if (state == State::Failed || state == State::Closed) {
        return;
    }

    switch (event.kind) {
    case EventKind::Entered:
        state = State::Entered;
        id = event.lobby;
        inviteCode = event.inviteCode;
        localMember = event.member;
        maxMembers = event.maxMembers;
        data = event.data;
        break;
    case EventKind::Failed:
        end(State::Failed, event);
        break;
    case EventKind::Joined:
        members.push_back({.id = std::string(event.member), .name = std::string(event.name)});
        break;
    case EventKind::Left:
        std::erase_if(members, [&event](const Member& member) { return member.id == event.member; });
        break;
    case EventKind::DataChanged:
        data = event.data;
        break;
    case EventKind::OwnerChanged:
        owner = event.member;
        break;
    case EventKind::ConnectionChanged:
        if (const auto member = std::ranges::find(members, event.member, &Member::id); member != members.end()) {
            member->connected = event.connected;
        }

        break;
    case EventKind::Closed:
        end(State::Closed, event);
        break;
    }

    events.push_back({.kind = event.kind, .member = std::string(event.member), .name = std::string(event.name), .code = event.code, .message = std::string(event.message), .connected = event.connected});
}

void Lobby::end(State value, const LobbyClient::Event& event) {
    state = value;
    failed = true;
    failureCode = event.code;
    failureMessage = event.message;
}

} // namespace haylen::net
