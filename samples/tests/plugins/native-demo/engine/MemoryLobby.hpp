#pragma once

#include <string>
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
    MemoryLobby(MemoryMatchmaker& owner, std::string room, std::string member, haylen::core::ContractCallback events) noexcept : matchmaker(owner), roomId(std::move(room)), memberId(std::move(member)), callback(std::move(events)) {}

    [[nodiscard]] const std::string& getRoom() const noexcept {
        return roomId;
    }

    [[nodiscard]] const std::string& getMember() const noexcept {
        return memberId;
    }

    void report(const haylen::net::LobbyClient::Event& event) const;

    void setData(const haylen::core::Variant& data) override;

    // Leaving destroys the place, so nothing runs after it.
    void release() noexcept override;

  private:
    MemoryMatchmaker& matchmaker;
    std::string roomId;
    std::string memberId;
    haylen::core::ContractCallback callback;
};

} // namespace native_demo_plugin
