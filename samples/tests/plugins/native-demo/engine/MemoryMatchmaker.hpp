#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenNet.h>

#include "HeldCallback.hpp"
#include "LobbyData.hpp"
#include "MemoryLobby.hpp"

namespace native_demo {

// The matchmaker "native-demo.Lobbies", whose lobbies live in the memory of the app, as a plugin brings the lobbies of a store or of a cloud service. Each lobby has the ID "lobby-<n>" and the invite code "DEMO<n>", and its members are "member-<n>" with the name "Player <n>" in the order they arrived. It reports everything at once, inside the call that causes it.
class MemoryMatchmaker final {
  public:
    MemoryMatchmaker() = default;
    MemoryMatchmaker(const MemoryMatchmaker&) = delete;
    MemoryMatchmaker& operator=(const MemoryMatchmaker&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    HaylenResult changeData(const MemoryLobby& place, HaylenVariant data, HaylenError* error);
    void leave(MemoryLobby& place);

  private:
    struct Room {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        std::uint32_t visibility = HAYLEN_NET_MATCHMAKER_VISIBILITY_PUBLIC;
        LobbyData data;
        std::string owner;
        std::vector<const MemoryLobby*> members;
    };

    static HaylenResult hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) noexcept;
    static HaylenResult joinLobby(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept;
    static HaylenResult findLobbies(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error) noexcept;

    HaylenResult host(HeldCallback events, const HaylenNetMatchmakerLobbyOptions& options, HaylenObject* result, HaylenError* error);
    HaylenResult join(std::string_view lobby, HeldCallback events, HaylenObject* result);
    HaylenResult find(HaylenVariant filter, const HeldCallback& done, HaylenError* error);
    [[nodiscard]] MemoryLobby& addPlace(std::string room, HeldCallback events);
    [[nodiscard]] Room* findRoom(std::string_view lobby);
    void enter(Room& room, const MemoryLobby& place);
    [[nodiscard]] static std::string nameOf(std::string_view member);

    static const HaylenNetMatchmakerTable kTable;

    std::vector<Room> rooms;
    std::vector<std::unique_ptr<MemoryLobby>> places;
    std::uint32_t nextRoom = 1;
    std::uint32_t nextMember = 1;
};

} // namespace native_demo
