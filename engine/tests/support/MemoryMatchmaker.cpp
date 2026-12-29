#include "support/MemoryMatchmaker.hpp"

#include <algorithm>
#include <format>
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
    rooms.push_back({.id = std::format("room-{}", number), .code = std::format("CODE{}", number), .maxMembers = options.maxMembers, .visibility = options.visibility, .data = options.data, .owner = {}, .members = {}});
    Place& place = addPlace(rooms.back().id, std::move(held));
    enter(rooms.back(), place);
    return place.getClient();
}

net::LobbyClient MemoryMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events) {
    Room* room = findRoom(lobby);
    const bool open = room != nullptr && room->members.size() < room->maxMembers;

    // A place that could not enter belongs to no lobby, so its release tells no member anything.
    Place& place = addPlace(open ? room->id : std::string(), core::ContractCallback(events));
    if (!open) {
        const net::Failure failure = room == nullptr ? net::Failure{.code = net::Failure::Code::NotFound, .message = "No lobby has this ID or invite code."} : net::Failure{.code = net::Failure::Code::LobbyFull, .message = "The lobby is full."};
        place.report({.kind = net::LobbyClient::EventKind::Failed, .code = failure.code, .message = failure.message});
        return place.getClient();
    }

    enter(*room, place);
    return place.getClient();
}

// Every lobby that the search finds is copied first, so the answer borrows from copies that stay put while the callback runs.
void MemoryMatchmaker::findLobbies(const core::Variant& filter, HaylenCallback done) {
    const core::ContractCallback held(done);
    if (!filter.isNil() && filter.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The filter of a search is a map.");
    }

    std::vector<net::MatchmakerClient::LobbyInfo> found;
    for (const Room& room : rooms) {
        const bool open = room.visibility == net::MatchmakerClient::Visibility::Public && room.members.size() < room.maxMembers;
        if (open && matches(room.data, filter)) {
            found.push_back({.id = room.id, .memberCount = static_cast<std::uint32_t>(room.members.size()), .maxMembers = room.maxMembers, .data = room.data});
        }
    }

    std::vector<HaylenNetMatchmakerLobbyInfo> items;
    for (const net::MatchmakerClient::LobbyInfo& info : found) {
        items.push_back(net::MatchmakerClient::LobbyInfo::toC(info));
    }

    held.invoke(net::MatchmakerClient::Found::toC({.lobbies = items, .message = {}}).header);
}

void MemoryMatchmaker::Place::setData(const core::Variant& data) {
    Room* room = matchmaker.findRoom(roomId);
    if (room == nullptr || room->owner != memberId) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "Only the owner of the lobby changes its data.");
    }

    if (data.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The data of a lobby is a map.");
    }

    room->data = data;
    for (const Place* member : room->members) {
        member->report({.kind = net::LobbyClient::EventKind::DataChanged, .data = data});
    }
}

// Leaving destroys the place, so nothing runs after it.
void MemoryMatchmaker::Place::release() noexcept {
    matchmaker.leave(*this);
}

void MemoryMatchmaker::Place::report(const net::LobbyClient::Event& event) const {
    callback.invoke(net::LobbyClient::Event::toC(event).header);
}

MemoryMatchmaker::Place& MemoryMatchmaker::addPlace(std::string room, core::ContractCallback events) {
    places.push_back(std::make_unique<Place>(*this, std::move(room), std::format("player-{}", nextMember++), std::move(events)));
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

    place.report({.kind = net::LobbyClient::EventKind::Entered, .lobby = room.id, .inviteCode = room.code, .member = place.getMember(), .maxMembers = room.maxMembers, .data = room.data});
    place.report({.kind = net::LobbyClient::EventKind::OwnerChanged, .member = room.owner});
    for (const Place* member : room.members) {
        place.report({.kind = net::LobbyClient::EventKind::Joined, .member = member->getMember(), .name = nameOf(member->getMember())});
        if (member != &place) {
            member->report({.kind = net::LobbyClient::EventKind::Joined, .member = place.getMember(), .name = nameOf(place.getMember())});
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
