#pragma once

#include <utility>

#include "3d/graphics/DebugViewDrawer3D.hpp"
#include "3d/graphics/PostChain3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// Checks that a view can draw what its camera asks for, and picks the format and the samples of its images.
class CameraChecks3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const ViewImages3D& viewImages;
        const PostChain3D& postChain;
        const DebugViewDrawer3D& debugViewDrawer;
    };

    explicit CameraChecks3D(const Parts& parts) noexcept : shared(parts.shared), viewImages(parts.viewImages), postChain(parts.postChain), debugViewDrawer(parts.debugViewDrawer) {}

    [[nodiscard]] std::pair<gpu::Device::PixelFormat, int> checkCamera(const Camera3D& camera);

  private:
    RendererState3D& shared;
    const ViewImages3D& viewImages;
    const PostChain3D& postChain;
    const DebugViewDrawer3D& debugViewDrawer;
};

} // namespace haylen::graphics3d
