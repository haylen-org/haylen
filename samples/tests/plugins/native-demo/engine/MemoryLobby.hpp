#pragma once

#include <string>
#include <string_view>
#include <utility>

#include <haylen/core/ContractCallback.hpp>
#include <haylen/core/Variant.hpp>
#include <haylen/net/LobbyClient.hpp>
#include <haylen/net/LobbyProvider.hpp>

namespace native_demo_plugin {

class MemoryMatchmaker;

// The place of one member in a lobby of the demo matchmaker, which reports what happens to the lobby to the callback of whoever opened it.
class MemoryLobby final : public haylen::net::LobbyProvider {
  public:
    MemoryLobby(MemoryMatchmaker& owner, std::string room, std::string member, haylen::core::Variant data, haylen::core::ContractCallback events) noexcept : matchmaker(owner), roomId(std::move(room)), memberId(std::move(member)), memberData(std::move(data)), callback(std::move(events)) {}

    [[nodiscard]] const std::string& getRoom() const noexcept {
        return roomId;
    }

    [[nodiscard]] const std::string& getMember() const noexcept {
        return memberId;
    }

    [[nodiscard]] const haylen::core::Variant& getData() const noexcept {
        return memberData;
    }

    void report(const haylen::net::LobbyClient::Event& event) const;

    // Ends the place, which belongs to no lobby any more and stays with its holder until the holder releases it.
    void end(const haylen::net::LobbyClient::Event& reason);

    void replaceData(const haylen::core::Variant& data) override;
    void replaceMemberData(const haylen::core::Variant& data) override;
    void removeMember(std::string_view member) override;
    void transferOwnership(std::string_view member) override;
    void setLocked(bool locked) override;

    // Leaving destroys the place, so nothing runs after it.
    void release() noexcept override;

  private:
    MemoryMatchmaker& matchmaker;
    std::string roomId;
    std::string memberId;
    haylen::core::Variant memberData;
    haylen::core::ContractCallback callback;
};

} // namespace native_demo_plugin
