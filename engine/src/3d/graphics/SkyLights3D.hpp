#pragma once

#include <array>

#include "3d/graphics/CloudVolumes3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyDrawer3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Takes the environment of a view with the air around its eye, which dims the lights of the world and gives them their shade.
class SkyLights3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        EnvironmentBaker3D& environments;
        CloudVolumes3D& cloudVolumes;
        SkyShader3D& skyShaders;
        SkyDrawer3D& skyDrawer;
    };

    explicit SkyLights3D(const Parts& parts) noexcept : shared(parts.shared), environments(parts.environments), cloudVolumes(parts.cloudVolumes), skyShaders(parts.skyShaders), skyDrawer(parts.skyDrawer) {}

    // The caustics of the world that a light shines through, or null for one that casts a cookie of its own, that comes from no direction or that comes from the side or from below.
    [[nodiscard]] static const RenderWorld3D::Caustics* findCaustics(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept;
    void findEnvironment(ViewState3D& view);

    // Takes the environment of a view with the sun and the moon of its world as they are now, whose light the air of an atmosphere dims for the view.
    void takeSky(ViewState3D& view);

    // Whether the view draws the capture that runs, whose tiles all show the sky of the moment in which it began.
    [[nodiscard]] bool drawsCapture(const ViewState3D& view) const noexcept;

    // The time of the world that the sky of a view shows, which stands still through the tiles of a capture and while the paths of an image gather.
    [[nodiscard]] double findSkyTime(const ViewState3D& view, double now);
    [[nodiscard]] bool holdsSkyTime(const ViewState3D& view) const noexcept;

    // The shares of the light of the sun and of the moon that arrive through the air, and whether they leave the lights of a world as other ones than they are.
    [[nodiscard]] static std::array<math::Vec3, 2> findArriving(const lighting3d::Environment3D::Options& options, const SkySight3D& sight);
    [[nodiscard]] static bool isDimming(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept;

  private:
    void chooseSky(ViewState3D& view);
    void takeEnvironment(ViewState3D& view);
    static void dimLights(ViewState3D& view);

    // Takes what the clouds of a view leave of the light of the sun and the moon.
    void shadeLights(ViewState3D& view);

    RendererState3D& shared;
    EnvironmentBaker3D& environments;
    CloudVolumes3D& cloudVolumes;
    SkyShader3D& skyShaders;
    SkyDrawer3D& skyDrawer;
};

} // namespace haylen::graphics3d
