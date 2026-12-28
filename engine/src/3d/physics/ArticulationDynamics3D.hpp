#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class ArticulationSolver3D;

// The reduced state of an articulation and the dynamics of its tree: the place and turn of a free root, the angle or offset of each revolute and prismatic joint and the rotation of each spherical joint, with their velocities. The motions and forces of the tree are spatial vectors in the axes of the world about a reference point, the origin of the root at the start of each substep, so the numbers stay small wherever the tree stands. The mass matrix comes from the composite inertia of each subtree and the forces of gravity, of the velocities and of the app from one pass down and one pass up the tree, which keeps every step in a fixed order of the same operations on every platform.
class ArticulationDynamics3D final {
  public:
    // A motion about the reference point: the angular velocity and the velocity of the point of the body that passes through the reference point.
    struct Twist {
        math::Vec3 angular{};
        math::Vec3 linear{};
    };

    // A force about the reference point: the moment about it and the force.
    struct Wrench {
        math::Vec3 moment{};
        math::Vec3 force{};
    };

    // The sine and cosine of half an angle, which the limits of a spherical joint compare against without an inverse trigonometric function.
    struct HalfAngle {
        float sine = 0.0F;
        float cosine = 1.0F;
    };

    // A link and the joint to its parent, or to the world for the root, as the articulation built it: its mass, the diagonal of its inertia and its center of mass in its own space, the point of the joint in the space of the parent, or of the world, the rotation of the link in the space of the parent where the joint starts, the point of the joint in the space of the link and the axis of the joint in the space of the link.
    struct Joint {
        std::optional<std::size_t> parent{};
        Articulation3D::JointType type = Articulation3D::JointType::Spherical;
        float mass = 1.0F;
        math::Vec3 inertia{1.0F, 1.0F, 1.0F};
        math::Vec3 centerOfMass{};
        math::Vec3 anchorInParent{};
        math::Quat restInParent = math::Quat::identity();
        math::Vec3 anchorInLink{};
        math::Vec3 axis{0.0F, 1.0F, 0.0F};
        std::optional<float> lower{};
        std::optional<float> upper{};
        std::optional<HalfAngle> swingLimit{};
        std::optional<HalfAngle> twistLower{};
        std::optional<HalfAngle> twistUpper{};
        float damping = 0.0F;
        float stiffness = 0.0F;
    };

    // The joint of a link from where the link, its parent and its joint stand in the world at the start, with the mass, the diagonal of the inertia and the center of mass of the body of the link. The parent is a link of the tree, or the body that the root hangs from, or nothing for a root that holds to the world.
    [[nodiscard]] static Joint describe(const Articulation3D::Link& link, std::optional<Body3D::Transform> parent, const Body3D& body);

    // The free joint at the top of a tree whose root hangs from a dynamic body, which moves with the mass of the body in the solve of the tree, so the tree and the body push each other within the same solve.
    [[nodiscard]] static Joint describeBase(const Body3D& body);

    // The root starts at the transform, which only a free root keeps in its state.
    ArticulationDynamics3D(std::vector<Joint> built, const Body3D::Transform& root);

    [[nodiscard]] std::size_t getLinkCount() const noexcept {
        return joints.size();
    }
    [[nodiscard]] std::size_t getDegrees() const noexcept {
        return degrees;
    }
    [[nodiscard]] const Joint& getJoint(std::size_t link) const {
        return joints.at(link);
    }

    // Where the coordinates and the velocities of the joint of a link start in the state.
    [[nodiscard]] std::size_t getPositionOffset(std::size_t link) const {
        return positionOffsets.at(link);
    }
    [[nodiscard]] std::size_t getVelocityOffset(std::size_t link) const {
        return velocityOffsets.at(link);
    }

