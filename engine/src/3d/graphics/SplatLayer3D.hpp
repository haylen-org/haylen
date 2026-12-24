#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SplatDrawer3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"

namespace haylen::graphics3d {

// Orders the clouds of gaussian splats of a view and lays them over its light.
class SplatLayer3D final {
  public:
    SplatLayer3D(RendererState3D& state, const DrawBinder3D& draws) noexcept : shared(state), binder(draws) {}

    void orderSplats();
    [[nodiscard]] static std::size_t findCloudsEnd(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::size_t first);
    void prepareSplats(ViewState3D& view);
    void drawSplats(const ViewState3D& view, std::size_t first, std::size_t end);
    void drawCloud(const ViewState3D& view, const DrawItem3D& draw, const SplatDrawer3D::Look& look, SplatDrawer3D::Part part, const SplatDrawer3D::Target& target);
    void laySplats(const ViewState3D& view, SplatData3D::ColorSpace colorSpace, bool adds);
    [[nodiscard]] SplatDrawer3D::Look getSplatLook(const ViewState3D& view) const;

  private:
    [[nodiscard]] static std::uint64_t getInstanceKey(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;

    RendererState3D& shared;
    const DrawBinder3D& binder;
    std::optional<SplatDrawer3D> splatDrawer;
};

} // namespace haylen::graphics3d
