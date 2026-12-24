#pragma once

#include "haylen/3d/graphics/Views3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Cameras3DService;
class Materials3DService;
class RenderWorlds3DService;
class Renderer3D;

// The provider of `haylen.graphics3d.Views3D`, which draws the render worlds of plugins, scripts and scenes through the 3D renderer.
class Views3DService final : public Views3DProvider {
  public:
    Views3DService(Renderer3D& target, const RenderWorlds3DService& worldSource, const Cameras3DService& cameraSource, const Materials3DService& materialSource) noexcept : renderer(target), worlds(worldSource), cameras(cameraSource), materials(materialSource) {}

    // Takes the engine, whose frame composer opens the captures of the render targets, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void render(HaylenHandle world, HaylenHandle camera, const Views3DClient::Options& options) override;

  private:
    Renderer3D& renderer;
    const RenderWorlds3DService& worlds;
    const Cameras3DService& cameras;
    const Materials3DService& materials;
    core::Engine* engine = nullptr;
};

} // namespace haylen::graphics3d
