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

    std::optional<Variant> data = LobbyData::read(options.data);
    if (!data) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The data of a lobby is a map of texts, numbers and booleans.");
    }

    const std::uint32_t number = nextRoom++;
    rooms.push_back({.id = std::format("lobby-{}", number), .code = std::format("DEMO{}", number), .maxMembers = options.maxMembers, .visibility = options.visibility, .data = std::move(*data), .owner = {}, .members = {}});
    MemoryLobby& place = addPlace(rooms.back().id, std::move(held));
    enter(rooms.back(), place);
    return place.getClient();
}

// A place that could not enter belongs to no lobby, so its release tells no member anything.
LobbyClient MemoryMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events) {
    ContractCallback held(events);
    Room* room = findRoom(lobby);
    const bool open = room != nullptr && room->members.size() < room->maxMembers;
    MemoryLobby& place = addPlace(open ? room->id : std::string(), std::move(held));
    if (open) {
        enter(*room, place);
    } else {
        const bool missing = room == nullptr;
        place.report({.kind = EventKind::Failed, .code = missing ? FailureCode::NotFound : FailureCode::LobbyFull, .message = missing ? "No lobby has this ID or invite code." : "The lobby is full."});
    }

    return place.getClient();
}

// The answer borrows the ID and the data of every lobby it found, which stay put while the callback runs.
void MemoryMatchmaker::findLobbies(const Variant& filter, HaylenCallback done) {
    const ContractCallback held(done);
    const std::optional<Variant> wanted = LobbyData::read(filter);
    if (!wanted) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The filter of a search is a map of texts, numbers and booleans.");
    }

    std::vector<HaylenNetMatchmakerLobbyInfo> found;
    for (const Room& room : rooms) {
        const bool open = room.visibility == Visibility::Public && room.members.size() < room.maxMembers;
        if (open && LobbyData::holds(room.data, *wanted)) {
            found.push_back(MatchmakerClient::LobbyInfo::toC({.id = room.id, .memberCount = static_cast<std::uint32_t>(room.members.size()), .maxMembers = room.maxMembers, .data = room.data}));
        }
    }

    held.invoke(MatchmakerClient::Found::toC({.lobbies = found}).header);
}

void MemoryMatchmaker::changeData(const MemoryLobby& place, const Variant& data) {
    Room* room = findRoom(place.getRoom());
    if (room == nullptr || room->owner != place.getMember()) {
        throw ContractError(HAYLEN_RESULT_FAILED, "Only the owner of the lobby changes its data.");
    }

    std::optional<Variant> changed = data.isNil() ? std::nullopt : LobbyData::read(data);
    if (!changed) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The data of a lobby is a map of texts, numbers and booleans.");
    }

    room->data = std::move(*changed);
    for (const MemoryLobby* member : room->members) {
        member->report({.kind = EventKind::DataChanged, .data = room->data});
    }
}

// The next member owns a lobby whose owner left, and a lobby that its last member left ends.
void MemoryMatchmaker::leave(MemoryLobby& place) {
    const std::string member = place.getMember();
    const auto room = std::ranges::find_if(rooms, [&place](const Room& candidate) { return candidate.id == place.getRoom(); });
    if (room != rooms.end()) {
        std::erase(room->members, &place);
        for (const MemoryLobby* other : room->members) {
            other->report({.kind = EventKind::Left, .member = member});
        }

        if (room->owner == member && !room->members.empty()) {
            room->owner = room->members.front()->getMember();
            for (const MemoryLobby* other : room->members) {
                other->report({.kind = EventKind::OwnerChanged, .member = room->owner});
            }
        }

        if (room->members.empty()) {
            rooms.erase(room);
        }
    }

    std::erase_if(places, [&place](const std::unique_ptr<MemoryLobby>& held) { return held.get() == &place; });
}

MemoryLobby& MemoryMatchmaker::addPlace(std::string room, ContractCallback events) {
    places.push_back(std::make_unique<MemoryLobby>(*this, std::move(room), std::format("member-{}", nextMember++), std::move(events)));
    return *places.back();
}

MemoryMatchmaker::Room* MemoryMatchmaker::findRoom(std::string_view lobby) {
    const auto found = std::ranges::find_if(rooms, [lobby](const Room& room) { return room.id == lobby || room.code == lobby; });
    return found != rooms.end() ? &*found : nullptr;
}

// A member that enters hears the lobby, its owner and every member, itself among them, and the members before it hear it join.
void MemoryMatchmaker::enter(Room& room, const MemoryLobby& place) {
    room.members.push_back(&place);
    if (room.owner.empty()) {
        room.owner = place.getMember();
    }

    place.report({.kind = EventKind::Entered, .lobby = room.id, .inviteCode = room.code, .member = place.getMember(), .maxMembers = room.maxMembers, .data = room.data});
    place.report({.kind = EventKind::OwnerChanged, .member = room.owner});

    const std::string arrivingName = nameOf(place.getMember());
    for (const MemoryLobby* member : room.members) {
        const std::string memberName = nameOf(member->getMember());
        place.report({.kind = EventKind::Joined, .member = member->getMember(), .name = memberName});
        if (member != &place) {
            member->report({.kind = EventKind::Joined, .member = place.getMember(), .name = arrivingName});
        }
    }
}

std::string MemoryMatchmaker::nameOf(std::string_view member) {
    return std::format("Player {}", member.substr(member.find('-') + 1));
}

} // namespace native_demo_plugin
