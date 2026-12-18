#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"
#include "haylen/viewport/ViewportProvider.hpp"

namespace haylen::plugins {

class ViewportPlugin;

// The provider of `haylen.viewport.Viewport`, which reads and changes the mapping of the viewport plugin.
class ViewportService final : public viewport::ViewportProvider {
  public:
    explicit ViewportService(ViewportPlugin& owner) noexcept : plugin(owner) {}

    [[nodiscard]] viewport::ViewportClient::Mapping getMapping() noexcept override;
    void setScaling(viewport::ScalingPolicy scaling) noexcept override;
    void setDesignSize(math::Vec2 size) override;
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 point) noexcept override;
    [[nodiscard]] math::Vec2 toFramebuffer(math::Vec2 point) noexcept override;

  private:
    ViewportPlugin& plugin;
};

} // namespace haylen::plugins
