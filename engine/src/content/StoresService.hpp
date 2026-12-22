#pragma once

#include <memory>

#include "content/ProcessStores.hpp"
#include "core/OwnedEntries.hpp"
#include "haylen/content/StoreClient.hpp"
#include "haylen/content/StoresProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::content {

// The provider of `haylen.content.Stores`, which the kernel of the process provides, so a plugin of the process opens the content stores of the releases that open after it, before the first app. A store leaves once it is removed or its owner ends, and every store leaves with the service.
class StoresService final : public StoresProvider {
  public:
    explicit StoresService(const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(StoreClient store, HaylenOwner owner) override;
    void remove(HaylenHandle store) override;

  private:
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<std::shared_ptr<const ProcessStores::Store>> entries;
};

} // namespace haylen::content
