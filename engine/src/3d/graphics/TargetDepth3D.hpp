#pragma once

#include <array>
#include <memory>
#include <vector>

#include "3d/graphics/CasterDrawer3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::graphics3d {

// Writes the depth of the surfaces of a view into the render target that keeps it.
class TargetDepth3D final {
  public:
    // The rows of one image of a scene transition of 3D, which `transition3d.glsl` describes.
    struct TransitionImageRows {
        std::array<float, 4> size{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
        std::array<float, 4> range{};
    };

    TargetDepth3D(RendererState3D& state, CasterDrawer3D& casters) noexcept : shared(state), casterDrawer(casters) {}

    void beginDepths();
    void drawTargetDepth(const ViewState3D& view);
    [[nodiscard]] TransitionImageRows getTransitionRows(const graphics::RenderTarget& image);
    [[nodiscard]] static bool keepsDepth(const graphics::RenderTarget& target) noexcept;

  private:
    // The depth that the last 3D view of a frame wrote into a render target: the numbers that turn it into distances along the camera of that view, and the nearest and the farthest distances of the surfaces that the views of the frame drew there.
    struct TargetDepth {
        std::weak_ptr<graphics::RenderTargetResource> target;
        ViewEffect3D::Reconstruction reconstruction{};
        float nearest = 0.0F;
        float farthest = 0.0F;
    };

    void recordTargetDepth(const ViewState3D& view, const graphics::RenderTarget& target, bool first, float nearest, float farthest);

    RendererState3D& shared;
    CasterDrawer3D& casterDrawer;
    std::vector<TargetDepth> targetDepthRecords;

    // The render targets whose depth a view of the frame wrote, which the first view of the frame clears.
    std::vector<graphics::RenderTarget> depthTargets;
};

} // namespace haylen::graphics3d
