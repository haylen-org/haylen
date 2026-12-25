#pragma once

#include <cstdint>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DecalAtlas3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowImages3D.hpp"
#include "3d/graphics/SkyDrawer3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewLights3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// Draws the surfaces of a view into its G-buffer and into its light.
class SurfaceDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ShadowImages3D& shadowImages;
        const DecalAtlas3D& decalAtlas;
        const LightLayers3D& lightLayers;
        SurfaceVariants3D& variants;
        DrawBinder3D& binder;
        SurfacePipelines3D& pipelines;
        ViewImages3D& viewImages;
        SkyDrawer3D& skyDrawer;
        ViewStillness3D& stillness;
        const ViewLights3D& viewLights;
    };

    explicit SurfaceDrawer3D(const Parts& parts) noexcept : shared(parts.shared), shadowImages(parts.shadowImages), decalAtlas(parts.decalAtlas), lightLayers(parts.lightLayers), variants(parts.variants), binder(parts.binder), pipelines(parts.pipelines), viewImages(parts.viewImages), skyDrawer(parts.skyDrawer), stillness(parts.stillness), viewLights(parts.viewLights) {}

    void drawSurfaces(ViewState3D& view);
    void drawDepthSurfaces(const ViewState3D& view, DrawItem3D::Queue last, std::uint64_t passBits, bool prepass, bool pathsOnly = false);
    void drawDepthSurface(const ViewState3D& view, const DrawItem3D& draw, std::uint64_t passBits, bool prepass, bool adds, AppliedState3D& applied);
    void drawSurface(const ViewState3D& view, const DrawItem3D& draw, const MeshState3D& meshState, AppliedState3D& applied);
    void drawSurface(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, const MeshState3D& meshState, AppliedState3D& applied);
    void drawCaps(const ViewState3D& view, AppliedState3D& applied);
    void drawUntoned(ViewState3D& view);

  private:
    // The texture slots of the textures of a lit material after its base color texture: metallic and roughness, normal, occlusion and emissive.
    static constexpr int kSurfaceTextures = 4;

    [[nodiscard]] gpu::Device::Pipeline choosePipeline(const ViewState3D& view, const Mesh3D& mesh, const Material3D& material, const MeshState3D& meshState, std::uint64_t bits);

    RendererState3D& shared;
    ShadowImages3D& shadowImages;
    const DecalAtlas3D& decalAtlas;
    const LightLayers3D& lightLayers;
    SurfaceVariants3D& variants;
    DrawBinder3D& binder;
    SurfacePipelines3D& pipelines;
    ViewImages3D& viewImages;
    SkyDrawer3D& skyDrawer;
    ViewStillness3D& stillness;
    const ViewLights3D& viewLights;
};

} // namespace haylen::graphics3d
