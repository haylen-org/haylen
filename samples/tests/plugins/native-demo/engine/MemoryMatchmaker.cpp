#include "MemoryMatchmaker.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include <haylen/core/ContractError.hpp>

#include "LobbyData.hpp"

namespace native_demo_plugin {

using haylen::core::ContractCallback;
using haylen::core::ContractError;
using haylen::core::Variant;
using haylen::net::FailureCode;
using haylen::net::LobbyClient;
using haylen::net::MatchmakerClient;
using EventKind = LobbyClient::EventKind;

LobbyClient MemoryMatchmaker::hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) {
    ContractCallback held(events);
    if (options.maxMembers == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A lobby holds at least one member.");
    }

    Variant data = readData(options.data, "The data of a lobby");
    Variant memberData = readData(options.memberData, "The data of a member");
    const std::uint32_t number = nextRoom++;
    rooms.push_back({.id = std::format("lobby-{}", number), .code = std::format("DEMO{}", number), .maxMembers = options.maxMembers, .visibility = options.visibility, .data = std::move(data), .appVersion = std::string(options.appVersion), .owner = {}, .members = {}});
    MemoryLobby& place = addPlace(rooms.back().id, std::move(memberData), std::move(held));
    enter(rooms.back(), place);
    return place.getClient();
}

// A place that could not enter belongs to no lobby, so its release tells no member anything.
LobbyClient MemoryMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& options) {
    ContractCallback held(events);
    Variant memberData = readData(options.memberData, "The data of a member");
    Room* room = findRoom(lobby);
    std::optional<LobbyClient::Event> refusal;
    if (room == nullptr) {
        refusal = {.kind = EventKind::Failed, .code = FailureCode::NotFound, .message = "No lobby has this ID or invite code."};
    } else if (room->appVersion != options.appVersion) {
        refusal = {.kind = EventKind::Failed, .code = FailureCode::VersionMismatch, .message = "The players of the lobby have another version of the app."};
    } else if (room->locked) {
        refusal = {.kind = EventKind::Failed, .code = FailureCode::LobbyLocked, .message = "The lobby is locked, so nobody joins it."};
    } else if (room->members.size() >= room->maxMembers) {
        refusal = {.kind = EventKind::Failed, .code = FailureCode::LobbyFull, .message = "The lobby is full."};
    }

    MemoryLobby& place = addPlace(refusal ? std::string() : room->id, std::move(memberData), std::move(held));
    if (refusal) {
        place.report(*refusal);
    } else {
        enter(*room, place);
    }

    return place.getClient();
}

// The search and the join are one step, as a service decides them on its server, so nobody takes the last place in between.
LobbyClient MemoryMatchmaker::joinOrHostLobby(const Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& options) {
    const std::optional<Variant> wanted = LobbyData::read(filter);
    const auto found = std::ranges::find_if(rooms, [&](const Room& room) { return wanted && isFound(room, *wanted, options.appVersion); });
    return found == rooms.end() ? hostLobby(events, options) : joinLobby(std::string(found->id), events, {.memberData = options.memberData, .appVersion = options.appVersion});
}

bool MemoryMatchmaker::isFound(const Room& room, const Variant& filter, std::string_view appVersion) {
    const bool open = room.visibility == Visibility::Public && !room.locked && room.members.size() < room.maxMembers;
    return open && room.appVersion == appVersion && LobbyData::holds(room.data, filter);
}

Variant MemoryMatchmaker::readData(const Variant& data, std::string_view noun) {
    std::optional<Variant> read = LobbyData::read(data);
    if (!read) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("{} is a map of texts, numbers and booleans.", noun));
    }

    return std::move(*read);
}

// The answer borrows the ID and the data of every lobby it found, which stay put while the callback runs.
void MemoryMatchmaker::findLobbies(const MatchmakerClient::SearchOptions& options, HaylenCallback done) {
    const ContractCallback held(done);
    const std::optional<Variant> wanted = LobbyData::read(options.filter);
    if (!wanted) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The filter of a search is a map of texts, numbers and booleans.");
    }

    std::vector<HaylenNetMatchmakerLobbyInfo> found;
    for (const Room& room : rooms) {
        if (isFound(room, *wanted, options.appVersion)) {
            found.push_back(MatchmakerClient::LobbyInfo::toC({.id = room.id, .memberCount = static_cast<std::uint32_t>(room.members.size()), .maxMembers = room.maxMembers, .data = room.data}));
        }
    }

    held.invoke(MatchmakerClient::Found::toC({.lobbies = found}).header);
}

void MemoryMatchmaker::changeData(const MemoryLobby& place, const Variant& data) {
    Room& room = getOwned(place, "Only the owner of the lobby changes its data.");
    room.data = readData(data, "The data of a lobby");
    tell(room, {.kind = EventKind::DataChanged, .data = room.data});
}

