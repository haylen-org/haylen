#pragma once

#include "core/OwnedEntries.hpp"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/ApplicationsClient.hpp"
#include "haylen/core/ApplicationsProvider.hpp"
#include "haylen/core/Connection.hpp"

namespace haylen::core {

class Applications;
class LifetimesService;

// The provider of `haylen.core.Applications`, which adds the kinds of apps of the language runtimes of plugins to the kinds of the kernel, each with an application that hands the object of its runtime the entry of each app.
class ApplicationsService final : public ApplicationsProvider {
  public:
    ApplicationsService(Applications& target, const LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(const ApplicationsClient::Description& description, ApplicationClient application, HaylenOwner owner) override;
    void remove(HaylenHandle application) override;

  private:
    Applications& applications;
    const LifetimesService& lifetimes;
    OwnedEntries<Connection> entries;
};

} // namespace haylen::core
