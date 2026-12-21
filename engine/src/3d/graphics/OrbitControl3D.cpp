#include "haylen/3d/graphics/OrbitControl3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

OrbitControl3D::OrbitControl3D(const Options& value) : options(value) {
    if (!value.target.isFinite()) {
        throw std::invalid_argument("The target of an orbit control must be finite.");
    }
    checkTargetBounds(value.targetBounds);
    if (!(std::isfinite(value.minDistance) && value.minDistance > 0.0F && std::isfinite(value.maxDistance) && value.maxDistance >= value.minDistance)) {
        throw std::invalid_argument("The distances of an orbit control must be finite numbers above 0, with the least at most the most.");
    }
    const float limit = math::Math::kPi * 0.5F;
    if (!(value.minPitch >= -limit && value.maxPitch <= limit && value.minPitch <= value.maxPitch)) {
        throw std::invalid_argument("The pitch limits of an orbit control must lie within a right angle up and down, with the least at most the most.");
    }
    checkAmount(value.rotateSpeed, "rotate speed");
    checkAmount(value.panSpeed, "pan speed");
    checkAmount(value.moveSpeed, "move speed");
    checkAmount(value.zoomSpeed, "zoom speed");
    checkAmount(value.fastFactor, "fast factor");
    checkAmount(value.smoothing, "smoothing");
    checkAmount(value.inertia, "inertia");

    goalTarget = target = keepInBounds(value.target);
    setDistance(value.distance);
    distance = goalDistance;
}

void OrbitControl3D::setTarget(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The target of an orbit control must be finite.");
    }
    goalTarget = keepInBounds(value);
}

void OrbitControl3D::setTargetBounds(const std::optional<math::Box3D>& value) {
    checkTargetBounds(value);
    options.targetBounds = value;
    goalTarget = keepInBounds(goalTarget);
}

void OrbitControl3D::checkTargetBounds(const std::optional<math::Box3D>& value) {
    if (value && !(value->min.isFinite() && value->max.isFinite() && !value->isEmpty())) {
        throw std::invalid_argument("The target bounds of an orbit control must be a box whose corners are finite, with its least corner at most its most along each axis.");
    }
}

math::Vec3 OrbitControl3D::keepInBounds(math::Vec3 point) const noexcept {
    if (!options.targetBounds) {
        return point;
    }

    const math::Box3D& bounds = *options.targetBounds;
    return {std::clamp(point.x, bounds.min.x, bounds.max.x), std::clamp(point.y, bounds.min.y, bounds.max.y), std::clamp(point.z, bounds.min.z, bounds.max.z)};
}

void OrbitControl3D::setDistance(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The distance of an orbit control must be finite.");
    }
    goalDistance = std::clamp(value, options.minDistance, options.maxDistance);
}

void OrbitControl3D::lookFrom(math::Vec3 side) {
    if (!side.isFinite() || side.getLength() <= 0.0F) {
        throw std::invalid_argument("The direction that an orbit control looks from must be finite with a length above 0.");
    }

    const math::Vec3 forward = side.getNormalized() * -1.0F;
    const bool vertical = forward.x * forward.x + forward.z * forward.z < 1.0e-6F;
    const float yaw = vertical ? goalAngles.x : std::atan2(-forward.x, -forward.z);
    const float pitch = std::asin(std::clamp(forward.y, -1.0F, 1.0F));
    goalAngles = {yaw, isFree() ? pitch : std::clamp(pitch, options.minPitch, options.maxPitch)};
    goalTurn = getTurn(goalAngles.x, goalAngles.y);
    spin = {};
}

void OrbitControl3D::attach(const Camera3D& camera) {
    const math::Vec3 offset = camera.position - goalTarget;
    goalDistance = distance = std::clamp(offset.getLength(), options.minDistance, options.maxDistance);
    goalTurn = turn = camera.rotation.getNormalized();
    goalAngles = angles = getAngles(turn);
    goalAngles.y = angles.y = std::clamp(angles.y, options.minPitch, options.maxPitch);
    target = goalTarget;
    spin = {};
}

// The free modes turn around the up and right axes of the camera itself, so a drag always turns the view the way the pointer moves. A turn too small to change the goal, such as none at all, keeps the goal as it is, which normalizing it again would move.
void OrbitControl3D::turnFreely(math::Vec2 rotate) {
    const math::Vec3 up = goalTurn.rotate(math::Vec3::up());
    const math::Vec3 right = goalTurn.rotate(math::Vec3::right());
    const math::Quat yaw = math::Quat::fromAxisAngle(up, -rotate.x * options.rotateSpeed);
    const math::Quat pitch = math::Quat::fromAxisAngle(right, -rotate.y * options.rotateSpeed);
    const math::Quat turned = yaw * pitch * goalTurn;
    if (turned != goalTurn) {
        goalTurn = turned.getNormalized();
    }
}

void OrbitControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    const float speed = input.fast ? options.fastFactor : 1.0F;
    const bool map = options.mode == Mode::Map;
    const math::Vec2 rotate = map ? input.pan : input.rotate;
    const math::Vec2 pan = map ? input.rotate : input.pan;

    if (isFree()) {
        const bool held = rotate.getLengthSquared() > 0.0F;
        if (held && deltaTime > 0.0F) {
            spin = rotate * (1.0F / deltaTime);
        } else if (options.mode == Mode::Trackball && options.inertia > 0.0F) {
            spin = spin * std::exp(-deltaTime / options.inertia);
        } else {
            spin = {};
        }
        turnFreely(held ? rotate : spin * deltaTime);
    } else {
        goalAngles.x -= rotate.x * options.rotateSpeed;
        goalAngles.y = std::clamp(goalAngles.y - rotate.y * options.rotateSpeed, options.minPitch, options.maxPitch);
        goalTurn = getTurn(goalAngles.x, goalAngles.y);
    }

    goalDistance = std::clamp(goalDistance * std::pow(1.0F - options.zoomSpeed, input.zoom), options.minDistance, options.maxDistance);

    // The map pans over the ground and keeps the height of its target, while the other modes pan in the plane of the view.
    math::Vec3 right = goalTurn.rotate(math::Vec3::right());
    math::Vec3 up = goalTurn.rotate(math::Vec3::up());
    math::Vec3 back = goalTurn.rotate(math::Vec3::forward() * -1.0F);
    if (map) {
        right = math::Vec3{right.x, 0.0F, right.z}.getNormalized();
        back = math::Vec3::cross(right, math::Vec3::up());
        up = {};
    }
    const float reach = goalDistance * speed;
    goalTarget = goalTarget + (right * -pan.x + (map ? back * -pan.y : up * pan.y)) * (options.panSpeed * reach);
    goalTarget = goalTarget + (right * input.move.x + up * input.move.y + back * input.move.z) * (options.moveSpeed * reach * deltaTime);
    goalTarget = keepInBounds(goalTarget);

    const float blend = getBlend(options.smoothing, deltaTime);
    target = ease(target, goalTarget, blend);
    distance = ease(distance, goalDistance, blend);
    turn = ease(turn, goalTurn, blend);
    place(camera);
}

void OrbitControl3D::place(Camera3D& camera) const {
    camera.rotation = turn;
    camera.position = target + turn.rotate(math::Vec3::forward()) * -distance;
}

} // namespace haylen::graphics3d
