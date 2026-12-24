#include "haylen/3d/graphics/FollowControl3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/AngleLimit.hpp"

namespace haylen::graphics3d {

FollowControl3D::FollowControl3D(Options value) : options(std::move(value)) {
    if (!options.target.isFinite() || !options.pivot.isFinite()) {
        throw std::invalid_argument("The target and the pivot of a follow control must be finite.");
    }
    if (!(std::isfinite(options.minDistance) && options.minDistance > 0.0F && std::isfinite(options.maxDistance) && options.maxDistance >= options.minDistance && std::isfinite(options.distance))) {
        throw std::invalid_argument("The distances of a follow control must be finite numbers above 0, with the least at most the most.");
    }
    constexpr math::AngleLimit kQuarterTurn = math::AngleLimit::quarterTurn();
    if (!kQuarterTurn.holdsEitherWay(options.minPitch) || !kQuarterTurn.holdsEitherWay(options.maxPitch) || options.minPitch > options.maxPitch) {
        throw std::invalid_argument("The pitch limits of a follow control must lie within a right angle up and down, with the least at most the most.");
    }

    options.minPitch = kQuarterTurn.toExact(options.minPitch);
    options.maxPitch = kQuarterTurn.toExact(options.maxPitch);
    checkAmount(options.rotateSpeed, "rotate speed");
    checkZoomShare(options.zoomSpeed);
    checkAmount(options.margin, "margin");
    checkAmount(options.followSmoothing, "follow smoothing");
    checkAmount(options.turnSmoothing, "turn smoothing");
    checkAmount(options.armSmoothing, "arm smoothing");

    options.distance = std::clamp(options.distance, options.minDistance, options.maxDistance);
    pivot = options.target + options.pivot;
    arm = options.distance;
}

void FollowControl3D::setTarget(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The target of a follow control must be finite.");
    }
    options.target = value;
}

void FollowControl3D::attach(const Camera3D& camera) {
    goalAngles = angles = getAngles(camera.rotation.getNormalized());
    goalAngles.y = angles.y = std::clamp(angles.y, options.minPitch, options.maxPitch);
    pivot = options.target + options.pivot;
    arm = options.distance;
}

void FollowControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    checkFrame(input, deltaTime);
    goalAngles.x -= input.rotate.x * options.rotateSpeed;
    goalAngles.y = std::clamp(goalAngles.y - input.rotate.y * options.rotateSpeed, options.minPitch, options.maxPitch);
    options.distance = std::clamp(options.distance * std::pow(1.0F - options.zoomSpeed, input.zoom), options.minDistance, options.maxDistance);

    pivot = ease(pivot, options.target + options.pivot, getBlend(options.followSmoothing, deltaTime));
    angles = ease(angles, goalAngles, getBlend(options.turnSmoothing, deltaTime));
    const math::Quat turn = getTurn(angles.x, angles.y);
    const math::Vec3 back = turn.rotate(math::Vec3::forward() * -1.0F);

    // The arm shortens at once to clear what the probe hits and grows back slowly, so a pillar that passes never makes the camera jump out again.
    float reach = options.distance;
    if (options.probe) {
        if (const std::optional<float> hit = options.probe(math::Ray3D{pivot, back, options.distance + options.margin})) {
            reach = std::clamp(*hit - options.margin, 0.0F, options.distance);
        }
    }
    arm = reach < arm ? reach : ease(arm, reach, getBlend(options.armSmoothing, deltaTime));

    camera.rotation = turn;
    camera.position = pivot + back * arm;
}

void FollowControl3D::shiftOrigin(const math::DVec3& offset) {
    options.target = offset.rebase(options.target);
    pivot = offset.rebase(pivot);
}

} // namespace haylen::graphics3d
