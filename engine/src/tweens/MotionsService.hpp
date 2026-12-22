#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/MotionRegistry.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"
#include "haylen/tweens/MotionsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::tweens {

// The provider of `haylen.tweens.Motions`, which adds the motions of plugins to the motion registry of the engine under their names. A tween makes the motion of each of its values through the factory of the plugin, while its owner lasts and it was not removed.
class MotionsService final : public MotionsProvider {
  public:
    explicit MotionsService(core::MotionRegistry& registry) noexcept : motions(registry) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MotionFactoryClient factory, HaylenOwner owner) override;
    void remove(HaylenHandle factory) override;

  private:
    // An added motion, whose removal ends the lifetime that its factory checks before it calls the plugin.
    struct Entry {
        std::string name;
        core::Lifetime owner;
        std::unique_ptr<core::LifetimeSource> removal;
    };

    core::MotionRegistry& motions;
    const core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, Entry> added;
    HaylenHandle next = 1;
};

} // namespace haylen::tweens
