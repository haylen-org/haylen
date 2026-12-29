#include "haylen/net/Lobby.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::net {

std::shared_ptr<Lobby> Lobby::host(MatchmakerClient matchmaker, const Options& options, const core::Lifetime& lifetime, const core::Lifetime& holder) {
    std::shared_ptr<Lobby> lobby(new Lobby());
    const MatchmakerClient::LobbyOptions settings{.maxMembers = options.maxMembers, .visibility = options.visibility, .data = options.data, .memberData = options.memberData, .appVersion = options.appVersion};
    lobby->client = matchmaker.hostLobby(makeEvents(lobby), settings);
    lobby->follow(lifetime, holder);
    return lobby;
}

std::shared_ptr<Lobby> Lobby::join(MatchmakerClient matchmaker, std::string_view lobby, const JoinOptions& options, const core::Lifetime& lifetime, const core::Lifetime& holder) {
    std::shared_ptr<Lobby> joined(new Lobby());
    joined->client = matchmaker.joinLobby(lobby, makeEvents(joined), {.memberData = options.memberData, .appVersion = options.appVersion});
    joined->follow(lifetime, holder);
    return joined;
}

std::shared_ptr<Lobby> Lobby::joinOrHost(MatchmakerClient matchmaker, const core::Variant& filter, const Options& options, const core::Lifetime& lifetime, const core::Lifetime& holder) {
    std::shared_ptr<Lobby> lobby(new Lobby());
    const core::Variant merged = mergeData(options.data, filter);
    const MatchmakerClient::LobbyOptions settings{.maxMembers = options.maxMembers, .visibility = options.visibility, .data = merged, .memberData = options.memberData, .appVersion = options.appVersion};
    lobby->client = matchmaker.joinOrHostLobby(filter, makeEvents(lobby), settings);
    lobby->follow(lifetime, holder);
    return lobby;
}

core::Variant Lobby::toMap(const core::Variant& data) {
    return data.isNil() ? core::Variant::fromMap({}) : data;
}

core::Variant Lobby::mergeData(const core::Variant& data, const core::Variant& filter) {
    if (filter.getKind() != core::Variant::Kind::Map || (!data.isNil() && data.getKind() != core::Variant::Kind::Map)) {
        return data;
    }

    std::vector<std::pair<std::string, core::Variant>> entries;
    for (std::size_t index = 0; index < filter.getKeys().size(); ++index) {
        const std::string& key = filter.getKeys()[index];
        const core::Variant& wanted = filter.getValues()[index];
        const core::Variant* const given = data.isNil() ? nullptr : data.find(key);
        if (given != nullptr && *given != wanted) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The data of the lobby and the filter hold different values for \"{}\", so no player with the same filter would find the lobby.", key));
        }

        entries.emplace_back(key, wanted);
    }

    for (std::size_t index = 0; !data.isNil() && index < data.getKeys().size(); ++index) {
        if (filter.find(data.getKeys()[index]) == nullptr) {
            entries.emplace_back(data.getKeys()[index], data.getValues()[index]);
        }
    }

    return core::Variant::fromMap(std::move(entries));
}

Lobby::~Lobby() {
    close();
}

void Lobby::replaceData(const core::Variant& value) const {
    requireEntered();
    client.replaceData(value);
}

void Lobby::replaceMemberData(const core::Variant& value) const {
    requireEntered();
    client.replaceMemberData(value);
}

void Lobby::removeMember(std::string_view member) const {
    requireOtherMember(member);
    client.removeMember(member);
}

void Lobby::transferOwnership(std::string_view member) const {
    requireOtherMember(member);
    client.transferOwnership(member);
}

void Lobby::setLocked(bool value) const {
    requireEntered();
    client.setLocked(value);
}

void Lobby::requireEntered() const {
    if (state != State::Entered) {
        throw Failure::makeError(Failure::Code::NotOpen, "The player is not in the lobby, which has not entered yet, failed or closed.");
    }
}

void Lobby::requireOtherMember(std::string_view member) const {
    requireEntered();
    if (member == localMember || std::ranges::find(members, member, &Member::id) == members.end()) {
        throw Failure::makeError(Failure::Code::NotFound, std::format("No other member of the lobby has the ID \"{}\".", member));
    }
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
        locked = event.locked;
        data = event.data;
        break;
    case EventKind::Failed:
        end(State::Failed, event);
        break;
    case EventKind::Joined:
        members.push_back({.id = std::string(event.member), .name = std::string(event.name), .data = toMap(event.memberData)});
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
    case EventKind::MemberDataChanged:
        if (const auto member = std::ranges::find(members, event.member, &Member::id); member != members.end()) {
            member->data = toMap(event.memberData);
        }

        break;
    case EventKind::LockChanged:
        locked = event.locked;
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
