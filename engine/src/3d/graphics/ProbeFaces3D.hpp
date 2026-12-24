#pragma once

#include <cstdint>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/LightProbeGrids3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/ReflectionProbes3D.hpp"
#include "3d/graphics/RendererExtensions3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Draws the faces of the probes and tells which of them the changes of a world reach.
class ProbeFaces3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        EnvironmentBaker3D& environments;
        ReflectionProbes3D& reflectionProbes;
        LightProbeGrids3D& lightProbeGrids;
        const RendererExtensions3D& extensions;
        const ViewStillness3D& stillness;
        CameraChecks3D& cameraChecks;
        ViewPlanner3D& viewPlanner;
    };

    explicit ProbeFaces3D(const Parts& parts) noexcept : shared(parts.shared), environments(parts.environments), reflectionProbes(parts.reflectionProbes), lightProbeGrids(parts.lightProbeGrids), extensions(parts.extensions), stillness(parts.stillness), cameraChecks(parts.cameraChecks), viewPlanner(parts.viewPlanner) {}

    // Folds what every surface of a world shows besides the lights: the light of its environment, as an eye at a place sees the sky, its fog and the passes over its surfaces. Returns whether one of them moves by itself.
    [[nodiscard]] bool foldSurroundings(std::uint64_t& digest, const RenderWorld3D& world, math::Vec3 eye);

    // Tells the live grids that take their light from captures what changed in their worlds.
    void followCapturedWorlds();
    void prepareReflectionEnvironments(ViewState3D& view);
    [[nodiscard]] bool writeReflectionEnvironments(ViewState3D& view);
    void drawProbes(graphics::FrameSource& source, bool whole);

  private:
    void drawProbeFace(const ProbeFace3D& face, graphics::FrameSource& source);

    RendererState3D& shared;
    EnvironmentBaker3D& environments;
    ReflectionProbes3D& reflectionProbes;
    LightProbeGrids3D& lightProbeGrids;
    const RendererExtensions3D& extensions;
    const ViewStillness3D& stillness;
    CameraChecks3D& cameraChecks;
    ViewPlanner3D& viewPlanner;
};

} // namespace haylen::graphics3d
