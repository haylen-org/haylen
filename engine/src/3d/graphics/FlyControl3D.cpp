#include "haylen/3d/graphics/FlyControl3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

FlyControl3D::FlyControl3D(const Options& value) : options(value) {
    constexpr math::AngleLimit kQuarterTurn = math::AngleLimit::quarterTurn();
    if (!kQuarterTurn.holdsEitherWay(value.minPitch) || !kQuarterTurn.holdsEitherWay(value.maxPitch) || value.minPitch > value.maxPitch) {
        throw std::invalid_argument("The pitch limits of a fly control must lie within a right angle up and down, with the least at most the most.");
    }

    options.minPitch = kQuarterTurn.toExact(options.minPitch);
    options.maxPitch = kQuarterTurn.toExact(options.maxPitch);
    checkAmount(value.speed, "speed");
    checkAmount(value.fastFactor, "fast factor");
    checkAmount(value.rotateSpeed, "rotate speed");
    checkAmount(value.rollSpeed, "roll speed");
    checkAmount(value.zoomSpeed, "zoom speed");
    checkAmount(value.smoothing, "smoothing");
    checkAmount(value.bobHeight, "bob height");
    checkAmount(value.bobSway, "bob sway");
    if (!(std::isfinite(value.stepLength) && value.stepLength > 0.0F)) {
        throw std::invalid_argument("The step length of a fly control must be a finite number of meters above 0.");
    }
}

void FlyControl3D::attach(const Camera3D& camera) {
    goalAngles = angles = getAngles(camera.rotation.getNormalized());
    goalAngles.y = angles.y = std::clamp(angles.y, options.minPitch, options.maxPitch);
    goalTurn = turn = camera.rotation.getNormalized();
    velocity = {};
    position = walkedTo = camera.position;
    steps = strength = 0.0F;
}

void FlyControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    checkFrame(input, deltaTime);
    options.speed *= std::pow(1.0F + options.zoomSpeed, input.zoom);

    const float blend = getBlend(options.smoothing, deltaTime);
    turn = options.mode == Mode::Free ? turnFreely(input, blend, deltaTime) : turnUpright(input, blend);

    // The first person walks along the ground whatever the pitch, the fly control climbs with the look, and the free one also climbs along the up axis of the camera.
    const math::Quat heading = options.mode == Mode::FirstPerson ? getTurn(angles.x, 0.0F) : turn;
    const math::Vec3 right = heading.rotate(math::Vec3::right());
    const math::Vec3 back = heading.rotate(math::Vec3::forward() * -1.0F);
    const math::Vec3 climb = options.mode == Mode::Free ? turn.rotate(math::Vec3::up()) : math::Vec3::up();
    const math::Vec3 up = options.mode == Mode::FirstPerson ? math::Vec3{} : climb;
    math::Vec3 direction = right * input.move.x + up * input.move.y + back * input.move.z;
    if (direction.getLengthSquared() > 1.0F) {
        direction = direction.getNormalized();
    }

    const math::Vec3 goalVelocity = direction * (options.speed * (input.fast ? options.fastFactor : 1.0F));
    velocity = ease(velocity, goalVelocity, blend);
    position = position + velocity * deltaTime;
    camera.position = options.mode == Mode::FirstPerson ? position + makeBob(right, input.reducedMotion, deltaTime) : position;
    camera.rotation = turn;
}

void FlyControl3D::shiftOrigin(const math::DVec3& offset) {
    position = offset.rebase(position);
    walkedTo = offset.rebase(walkedTo);
}

math::Quat FlyControl3D::turnFreely(const Input& input, float blend, float deltaTime) {
    const math::Quat yaw = math::Quat::fromAxisAngle(goalTurn.rotate(math::Vec3::up()), -input.rotate.x * options.rotateSpeed);
    const math::Quat pitch = math::Quat::fromAxisAngle(goalTurn.rotate(math::Vec3::right()), -input.rotate.y * options.rotateSpeed);
    const math::Quat roll = math::Quat::fromAxisAngle(goalTurn.rotate(math::Vec3::forward()), input.roll * options.rollSpeed * deltaTime);
    const math::Quat turned = roll * yaw * pitch * goalTurn;

    // A turn too small to change the goal, such as none at all, keeps the goal as it is, which normalizing it again would move.
    if (turned != goalTurn) {
        goalTurn = turned.getNormalized();
    }

    return ease(turn, goalTurn, blend);
}

math::Quat FlyControl3D::turnUpright(const Input& input, float blend) {
    goalAngles.x -= input.rotate.x * options.rotateSpeed;
    goalAngles.y = std::clamp(goalAngles.y - input.rotate.y * options.rotateSpeed, options.minPitch, options.maxPitch);
    angles = ease(angles, goalAngles, blend);
    return getTurn(angles.x, angles.y);
}

void FlyControl3D::setPosition(math::Vec3 value) {
    if (!(std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z))) {
        throw std::invalid_argument("The position of a fly control must be finite.");
    }

    position = value;
}

// The head rises and falls once in every step and sways to one side and back over two, in full from a pace of one step a second.
math::Vec3 FlyControl3D::makeBob(math::Vec3 right, bool still, float deltaTime) {
    const math::Vec3 moved = position - walkedTo;
    walkedTo = position;
    const float walked = std::sqrt(moved.x * moved.x + moved.z * moved.z);
    const float pace = deltaTime > 0.0F ? std::min(1.0F, walked / (deltaTime * options.stepLength)) : 0.0F;
    strength = still ? 0.0F : ease(strength, pace, getBlend(kBobSmoothing, deltaTime));
    steps = std::fmod(steps + walked / options.stepLength, 2.0F);

    const float phase = steps * math::Math::kPi;
    return (math::Vec3::up() * (options.bobHeight * std::sin(phase * 2.0F)) + right * (options.bobSway * std::sin(phase))) * strength;
}

} // namespace haylen::graphics3d
