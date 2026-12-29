#include "support/MemoryMatchmaker.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <span>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::test {

// The callback belongs to the matchmaker from the call on, so a refusal releases it as it throws.
net::LobbyClient MemoryMatchmaker::hostLobby(HaylenCallback events, const net::MatchmakerClient::LobbyOptions& options) {
    core::ContractCallback held(events);
    if (options.maxMembers == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A lobby holds at least one member.");
    }

    const std::uint32_t number = nextRoom++;
    rooms.push_back({.id = std::format("room-{}", number), .code = std::format("CODE{}", number), .maxMembers = options.maxMembers, .visibility = options.visibility, .data = options.data, .appVersion = std::string(options.appVersion), .owner = {}, .members = {}});
    Place& place = addPlace(rooms.back().id, options.memberData, std::move(held));
    enter(rooms.back(), place);
    return place.getClient();
}

net::LobbyClient MemoryMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events, const net::MatchmakerClient::JoinOptions& options) {
    Room* room = findRoom(lobby);
    std::optional<net::Failure> failure;
    if (room == nullptr) {
        failure = {.code = net::Failure::Code::NotFound, .message = "No lobby has this ID or invite code."};
    } else if (room->appVersion != options.appVersion) {
        failure = {.code = net::Failure::Code::VersionMismatch, .message = "The players of the lobby have another version of the app."};
    } else if (room->locked) {
        failure = {.code = net::Failure::Code::LobbyLocked, .message = "The lobby is locked, so nobody joins it."};
    } else if (room->members.size() >= room->maxMembers) {
        failure = {.code = net::Failure::Code::LobbyFull, .message = "The lobby is full."};
    }

    // A place that could not enter belongs to no lobby, so its release tells no member anything.
    Place& place = addPlace(failure ? std::string() : room->id, options.memberData, core::ContractCallback(events));
    if (failure) {
        place.report({.kind = net::LobbyClient::EventKind::Failed, .code = failure->code, .message = failure->message});
        return place.getClient();
    }

    enter(*room, place);
    return place.getClient();
}

net::LobbyClient MemoryMatchmaker::joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const net::MatchmakerClient::LobbyOptions& options) {
    const auto found = std::ranges::find_if(rooms, [&](const Room& room) { return isFound(room, filter, options.appVersion); });
    return found == rooms.end() ? hostLobby(events, options) : joinLobby(std::string(found->id), events, {.memberData = options.memberData, .appVersion = options.appVersion});
}

bool MemoryMatchmaker::isFound(const Room& room, const core::Variant& filter, std::string_view appVersion) {
    const bool open = room.visibility == net::MatchmakerClient::Visibility::Public && !room.locked && room.members.size() < room.maxMembers;
    return open && room.appVersion == appVersion && matches(room.data, filter);
}

// Every lobby that the search finds is copied first, so the answer borrows from copies that stay put while the callback runs.
void MemoryMatchmaker::findLobbies(const net::MatchmakerClient::SearchOptions& options, HaylenCallback done) {
    const core::ContractCallback held(done);
    if (!options.filter.isNil() && options.filter.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The filter of a search is a map.");
    }

    std::vector<net::MatchmakerClient::LobbyInfo> found;
    for (const Room& room : rooms) {
        if (isFound(room, options.filter, options.appVersion)) {
            found.push_back({.id = room.id, .memberCount = static_cast<std::uint32_t>(room.members.size()), .maxMembers = room.maxMembers, .data = room.data});
        }
    }

    std::vector<HaylenNetMatchmakerLobbyInfo> items;
    for (const net::MatchmakerClient::LobbyInfo& info : found) {
        items.push_back(net::MatchmakerClient::LobbyInfo::toC(info));
    }

    held.invoke(net::MatchmakerClient::Found::toC({.lobbies = items, .message = {}}).header);
}

void MemoryMatchmaker::Place::replaceData(const core::Variant& data) {
    Room& room = getOwned("Only the owner of the lobby changes its data.");
    if (data.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The data of a lobby is a map.");
    }

    room.data = data;
    tell(room, {.kind = net::LobbyClient::EventKind::DataChanged, .data = data});
}

void MemoryMatchmaker::Place::replaceMemberData(const core::Variant& data) {
    memberData = data;
    if (const Room* const room = matchmaker.findRoom(roomId); room != nullptr) {
        tell(*room, {.kind = net::LobbyClient::EventKind::MemberDataChanged, .member = memberId, .memberData = memberData});
    }
}

// The member keeps its place, which belongs to no lobby any more, until its holder releases it.
void MemoryMatchmaker::Place::removeMember(std::string_view member) {
    Room& room = getOwned("Only the owner of the lobby removes a member.");
    const auto found = std::ranges::find(room.members, member, &Place::getMember);
    Place& removed = **found;
    room.members.erase(found);
    removed.roomId.clear();
    removed.report({.kind = net::LobbyClient::EventKind::Closed, .code = net::Failure::Code::Removed, .message = "The owner of the lobby removed the player."});
    tell(room, {.kind = net::LobbyClient::EventKind::Left, .member = removed.memberId});
}

