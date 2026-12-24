#include "haylen/3d/graphics/CameraShake3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

CameraShake3D::CameraShake3D(const Options& value) : options(value), noise(value.seed) {
    const bool angles = value.maxAngles.isFinite() && value.maxAngles.x >= 0.0F && value.maxAngles.y >= 0.0F && value.maxAngles.z >= 0.0F;
    const bool offset = value.maxOffset.isFinite() && value.maxOffset.x >= 0.0F && value.maxOffset.y >= 0.0F && value.maxOffset.z >= 0.0F;
    if (!angles || !offset) {
        throw std::invalid_argument("The limits of a camera shake must be finite numbers of 0 or more.");
    }
    if (!(std::isfinite(value.decay) && value.decay >= 0.0F && std::isfinite(value.frequency) && value.frequency >= 0.0F)) {
        throw std::invalid_argument("The decay and the frequency of a camera shake must be finite numbers of 0 or more.");
    }
}

void CameraShake3D::addTrauma(float amount) {
    if (!std::isfinite(amount)) {
        throw std::invalid_argument("The trauma that a camera shake takes must be finite.");
    }
    trauma = std::clamp(trauma + amount, 0.0F, 1.0F);
}

void CameraShake3D::setTrauma(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The trauma of a camera shake must be finite.");
    }
    trauma = std::clamp(value, 0.0F, 1.0F);
}

void CameraShake3D::apply(Camera3D& camera, float deltaTime, bool reducedMotion) {
    if (!(std::isfinite(deltaTime) && deltaTime >= 0.0F)) {
        throw std::invalid_argument("The time of an update of a camera shake must be a finite number of seconds of 0 or more.");
    }

    wave = std::fmod(wave + deltaTime * options.frequency, kNoisePeriod);
    trauma = std::max(0.0F, trauma - options.decay * deltaTime);
    const float shake = trauma * trauma;
    if (shake <= 0.0F || reducedMotion) {
        return;
    }

    // Each axis reads the noise along a line of its own, so the axes shake apart from each other.
    const math::Vec3 angles = math::Vec3{noise.perlin(math::Vec3{wave, 0.0F, 0.0F}), noise.perlin(math::Vec3{wave, 17.0F, 0.0F}), noise.perlin(math::Vec3{wave, 34.0F, 0.0F})} * shake;
    const math::Vec3 offset = math::Vec3{noise.perlin(math::Vec3{wave, 51.0F, 0.0F}), noise.perlin(math::Vec3{wave, 68.0F, 0.0F}), noise.perlin(math::Vec3{wave, 85.0F, 0.0F})} * shake;
    const math::Quat yaw = math::Quat::fromAxisAngle(math::Vec3::up(), angles.x * options.maxAngles.x);
    const math::Quat pitch = math::Quat::fromAxisAngle(math::Vec3::right(), angles.y * options.maxAngles.y);
    const math::Quat roll = math::Quat::fromAxisAngle(math::Vec3::forward(), angles.z * options.maxAngles.z);
    const math::Vec3 local = offset * options.maxOffset;
    camera.position = camera.position + camera.rotation.rotate(local);
    camera.rotation = (camera.rotation * yaw * pitch * roll).getNormalized();
}

} // namespace haylen::graphics3d
