#pragma once

#include <cstddef>
#include <optional>

#include "3d/graphics/CasterDrawer3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/ViewBlock3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

// Draws the shadows that a view finds on its screen: contact shadows, shadow volumes and planar shadows.
class ScreenShadowDrawer3D final {
  public:
    ScreenShadowDrawer3D(RendererState3D& state, const ShadowPlanner3D& tiles, CasterDrawer3D& casters) noexcept : shared(state), planner(tiles), casterDrawer(casters) {}

    void assignContactShadows(ViewState3D& view, std::size_t taken) const;
    void assignScreenShadows(ViewState3D& view, std::size_t taken) const;
    void prepareScreenShadows(ViewState3D& view);
    void drawScreenShadows(ViewState3D& view);

  private:
    [[nodiscard]] static float getPlaneSide(const math::Plane3D& plane, const ViewBlock3D& block) noexcept;
    void drawShadowVolumes(const ViewState3D& view, const lighting3d::Light3D& light);
    void drawPlanarCasters(ViewState3D& view, const lighting3d::Light3D& light);
    [[nodiscard]] bool castsDepth(const RenderWorld3D::Instances& instances, std::size_t place) const;

    RendererState3D& shared;
    const ShadowPlanner3D& planner;
    CasterDrawer3D& casterDrawer;

    // The programs of the shadow volumes and of the planar shadows.
    std::optional<graphics::Shader> screenShadowsShader;
};

} // namespace haylen::graphics3d
