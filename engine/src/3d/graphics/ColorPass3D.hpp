#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "3d/graphics/CloudDrawer3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyDrawer3D.hpp"
#include "3d/graphics/SplatLayer3D.hpp"
#include "3d/graphics/SurfaceDrawer3D.hpp"
#include "3d/graphics/TransparencyDrawer3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewPaths3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// Draws the light of a view: its opaque surfaces, its sky, its clouds, its blended surfaces and its overlays, in that order.
class ColorPass3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ViewImages3D& viewImages;
        SplatLayer3D& splatLayer;
        SkyDrawer3D& skyDrawer;
        CloudDrawer3D& cloudDrawer;
        SurfaceDrawer3D& surfaceDrawer;
        ViewPaths3D& viewPaths;
        TransparencyDrawer3D& transparencyDrawer;
    };

    explicit ColorPass3D(const Parts& parts) noexcept : shared(parts.shared), viewImages(parts.viewImages), splatLayer(parts.splatLayer), skyDrawer(parts.skyDrawer), cloudDrawer(parts.cloudDrawer), surfaceDrawer(parts.surfaceDrawer), viewPaths(parts.viewPaths), transparencyDrawer(parts.transparencyDrawer) {}

    void drawView(ViewState3D& view);

  private:
    // The pass that a draw of a view draws in: the pass of the view, a pass of the blended surfaces into the light alone, or into the light and the light that the blended surfaces add, which an overlay cut by a mask never draws in, since the variants that draw into both take no mask.
    enum class DrawPass : std::uint8_t {
        View,
        Light,
        Added,
    };

    [[nodiscard]] static DrawPass getDrawPass(const ViewState3D& view, const Material3D& material, DrawItem3D::Queue queue) noexcept;
    void layOverlays(const ViewState3D& view, std::size_t overlays, bool clearsAdded);
    [[nodiscard]] static std::size_t findOverlays(const ViewState3D& view);
    [[nodiscard]] static std::size_t findLastPass(const ViewState3D& view, std::size_t first, std::size_t end, DrawPass pass);
    void beginBlendedPass(const ViewState3D& view, DrawPass pass, bool clearsAdded, bool last, std::string_view label, bool resolves = false);
    void resolveAdded(const ViewState3D& view, DrawPass lastPass);

    RendererState3D& shared;
    ViewImages3D& viewImages;
    SplatLayer3D& splatLayer;
    SkyDrawer3D& skyDrawer;
    CloudDrawer3D& cloudDrawer;
    SurfaceDrawer3D& surfaceDrawer;
    ViewPaths3D& viewPaths;
    TransparencyDrawer3D& transparencyDrawer;
};

} // namespace haylen::graphics3d
