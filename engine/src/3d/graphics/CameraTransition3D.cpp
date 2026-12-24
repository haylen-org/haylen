#include "haylen/3d/graphics/CameraTransition3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "haylen/math/Math.hpp"
#include "haylen/math/Photometry.hpp"

namespace haylen::graphics3d {

CameraTransition3D::CameraTransition3D(const Camera3D& from, const Options& value) : options(value), position(from.position), rotation(from.rotation.getNormalized()), projection(from.projection), fovAxis(from.fovAxis), start(readLens(from)) {
    if (!(std::isfinite(value.duration) && value.duration > 0.0F)) {
        throw std::invalid_argument("The duration of a camera transition must be a finite number above 0.");
    }
}

float CameraTransition3D::getProgress() const noexcept {
    return std::clamp(time / options.duration, 0.0F, 1.0F);
}

void CameraTransition3D::apply(Camera3D& camera, float deltaTime) {
    if (!(std::isfinite(deltaTime) && deltaTime >= 0.0F)) {
        throw std::invalid_argument("The time of an update of a camera transition must be a finite number of seconds of 0 or more.");
    }

    time += deltaTime;
    const float blend = math::Easing::apply(options.easing, getProgress());
    camera.position = math::Vec3::lerp(position, camera.position, blend);
    camera.rotation = math::Quat::slerp(rotation, camera.rotation, blend);

    aim(camera);
    const Lens shown = isFinished() ? goal : blendLens(camera, std::clamp(blend, 0.0F, 1.0F));
    camera.fieldOfView = shown.fieldOfView;
    camera.orthographicSize = shown.orthographicSize;
    camera.exposure = shown.exposure;
    camera.physical = shown.physical;
    written = shown;
}

CameraTransition3D::Lens CameraTransition3D::readLens(const Camera3D& camera) {
    return {.fieldOfView = camera.fieldOfView, .orthographicSize = camera.orthographicSize, .exposure = camera.exposure, .physical = camera.physical};
}

// The controls place the camera in every frame but leave its lens alone, so a value that the camera still holds as the last frame wrote it is no goal.
void CameraTransition3D::aim(const Camera3D& camera) {
    const Lens now = readLens(camera);
    if (!written || now.fieldOfView != written->fieldOfView) {
        goal.fieldOfView = now.fieldOfView;
    }
    if (!written || now.orthographicSize != written->orthographicSize) {
        goal.orthographicSize = now.orthographicSize;
    }
    if (!written || now.exposure != written->exposure) {
        goal.exposure = now.exposure;
    }
    if (!written || now.physical != written->physical) {
        goal.physical = now.physical;
    }
}

CameraTransition3D::Lens CameraTransition3D::blendLens(const Camera3D& camera, float share) const {
    const bool sameView = camera.projection == projection && camera.fovAxis == fovAxis;
    const float lensShare = sameView ? share : 1.0F;
    Lens lens{
        .fieldOfView = math::Math::lerp(start.fieldOfView, goal.fieldOfView, lensShare),
        .orthographicSize = math::Math::lerp(start.orthographicSize, goal.orthographicSize, lensShare),
        .exposure = math::Math::lerp(start.exposure, goal.exposure, share),
        .physical = std::nullopt,
    };
    if (!start.physical && !goal.physical) {
        return lens;
    }

    const Camera3D::Physical from = toPhysical(start, goal, camera.fovAxis);
    const Camera3D::Physical to = toPhysical(goal, start, camera.fovAxis);
    lens.physical = Camera3D::Physical{
        .focalLength = math::Math::lerp(from.focalLength, to.focalLength, lensShare),
        .sensor = {math::Math::lerp(from.sensor.x, to.sensor.x, lensShare), math::Math::lerp(from.sensor.y, to.sensor.y, lensShare)},
        .aperture = math::Math::lerp(from.aperture, to.aperture, share),
        .shutterTime = math::Math::lerp(from.shutterTime, to.shutterTime, share),
        .iso = math::Math::lerp(from.iso, to.iso, share),
    };
    return lens;
}

// A plain camera takes the physical camera of the other with the focal length of its own field of view and the sensitivity of its own exposure, which grows with it, where a camera that shows nothing takes the least sensitivity that a physical camera has.
Camera3D::Physical CameraTransition3D::toPhysical(const Lens& lens, const Lens& other, Camera3D::FovAxis axis) {
    if (lens.physical) {
        return *lens.physical;
    }

    Camera3D::Physical physical = *other.physical;
    const float side = axis == Camera3D::FovAxis::Vertical ? physical.sensor.y : physical.sensor.x;
    const float exposure = math::Photometry::exposure(physical.getEv100());
    physical.focalLength = side / (2.0F * std::tan(lens.fieldOfView * 0.5F));
    physical.iso = std::max(physical.iso * lens.exposure / exposure, std::numeric_limits<float>::min());
    return physical;
}

} // namespace haylen::graphics3d