    [[nodiscard]] std::span<float> getPositions() noexcept {
        return positions;
    }
    [[nodiscard]] std::span<const float> getPositions() const noexcept {
        return positions;
    }
    [[nodiscard]] std::span<float> getVelocities() noexcept {
        return velocities;
    }
    [[nodiscard]] std::span<const float> getVelocities() const noexcept {
        return velocities;
    }
    [[nodiscard]] std::span<float> getTargets() noexcept {
        return targets;
    }
    [[nodiscard]] std::span<const float> getTargets() const noexcept {
        return targets;
    }

    // Places every link and finds the motion of every degree of freedom for the state as it is now. Every call below reads what the last update found.
    void update();

    [[nodiscard]] Body3D::Transform getTransform(std::size_t link) const;
    [[nodiscard]] math::Vec3 getCenter(std::size_t link) const {
        return poses.at(link).center;
    }

    // The motion of a link from the velocities of every joint above it, as the last update placed them.
    [[nodiscard]] Twist getMotion(std::size_t link) const;

    // The velocity of a point of the world that moves with the link.
    [[nodiscard]] math::Vec3 getPointVelocity(std::size_t link, math::Vec3 point) const;

    // Places a free joint, with its angular velocity and the velocity of its origin. Call `update` after it.
    void setFree(std::size_t link, const Body3D::Transform& transform, math::Vec3 angular, math::Vec3 linear);

    // Gives a link the mass of the body that moves it, such as the body that a tree hangs from, whose mass the app may change.
    void setMass(std::size_t link, float mass, math::Vec3 inertia, math::Vec3 centerOfMass);

    // Stops every joint, as a tree that falls asleep does.
    void clearVelocities() noexcept;
    [[nodiscard]] math::Vec3 getReference() const noexcept {
        return reference;
    }

    // Writes the mass matrix into the matrix of `degrees` rows and columns, stored by rows.
    void computeMassMatrix(std::span<double> matrix);

    // Writes the forces that move each degree of freedom: gravity, the forces of the velocities, the springs of the joints and the forces and torques of the app, less what holds the tree up.
    void computeForces(math::Vec3 gravity, std::span<double> forces);

    // Adds to the mass matrix what the next velocities take: the damping and the stiffness of the joints, and the stiffness that the forces of the last `computeForces` give the tree as they pull it straight, which keep a stiff spring and a light chain under a heavy pull steady at any step.
    void addImplicitTerms(std::span<double> matrix, float seconds);

    // Writes how fast the motion of every degree of freedom moves the link against the wrench, such as the push of a contact along its normal at its point.
    void computeRow(std::size_t link, const Wrench& wrench, std::span<double> row) const;

    // Adds a row to the solver, on the tree of the solver that holds these joints, for each limit that the velocities that the substep predicts reach.
    void addLimitRows(ArticulationSolver3D& solver, std::size_t tree, std::span<const double> predicted, float seconds) const;

    // Takes the velocities and moves the coordinates by them over the seconds.
    void integrate(std::span<const double> solved, float seconds);

    // Adds a force at a point of the world or a torque to a link until the forces are cleared after the step.
    void applyForce(std::size_t link, math::Vec3 force, std::optional<math::Vec3> point);
    void applyTorque(std::size_t link, math::Vec3 torque);
    void clearForces() noexcept;

    void shiftOrigin(math::Vec3 offset);

