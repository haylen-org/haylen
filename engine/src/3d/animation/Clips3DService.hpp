#pragma once

#include "core/SharedEntries.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Clips3DProvider.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation3d {

// The provider of `haylen.animation3d.Clips3D`, which makes the clips of plugins and keeps them by their handles until they are released or their owners end.
class Clips3DService final : public Clips3DProvider {
  public:
    // Takes the engine, whose kernel holds the owners of the handles, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Clips3DClient::Options& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle clip) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle clip) override;

  private:
    [[nodiscard]] static Track3D toTrack(const Clips3DClient::Track& given);

    core::SharedEntries<Clip3D> clips{"clip"};
};

} // namespace haylen::animation3d
