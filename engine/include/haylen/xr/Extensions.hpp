#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/ExtensionsProvider.hpp"

namespace haylen::xr {

// The extensions of the sessions of XR that plugins add, as the registry `haylen.xr.Extensions`, which the XR plugin holds and every session that opens asks, in the order the extensions were added.
class Extensions final : public ExtensionsProvider {
  public:
    // An extension with the handle that it was added under.
    struct Entry {
        HaylenHandle handle = 0;
        ExtensionClient client;
    };

    // The XR plugin starts the registry once it starts, with what runs once an extension leaves, and stops it once it stops.
    void start(core::LifetimesClient lifetimes, std::function<void(HaylenHandle)> leaving);
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(ExtensionClient extension, HaylenOwner owner) override;
    void remove(HaylenHandle extension) override;

    // The extensions in the order they were added.
    [[nodiscard]] std::vector<Entry> getOrder() const;

  private:
    std::optional<core::ContractRegistry<ExtensionClient>> registry;
    std::vector<HaylenHandle> order;
};

} // namespace haylen::xr
