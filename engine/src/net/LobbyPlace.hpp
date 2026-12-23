#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LobbyProvider.hpp"
#include "net/LobbyProtocol.hpp"

namespace haylen::net {

class LobbyConnection;
class LobbyPeer;

// The place of a player in a lobby of a `LobbyConnection`, which keeps the connection alive until its holder releases it and hands what the server tells of the lobby to the callback of its holder and to the peer that joins its members.
class LobbyPlace final : public LobbyProvider {
  public:
    LobbyPlace(std::shared_ptr<LobbyConnection> holder, std::uint32_t value, core::ContractCallback callback) noexcept;

    void setData(const core::Variant& data) override;
    void release() noexcept override;

    void hear(const LobbyProtocol::Message& message);

    // Reports that the player is in the lobby no more, or that it never entered, with the reason.
    void end(std::string_view reason);

    // Hands the place the one peer that joins its members, or takes it away.
    void setPeer(LobbyPeer* value);

    [[nodiscard]] LobbyPeer* getPeer() const noexcept {
        return peer;
    }

    [[nodiscard]] std::uint32_t getNumber() const noexcept {
        return number;
    }

    [[nodiscard]] std::uint32_t getMember() const noexcept {
        return member;
    }

    [[nodiscard]] bool isOwner() const noexcept {
        return owner != 0 && owner == member;
    }

    // Whether the player is in the lobby with the ID.
    [[nodiscard]] bool holds(std::string_view lobby) const noexcept {
        return state == State::Entered && id == lobby;
    }

    [[nodiscard]] bool isEnded() const noexcept {
        return state == State::Ended;
    }

  private:
    enum class State : std::uint8_t {
        Entering,
        Entered,
        Ended,
    };

    void hearPeer(const LobbyProtocol::Message& message);
    void report(const LobbyClient::Event& event) const;

    std::shared_ptr<LobbyConnection> connection;
    std::uint32_t number = 0;
    core::ContractCallback events;
    State state = State::Entering;
    std::string id;
    std::uint32_t member = 0;
    std::uint32_t owner = 0;
    LobbyPeer* peer = nullptr;

    // The peers that were released before the server answered them, whose answers belong to nobody.
    std::uint32_t staleAnswers = 0;
};

} // namespace haylen::net
