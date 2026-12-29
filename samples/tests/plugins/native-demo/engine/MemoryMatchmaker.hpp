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
    [[nodiscard]] haylen::net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const haylen::net::MatchmakerClient::JoinOptions& options) override;
    [[nodiscard]] haylen::net::LobbyClient joinOrHostLobby(const haylen::core::Variant& filter, HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options) override;
    void findLobbies(const haylen::net::MatchmakerClient::SearchOptions& options, HaylenCallback done) override;

    // Reads a map of texts, numbers and booleans, which the noun names in the sentence of the failure. Throws `haylen::core::ContractError` for any other value.
    [[nodiscard]] static haylen::core::Variant readData(const haylen::core::Variant& data, std::string_view noun);

    void changeData(const MemoryLobby& place, const haylen::core::Variant& data);
    void tellMemberData(const MemoryLobby& place);
    void removeMember(const MemoryLobby& place, std::string_view member);
    void transferOwnership(const MemoryLobby& place, std::string_view member);
    void setLocked(const MemoryLobby& place, bool locked);
    void leave(MemoryLobby& place);

  private:
    using Visibility = haylen::net::MatchmakerClient::Visibility;

    struct Room {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        Visibility visibility = Visibility::Public;
        haylen::core::Variant data;
        std::string appVersion;
        bool locked = false;
        std::string owner;
        std::vector<MemoryLobby*> members;
    };

    [[nodiscard]] MemoryLobby& addPlace(std::string room, haylen::core::Variant data, haylen::core::ContractCallback events);
    [[nodiscard]] Room* findRoom(std::string_view lobby);
    void enter(Room& room, MemoryLobby& place);

    // The lobby of the place, which its owner alone changes. Throws `haylen::core::ContractError` with the refusal for another member.
    [[nodiscard]] Room& getOwned(const MemoryLobby& place, std::string_view refusal);
    [[nodiscard]] static bool isFound(const Room& room, const haylen::core::Variant& filter, std::string_view appVersion);
    static void tell(const Room& room, const haylen::net::LobbyClient::Event& event);
    [[nodiscard]] static std::string nameOf(std::string_view member);

    std::vector<Room> rooms;
    std::vector<std::unique_ptr<MemoryLobby>> places;
    std::uint32_t nextRoom = 1;
    std::uint32_t nextMember = 1;
};

} // namespace native_demo_plugin
