#pragma once

#include <memory>

#include "core/OwnedEntries.hpp"
#include "haylen/content/KeyProvider.hpp"
#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/content/KeyProvidersProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::content {

// The provider of `haylen.content.KeyProviders`, which the kernel of the process provides, so the plugins of the process give the keys of a protected release before the first app opens it. A provider leaves once it is removed or its owner ends, and every provider leaves with the service.
class KeyProvidersService final : public KeyProvidersProvider {
  public:
    explicit KeyProvidersService(const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(KeyProviderClient keys, HaylenOwner owner) override;
    void remove(HaylenHandle provider) override;

  private:
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<std::shared_ptr<const KeyProvider>> entries;
};

} // namespace haylen::content
