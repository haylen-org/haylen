#include "ArPose.hpp"

#include <cmath>

namespace native_demo_plugin {

ArPose ArPose::fromYawPitch(HaylenVec3 place, float yaw, float pitch) noexcept {
    const HaylenQuat around{0.0F, std::sin(yaw * 0.5F), 0.0F, std::cos(yaw * 0.5F)};
    const HaylenQuat across{std::sin(pitch * 0.5F), 0.0F, 0.0F, std::cos(pitch * 0.5F)};
    return {place, multiply(around, across)};
}

// The turn takes the shortest way from the vertical axis to the normal, and the half turn around the axis across for a normal that points straight down.
HaylenQuat ArPose::alongNormal(HaylenVec3 normal) noexcept {
    const float cosine = normal.y;
    if (cosine < -0.9999F) {
        return {1.0F, 0.0F, 0.0F, 0.0F};
    }

    const HaylenQuat turn{normal.z, 0.0F, -normal.x, 1.0F + cosine};
    const float length = std::sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z + turn.w * turn.w);
    return {turn.x / length, turn.y / length, turn.z / length, turn.w / length};
}

ArPose ArPose::compose(const ArPose& child) const noexcept {
    return {apply(child.position), multiply(orientation, child.orientation)};
}

ArPose ArPose::inverse() const noexcept {
    const HaylenQuat turn = conjugate(orientation);
    const ArPose turned({0.0F, 0.0F, 0.0F}, turn);
    return {scale(turned.rotate(position), -1.0F), turn};
}

HaylenVec3 ArPose::apply(HaylenVec3 point) const noexcept {
    return add(rotate(point), position);
}

// The rotation of a vector by a quaternion of length 1, as `v + 2w (q × v) + 2 q × (q × v)`.
HaylenVec3 ArPose::rotate(HaylenVec3 vector) const noexcept {
    const HaylenQuat& q = orientation;
    const HaylenVec3 cross{q.y * vector.z - q.z * vector.y, q.z * vector.x - q.x * vector.z, q.x * vector.y - q.y * vector.x};
    const HaylenVec3 twice{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z, q.x * cross.y - q.y * cross.x};
    return {vector.x + 2.0F * (q.w * cross.x + twice.x), vector.y + 2.0F * (q.w * cross.y + twice.y), vector.z + 2.0F * (q.w * cross.z + twice.z)};
}

HaylenXrSessionPose ArPose::toPose() const noexcept {
    HaylenXrSessionPose pose{};
    pose.header.type = HAYLEN_XR_SESSION_POSE_TYPE;
    pose.position = position;
    pose.orientation = orientation;
    return pose;
}

HaylenVec3 ArPose::add(HaylenVec3 first, HaylenVec3 second) noexcept {
    return {first.x + second.x, first.y + second.y, first.z + second.z};
}

HaylenVec3 ArPose::scale(HaylenVec3 vector, float factor) noexcept {
    return {vector.x * factor, vector.y * factor, vector.z * factor};
}

float ArPose::dot(HaylenVec3 first, HaylenVec3 second) noexcept {
    return first.x * second.x + first.y * second.y + first.z * second.z;
}

HaylenVec3 ArPose::normalize(HaylenVec3 vector) noexcept {
    const float length = std::sqrt(dot(vector, vector));
    return length > 0.0F ? scale(vector, 1.0F / length) : vector;
}

HaylenQuat ArPose::multiply(HaylenQuat first, HaylenQuat second) noexcept {
    return {
        first.w * second.x + first.x * second.w + first.y * second.z - first.z * second.y,
        first.w * second.y - first.x * second.z + first.y * second.w + first.z * second.x,
        first.w * second.z + first.x * second.y - first.y * second.x + first.z * second.w,
        first.w * second.w - first.x * second.x - first.y * second.y - first.z * second.z,
    };
}

HaylenQuat ArPose::conjugate(HaylenQuat value) noexcept {
    return {-value.x, -value.y, -value.z, value.w};
}

} // namespace native_demo_plugin
