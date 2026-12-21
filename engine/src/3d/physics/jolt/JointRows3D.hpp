#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>

#include <array>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Simulation.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d::jolt {

// Writes the degrees that a joint of Jolt holds one of its bodies at, where the bodies stand, as rows that the solve of an articulation that the body carries takes. Each row pushes the body, and the other body the other way: the moves of the second body against the first along an axis and its turns around one, which a lock holds, a limit bounds and a motor or friction drives, take the side of the body, so the same joint gives the same rows to either of its bodies.
class JointRows3D final {
  public:
    using BodyId = physics3d::Simulation::BodyId;
    using JointRow = physics3d::Simulation::JointRow;

    // Reads the frames of the joint, in which each body holds its point and axes, for the rows of the body on the second side of the joint or on the first.
    JointRows3D(const JPH::TwoBodyConstraint& constraint, const JPH::Body& first, const JPH::Body& second, bool onSecond, std::optional<BodyId> other, std::vector<JointRow>& rows);

    // The axes of the frame of the first body in the world: its `x` along the axis of the joint and its `y` along its normal.
    [[nodiscard]] math::Vec3 getAxis(int index) const;

    // How far the point of the second body stands from the point of the first along an axis, and between them.
    [[nodiscard]] float getMove(math::Vec3 axis) const;
    [[nodiscard]] float getLength() const;

    // The twist of the second body against the first around the axis of the frame of the first, from -pi to pi.
    [[nodiscard]] float getTwist() const;

    // Locks the point of the body to the point of the other body along the axes of the world, or along one axis.
    void lockPoint();
    void lockMove(math::Vec3 axis);

    // Locks the turn of the body against the other one around every axis, around one axis, or around the axes across the axis of a hinge, which the turn around the hinge leaves out.
    void lockTurn();
    void lockTurnAround(math::Vec3 axis);
    void lockHinge();

    // Keeps the move of the second body against the first along the axis, or its turn around it, which stands at `value`, between the bounds, and the length between the points between them.
    void limitMove(math::Vec3 axis, float value, float lower, float upper);
    void limitTurn(math::Vec3 axis, float value, float lower, float upper);
    void limitLength(float lower, float upper);

    // Keeps the axis of the second body within the cone of the half angle around the axis of the first, or within the ellipse of the half angles of the swing around the `y` and the `z` of the frame of the first, as the swing of a swing twist joint holds it.
    void limitCone(float halfAngle);
    void limitSwing(float yHalfAngle, float zHalfAngle);

    // Drives the move of the second body against the first along the axis, or its turn around it, at the velocity with at most the force or torque.
    void driveMove(math::Vec3 axis, float velocity, float force);
    void driveTurn(math::Vec3 axis, float velocity, float torque);

  private:
    static constexpr std::array<math::Vec3, 3> kAxes{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};

    // The turn of the second body against the first in the frame of the first, on the side of the rotations whose `w` is not negative.
    [[nodiscard]] math::Quat getRelative() const;

    // Keeps a swing of the angle around the axis in the world below the largest angle, or locks the swing of a joint whose largest angle is nothing while it stands straight.
    void limitBend(math::Vec3 axis, float angle, float largest);

    // The turn that takes the frame of the other body to the frame of the body, as a vector along its axis as long as its angle.
    [[nodiscard]] math::Vec3 getTurn() const;

    void add(bool turn, math::Vec3 direction, float depth, float velocity, float lower, float upper);

    std::optional<BodyId> other;
    std::vector<JointRow>& rows;
    float side = 1.0F;
    math::Vec3 firstPoint{};
    math::Vec3 secondPoint{};
    math::Quat firstRotation{};
    math::Quat secondRotation{};
};

} // namespace haylen::physics3d::jolt