void MemoryMatchmaker::tellMemberData(const MemoryLobby& place) {
    if (const Room* const room = findRoom(place.getRoom()); room != nullptr) {
        tell(*room, {.kind = EventKind::MemberDataChanged, .member = place.getMember(), .memberData = place.getData()});
    }
}

void MemoryMatchmaker::removeMember(const MemoryLobby& place, std::string_view member) {
    Room& room = getOwned(place, "Only the owner of the lobby removes a member.");
    const auto found = std::ranges::find(room.members, member, &MemoryLobby::getMember);
    if (found == room.members.end() || member == room.owner) {
        throw ContractError(HAYLEN_RESULT_FAILED, "The lobby has no other member of this ID.");
    }

    MemoryLobby& removed = **found;
    room.members.erase(found);
    removed.end({.kind = EventKind::Closed, .code = FailureCode::Removed, .message = "The owner of the lobby removed the player."});
    tell(room, {.kind = EventKind::Left, .member = removed.getMember()});
}

void MemoryMatchmaker::transferOwnership(const MemoryLobby& place, std::string_view member) {
    Room& room = getOwned(place, "Only the owner of the lobby hands it to another member.");
    if (std::ranges::find(room.members, member, &MemoryLobby::getMember) == room.members.end()) {
        throw ContractError(HAYLEN_RESULT_FAILED, "The lobby has no member of this ID.");
    }

    room.owner = member;
    tell(room, {.kind = EventKind::OwnerChanged, .member = room.owner});
}

void MemoryMatchmaker::setLocked(const MemoryLobby& place, bool locked) {
    Room& room = getOwned(place, "Only the owner of the lobby locks and unlocks it.");
    room.locked = locked;
    tell(room, {.kind = EventKind::LockChanged, .locked = locked});
}

MemoryMatchmaker::Room& MemoryMatchmaker::getOwned(const MemoryLobby& place, std::string_view refusal) {
    Room* const room = findRoom(place.getRoom());
    if (room == nullptr || room->owner != place.getMember()) {
        throw ContractError(HAYLEN_RESULT_FAILED, std::string(refusal));
    }

    return *room;
}

void MemoryMatchmaker::tell(const Room& room, const LobbyClient::Event& event) {
    for (const MemoryLobby* member : room.members) {
        member->report(event);
    }
}

// The next member owns a lobby whose owner left, and a lobby that its last member left ends.
void MemoryMatchmaker::leave(MemoryLobby& place) {
    const std::string member = place.getMember();
    const auto room = std::ranges::find_if(rooms, [&place](const Room& candidate) { return candidate.id == place.getRoom(); });
    if (room != rooms.end()) {
        std::erase(room->members, &place);
        tell(*room, {.kind = EventKind::Left, .member = member});
        if (room->owner == member && !room->members.empty()) {
            room->owner = room->members.front()->getMember();
            tell(*room, {.kind = EventKind::OwnerChanged, .member = room->owner});
        }

        if (room->members.empty()) {
            rooms.erase(room);
        }
    }

    std::erase_if(places, [&place](const std::unique_ptr<MemoryLobby>& held) { return held.get() == &place; });
}

MemoryLobby& MemoryMatchmaker::addPlace(std::string room, Variant data, ContractCallback events) {
    places.push_back(std::make_unique<MemoryLobby>(*this, std::move(room), std::format("member-{}", nextMember++), std::move(data), std::move(events)));
    return *places.back();
}

MemoryMatchmaker::Room* MemoryMatchmaker::findRoom(std::string_view lobby) {
    const auto found = std::ranges::find_if(rooms, [lobby](const Room& room) { return room.id == lobby || room.code == lobby; });
    return found != rooms.end() ? &*found : nullptr;
}

// A member that enters hears the lobby, its owner and every member, itself among them, and the members before it hear it join.
void MemoryMatchmaker::enter(Room& room, MemoryLobby& place) {
    room.members.push_back(&place);
    if (room.owner.empty()) {
        room.owner = place.getMember();
    }

    place.report({.kind = EventKind::Entered, .lobby = room.id, .inviteCode = room.code, .member = place.getMember(), .maxMembers = room.maxMembers, .data = room.data, .locked = room.locked});
    place.report({.kind = EventKind::OwnerChanged, .member = room.owner});

    const std::string arrivingName = nameOf(place.getMember());
    for (const MemoryLobby* member : room.members) {
        const std::string memberName = nameOf(member->getMember());
        place.report({.kind = EventKind::Joined, .member = member->getMember(), .name = memberName, .memberData = member->getData()});
        if (member != &place) {
            member->report({.kind = EventKind::Joined, .member = place.getMember(), .name = arrivingName, .memberData = place.getData()});
        }
    }
}

std::string MemoryMatchmaker::nameOf(std::string_view member) {
    return std::format("Player {}", member.substr(member.find('-') + 1));
}

} // namespace native_demo_plugin
