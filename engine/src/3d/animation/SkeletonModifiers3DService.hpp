#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::animation3d {

class SkeletonModifiers3D;

// The provider of `haylen.animation3d.SkeletonModifiers3D`, which adds the kinds of plugins to those that the descriptions of animators name, until they are removed or their owners end.
class SkeletonModifiers3DService final : public SkeletonModifiers3DProvider {
  public:
    explicit SkeletonModifiers3DService(SkeletonModifiers3D& target) noexcept : kinds(target) {}

    // Takes the owners of the kernel, which turn the owners of the kinds into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Lets go of every kind once the plugin stops.
    void stop() {
        added.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, SkeletonModifier3DClient modifier, HaylenOwner owner) override;
    void remove(HaylenHandle modifier) override;

  private:
    // A kind among those of the animators, with the lifetime that tells its modifiers once it left.
    struct Entry {
        core::Connection connection{};
        std::shared_ptr<core::LifetimeSource> presence{};
    };

    static void leave(const Entry& entry);

    SkeletonModifiers3D& kinds;
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<Entry> added{&SkeletonModifiers3DService::leave};
};

} // namespace haylen::animation3d
