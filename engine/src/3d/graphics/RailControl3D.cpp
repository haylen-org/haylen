#include "haylen/3d/graphics/RailControl3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::graphics3d {

RailControl3D::RailControl3D(math::Spline3D value, const Options& settings) : rail(std::move(value)), options(settings) {
    if (!(rail.getLength() > 0.0F)) {
        throw std::invalid_argument("The rail of a rail control needs a length above 0.");
    }
    checkAmount(options.speed, "speed");
    checkAmount(options.smoothing, "smoothing");
    setDistance(options.distance);
    setTarget(options.target);
}

float RailControl3D::wrap(float value) const noexcept {
    const float length = rail.getLength();
    if (!rail.isClosed()) {
        return std::clamp(value, 0.0F, length);
    }
    const float wrapped = std::fmod(value, length);
    return wrapped < 0.0F ? wrapped + length : wrapped;
}

void RailControl3D::setDistance(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The distance along the rail of a rail control must be finite.");
    }
    options.distance = wrap(value);
}

void RailControl3D::setTarget(const std::optional<math::Vec3>& value) {
    if (value && !value->isFinite()) {
        throw std::invalid_argument("The target of a rail control must be finite.");
    }
    options.target = value;
}

void RailControl3D::attach(const Camera3D& camera) {
    position = camera.position;
    turn = camera.rotation.getNormalized();
    placed = true;
}

void RailControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    checkFrame(input, deltaTime);
    math::Vec3 goal{};
    if (options.target) {
        const math::Spline3D::ClosestPoint closest = rail.getClosestPoint(*options.target);
        goal = closest.point;
        options.distance = rail.getDistanceAtParameter(closest.t);
    } else {
        setDistance(options.distance - input.move.z * options.speed * deltaTime);
        goal = rail.getPointAtDistance(options.distance);
    }

    const math::Vec3 look = options.target ? *options.target - goal : rail.getTangentAtDistance(options.distance);
    const math::Quat goalTurn = look.getLengthSquared() > 0.0F ? math::Quat::lookRotation(look.getNormalized()) : turn;
    const float blend = placed ? getBlend(options.smoothing, deltaTime) : 1.0F;
    position = ease(position, goal, blend);
    turn = ease(turn, goalTurn, blend);
    placed = true;

    camera.position = position;
    camera.rotation = turn;
}

void RailControl3D::shiftOrigin(const math::DVec3& offset) {
    rail.shiftOrigin(offset);
    position = offset.rebase(position);
    if (options.target) {
        options.target = offset.rebase(*options.target);
    }
}

} // namespace haylen::graphics3d
