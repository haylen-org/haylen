// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `61256e4912b5c7e293f50e1bc71d3ed0a70d86cb2bb073438f5dd1a57898cd96`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.LobbyServer`, which calls the table of its provider. A lobby server that `Lobbies` opened: the meeting place of the players of a game over the server peers that it is given, such as those of a WebSocket session for pages and of a UDP session for native apps. The network plugin serves it in every frame. The one who opened it lets it go once with `release`, which ends every lobby and the connections of its players.
class LobbyServerClient final {
  public:
    // How busy the server is.
    struct Stats {
        static constexpr std::uint64_t kType = HAYLEN_NET_LOBBY_SERVER_STATS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.LobbyServer.Stats";

        std::uint32_t players{};
        std::uint32_t lobbies{};
        std::uint32_t members{};
        std::uint64_t relayedBytes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetLobbyServerStats toC(const Stats& value) noexcept {
            HaylenNetLobbyServerStats result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.players = value.players;
            result.lobbies = value.lobbies;
            result.members = value.members;
            result.relayedBytes = value.relayedBytes;
            return result;
        }
        [[nodiscard]] static Stats fromC(const HaylenNetLobbyServerStats& value) noexcept {
            Stats result;
            result.players = value.players;
            result.lobbies = value.lobbies;
            result.members = value.members;
            result.relayedBytes = value.relayedBytes;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.LobbyServer";

    LobbyServerClient() = default;
    explicit LobbyServerClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetLobbyServerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->addPeer == nullptr) {
            return "the function \"addPeer\"";
        }
        if (table->getStats == nullptr) {
            return "the function \"getStats\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void addPeer(PeerClient peer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPeer(self, peer.getObject(), failure.getError());
        failure.check(code, kName, "addPeer");
    }

    [[nodiscard]] LobbyServerClient::Stats getStats() const noexcept {
        HaylenNetLobbyServerStats result{};
        table->getStats(self, &result);
        return LobbyServerClient::Stats::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetLobbyServerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
