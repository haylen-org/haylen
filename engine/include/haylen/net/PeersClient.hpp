// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e025b70022bc2f3429caa81c12b4ea0d630906773ef7f208ae6266403a5565af`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Peers`, which calls the table of its provider. The peers that the app and its plugins share by name, so one of them opens the session and another one plays over it, such as a plugin that rolls a match back over the peer of the app, or an app over the peer of the network of a store. Whoever shares a peer keeps it. A message is read once, so one side alone calls `receive`, the one that the documentation of the plugin names.
class PeersClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.Peers";

    PeersClient() = default;
    explicit PeersClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetPeersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, PeerClient peer, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), peer.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle peer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, peer, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] PeerClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWholeBorrowed<PeerClient>(result, kName, "find");
        return PeerClient(result);
    }

  private:
    const HaylenNetPeersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
