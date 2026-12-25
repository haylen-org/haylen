#pragma once

#include <optional>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/PathTracer3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SurfaceDrawer3D.hpp"
#include "3d/graphics/ViewLights3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"

namespace haylen::graphics3d {

// Plans the path tracing of a view and draws its image.
class ViewPaths3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const DrawBinder3D& binder;
        const ViewLights3D& viewLights;
        SurfaceDrawer3D& surfaceDrawer;
    };

    explicit ViewPaths3D(const Parts& parts) noexcept : shared(parts.shared), binder(parts.binder), viewLights(parts.viewLights), surfaceDrawer(parts.surfaceDrawer) {}

    // The view traces the paths of the camera that it draws through, which holds the path tracing of its picture until the programs of the camera that the app gives it compiled.
    void choosePaths(ViewState3D& view, const ViewSight3D& sight, const Camera3D& camera);
    void planPaths(ViewState3D& view, const WorldBuffer3D& buffer);
    void drawPaths(const ViewState3D& view, AppliedState3D& applied);

    [[nodiscard]] const std::optional<PathTracer3D::Programs>& getPathPrograms() const noexcept {
        return pathPrograms;
    }

  private:
    RendererState3D& shared;
    const DrawBinder3D& binder;
    const ViewLights3D& viewLights;
    SurfaceDrawer3D& surfaceDrawer;
    std::optional<PathTracer3D::Programs> pathPrograms;
};

} // namespace haylen::graphics3d
