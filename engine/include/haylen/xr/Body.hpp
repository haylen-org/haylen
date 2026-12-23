#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// A body that a runtime or an extension tracks in the frame that the app updates, of the person who wears the headset or of the person whom the camera of a phone sees, with 22 joints in the space of the session. The turn of a joint is how it turned from the pose of a T, in which the person stands upright and looks along the negative z axis with the arms out to the sides and the palms down, so an avatar of any skeleton follows it from its own rest pose.
struct Body {
    // The joints of the body, by the names of the bones of the humanoid profile that they move.
    enum class Joint : std::uint8_t {
        Hips,
        Spine,
        Chest,
        UpperChest,
        Neck,
        Head,
        LeftShoulder,
        LeftUpperArm,
        LeftLowerArm,
        LeftHand,
        RightShoulder,
        RightUpperArm,
        RightLowerArm,
        RightHand,
        LeftUpperLeg,
        LeftLowerLeg,
        LeftFoot,
        LeftToes,
        RightUpperLeg,
        RightLowerLeg,
        RightFoot,
        RightToes,
    };

    static constexpr std::size_t kJoints = 22;

    bool tracked = false;
    std::array<TrackingClient::BodyJoint, kJoints> joints{};

    [[nodiscard]] const TrackingClient::BodyJoint& getJoint(Joint joint) const noexcept {
        return joints[static_cast<std::size_t>(joint)];
    }
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Body::Joint> : EnumTable<haylen::xr::Body::Joint> {
    static constexpr std::array<Entry, 22> kNames{{
        {"hips", Value::Hips}, {"spine", Value::Spine}, {"chest", Value::Chest}, {"upperChest", Value::UpperChest}, {"neck", Value::Neck}, {"head", Value::Head}, {"leftShoulder", Value::LeftShoulder}, {"leftUpperArm", Value::LeftUpperArm}, {"leftLowerArm", Value::LeftLowerArm}, {"leftHand", Value::LeftHand}, {"rightShoulder", Value::RightShoulder}, {"rightUpperArm", Value::RightUpperArm}, {"rightLowerArm", Value::RightLowerArm}, {"rightHand", Value::RightHand}, {"leftUpperLeg", Value::LeftUpperLeg}, {"leftLowerLeg", Value::LeftLowerLeg}, {"leftFoot", Value::LeftFoot}, {"leftToes", Value::LeftToes}, {"rightUpperLeg", Value::RightUpperLeg}, {"rightLowerLeg", Value::RightLowerLeg}, {"rightFoot", Value::RightFoot}, {"rightToes", Value::RightToes},
    }};
};

} // namespace haylen::core
