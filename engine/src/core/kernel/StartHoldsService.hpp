#pragma once

#include "haylen/core/StartHolds.hpp"
#include "haylen/core/StartHoldsProvider.hpp"

namespace haylen::core {

class LifetimesService;

// The provider of `haylen.core.StartHolds`, which keeps the start of the app for the owners of plugins.
class StartHoldsService final : public StartHoldsProvider {
  public:
    StartHoldsService(StartHolds& engineHolds, const LifetimesService& owners) noexcept : holds(engineHolds), lifetimes(owners) {}

    void hold(const StartHoldsClient::Options& options) override;

  private:
    StartHolds& holds;
    const LifetimesService& lifetimes;
};

} // namespace haylen::core
