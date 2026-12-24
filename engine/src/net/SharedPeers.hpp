#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/NamedEntries.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeersProvider.hpp"

namespace haylen::net {

// The service `haylen.net.Peers`, where the app and its plugins share peers by name, with the entries that the app adds, which leave with their connection, their owner or the peer.
class SharedPeers final {
  public:
    using Registry = core::NamedRegistry<PeersProvider, PeerClient>;

    SharedPeers();

    [[nodiscard]] HaylenObject getObject() noexcept {
        return registry.getObject();
    }

    void start(core::LifetimesClient lifetimes);
    void stop();

    // Shares the peer until the connection disconnects or either lifetime ends, the one of the peer or the one of the owner. Throws `core::ContractError` with `invalid` for a name without an id and a dot or that another shared peer holds.
    core::Connection add(std::string_view name, PeerClient peer, const core::Lifetime& lifetime, const core::Lifetime& owner);

    // Finds the peer that the app or a plugin shares under the name, with the lifetime that ends when it leaves.
    [[nodiscard]] std::optional<Registry::Entry> find(std::string_view name) const;

  private:
    // A peer that the app shares, with its handle while it stands in the registry.
    struct Entry {
        std::string name;
        PeerClient peer{};
        HaylenHandle handle = 0;

        [[nodiscard]] const std::string& getName() const noexcept {
            return name;
        }
    };

    // Puts the peers of the app in the registry that plugins share theirs through.
    class Names final : public core::NamedEntries<Entry>::Holder {
      public:
        explicit Names(Registry& owner) noexcept : registry(owner) {}

        void addEntry(const std::shared_ptr<Entry>& entry) override;
        void removeEntry(const Entry& entry) override;
        [[nodiscard]] bool takeOver(Entry& held, Entry& added) override;

      private:
        Registry& registry;
    };

    Registry registry;
    Names names{registry};
    core::NamedEntries<Entry> entries{names};
};

} // namespace haylen::net
