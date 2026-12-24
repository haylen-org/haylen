#pragma once

#include <cstdint>
#include <vector>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyLights3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// Folds what a view draws into digests, which tell whether it draws what the frame before drew, and follows the meshes that move.
class ViewStillness3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        SurfaceVariants3D& variants;
        SurfacePipelines3D& pipelines;
        const SkyLights3D& skyLights;
    };

    explicit ViewStillness3D(const Parts& parts) noexcept : shared(parts.shared), variants(parts.variants), pipelines(parts.pipelines), skyLights(parts.skyLights) {}

    [[nodiscard]] bool foldSurface(std::uint64_t& digest, const Mesh3D& mesh, const Material3D& material) const;
    [[nodiscard]] bool foldMaterial(std::uint64_t& digest, const Material3D& material) const;
    void foldCamera(ViewState3D& view) const;
    void foldCaustics(std::uint64_t& digest, const RenderWorld3D& world) const;

    // Notes that a view follows the motion of the mesh of the draw, and returns the bit of the variant that shows the motion of its vertices, or 0 for a mesh whose vertices stand still, for copies that a compute program writes, whose records name no weights, for a surface shader without the feature `morph` and while the pipeline of the variant compiles.
    [[nodiscard]] std::uint64_t followMotion(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, std::uint64_t bits);
    void endMotion() noexcept;

  private:
    RendererState3D& shared;
    SurfaceVariants3D& variants;
    SurfacePipelines3D& pipelines;
    const SkyLights3D& skyLights;

    // The meshes whose motion a view followed in this frame and in the frame before.
    std::vector<Mesh3D> followedMeshes;
    std::vector<Mesh3D> followedBefore;
};

} // namespace haylen::graphics3d
