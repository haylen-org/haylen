#include "haylen/3d/graphics/Camera3D.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Photometry.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

float Camera3D::Physical::getEv100() const {
    check();
    return math::Photometry::ev100FromCamera(aperture, shutterTime, iso);
}

void Camera3D::Physical::check() const {
    const auto positive = [](float value) { return std::isfinite(value) && value > 0.0F; };
    if (!(positive(focalLength) && positive(sensor.x) && positive(sensor.y) && positive(aperture) && positive(shutterTime) && positive(iso))) {
        throw std::invalid_argument("The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0.");
    }
}

void Camera3D::lookAt(math::Vec3 target, math::Vec3 up) {
    const math::Vec3 direction = target - position;
    if (direction.isZero() || !direction.isFinite()) {
        throw std::invalid_argument("A camera cannot look at its own position, so the point it looks at must lie apart from it.");
    }

    rotation = math::Quat::lookRotation(direction, up);
}

math::Vec3 Camera3D::getForward() const noexcept {
    return rotation.rotate(math::Vec3::forward());
}

math::Vec3 Camera3D::getRight() const noexcept {
    return rotation.rotate(math::Vec3::right());
}

math::Vec3 Camera3D::getUp() const noexcept {
    return rotation.rotate(math::Vec3::up());
}

math::Mat4 Camera3D::getWorldMatrix() const noexcept {
    return math::Mat4::fromLinear(rotation.toMatrix(), position);
}

math::Mat4 Camera3D::getViewMatrix() const noexcept {
    const math::Mat3 inverseTurn = rotation.toMatrix().getTransposed();
    return math::Mat4::fromLinear(inverseTurn, -(inverseTurn * position));
}

float Camera3D::getVerticalFieldOfView(float aspect) const {
    if (!(std::isfinite(aspect) && aspect > 0.0F)) {
        throw std::invalid_argument("The aspect of the view of a camera must be a finite number above 0.");
    }

    float span = fieldOfView;
    if (physical) {
        physical->check();
        const float side = fovAxis == FovAxis::Vertical ? physical->sensor.y : physical->sensor.x;
        span = 2.0F * std::atan(side / (2.0F * physical->focalLength));
    } else {
        checkFieldOfView(span);
    }

    if (fovAxis == FovAxis::Vertical) {
        return span;
    }

    return 2.0F * std::atan(std::tan(span * 0.5F) / aspect);
}

float Camera3D::getAppliedExposure() const {
    if (physical) {
        return math::Photometry::exposure(physical->getEv100());
    }

    checkExposure(exposure);
    return exposure;
}

math::Mat4 Camera3D::getProjectionMatrix(math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    if (!(size.x > 0.0F && size.y > 0.0F && std::isfinite(size.x) && std::isfinite(size.y))) {
        throw std::invalid_argument("The view of a camera must be a finite number of pixels above 0 on both axes.");
    }

    math::Mat4 result = makeProjection(size.x / size.y, depthRange, reversedDepth);

    // The plane reaches the projection in the space of the camera, where the camera sits at the origin and looks along negative z.
    if (obliquePlane) {
        const math::Vec3 normal = rotation.getInverse().rotate(obliquePlane->normal);
        const math::Plane local{normal, obliquePlane->distance - math::Vec3::dot(obliquePlane->normal, position)};
        result = result.getObliqueNearPlane(local, depthRange, reversedDepth);
    }

    // Each pixel of jitter moves the view by two pixels of the range from -1 to 1, scaled by w so it holds at every depth.
    if (!jitter.isZero()) {
        const float shiftX = 2.0F * jitter.x / size.x;
        const float shiftY = -2.0F * jitter.y / size.y;
        for (std::size_t column = 0; column < 4; ++column) {
            const float w = result.values[column * 4 + 3];
            result.values[column * 4] += shiftX * w;
            result.values[column * 4 + 1] += shiftY * w;
        }
    }

    return result;
}

math::Rect Camera3D::getViewArea(const math::Rect& destination) const {
    checkPart(viewport);
    return {destination.x + viewport.x * destination.width, destination.y + viewport.y * destination.height, viewport.width * destination.width, viewport.height * destination.height};
}

