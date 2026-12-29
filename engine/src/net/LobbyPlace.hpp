#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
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

    void setData(const core::Variant& value) override;
    void release() noexcept override;

    void hear(const LobbyProtocol::Message& message);

    // Reports that the player is in the lobby no more, or that it never entered, with the reason.
    void end(std::string_view reason);

    // The connection to the server ended, which ends a place that the player has not entered yet and keeps the others until the server tells of them again.
    void loseServer(std::string_view reason);

    // Ends a place whose server is gone for good, whose peer keeps the players that it reaches directly.
    void detach(std::string_view reason);

    // Whether the place waits for the server to tell of it again.
    [[nodiscard]] bool isLost() const noexcept {
        return lost;
    }

    // Asks the server to open the peer of the place, or leaves that to the return of the server.
    void askForPeer();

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
    void hearMember(const LobbyProtocol::Message& message);

    // Reports what changed while the player was away, once the server told all that it knows of the place.
    void settle();

    void finish(std::string_view reason);
    void report(const LobbyClient::Event& event) const;

    std::shared_ptr<LobbyConnection> connection;
    std::uint32_t number = 0;
    core::ContractCallback events;
    State state = State::Entering;
    std::string id;
    std::uint32_t member = 0;
    std::uint32_t owner = 0;
    core::Variant data;

    // The data that the owner asked for and that the server has not told yet, which goes again after a lost connection.
    std::optional<core::Variant> wantedData;

    // The members and whether each one is connected to the server, and who of them the server told after a lost connection so far.
    std::map<std::uint32_t, bool> members;
    std::set<std::uint32_t> told;
    std::uint32_t toldStation = 0;
    bool lost = false;
    LobbyPeer* peer = nullptr;

    // The peers that were released before the server answered them, whose answers belong to nobody.
    std::uint32_t staleAnswers = 0;
};

} // namespace haylen::net
