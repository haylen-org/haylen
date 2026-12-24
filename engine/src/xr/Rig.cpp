#include "haylen/xr/Rig.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::xr {

void Rig::Options::check() const {
    if (!(snapAngle > 0.0F) || !std::isfinite(snapAngle)) {
        throw std::invalid_argument("The \"snapAngle\" of a rig of XR is an angle in radians above 0.");
    }

    if (!(turnSpeed > 0.0F) || !std::isfinite(turnSpeed)) {
        throw std::invalid_argument("The \"turnSpeed\" of a rig of XR is a speed in radians per second above 0.");
    }

    if (!(moveSpeed > 0.0F) || !std::isfinite(moveSpeed)) {
        throw std::invalid_argument("The \"moveSpeed\" of a rig of XR is a speed in meters per second above 0.");
    }

    if (!(eyeHeight >= 0.0F) || !std::isfinite(eyeHeight)) {
        throw std::invalid_argument("The \"eyeHeight\" of a rig of XR is a height in meters of 0 or more.");
    }

    if (!(vignetteStrength >= 0.0F && vignetteStrength <= 1.0F)) {
        throw std::invalid_argument("The \"vignetteStrength\" of a rig of XR is a strength from 0 to 1.");
    }
}

Rig::Rig(const Options& value) : options(value) {
    options.check();
}

void Rig::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Rig::setPosition(math::Vec3 value) {
    checkFinite("position", value);
    position = value;
}

void Rig::setYaw(float value) {
    checkFinite("yaw", {value, 0.0F, 0.0F});
    yaw = math::Math::wrapAngle(value);
}

void Rig::setHeightOffset(float value) {
    checkFinite("heightOffset", {0.0F, value, 0.0F});
    heightOffset = value;
}

math::Vec3 Rig::getOrigin() const noexcept {
    return position + math::Vec3::up() * heightOffset;
}

math::Quat Rig::getRotation() const noexcept {
    return math::Quat::fromAxisAngle(math::Vec3::up(), yaw);
}

Session::Pose Rig::toWorld(const Session::Pose& pose) const noexcept {
    const math::Quat rotation = getRotation();
    return {.position = getOrigin() + rotation.rotate(pose.position), .orientation = rotation * pose.orientation};
}

std::optional<Session::Pose> Rig::getViewerPose(const Session& session) const noexcept {
    const std::optional<Session::Pose> viewer = session.getViewerPose();
    if (!viewer) {
        return std::nullopt;
    }

    return toWorld(*viewer);
}

// The rig turns about its origin and then moves back by what the head moved, so the head stays where it was.
void Rig::turn(const Session& session, float angle) {
    checkFinite("angle", {angle, 0.0F, 0.0F});
    const Session::Pose head = requireViewer(session);
    const math::Vec3 before = toWorld(head).position;
    yaw = math::Math::wrapAngle(yaw + angle);
    const math::Vec3 after = toWorld(head).position;
    position = position + (before - after);
}

// A stick to the right turns the rig to the right, which is a negative angle about the vertical axis.
void Rig::updateTurn(const Session& session, float axis, float seconds) {
    checkSeconds(seconds);
    checkFinite("axis", {axis, 0.0F, 0.0F});
    const float strength = std::min(std::abs(axis), 1.0F);
    const bool snap = options.turning == Turning::Snap || reducedMotion;
    if (!snap) {
        if (strength > 0.0F) {
            turn(session, -std::copysign(strength, axis) * options.turnSpeed * seconds);
            motion = std::max(motion, strength);
        }

        return;
    }

    if (strength <= kSnapRelease) {
        snapArmed = true;
        return;
    }

    if (!snapArmed || strength < kSnapPress) {
        return;
    }

    snapArmed = false;
    turn(session, axis > 0.0F ? -options.snapAngle : options.snapAngle);
}

