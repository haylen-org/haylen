#pragma once

#include <map>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/InterpolatorRegistry.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"
#include "haylen/tweens/InterpolatorsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::tweens {

// The provider of `haylen.tweens.Interpolators`, which adds the interpolators of plugins to the interpolator registry of the engine under their names. An interpolator calls the object of its plugin while its owner lasts and it was not removed, and a tween that still blends with it after that fails with a sentence that names it.
class InterpolatorsService final : public InterpolatorsProvider {
  public:
    explicit InterpolatorsService(core::InterpolatorRegistry& registry) noexcept : interpolators(registry) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, InterpolatorClient interpolator, HaylenOwner owner) override;
    void remove(HaylenHandle interpolator) override;

  private:
    // An added interpolator, whose removal ends the lifetime that its function checks before it calls the plugin.
    struct Entry {
        core::InterpolatorRegistry::Id value = 0;
        core::Lifetime owner;
        std::unique_ptr<core::LifetimeSource> removal;
    };

    core::InterpolatorRegistry& interpolators;
    const core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, Entry> added;
    HaylenHandle next = 1;
};

} // namespace haylen::tweens
