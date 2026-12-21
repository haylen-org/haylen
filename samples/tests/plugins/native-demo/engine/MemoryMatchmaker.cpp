#include "MemoryMatchmaker.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "Contract.hpp"

namespace native_demo {

const HaylenNetMatchmakerTable MemoryMatchmaker::kTable{&MemoryMatchmaker::hostLobby, &MemoryMatchmaker::joinLobby, &MemoryMatchmaker::findLobbies};

HaylenResult MemoryMatchmaker::changeData(const MemoryLobby& place, HaylenVariant data, HaylenError* error) {
    Room* room = findRoom(place.getRoom());
    if (room == nullptr || room->owner != place.getMember()) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "Only the owner of the lobby changes its data.");
    }

    std::optional<LobbyData> changed = data.kind == HAYLEN_VARIANT_MAP ? LobbyData::read(data) : std::nullopt;
    if (!changed) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a lobby is a map of texts, numbers and booleans.");
    }

    room->data = std::move(*changed);
    HaylenNetLobbyEvent event = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED);
    event.data = room->data.view();
    for (const MemoryLobby* member : room->members) {
        member->report(event);
    }

    return HAYLEN_RESULT_OK;
}

// The next member owns a lobby whose owner left, and a lobby that its last member left ends.
void MemoryMatchmaker::leave(MemoryLobby& place) {
    const std::string member = place.getMember();
    const auto room = std::ranges::find_if(rooms, [&place](const Room& candidate) { return candidate.id == place.getRoom(); });
    if (room != rooms.end()) {
        std::erase(room->members, &place);
        HaylenNetLobbyEvent left = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_LEFT);
        left.member = Contract::text(member);
        for (const MemoryLobby* other : room->members) {
            other->report(left);
        }

        if (room->owner == member && !room->members.empty()) {
            room->owner = room->members.front()->getMember();
            HaylenNetLobbyEvent owner = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED);
            owner.member = Contract::text(room->owner);
            for (const MemoryLobby* other : room->members) {
                other->report(owner);
            }
        }

        if (room->members.empty()) {
            rooms.erase(room);
        }
    }

    std::erase_if(places, [&place](const std::unique_ptr<MemoryLobby>& held) { return held.get() == &place; });
}

// The callback belongs to the matchmaker from the call on, so a refusal releases it.
HaylenResult MemoryMatchmaker::hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) noexcept {
    HeldCallback held(events);
    auto* matchmaker = static_cast<MemoryMatchmaker*>(self);
    return Contract::guard(error, [&] { return matchmaker->host(std::move(held), *options, result, error); });
}

HaylenResult MemoryMatchmaker::joinLobby(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
    HeldCallback held(events);
    auto* matchmaker = static_cast<MemoryMatchmaker*>(self);
    return Contract::guard(error, [&] { return matchmaker->join(Contract::view(lobby), std::move(held), result); });
}

HaylenResult MemoryMatchmaker::findLobbies(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error) noexcept {
    const HeldCallback held(done);
    auto* matchmaker = static_cast<MemoryMatchmaker*>(self);
    return Contract::guard(error, [&] { return matchmaker->find(filter, held, error); });
}

HaylenResult MemoryMatchmaker::host(HeldCallback events, const HaylenNetMatchmakerLobbyOptions& options, HaylenObject* result, HaylenError* error) {
    if (options.maxMembers == 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "A lobby holds at least one member.");
    }

    std::optional<LobbyData> data = LobbyData::read(options.data);
    if (!data) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a lobby is a map of texts, numbers and booleans.");
    }

    const std::uint32_t number = nextRoom++;
    rooms.push_back({.id = std::format("lobby-{}", number), .code = std::format("DEMO{}", number), .maxMembers = options.maxMembers, .visibility = options.visibility, .data = std::move(*data), .owner = {}, .members = {}});
    MemoryLobby& place = addPlace(rooms.back().id, std::move(events));
    enter(rooms.back(), place);
    *result = place.getObject();
    return HAYLEN_RESULT_OK;
}

// A place that could not enter belongs to no lobby, so its release tells no member anything.
HaylenResult MemoryMatchmaker::join(std::string_view lobby, HeldCallback events, HaylenObject* result) {
    Room* room = findRoom(lobby);
    const bool open = room != nullptr && room->members.size() < room->maxMembers;
    MemoryLobby& place = addPlace(open ? room->id : std::string(), std::move(events));
    *result = place.getObject();
    if (open) {
        enter(*room, place);
        return HAYLEN_RESULT_OK;
    }

    HaylenNetLobbyEvent failed = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED);
    failed.message = Contract::text(room == nullptr ? "No lobby has this ID or invite code." : "The lobby is full.");
    place.report(failed);
    return HAYLEN_RESULT_OK;
}

// The answer borrows the data of every room it found, which stays put while the callback runs.
HaylenResult MemoryMatchmaker::find(HaylenVariant filter, const HeldCallback& done, HaylenError* error) {
    const std::optional<LobbyData> wanted = LobbyData::read(filter);
    if (!wanted) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter of a search is a map of texts, numbers and booleans.");
    }

    std::vector<HaylenNetMatchmakerLobbyInfo> found;
    for (Room& room : rooms) {
        const bool open = room.visibility == HAYLEN_NET_MATCHMAKER_VISIBILITY_PUBLIC && room.members.size() < room.maxMembers;
        if (!open || !room.data.holds(*wanted)) {
            continue;
        }

        HaylenNetMatchmakerLobbyInfo info{};
        info.header.type = HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE;
        info.lobby = Contract::text(room.id);
        info.members = static_cast<std::uint32_t>(room.members.size());
        info.maxMembers = room.maxMembers;
        info.data = room.data.view();
        found.push_back(info);
    }

    HaylenNetMatchmakerFound answer{};
    answer.header.type = HAYLEN_NET_MATCHMAKER_FOUND_TYPE;
    answer.lobbies = found.data();
    answer.lobbiesCount = found.size();
    done.invoke(answer.header);
    return HAYLEN_RESULT_OK;
}

MemoryLobby& MemoryMatchmaker::addPlace(std::string room, HeldCallback events) {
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

    HaylenNetLobbyEvent entered = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED);
    entered.lobby = Contract::text(room.id);
    entered.code = Contract::text(room.code);
    entered.member = Contract::text(place.getMember());
    entered.maxMembers = room.maxMembers;
    entered.data = room.data.view();
    place.report(entered);

    HaylenNetLobbyEvent owner = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED);
    owner.member = Contract::text(room.owner);
    place.report(owner);

    const std::string arrivingName = nameOf(place.getMember());
    for (const MemoryLobby* member : room.members) {
        const std::string memberName = nameOf(member->getMember());
        HaylenNetLobbyEvent joined = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_JOINED);
        joined.member = Contract::text(member->getMember());
        joined.name = Contract::text(memberName);
        place.report(joined);
        if (member == &place) {
            continue;
        }

        HaylenNetLobbyEvent arrived = MemoryLobby::makeEvent(HAYLEN_NET_LOBBY_EVENT_KIND_JOINED);
        arrived.member = Contract::text(place.getMember());
        arrived.name = Contract::text(arrivingName);
        member->report(arrived);
    }
}

std::string MemoryMatchmaker::nameOf(std::string_view member) {
    return std::format("Player {}", member.substr(member.find('-') + 1));
}

} // namespace native_demo
