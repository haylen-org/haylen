#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>

#include <array>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d::jolt {

// Writes the degrees that a joint of Jolt holds one of its bodies at, where the bodies stand, as rows that the solve of an articulation that the body carries takes. Each row measures the motion of the second body against the first, which a lock holds, a limit bounds, a spring pulls and a motor or friction drives, and takes the side of the body, so the same joint gives the same rows to either of its bodies.
class JointRows3D final {
  public:
    using BodyId = physics3d::Simulation3D::BodyId;
    using JointId = physics3d::Simulation3D::JointId;
    using JointRow = physics3d::Simulation3D::JointRow;

    // One side of a row: a move of the point of a body along the direction, or a turn of the body around it, which the length of the direction scales.
    struct Part {
        bool turn = false;
        math::Vec3 direction{};
        math::Vec3 point{};
    };

    // Reads the frames of the joint, in which each body holds its point and axes, for the rows of the body on the second side of the joint or on the first.
    JointRows3D(JointId joint, const JPH::TwoBodyConstraint& constraint, const JPH::Body& first, const JPH::Body& second, bool onSecond, std::optional<BodyId> other, std::vector<JointRow>& rows);

    // The axes of the frame of the first body in the world, its `x` along the axis of the joint and its `y` along its normal, and those of the frame of the second body.
    [[nodiscard]] math::Vec3 getAxis(int index) const;
    [[nodiscard]] math::Vec3 getSecondAxis(int index) const;

    // The points and the rotations of the frames of the joint in the world, and the center of mass of the second body.
    [[nodiscard]] math::Vec3 getFirstPoint() const noexcept {
        return firstPoint;
    }
    [[nodiscard]] math::Vec3 getSecondPoint() const noexcept {
        return secondPoint;
    }
    [[nodiscard]] const math::Quat& getFirstRotation() const noexcept {
        return firstRotation;
    }
    [[nodiscard]] math::Vec3 getSecondCenter() const noexcept {
        return secondCenter;
    }

    // How far the point of the second body stands from the point of the first along an axis, and between them.
    [[nodiscard]] float getMove(math::Vec3 axis) const;
    [[nodiscard]] float getLength() const;

    // The turn of the second frame against the first in the frame of the first, on the side of the rotations whose `w` is not negative.
    [[nodiscard]] math::Quat getRelative() const;

    // The twist of the second body against the first around the axis of the frame of the first, from -pi to pi.
    [[nodiscard]] float getTwist() const;

    // Locks the point of the body to the point of the other body along the axes of the world, or along one axis.
    void lockPoint();
    void lockMove(math::Vec3 axis);

    // Locks the turn of the body against the other one around every axis, or around one axis.
    void lockTurn();
    void lockTurnAround(math::Vec3 axis);

    // Locks the frame of the second body at the rotation against the frame of the first, in the frame of the first, around every axis.
    void lockTurnAt(const math::Quat& relative);

    // Keeps the axis of the second body along the axis of the first, with two rows around the axes across them, which leave the turn around the axis free, as the axis of a hinge does.
    void lockAxes(math::Vec3 firstAxis, math::Vec3 secondAxis, math::Vec3 across, math::Vec3 otherAcross);
    void lockHinge();

    // Keeps the move of the second body against the first along the axis, or its turn around it, which stands at `value`, between the bounds, and the length between the points between them. A limit that a spring softens pulls back only past a bound, through the spring, as the world does.
    void limitMove(math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring = std::nullopt);
    void limitTurn(math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring = std::nullopt);
    void limitLength(float lower, float upper, const std::optional<Joint3D::Spring>& spring = std::nullopt);

    // Keeps the axis of the second body within the cone of the half angle around the axis of the first, or within the ellipse of the half angles of the swing around the `y` and the `z` of the frame of the first, as the swing of a swing twist joint holds it.
    void limitCone(float halfAngle);
    void limitSwing(float yHalfAngle, float zHalfAngle);

    // The sides of a row along the same direction for each body, at the points of the frames.
    [[nodiscard]] Part getFirstPart(bool turn, math::Vec3 direction) const noexcept {
        return {.turn = turn, .direction = direction, .point = firstPoint};
    }
    [[nodiscard]] Part getSecondPart(bool turn, math::Vec3 direction) const noexcept {
        return {.turn = turn, .direction = direction, .point = secondPoint};
    }

    // Adds a row that measures the motion of the second side less that of the first, which closes the depth and moves at the velocity with a force between the bounds, at once or through the spring.
    void add(const Part& first, const Part& second, float depth, float velocity, float lower, float upper, const std::optional<Joint3D::Spring>& spring = std::nullopt);

  private:
    static constexpr std::array<math::Vec3, 3> kAxes{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};

    // Keeps a swing of the angle around the axis in the world below the largest angle, or locks the swing of a joint whose largest angle is nothing while it stands straight.
    void limitBend(math::Vec3 axis, float angle, float largest);

    // Keeps a measure that stands at `value` between the bounds, with rigid rows on both sides or a soft row past a bound.
    void limitBetween(bool turn, math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring);

    // The turn that takes the frame of the second body from where the rotation against the first holds it, as a vector along its axis as long as its angle.
    [[nodiscard]] math::Vec3 getTurn(const math::Quat& relative) const;

    // Adds a row whose sides move along the same direction, at the points of the frames.
    void addSame(bool turn, math::Vec3 direction, float depth, float velocity, float lower, float upper, const std::optional<Joint3D::Spring>& spring = std::nullopt);

    JointId joint = 0;
    std::optional<BodyId> other;
    std::vector<JointRow>& rows;
    bool onSecond = true;
    math::Vec3 firstPoint{};
    math::Vec3 secondPoint{};
    math::Vec3 secondCenter{};
    math::Quat firstRotation{};
    math::Quat secondRotation{};
};

} // namespace haylen::physics3d::jolt
