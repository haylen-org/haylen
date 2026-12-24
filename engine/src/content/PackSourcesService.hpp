#pragma once

#include "haylen/content/PackSourceClient.hpp"
#include "haylen/content/PackSourcesProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {
class JobSystem;
class LifetimesService;
} // namespace haylen::core

namespace haylen::content {

class ContentManager;

// The provider of `haylen.content.PackSources`, which adds the sources of packs of plugins of any language to the content manager of an engine after the sources added before them. A source leaves once it is removed or its owner ends, and every source leaves with the service.
class PackSourcesService final : public PackSourcesProvider {
  public:
    PackSourcesService(ContentManager& manager, core::JobSystem& system, const core::LifetimesService& owners);

    HaylenHandle add(PackSourceClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;

  private:
    ContentManager& content;
    core::JobSystem& jobs;
    const core::LifetimesService& lifetimes;
    core::LifetimeSource lifetime;
    core::OwnedEntries<core::Connection> entries;
};

} // namespace haylen::content
