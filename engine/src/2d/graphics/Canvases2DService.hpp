#pragma once

#include "haylen/2d/graphics/Canvases2DProvider.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::graphics2d {

class DrawLists2DService;

// The provider of `haylen.graphics2d.Canvases2D`, which begins the canvases of plugins in the 2D renderer and draws their lists into the open canvas through its batch entry `Renderer2D::drawList`.
class Canvases2DService final : public Canvases2DProvider {
  public:
    Canvases2DService(Renderer2D& target, DrawLists2DService& source) noexcept : renderer(target), lists(source) {}

    void beginScreen(const Canvases2DClient::Canvas& canvas) override;
    void beginWorld(const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) override;
    void draw(HaylenHandle list) override;

  private:
    [[nodiscard]] static Renderer2D::CanvasOptions toOptions(const Canvases2DClient::Canvas& canvas);

    Renderer2D& renderer;
    DrawLists2DService& lists;
};

} // namespace haylen::graphics2d
