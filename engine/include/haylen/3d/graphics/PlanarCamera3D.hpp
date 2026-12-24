#pragma once

#include <optional>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Makes the cameras that draw what a flat surface shows: a mirror, a refractor such as the face of water or glass, and a portal whose entrance shows what its exit faces. A surface is a rectangle given as the corners of a screen, whose front faces the side where its right edge runs from the lower left to the lower right corner and its up edge from the lower left to the upper left corner turn counter-clockwise. Each camera that comes back looks through a screen projection with an oblique plane at the surface, so nothing between the eye and the surface hides the view, and draws into a render target that a material of the surface reads. It takes every setting of the camera it starts from but its effects, its path tracing and its logarithmic depth, which the oblique plane rules out, its jitter, its viewport and its scissor, so it covers its whole target.
class PlanarCamera3D final {
  public:
    // The image of a mirror runs from its right edge to its left one, as a reflection does, so the mesh of the mirror reads it with the coordinate u from 1 at its left edge to 0 at its right one. Returns nothing for a camera that does not stand in front of the mirror. Throws `std::invalid_argument` for a mirror that is not a rectangle or a camera that is orthographic or has two eyes.
    [[nodiscard]] static std::optional<Camera3D> reflect(const Camera3D& camera, const Camera3D::Screen& mirror);

    // Returns the camera that sees the world as a plane without edges mirrors it, such as still water, whose normal faces the camera. Its image shows the same directions as the image of the camera, turned left to right. Returns nothing for a camera that does not stand in front of the plane. Throws `std::invalid_argument` for a camera with two eyes.
    [[nodiscard]] static std::optional<Camera3D> reflect(const Camera3D& camera, const math::Plane3D& mirror);

    // Looks through the surface into what lies behind it, as through the face of water or a block of glass whose index of refraction is the ratio of the speed of light in front of the surface to the speed behind it, such as 1.33 from air into water. Each point behind the surface shows at the depth that refraction gives it for a view straight onto the surface, such as the floor of a pool that looks closer than it is. The image maps onto the surface with the coordinate u from 0 at its left edge. Returns nothing for a camera that does not stand in front of the surface. Throws `std::invalid_argument` for a surface that is not a rectangle, an index that is not a finite number above 0, or a camera that is orthographic or has two eyes.
    [[nodiscard]] static std::optional<Camera3D> refract(const Camera3D& camera, const Camera3D::Screen& surface, float indexOfRefraction);

    // Looks out of the exit of a portal as the camera looks into its entrance, so the entrance shows what lies in front of the exit, scaled by the width of the exit over the width of the entrance. The image maps onto the entrance with the coordinate u from 0 at its left edge. Returns nothing for a camera that does not stand in front of the entrance. Throws `std::invalid_argument` for an entrance or an exit that is not a rectangle, an exit whose proportions differ from those of the entrance, or a camera that is orthographic or has two eyes.
    [[nodiscard]] static std::optional<Camera3D> throughPortal(const Camera3D& camera, const Camera3D::Screen& entrance, const Camera3D::Screen& exit);

  private:
    static constexpr float kProportionTolerance = 1e-3F;

    struct Frame {
        math::Vec3 origin;
        math::Vec3 right;
        math::Vec3 up;
        math::Vec3 normal;
        float width = 0.0F;
        float height = 0.0F;
    };

    [[nodiscard]] static Frame getFrame(const Camera3D::Screen& surface);
    static void checkCamera(const Camera3D& camera);
    static void checkEyes(const Camera3D& camera);

    // Leaves out of the camera what belongs to the view it came from alone, and starts its view at the plane.
    static void startAtPlane(Camera3D& camera, const math::Plane3D& obliquePlane);
    [[nodiscard]] static Camera3D makeCamera(const Camera3D& camera, math::Vec3 eye, const Camera3D::Screen& screen, const math::Plane3D& obliquePlane);
};

} // namespace haylen::graphics3d
