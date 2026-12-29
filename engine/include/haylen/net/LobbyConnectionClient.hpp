// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `9f47728e2f66f185cbaaa31f5b9455c27619fb24e1a7b8f416cbdc8ca7d16d7d`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.LobbyConnection`, which calls the table of its provider. The connection of the player to a lobby server, which `Lobbies` opened. While it lasts, its name in `Matchmakers` hosts, joins and finds the lobbies of the server, and the same name in `Transports` opens the peers of a lobby. The one who opened it lets it go once with `release`, which leaves every lobby and ends the connection to the server.
class LobbyConnectionClient final {
  public:
    // Where the connection is.
    enum class State : std::uint32_t {
        Connecting,
        Connected,
        Closed,
        Reconnecting,
    };

    static constexpr std::string_view kName = "haylen.net.LobbyConnection";

    LobbyConnectionClient() = default;
    explicit LobbyConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetLobbyConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getState == nullptr) {
            return "the function \"getState\"";
        }
        if (table->getMessage == nullptr) {
            return "the function \"getMessage\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] LobbyConnectionClient::State getState() const noexcept {
        return static_cast<LobbyConnectionClient::State>(table->getState(self));
    }

    [[nodiscard]] std::string_view getMessage() const noexcept {
        return haylen::core::ContractValues::fromC(table->getMessage(self));
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetLobbyConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::LobbyConnectionClient::State> : EnumTable<haylen::net::LobbyConnectionClient::State> {
    static constexpr std::array<Entry, 4> kNames{{{"connecting", Value::Connecting}, {"connected", Value::Connected}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}}};
};

} // namespace haylen::core