// The rig moves along the floor where the head looks, so a person who looks down still walks forward, and a stick pushed past its edge moves no faster.
void Rig::move(const Session& session, math::Vec2 axis, float seconds) {
    checkSeconds(seconds);
    checkFinite("axis", {axis.x, axis.y, 0.0F});
    const float length = axis.getLength();
    if (length == 0.0F) {
        return;
    }

    const math::Vec2 steer = length > 1.0F ? axis / length : axis;
    const float heading = getHeadYaw(toWorld(requireViewer(session)).orientation);
    const math::Vec3 forward{-math::Math::sin(heading), 0.0F, -math::Math::cos(heading)};
    const math::Vec3 right{math::Math::cos(heading), 0.0F, -math::Math::sin(heading)};
    position = position + (forward * steer.y + right * steer.x) * (options.moveSpeed * seconds);
    motion = std::max(motion, std::min(length, 1.0F));
}

void Rig::teleport(const Session& session, math::Vec3 point, std::optional<float> facing) {
    checkFinite("point", point);
    checkFinite("facing", {facing.value_or(0.0F), 0.0F, 0.0F});
    if (facing) {
        const float heading = getHeadYaw(toWorld(requireViewer(session)).orientation);
        turn(session, math::Math::wrapAngle(*facing - heading));
    }

    const math::Vec3 head = toWorld(requireViewer(session)).position;
    position = math::Vec3{position.x + point.x - head.x, point.y, position.z + point.z - head.z};
}

void Rig::recenter(const Session& session, math::Vec3 point, float facing, Posture posture) {
    teleport(session, point, facing);
    if (posture == Posture::Seated || !hasFloor(session.getSpace())) {
        calibrateHeight(session);
        return;
    }

    heightOffset = 0.0F;
}

void Rig::calibrateHeight(const Session& session) {
    heightOffset = options.eyeHeight - requireViewer(session).position.y;
}

// The vignette follows the strongest motion of the frame, at once under reduced motion and over a quarter of a second otherwise.
void Rig::update(float seconds) {
    checkSeconds(seconds);
    const float target = reducedMotion && motion > 0.0F ? options.vignetteStrength : options.vignetteStrength * motion;
    motion = 0.0F;
    if (reducedMotion) {
        vignette = target;
        return;
    }

    const float step = kVignetteSpeed * seconds;
    vignette = target > vignette ? std::min(target, vignette + step) : std::max(target, vignette - step);
}

Session::Pose Rig::requireViewer(const Session& session) const {
    const std::optional<Session::Pose> viewer = session.getViewerPose();
    if (!viewer) {
        throw std::logic_error("The XR session drew no frame yet, so the rig does not know where the head of the person is. Steer the rig once the session runs.");
    }

    return *viewer;
}

// The yaw of a turn is the angle about the vertical axis of the direction it looks along, measured from the forward axis toward the left. A head that looks almost straight down or up tells its heading by its top, which points ahead for one that looks down and back for one that looks up.
float Rig::getHeadYaw(const math::Quat& orientation) noexcept {
    const math::Vec3 looking = orientation.rotate(math::Vec3::forward());
    if (std::abs(looking.y) < kSteepLook) {
        return math::Math::atan2(-looking.x, -looking.z);
    }

    const math::Vec3 ahead = orientation.rotate(math::Vec3::up()) * (looking.y < 0.0F ? 1.0F : -1.0F);
    return math::Math::atan2(-ahead.x, -ahead.z);
}

// Only the spaces whose origin lies on the floor tell the height of the head above it.
bool Rig::hasFloor(Session::Space space) noexcept {
    return space == Session::Space::LocalFloor || space == Session::Space::Stage;
}

void Rig::checkSeconds(float seconds) {
    if (!(seconds >= 0.0F) || !std::isfinite(seconds)) {
        throw std::invalid_argument("The seconds of a frame that steers a rig of XR are 0 or more.");
    }
}

void Rig::checkFinite(std::string_view name, math::Vec3 value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z)) {
        throw std::invalid_argument(std::format("The \"{}\" of a rig of XR takes finite numbers.", name));
    }
}

} // namespace haylen::xr
