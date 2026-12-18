#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/tweens/EasingClient.hpp"
#include "haylen/tweens/EasingsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::plugins {

// The provider of `haylen.tweens.Easings`, which adds the easing curves of plugins to the easing registry of the engine under their names. A curve calls the object of its plugin while its owner lasts and it was not removed, and a tween that still eases with it after that fails with a sentence that names the curve.
class EasingsService final : public tweens::EasingsProvider {
  public:
    explicit EasingsService(core::EasingRegistry& registry) noexcept : easings(registry) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, tweens::EasingClient easing, HaylenOwner owner) override;
    void remove(HaylenHandle easing) override;

  private:
    // An added curve, whose removal ends the lifetime that its function checks before it calls the plugin.
    struct Entry {
        std::string name;
        core::Lifetime owner;
        std::unique_ptr<core::LifetimeSource> removal;
    };

    [[nodiscard]] static float apply(const tweens::EasingClient& easing, const core::Lifetime& owner, const core::Lifetime& removal, const std::string& name, float progress);

    core::EasingRegistry& easings;
    const core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, Entry> added;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
