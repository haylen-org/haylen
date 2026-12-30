#pragma once

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Canvases2DProvider.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

class DrawLists2DService;

// The provider of `haylen.graphics2d.Canvases2D`, which begins the canvases of plugins in the 2D renderer and draws their lists into the open canvas through its batch entry `Renderer2D::drawList`.
class Canvases2DService final : public Canvases2DProvider {
  public:
    Canvases2DService(Renderer2D& target, DrawLists2DService& source) noexcept : renderer(target), lists(source) {}

    // Takes the engine, whose render targets the canvases draw into, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void beginScreen(const Canvases2DClient::Canvas& canvas) override;
    void beginWorld(const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) override;
    void beginTarget(HaylenHandle target, const Canvases2DClient::Canvas& canvas) override;
    void beginTargetWorld(HaylenHandle target, const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) override;
    void draw(HaylenHandle list) override;
    [[nodiscard]] Canvases2DClient::Placement getDefaultPlacement() noexcept override;
    void drawPlaced(HaylenHandle list, const Canvases2DClient::Placement& placement) override;
    void drawLight(const Canvases2DClient::Light& light) override;
    void drawOccluder(const Canvases2DClient::Occluder& occluder) override;

  private:
    [[nodiscard]] static Renderer2D::CanvasOptions toOptions(const Canvases2DClient::Canvas& canvas);

    // Returns the camera of a canvas, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one whose zoom is not above 0.
    [[nodiscard]] static Camera2D toCamera(const Canvases2DClient::Camera& camera);
    void beginTarget(const graphics::RenderTarget& target, const Camera2D& camera, const Canvases2DClient::Canvas& canvas);

    Renderer2D& renderer;
    DrawLists2DService& lists;
    core::Engine* engine = nullptr;

    // The occluder that the last call drew, whose points keep their room for the next one.
    lighting2d::Occluder2D outline;
};

} // namespace haylen::graphics2d
