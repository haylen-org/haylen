#pragma once

#include <cstdint>
#include <optional>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowImages3D.hpp"
#include "3d/graphics/ShadowMaps3D.hpp"
#include "3d/graphics/SplatLayer3D.hpp"
#include "3d/graphics/SurfaceDrawer3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Draws the weighted surfaces of a view, the copy of the light that transmissive ones read, and what reactive ones cover.
class TransparencyDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ShadowImages3D& shadowImages;
        const SurfaceVariants3D& variants;
        DrawBinder3D& binder;
        SurfacePipelines3D& pipelines;
        ViewImages3D& viewImages;
        SplatLayer3D& splatLayer;
        SurfaceDrawer3D& surfaceDrawer;
        ShadowMaps3D& shadowMaps;
    };

    explicit TransparencyDrawer3D(const Parts& parts) noexcept : shared(parts.shared), shadowImages(parts.shadowImages), variants(parts.variants), binder(parts.binder), pipelines(parts.pipelines), viewImages(parts.viewImages), splatLayer(parts.splatLayer), surfaceDrawer(parts.surfaceDrawer), shadowMaps(parts.shadowMaps) {}

    void prepareTransparency(ViewState3D& view);
    void drawWeighted(const ViewState3D& view);
    void drawReactive(const ViewState3D& view);
    void layWeighted(const ViewState3D& view);
    void copyLight(const ViewState3D& view);

  private:
    // The images that the variants of the revealage draw the alpha of a blended surface into: the revealage of weighted transparency, which multiplies what it holds by 1 minus the alpha, and the reactive mask of an antialiasing, which takes the alpha over what it holds.
    enum class Revealed : std::uint8_t {
        Revealage,
        Reactive,
    };

    // The pipelines of the revealage live with the surface shader under keys past those of the pipelines of the views.
    static constexpr std::uint64_t kRevealKey = 1ULL << 51U;

    // The pipelines of the reactive mask take the key of the revealage with a bit in the place of the state of the surfaces of a view, which no pipeline of the revealage takes, since they draw the same variants with a blend of their own.
    static constexpr std::uint64_t kReactiveKey = kRevealKey | (1ULL << 42U);

    // The formats of the images of weighted transparency: half floats for the sums of the light and the alpha that each surface adds, and bytes for the revealage, the product of 1 minus the alpha of every surface.
    static constexpr gpu::Device::PixelFormat kSumsFormat = DeviceSupport3D::kSumsFormat;

    void drawRevealage(const ViewState3D& view, const DrawItem3D& draw, AppliedState3D& applied, Revealed revealed);
    [[nodiscard]] gpu::Device::Pipeline getRevealPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view, Revealed revealed);

    RendererState3D& shared;
    ShadowImages3D& shadowImages;
    const SurfaceVariants3D& variants;
    DrawBinder3D& binder;
    SurfacePipelines3D& pipelines;
    ViewImages3D& viewImages;
    SplatLayer3D& splatLayer;
    SurfaceDrawer3D& surfaceDrawer;
    ShadowMaps3D& shadowMaps;
    std::optional<graphics::Shader> weightedShader;
};

} // namespace haylen::graphics3d
