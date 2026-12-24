#pragma once

#include "core/SharedEntries.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/3d/animation/Timelines3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation3d {

// The provider of `haylen.animation3d.Timelines3D`, which makes the timelines of plugins and keeps them by their handles until they are released or their owners end.
class Timelines3DService final : public Timelines3DProvider {
  public:
    // Takes the engine, whose kernel holds the owners of the handles, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Timelines3DClient::Options& options) override;
    void replace(HaylenHandle timeline, const Timelines3DClient::Options& options) override;
    [[nodiscard]] Timelines3DClient::Info getInfo(HaylenHandle timeline) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle timeline) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle timeline) override;

  private:
    // Reads a description, whose mistakes name the function that took it.
    [[nodiscard]] static Timeline3D read(const Timelines3DClient::Options& options, const char* function);

    core::SharedEntries<Timeline3D> timelines{"timeline"};
};

} // namespace haylen::animation3d
