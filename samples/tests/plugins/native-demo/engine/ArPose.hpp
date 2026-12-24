#pragma once

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>

namespace native_demo_plugin {

// A place and a turn in meters, which the runtime of augmented reality of the demo moves its spaces, its camera and the surfaces of its room with.
class ArPose final {
  public:
    ArPose() noexcept = default;
    ArPose(HaylenVec3 place, HaylenQuat turn) noexcept : position(place), orientation(turn) {}

    // The turn around the vertical axis by `yaw` and then around the axis across by `pitch`, in radians, as a head that looks around and down.
    [[nodiscard]] static ArPose fromYawPitch(HaylenVec3 place, float yaw, float pitch) noexcept;

    // The turn that carries the vertical axis onto a normal of length 1, which a surface takes so its `y` axis is its normal.
    [[nodiscard]] static HaylenQuat alongNormal(HaylenVec3 normal) noexcept;

    [[nodiscard]] HaylenVec3 getPosition() const noexcept {
        return position;
    }

    [[nodiscard]] HaylenQuat getOrientation() const noexcept {
        return orientation;
    }

    // The pose of a child of this pose in the space this pose lies in.
    [[nodiscard]] ArPose compose(const ArPose& child) const noexcept;
    [[nodiscard]] ArPose inverse() const noexcept;
    [[nodiscard]] HaylenVec3 apply(HaylenVec3 point) const noexcept;
    [[nodiscard]] HaylenVec3 rotate(HaylenVec3 vector) const noexcept;
    [[nodiscard]] HaylenXrSessionPose toPose() const noexcept;

    [[nodiscard]] static HaylenVec3 add(HaylenVec3 first, HaylenVec3 second) noexcept;
    [[nodiscard]] static HaylenVec3 scale(HaylenVec3 vector, float factor) noexcept;
    [[nodiscard]] static float dot(HaylenVec3 first, HaylenVec3 second) noexcept;
    [[nodiscard]] static HaylenVec3 normalize(HaylenVec3 vector) noexcept;

  private:
    [[nodiscard]] static HaylenQuat multiply(HaylenQuat first, HaylenQuat second) noexcept;
    [[nodiscard]] static HaylenQuat conjugate(HaylenQuat value) noexcept;

    HaylenVec3 position{0.0F, 0.0F, 0.0F};
    HaylenQuat orientation{0.0F, 0.0F, 0.0F, 1.0F};
};

} // namespace native_demo_plugin
