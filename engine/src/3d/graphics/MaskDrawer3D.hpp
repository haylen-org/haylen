#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MaskInk3D.hpp"
#include "3d/graphics/MeshEdges3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SplatLayer3D.hpp"
#include "3d/graphics/StereoViewBlock3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewBlock3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Draws the masks of the outlines and of the effects of the lens that name their surfaces, and the edge of the outlines.
class MaskDrawer3D final {
  public:
    // The view block that the masks of a view draw through: the block of the view, or the block of both eyes for the first eye of a pair that draws in one pass of two views, with the matrix from the world to clip space of the first eye, and the depth of the surfaces of the view, which tells the ones in sight.
    struct MaskView {
        ViewBlock3D block;
        StereoViewBlock3D eyes;
        bool stereo = false;
        gpu::Device::Image depth{};

        [[nodiscard]] std::span<const std::byte> getBytes() const noexcept {
            return stereo ? std::as_bytes(std::span(&eyes, 1)) : std::as_bytes(std::span(&block, 1));
        }
    };

    static constexpr std::size_t kNoMask = std::numeric_limits<std::size_t>::max();

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        SurfaceVariants3D& variants;
        DrawBinder3D& binder;
        SurfacePipelines3D& pipelines;
        SplatLayer3D& splatLayer;
    };

    explicit MaskDrawer3D(const Parts& parts) noexcept : shared(parts.shared), variants(parts.variants), binder(parts.binder), pipelines(parts.pipelines), splatLayer(parts.splatLayer) {}

    void forgetEdges();
    void collectEdges();
    void collectOutlines(ViewState3D& view);
    void drawOutlineEdge(const ViewState3D& view, const graphics::FramePass& pass, const math::Rect2D& clip);
    void prepareOutlines(ViewState3D& view);
    void drawOutlines(ViewState3D& view);
    [[nodiscard]] MaskView makeMaskView(const ViewState3D& view, bool jittered) const;
    [[nodiscard]] gpu::Device::Pipeline getMaskPipeline(const ViewState3D& view, const DrawItem3D& draw, const MaskInk3D& ink, int samples);
    void drawMaskSurface(const ViewState3D& view, const MaskView& mask, const DrawItem3D& draw, const MaskInk3D& ink, int samples, AppliedState3D& applied);
    void collectPostMasks(ViewState3D& view);
    void preparePostMasks(ViewState3D& view);
    void drawPostMasks(ViewState3D& view);
    [[nodiscard]] gpu::Device::Image mixPostMask(const ViewState3D& view, std::size_t index, const std::array<graphics::GpuObject<gpu::Device::Image>, 3>& images, gpu::Device::Image before, gpu::Device::Image after);

  private:
    // The block of the mix of a masked effect, whose row `mask3d.glsl` describes.
    struct MaskBlock {
        std::array<float, 4> settings{};
    };

    // The pipelines of the outlines live with the surface shader under a key past those of the pipelines of the views.
    static constexpr std::uint64_t kOutlineKey = 1ULL << 52U;

    // The place of the use of the layers in the key of the pipeline of a mask, past its samples and the bits of its surface.
    static constexpr std::uint32_t kMaskLayersShift = 32U;

    [[nodiscard]] bool masksStencil(const ViewState3D& view) const noexcept;
    [[nodiscard]] gpu::Device::PixelFormat getMaskDepthFormat(const ViewState3D& view) const noexcept;
    [[nodiscard]] RenderState3D getMaskState(const ViewState3D& view, const DrawItem3D& draw) const noexcept;
    void drawMaskClouds(const ViewState3D& view, const ViewState3D::PostMaskPass& pass);
    [[nodiscard]] gpu::Device::Pipeline getOutlinePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, int samples, MaskInk3D::Layers layers, const RenderState3D& render);

    RendererState3D& shared;
    SurfaceVariants3D& variants;
    DrawBinder3D& binder;
    SurfacePipelines3D& pipelines;
    SplatLayer3D& splatLayer;
    std::optional<graphics::Shader> maskShader;
    std::optional<graphics::Shader> outlineShader;

    // The edges of the meshes that the outlines draw as lines.
    MeshEdges3D meshEdges{shared.device};
};

} // namespace haylen::graphics3d
