#pragma once

#include "core/OwnedEntries.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/assets/TypesProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::assets {

class Manager;

// The provider of `haylen.assets.Types`, which adds the asset types of plugins to the asset manager of an engine next to the types of the engine. A type ends once it is removed or its owner ends, and every type ends with the service.
class TypesService final : public TypesProvider {
  public:
    TypesService(Manager& manager, const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(TypeClient type, HaylenOwner owner) override;
    void remove(HaylenHandle type) override;

  private:
    Manager& assets;
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<core::Connection> entries;
};

} // namespace haylen::assets
