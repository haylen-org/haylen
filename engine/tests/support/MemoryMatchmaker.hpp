#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/LobbyProvider.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakerProvider.hpp"

namespace haylen::test {

// A matchmaker that a test adds to `haylen.net.Matchmakers` as a plugin adds the lobbies of a store, whose lobbies live in its memory. Each lobby has the ID `room-<n>` and the invite code `CODE<n>`, and its members are `player-<n>` with the name `Player <n>` in the order they arrived. It reports everything at once, inside the call that causes it.
class MemoryMatchmaker final : public net::MatchmakerProvider {
  public:
    MemoryMatchmaker() = default;
    MemoryMatchmaker(const MemoryMatchmaker&) = delete;
    MemoryMatchmaker& operator=(const MemoryMatchmaker&) = delete;

    [[nodiscard]] net::LobbyClient hostLobby(HaylenCallback events, const net::MatchmakerClient::LobbyOptions& options) override;
    [[nodiscard]] net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const net::MatchmakerClient::JoinOptions& options) override;
    [[nodiscard]] net::LobbyClient joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const net::MatchmakerClient::LobbyOptions& options) override;
    void findLobbies(const net::MatchmakerClient::SearchOptions& options, HaylenCallback done) override;

    // The places that no holder released yet, which a holder that forgets its lobby leaves behind.
    [[nodiscard]] std::size_t getPlaceCount() const noexcept {
        return places.size();
    }

  private:
    struct Room;

    // The place of one member in a lobby, which reports to the callback of its holder.
    class Place final : public net::LobbyProvider {
      public:
        Place(MemoryMatchmaker& owner, std::string room, std::string member, core::Variant data, core::ContractCallback events) noexcept : matchmaker(owner), roomId(std::move(room)), memberId(std::move(member)), memberData(std::move(data)), callback(std::move(events)) {}

        void replaceData(const core::Variant& data) override;
        void replaceMemberData(const core::Variant& data) override;
        void removeMember(std::string_view member) override;
        void transferOwnership(std::string_view member) override;
        void setLocked(bool locked) override;
        void release() noexcept override;
        void report(const net::LobbyClient::Event& event) const;

        [[nodiscard]] const std::string& getRoom() const noexcept {
            return roomId;
        }

        [[nodiscard]] const std::string& getMember() const noexcept {
            return memberId;
        }

        [[nodiscard]] const core::Variant& getData() const noexcept {
            return memberData;
        }

      private:
        // The lobby of the place, which its owner alone changes. Throws `core::ContractError` for another member.
        [[nodiscard]] Room& getOwned(std::string_view refusal) const;

        MemoryMatchmaker& matchmaker;
        std::string roomId;
        std::string memberId;
        core::Variant memberData;
        core::ContractCallback callback;
    };

    struct Room {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        net::MatchmakerClient::Visibility visibility = net::MatchmakerClient::Visibility::Public;
        core::Variant data;
        std::string appVersion;
        bool locked = false;
        std::string owner;
        std::vector<Place*> members;
    };

    [[nodiscard]] Place& addPlace(std::string room, core::Variant data, core::ContractCallback events);
    [[nodiscard]] static bool isFound(const Room& room, const core::Variant& filter, std::string_view appVersion);
    static void tell(const Room& room, const net::LobbyClient::Event& event);
    [[nodiscard]] Room* findRoom(std::string_view lobby);
    void enter(Room& room, Place& place);
    void leave(Place& place);
    [[nodiscard]] static std::string nameOf(std::string_view member);
    [[nodiscard]] static bool matches(const core::Variant& data, const core::Variant& filter);

    std::vector<Room> rooms;
    std::vector<std::unique_ptr<Place>> places;
    std::uint32_t nextRoom = 1;
    std::uint32_t nextMember = 1;
};

} // namespace haylen::test
