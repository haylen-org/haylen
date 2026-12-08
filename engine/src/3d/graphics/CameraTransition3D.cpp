#include "haylen/3d/graphics/CameraTransition3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

CameraTransition3D::CameraTransition3D(const Camera3D& from, const Options& value) : options(value), position(from.position), rotation(from.rotation.getNormalized()), fieldOfView(from.fieldOfView) {
    if (!(std::isfinite(value.duration) && value.duration > 0.0F)) {
        throw std::invalid_argument("The duration of a camera transition must be a finite number above 0.");
    }
}

float CameraTransition3D::getProgress() const noexcept {
    return std::clamp(time / options.duration, 0.0F, 1.0F);
}

void CameraTransition3D::apply(Camera3D& camera, float deltaTime) {
    time += deltaTime;
    const float blend = math::Easing::apply(options.easing, getProgress());
    camera.position = math::Vec3::lerp(position, camera.position, blend);
    camera.rotation = math::Quat::slerp(rotation, camera.rotation, blend);
    camera.fieldOfView = fieldOfView + (camera.fieldOfView - fieldOfView) * blend;
}

} // namespace haylen::graphics3d
