#include "haylen/3d/graphics/FlyControl3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

FlyControl3D::FlyControl3D(const Options& value) : options(value) {
    const float limit = math::Math::kPi * 0.5F;
    if (!(value.minPitch >= -limit && value.maxPitch <= limit && value.minPitch <= value.maxPitch)) {
        throw std::invalid_argument("The pitch limits of a fly control must lie within a right angle up and down, with the least at most the most.");
    }
    checkAmount(value.speed, "speed");
    checkAmount(value.fastFactor, "fast factor");
    checkAmount(value.rotateSpeed, "rotate speed");
    checkAmount(value.zoomSpeed, "zoom speed");
    checkAmount(value.smoothing, "smoothing");
}

void FlyControl3D::attach(const Camera3D& camera) {
    goalAngles = angles = getAngles(camera.rotation.getNormalized());
    goalAngles.y = angles.y = std::clamp(angles.y, options.minPitch, options.maxPitch);
    velocity = {};
}

void FlyControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    goalAngles.x -= input.rotate.x * options.rotateSpeed;
    goalAngles.y = std::clamp(goalAngles.y - input.rotate.y * options.rotateSpeed, options.minPitch, options.maxPitch);
    options.speed *= std::pow(1.0F + options.zoomSpeed, input.zoom);

    const float blend = getBlend(options.smoothing, deltaTime);
    angles = angles + (goalAngles - angles) * blend;
    const math::Quat turn = getTurn(angles.x, angles.y);

    // The first person walks along the ground whatever the pitch, and only the fly control climbs with the look.
    const math::Quat heading = options.mode == Mode::FirstPerson ? getTurn(angles.x, 0.0F) : turn;
    const math::Vec3 right = heading.rotate(math::Vec3::right());
    const math::Vec3 back = heading.rotate(math::Vec3::forward() * -1.0F);
    const math::Vec3 up = options.mode == Mode::FirstPerson ? math::Vec3{} : math::Vec3::up();
    math::Vec3 direction = right * input.move.x + up * input.move.y + back * input.move.z;
    if (direction.getLengthSquared() > 1.0F) {
        direction = direction.getNormalized();
    }

    const math::Vec3 goalVelocity = direction * (options.speed * (input.fast ? options.fastFactor : 1.0F));
    velocity = math::Vec3::lerp(velocity, goalVelocity, blend);
    camera.position = camera.position + velocity * deltaTime;
    camera.rotation = turn;
}

} // namespace haylen::graphics3d
