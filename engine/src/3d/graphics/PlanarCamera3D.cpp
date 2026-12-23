#include "haylen/3d/graphics/PlanarCamera3D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// The reflected eye looks at the back of the mirror, so its screen takes the corners of the mirror as they show from behind, which turns the image left to right.
std::optional<Camera3D> PlanarCamera3D::reflect(const Camera3D& camera, const Camera3D::Screen& mirror) {
    checkCamera(camera);
    const Frame frame = getFrame(mirror);
    const float distance = math::Vec3::dot(camera.position - frame.origin, frame.normal);
    if (!(distance > 0.0F)) {
        return std::nullopt;
    }

    const math::Vec3 eye = camera.position - frame.normal * (2.0F * distance);
    const Camera3D::Screen back{.lowerLeft = mirror.lowerRight, .lowerRight = mirror.lowerLeft, .upperLeft = mirror.upperLeft + (mirror.lowerRight - mirror.lowerLeft)};
    return makeCamera(camera, eye, back, math::Plane3D::fromPoint(frame.normal, frame.origin));
}

// The mirrored axes of a camera would turn right-handed axes into left-handed ones, so the camera keeps its forward and its up axis, and its right axis and what lies along it turn around.
std::optional<Camera3D> PlanarCamera3D::reflect(const Camera3D& camera, const math::Plane3D& mirror) {
    checkEyes(camera);
    const float distance = mirror.getSignedDistance(camera.position);
    if (!(distance > 0.0F)) {
        return std::nullopt;
    }

    const auto across = [&mirror](math::Vec3 point) { return point - mirror.normal * (2.0F * mirror.getSignedDistance(point)); };
    Camera3D result = camera;
    result.position = across(camera.position);
    result.lookAt(across(camera.position + camera.getForward()), across(camera.position + camera.getUp()) - result.position);
    result.edges.left = -camera.edges.right;
    result.edges.right = -camera.edges.left;
    if (camera.projection == Camera3D::Projection::Screen) {
        const Camera3D::Screen& screen = camera.screen;
        result.screen = {.lowerLeft = across(screen.lowerRight), .lowerRight = across(screen.lowerLeft), .upperLeft = across(screen.upperLeft + screen.lowerRight - screen.lowerLeft)};
    }

    startAtPlane(result, mirror);
    return result;
}

// A point at a depth behind the surface shows at that depth over the index for a view straight onto the surface, and an eye moved away from the surface to its distance times the index sees each point there.
std::optional<Camera3D> PlanarCamera3D::refract(const Camera3D& camera, const Camera3D::Screen& surface, float indexOfRefraction) {
    if (!(std::isfinite(indexOfRefraction) && indexOfRefraction > 0.0F)) {
        throw std::invalid_argument("The index of refraction of a surface must be a finite number above 0.");
    }

    checkCamera(camera);
    const Frame frame = getFrame(surface);
    const float distance = math::Vec3::dot(camera.position - frame.origin, frame.normal);
    if (!(distance > 0.0F)) {
        return std::nullopt;
    }

    const math::Vec3 eye = camera.position + frame.normal * ((indexOfRefraction - 1.0F) * distance);
    return makeCamera(camera, eye, surface, math::Plane3D::fromPoint(-frame.normal, frame.origin));
}

// The eye keeps its place relative to the entrance in the frame of the exit seen from behind, whose lower left corner is the lower right corner of the exit, so the left edge of the entrance shows the left edge of the view out of the exit.
std::optional<Camera3D> PlanarCamera3D::throughPortal(const Camera3D& camera, const Camera3D::Screen& entrance, const Camera3D::Screen& exit) {
    checkCamera(camera);
    const Frame from = getFrame(entrance);
    const Frame to = getFrame(exit);
    const float fromShape = from.width / from.height;
    const float toShape = to.width / to.height;
    if (std::abs(fromShape - toShape) > kProportionTolerance * fromShape) {
        throw std::invalid_argument("The exit of a portal must have the proportions of its entrance, so the view out of it keeps its shape.");
    }

    const math::Vec3 offset = camera.position - from.origin;
    const float distance = math::Vec3::dot(offset, from.normal);
    if (!(distance > 0.0F)) {
        return std::nullopt;
    }

    const float scale = to.width / from.width;
    const math::Vec3 alongRight = -to.right * (math::Vec3::dot(offset, from.right) * scale);
    const math::Vec3 alongUp = to.up * (math::Vec3::dot(offset, from.up) * scale);
    const math::Vec3 alongNormal = -to.normal * (distance * scale);
    const math::Vec3 eye = exit.lowerRight + alongRight + alongUp + alongNormal;
    const Camera3D::Screen back{.lowerLeft = exit.lowerRight, .lowerRight = exit.lowerLeft, .upperLeft = exit.upperLeft + (exit.lowerRight - exit.lowerLeft)};
    return makeCamera(camera, eye, back, math::Plane3D::fromPoint(to.normal, to.origin));
}

PlanarCamera3D::Frame PlanarCamera3D::getFrame(const Camera3D::Screen& surface) {
    surface.check();
    const math::Vec3 across = surface.lowerRight - surface.lowerLeft;
    const math::Vec3 along = surface.upperLeft - surface.lowerLeft;
    const math::Vec3 right = across.getNormalized();
    const math::Vec3 up = along.getNormalized();
    return {.origin = surface.lowerLeft, .right = right, .up = up, .normal = math::Vec3::cross(right, up), .width = across.getLength(), .height = along.getLength()};
}

void PlanarCamera3D::checkCamera(const Camera3D& camera) {
    if (camera.projection == Camera3D::Projection::Orthographic) {
        throw std::invalid_argument("A camera that looks into a mirror, a refractor or a portal must have a perspective, since the view through the surface starts from its eye.");
    }

    checkEyes(camera);
}

void PlanarCamera3D::checkEyes(const Camera3D& camera) {
    if (camera.stereo) {
        throw std::invalid_argument("A camera with two eyes cannot look into a mirror, a refractor or a portal. Give each eye a camera of its own at the position of that eye.");
    }
}

Camera3D PlanarCamera3D::makeCamera(const Camera3D& camera, math::Vec3 eye, const Camera3D::Screen& screen, const math::Plane3D& obliquePlane) {
    Camera3D result = camera;
    result.projection = Camera3D::Projection::Screen;
    result.screen = screen;
    result.position = eye;
    result.rotation = result.getOrientation();
    startAtPlane(result, obliquePlane);
    return result;
}

void PlanarCamera3D::startAtPlane(Camera3D& camera, const math::Plane3D& obliquePlane) {
    camera.obliquePlane = obliquePlane;
    camera.effects.clear();
    camera.pathTracing.reset();
    camera.logarithmicDepth = false;
    camera.jitter = {};
    camera.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    camera.scissor.reset();
}

} // namespace haylen::graphics3d
