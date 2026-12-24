#pragma once

#include <vector>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/ImpostorBakes3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::graphics3d {

// Draws the views that an impostor bakes from.
class ImpostorCaptures3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ImpostorBakes3D& impostors;
        const SurfaceVariants3D& variants;
        const ViewStillness3D& stillness;
        CameraChecks3D& cameraChecks;
        ViewPlanner3D& viewPlanner;
    };

    explicit ImpostorCaptures3D(const Parts& parts) noexcept : shared(parts.shared), impostors(parts.impostors), variants(parts.variants), stillness(parts.stillness), cameraChecks(parts.cameraChecks), viewPlanner(parts.viewPlanner) {}

    void bakeImpostor(const Mesh3D& mesh, std::vector<Material3D> materials, const Impostor3D::Options& options, Renderer3D::ImpostorCallback done, core::Lifetime owner);
    void drawImpostors(graphics::FrameSource& source);

  private:
    // Throws the sentence that says why the views of an impostor cannot draw the model: a material that blends, or a feature or a variant of a shader that the app leaves out.
    void checkImpostor(const Mesh3D& mesh, const std::vector<Material3D>& materials) const;

    RendererState3D& shared;
    ImpostorBakes3D& impostors;
    const SurfaceVariants3D& variants;
    const ViewStillness3D& stillness;
    CameraChecks3D& cameraChecks;
    ViewPlanner3D& viewPlanner;
    graphics::RenderTarget impostorTarget;
};

} // namespace haylen::graphics3d
