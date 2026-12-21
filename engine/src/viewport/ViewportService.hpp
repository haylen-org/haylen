#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"
#include "haylen/viewport/ViewportProvider.hpp"

namespace haylen::viewport {

class ViewportPlugin;

// The provider of `haylen.viewport.Viewport`, which reads and changes the mapping of the viewport plugin.
class ViewportService final : public ViewportProvider {
  public:
    explicit ViewportService(ViewportPlugin& owner) noexcept : plugin(owner) {}

    [[nodiscard]] ViewportClient::Mapping getMapping() noexcept override;
    void setScaling(ScalingPolicy scaling) noexcept override;
    void setDesignSize(math::Vec2 size) override;
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 point) noexcept override;
    [[nodiscard]] math::Vec2 toFramebuffer(math::Vec2 point) noexcept override;

  private:
    ViewportPlugin& plugin;
};

} // namespace haylen::viewport
