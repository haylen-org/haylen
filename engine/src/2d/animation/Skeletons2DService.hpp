#pragma once

#include "core/SharedEntries.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/Skeletons2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation2d {

// The provider of `haylen.animation2d.Skeletons2D`, which makes the skeletons of plugins and keeps them by their handles until they are released or their owners end.
class Skeletons2DService final : public Skeletons2DProvider {
  public:
    // Takes the engine, whose sprite atlases the skeletons draw from, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Skeletons2DClient::Options& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle skeleton) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle skeleton) override;

  private:
    // How the sentences of a mistake name the document of a plugin, which is no file.
    static constexpr const char* kDocument = "Skeletons2D.create";

    core::Engine* engine = nullptr;
    core::SharedEntries<Skeleton2D> skeletons{"skeleton"};
};

} // namespace haylen::animation2d