void MemoryMatchmaker::Place::transferOwnership(std::string_view member) {
    Room& room = getOwned("Only the owner of the lobby hands it to another member.");
    room.owner = member;
    tell(room, {.kind = net::LobbyClient::EventKind::OwnerChanged, .member = room.owner});
}

void MemoryMatchmaker::Place::setLocked(bool locked) {
    Room& room = getOwned("Only the owner of the lobby locks and unlocks it.");
    room.locked = locked;
    tell(room, {.kind = net::LobbyClient::EventKind::LockChanged, .locked = locked});
}

MemoryMatchmaker::Room& MemoryMatchmaker::Place::getOwned(std::string_view refusal) const {
    Room* const room = matchmaker.findRoom(roomId);
    if (room == nullptr || room->owner != memberId) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::string(refusal));
    }

    return *room;
}

void MemoryMatchmaker::tell(const Room& room, const net::LobbyClient::Event& event) {
    for (const Place* member : room.members) {
        member->report(event);
    }
}

// Leaving destroys the place, so nothing runs after it.
void MemoryMatchmaker::Place::release() noexcept {
    matchmaker.leave(*this);
}

void MemoryMatchmaker::Place::report(const net::LobbyClient::Event& event) const {
    callback.invoke(net::LobbyClient::Event::toC(event).header);
}

MemoryMatchmaker::Place& MemoryMatchmaker::addPlace(std::string room, core::Variant data, core::ContractCallback events) {
    places.push_back(std::make_unique<Place>(*this, std::move(room), std::format("player-{}", nextMember++), std::move(data), std::move(events)));
    return *places.back();
}

MemoryMatchmaker::Room* MemoryMatchmaker::findRoom(std::string_view lobby) {
    const auto found = std::ranges::find_if(rooms, [lobby](const Room& room) { return room.id == lobby || room.code == lobby; });
    return found != rooms.end() ? &*found : nullptr;
}

// A member that enters hears the lobby, its owner and every member, itself among them, and the members before it hear it join.
void MemoryMatchmaker::enter(Room& room, Place& place) {
    room.members.push_back(&place);
    if (room.owner.empty()) {
        room.owner = place.getMember();
    }

    place.report({.kind = net::LobbyClient::EventKind::Entered, .lobby = room.id, .inviteCode = room.code, .member = place.getMember(), .maxMembers = room.maxMembers, .data = room.data, .locked = room.locked});
    place.report({.kind = net::LobbyClient::EventKind::OwnerChanged, .member = room.owner});
    for (const Place* member : room.members) {
        place.report({.kind = net::LobbyClient::EventKind::Joined, .member = member->getMember(), .name = nameOf(member->getMember()), .memberData = member->getData()});
        if (member != &place) {
            member->report({.kind = net::LobbyClient::EventKind::Joined, .member = place.getMember(), .name = nameOf(place.getMember()), .memberData = place.getData()});
        }
    }
}

// The next member owns a lobby whose owner left, and a lobby that its last member left ends.
void MemoryMatchmaker::leave(Place& place) {
    const std::string member = place.getMember();
    const auto room = std::ranges::find_if(rooms, [&place](const Room& candidate) { return candidate.id == place.getRoom(); });
    if (room != rooms.end()) {
        std::erase(room->members, &place);
        for (const Place* other : room->members) {
            other->report({.kind = net::LobbyClient::EventKind::Left, .member = member});
        }

        if (room->owner == member && !room->members.empty()) {
            room->owner = room->members.front()->getMember();
            for (const Place* other : room->members) {
                other->report({.kind = net::LobbyClient::EventKind::OwnerChanged, .member = room->owner});
            }
        }

        if (room->members.empty()) {
            rooms.erase(room);
        }
    }

    std::erase_if(places, [&place](const std::unique_ptr<Place>& held) { return held.get() == &place; });
}

std::string MemoryMatchmaker::nameOf(std::string_view member) {
    return std::format("Player {}", member.substr(member.find('-') + 1));
}

bool MemoryMatchmaker::matches(const core::Variant& data, const core::Variant& filter) {
    if (filter.isNil()) {
        return true;
    }

    if (data.getKind() != core::Variant::Kind::Map) {
        return false;
    }

    const std::span<const std::string> keys = filter.getKeys();
    const std::span<const core::Variant> values = filter.getValues();
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const core::Variant* held = data.find(keys[index]);
        if (held == nullptr || *held != values[index]) {
            return false;
        }
    }

    return true;
}

} // namespace haylen::test