    // The coordinates, velocities, targets, pushes for the next step and place of the root, which a saved state of the world keeps.
    void saveState(WorldState3D::Writer& state) const;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state);
    void hashState(core::Fnv1a<std::uint64_t>& hash) const;

  private:
    static constexpr std::array<math::Vec3, 3> kAxes{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};

    // The share of the depth past a limit that each substep closes, which pulls a joint back without a kick.
    static constexpr double kLimitRecovery = 0.2;

    // Below this sine a spherical joint has no direction of swing to limit.
    static constexpr float kSmallestSine = 1.0e-6F;
    static constexpr math::Mat3 kNoStiffness{{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F}};

    // The inertia of a body or of a subtree about the reference point: its mass, its mass times its center from the reference point and its rotational inertia about the reference point.
    struct Inertia {
        float mass = 0.0F;
        math::Vec3 moment{};
        math::Mat3 rotational{{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F}};
    };

    // Where a link stands: its turn, its origin, its center of mass and the point of its joint, all in the world.
    struct Pose {
        math::Quat rotation = math::Quat::identity();
        math::Vec3 origin{};
        math::Vec3 center{};
        math::Vec3 point{};
    };

    // A force and a torque about the center of mass of a link that the app applied.
    struct Load {
        math::Vec3 force{};
        math::Vec3 torque{};
    };

    // The rotation of the turn vector, through `math::Math` so it is the same on every platform.
    [[nodiscard]] static math::Quat exponential(math::Vec3 turn);
    [[nodiscard]] static math::Quat readQuat(std::span<const float> values, std::size_t offset) noexcept;
    static void writeQuat(std::span<float> values, std::size_t offset, const math::Quat& value) noexcept;
    [[nodiscard]] static std::size_t positionsOf(Articulation3D::JointType type) noexcept;
    [[nodiscard]] static std::size_t degreesOf(Articulation3D::JointType type) noexcept;
    [[nodiscard]] static HalfAngle halfOf(float angle) noexcept;

    [[nodiscard]] static Twist cross(const Twist& motion, const Twist& other) noexcept;
    [[nodiscard]] static Wrench crossForce(const Twist& motion, const Wrench& force) noexcept;
    [[nodiscard]] static float dot(const Twist& motion, const Wrench& force) noexcept;
    [[nodiscard]] static Wrench apply(const Inertia& inertia, const Twist& motion) noexcept;
    [[nodiscard]] static Wrench add(const Wrench& first, const Wrench& second) noexcept;
    [[nodiscard]] static Twist add(const Twist& first, const Twist& second) noexcept;
    static void add(Inertia& total, const Inertia& part) noexcept;
    static void add(math::Mat3& total, const math::Mat3& part) noexcept;

    // The stiffness against a turn that a force gives the arm whose end it pulls.
    [[nodiscard]] static math::Mat3 tensionOf(math::Vec3 arm, math::Vec3 force) noexcept;

    [[nodiscard]] Pose place(std::size_t link) const;
    void findColumns(std::size_t link);
    [[nodiscard]] Inertia inertiaOf(std::size_t link) const;
    [[nodiscard]] Twist motionOf(std::size_t link) const;
    [[nodiscard]] Twist biasOf(std::size_t link, const Twist& velocity) const;

    // Adds the force of the spring of a joint that pulls it toward its target.
    void addSpring(std::size_t link, std::span<double> forces) const;

    void addTensions(std::span<double> matrix, float seconds);

    // Adds the stiffness that the subtree of a link gives the degrees of its joint and of every joint above it.
    void addTension(std::size_t link, std::span<double> matrix, double share) const;

    // Adds the rows of the swing and twist limits of a spherical joint.
    void addSphericalRows(std::size_t link, ArticulationSolver3D& solver, std::size_t tree, std::span<const double> predicted, float seconds) const;

    // Adds a row that keeps a measure of a joint from shrinking below zero, when the velocities that the substep predicts would take it there.
    void addLimitRow(ArticulationSolver3D& solver, std::size_t tree, std::size_t link, math::Vec3 direction, float gap, std::span<const double> predicted, float seconds) const;

    std::vector<Joint> joints;
    std::vector<std::size_t> positionOffsets;
    std::vector<std::size_t> velocityOffsets;
    std::size_t degrees = 0;
    std::vector<float> positions;
    std::vector<float> velocities;
    std::vector<float> targets;
    std::vector<Load> loads;

    // What the last update found, which the steps reuse so they allocate nothing.
    math::Vec3 reference{};
    std::vector<Pose> poses;
    std::vector<Twist> columns;
    std::vector<Twist> motions;
    std::vector<Twist> accelerations;
    std::vector<Wrench> wrenches;
    std::vector<Inertia> composites;
    std::vector<math::Vec3> holds;
    std::vector<math::Mat3> tensions;
};

} // namespace haylen::physics3d
