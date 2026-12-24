#pragma once

#include <optional>

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d::jolt {

// What the motors of a joint drive at in the step that comes, so a motor of any strength stops at the limits of its joint, rests there without pressing against them and leaves them at once when it turns around. The solver holds a limit against a motor by adding up what both push, step after step, so a strong motor that drove into its limit would never let go of it.
class MotorAim3D final {
  public:
    // The limits of a turn or a move, which a spring softens or which hold it rigidly.
    struct Limits {
        float lower = 0.0F;
        float upper = 0.0F;
        bool soft = false;
    };

    // The speed that takes the joint no farther than its limit within the step, and 0 past a rigid limit, whose way back is that of the limit alone. It is empty past a soft limit that the speed does not lead back from, where the motor lets go so that the spring of the limit pulls the joint back.
    [[nodiscard]] static std::optional<float> boundSpeed(float speed, float position, const Limits& limits, float seconds) noexcept;

    // The place within the limits that a motor pulls toward from `position`.
    [[nodiscard]] static float boundTarget(float target, const Limits& limits) noexcept;

    // The angle within the limits that a motor pulls toward from `angle`. A target more than half a turn away gives an angle just under half a turn on the way that lies between the limits, since the solver takes the short way round.
    [[nodiscard]] static float boundAngle(float target, float angle, const Limits& limits) noexcept;

    // The rotation toward `target` from `relative` whose twist around `x` goes the way that lies between the limits of the twist, or `target` for a twist that turns all the way around.
    [[nodiscard]] static math::Quat boundTwist(const math::Quat& target, const math::Quat& relative, const Limits& twist) noexcept;

    // The part of `spin` around `y` and `z` of the second frame, turned by `relative` against the first, that swings the joint no farther than the ellipse of its half angles within the step, and that slides along the ellipse once it stands on it.
    [[nodiscard]] static math::Vec3 boundSwing(math::Vec3 spin, const math::Quat& relative, float yHalfAngle, float zHalfAngle, float seconds) noexcept;

  private:
    // How far the swing with the components `y` and `z` reaches into the ellipse of the sines, 1 on its edge, leaving out an axis that holds.
    [[nodiscard]] static float measureReach(float y, float z, float ySine, float zSine) noexcept;

    // How far past a soft limit, in meters or radians, a joint stands before its motor lets go of it, so the rounding of a place at the limit drops nothing.
    static constexpr float kPastLimit = 1.0e-3F;

    // How much less than half a turn a motor asks for on the long way round, in radians.
    static constexpr float kUnderHalfTurn = 1.0e-2F;

    // The sine of half an angle that holds its axis.
    static constexpr float kNarrowest = 1.0e-6F;
};

} // namespace haylen::physics3d::jolt
