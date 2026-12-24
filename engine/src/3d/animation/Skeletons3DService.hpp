#pragma once

#include "core/SharedEntries.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skeletons3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation3d {

// The provider of `haylen.animation3d.Skeletons3D`, which makes the skeletons of plugins and keeps them by their handles until they are released or their owners end.
class Skeletons3DService final : public Skeletons3DProvider {
  public:
    // Takes the engine, whose kernel holds the owners of the handles, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Skeletons3DClient::Options& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle skeleton) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle skeleton) override;

  private:
    core::SharedEntries<Skeleton3D> skeletons{"skeleton"};
};

} // namespace haylen::animation3d