math::Vec3 Camera3D::project(math::Vec3 point, const math::Rect& destination) const {
    const math::Rect area = getViewArea(destination);
    const math::Vec3 local = getViewMatrix().apply(point);
    const math::Vec4 clip = getPlainProjection(area.width / area.height) * math::Vec4::fromVec3(local, 1.0F);
    const math::Vec2 device{clip.x / clip.w, clip.y / clip.w};
    return {area.x + (device.x + 1.0F) * 0.5F * area.width, area.y + (1.0F - device.y) * 0.5F * area.height, -local.z};
}

// A perspective scales the point of the near plane out to the depth along its line through the camera, and an orthographic view keeps it and moves it to the depth.
math::Vec3 Camera3D::unproject(math::Vec2 point, float depth, const math::Rect& destination) const {
    if (!std::isfinite(depth)) {
        throw std::invalid_argument("The depth of a point that a camera unprojects must be a finite number of meters.");
    }

    const math::Rect area = getViewArea(destination);
    const math::Mat4 inverse = getPlainProjection(area.width / area.height).getInverse();
    const math::Vec2 device = toDevice(point, area);
    const math::Vec3 onNear = inverse.apply({device.x, device.y, 0.0F});
    const math::Vec3 local = projection == Projection::Orthographic ? math::Vec3{onNear.x, onNear.y, -depth} : onNear * (depth / -onNear.z);
    return getWorldMatrix().apply(local);
}

math::Ray3D Camera3D::getRay(math::Vec2 point, const math::Rect& destination) const {
    const math::Rect area = getViewArea(destination);
    const math::Mat4 viewProjection = getPlainProjection(area.width / area.height) * getViewMatrix();
    return math::Ray3D::fromView(viewProjection, toDevice(point, area), math::Mat4::DepthRange::ZeroToOne, false);
}

void Camera3D::checkFieldOfView(float value) {
    if (!(value > 0.0F && value < math::Math::kPi)) {
        throw std::invalid_argument("The field of view of a camera must be an angle above 0 and below pi radians.");
    }
}

void Camera3D::checkOrthographicSize(float value) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument("The orthographic size of a camera must be a finite number of meters above 0.");
    }
}

void Camera3D::checkExposure(float value) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument("The exposure of a camera must be a finite number above 0.");
    }
}

void Camera3D::checkPart(const math::Rect& value) {
    const bool inside = value.x >= 0.0F && value.y >= 0.0F && value.width > 0.0F && value.height > 0.0F && value.x + value.width <= 1.0F && value.y + value.height <= 1.0F;
    if (!inside) {
        throw std::invalid_argument("The viewport and the scissor of a camera must be parts of its destination, from 0 to 1 on each axis, with a width and a height above 0.");
    }
}

math::Mat4 Camera3D::getPlainProjection(float aspect) const {
    return makeProjection(aspect, math::Mat4::DepthRange::ZeroToOne, false);
}

math::Mat4 Camera3D::makeProjection(float aspect, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    if (projection == Projection::Perspective) {
        return math::Mat4::perspective({.fieldOfView = getVerticalFieldOfView(aspect), .aspect = aspect, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
    }

    if (projection == Projection::Orthographic) {
        checkOrthographicSize(orthographicSize);
        const float height = fovAxis == FovAxis::Vertical ? orthographicSize : orthographicSize / aspect;
        const float halfHeight = height * 0.5F;
        const float halfWidth = halfHeight * aspect;
        return math::Mat4::orthographic({.left = -halfWidth, .right = halfWidth, .bottom = -halfHeight, .top = halfHeight, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
    }

    return math::Mat4::asymmetricPerspective({.left = edges.left, .right = edges.right, .bottom = edges.bottom, .top = edges.top, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
}

math::Vec2 Camera3D::toDevice(math::Vec2 point, const math::Rect& area) {
    if (!(std::isfinite(point.x) && std::isfinite(point.y))) {
        throw std::invalid_argument("A point of the view of a camera must have finite coordinates.");
    }

    return {(point.x - area.x) / area.width * 2.0F - 1.0F, 1.0F - (point.y - area.y) / area.height * 2.0F};
}

} // namespace haylen::graphics3d
