#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <haylen/core/ContractCallback.hpp>
#include <haylen/core/Variant.hpp>
#include <haylen/net/LobbyClient.hpp>
#include <haylen/net/MatchmakerClient.hpp>
#include <haylen/net/MatchmakerProvider.hpp>

#include "MemoryLobby.hpp"

namespace native_demo_plugin {

// The matchmaker "native-demo.Lobbies", whose lobbies live in the memory of the app, as a plugin brings the lobbies of a store or of a cloud service. Each lobby has the ID "lobby-<n>" and the invite code "DEMO<n>", and its members are "member-<n>" with the name "Player <n>" in the order they arrived. It reports everything at once, inside the call that causes it.
class MemoryMatchmaker final : public haylen::net::MatchmakerProvider {
  public:
    // The callback of every call belongs to the matchmaker from the call on, so a refusal releases it.
    [[nodiscard]] haylen::net::LobbyClient hostLobby(HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options) override;
    [[nodiscard]] haylen::net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events) override;
    void findLobbies(const haylen::core::Variant& filter, HaylenCallback done) override;

    void changeData(const MemoryLobby& place, const haylen::core::Variant& data);
    void leave(MemoryLobby& place);

  private:
    using Visibility = haylen::net::MatchmakerClient::Visibility;

    struct Room {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        Visibility visibility = Visibility::Public;
        haylen::core::Variant data;
        std::string owner;
        std::vector<const MemoryLobby*> members;
    };

    [[nodiscard]] MemoryLobby& addPlace(std::string room, haylen::core::ContractCallback events);
    [[nodiscard]] Room* findRoom(std::string_view lobby);
    void enter(Room& room, const MemoryLobby& place);
    [[nodiscard]] static std::string nameOf(std::string_view member);

    std::vector<Room> rooms;
    std::vector<std::unique_ptr<MemoryLobby>> places;
    std::uint32_t nextRoom = 1;
    std::uint32_t nextMember = 1;
};

} // namespace native_demo_plugin
