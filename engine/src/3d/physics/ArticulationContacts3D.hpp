#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/ArticulationDynamics3D.hpp"
#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionFilter.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"
#include "haylen/3d/physics/Simulation.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class World;

// The contacts of the links of an articulation, and of the dynamic body that carries it, with the bodies of its world, and the joints that hold that body. Each step finds them once where the links stand, at up to four points of the faces of a link and of each part of a body that touch or lie within the speculative distance of the world, as the contacts of bodies hold them, so a flat link rests on a flat body without rocking, and each substep turns them into a row along the normal and two rows of friction from where the links stand then, so a link that leaves a body within the step stops pushing it. A static body holds still, a kinematic body moves at its own velocity, and a dynamic body moves back in the solve and takes the impulses of every substep once the step ends. The degrees that the joints of the body that carries the tree hold it at join the solve the same way, so a heavy tree on a body that a joint holds weighs on the joint at once. It allocates nothing once its storage grew.
class ArticulationContacts3D final {
  public:
    // Forgets the contacts of the last step and the bodies of the solver, before the step collects its own.
    void clear(ArticulationSolver3D& solver);

    // Finds the bodies that a link, or the dynamic body that carries the tree, overlaps and that its filter lets it meet, besides the ignored ones, such as the links and the parent of the articulation, gives the solver the dynamic ones and whose place follows the joint of the dynamics.
    void collect(World& world, const ArticulationDynamics3D& dynamics, const Body& body, std::size_t joint, std::span<const Body> ignored, const CollisionFilter& filter, ArticulationSolver3D& solver);

    // Takes the degrees that the joints of the dynamic body that carries the tree, which follows the joint 0 of the dynamics, hold it at, as the world reads them where the bodies stand. The link at each index of `links` follows the joint after it, so a joint between the body and a link holds the two inside the tree.
    void collectJoints(World& world, const ArticulationDynamics3D& dynamics, const Body& body, std::span<const Body> links, ArticulationSolver3D& solver);

    // Adds the rows of every contact and joint to the solver. A contact deeper than the slop pushes the link out by a share of the rest of its depth in each substep, and one less deep, or one that does not touch yet, lets the link close in to the slop within the substep. A lock of a joint closes a share of its depth either way in each substep, and a limit as a contact does without a slop.
    void addRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float slop, float seconds);

    // Keeps the impulses that the solve of a substep of `seconds` gave the rows of the contacts and joints, and how far the bodies on the other side of the joints moved in it.
    void gather(const ArticulationSolver3D& solver, float seconds);

    // Pushes the dynamic bodies back by the impulses of every substep of the step, at the points of their contacts and joints.
    void push();

  private:
    // The share of the depth past the slop that each substep closes, which pushes a link out without a kick.
    static constexpr double kRecovery = 0.2;

    // A link, or the body that carries the tree, in a body: the joint of the dynamics that moves it, the point on the surface of the body and the same point in the space of the link, both where the step began, the normal that pushes the link out with two tangents, the depth, the friction of the pair, the velocity of a kinematic body at the point, the dynamic body in the solver with its center of mass, the first row of the last substep and the impulse that the link took so far.
    struct Contact {
        std::size_t joint = 0;
        Body body;
        math::Vec3 point{};
        math::Vec3 local{};
        math::Vec3 normal{};
        math::Vec3 tangent{};
        math::Vec3 bitangent{};
        float depth = 0.0F;
        double friction = 0.0;
        math::Vec3 velocity{};
        std::optional<std::size_t> state{};
        math::Vec3 center{};
        std::size_t row = 0;
        math::Vec3 impulse{};
    };

    // A degree that a joint holds the body that carries the tree at: the row as the world read it, the point of the body in the space of the joint 0 and its rotation where the step began, the link of the tree on the other side with its point in its own space and its rotation then, or the body outside the tree with the velocity and spin of a kinematic one and the dynamic one in the solver with its center of mass, the row of the last substep, the impulse that the other side took so far and how far a body outside the tree moved along the row in the substeps so far.
    struct Hold {
        Simulation::JointRow row{};
        math::Vec3 local{};
        math::Quat rotation{};
        std::optional<std::size_t> link{};
        math::Vec3 linkLocal{};
        math::Quat linkRotation{};
        std::optional<Body> other{};
        math::Vec3 velocity{};
        math::Vec3 spin{};
        std::optional<std::size_t> state{};
        math::Vec3 center{};
        std::size_t index = 0;
        double impulse = 0.0;
        double moved = 0.0;
    };

    // The velocity along a row of a hold of the body outside the tree on its other side, as the solve moves a dynamic one.
    [[nodiscard]] static double otherVelocity(const Hold& hold, const ArticulationSolver3D& solver);

    // The arm of the push of a row of a hold on the dynamic body on its other side.
    [[nodiscard]] static math::Vec3 armOf(const Hold& hold);

    // How far a side of a hold moved along its direction since the step began, from its point at `start` or its rotation, by the joint of the dynamics that moves it.
    [[nodiscard]] static double movedAlong(const Hold& hold, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local, const math::Quat& rotation, math::Vec3 start);

    // The push that a row of a hold gives the joint of the dynamics that moves a side of it, at the point where that side stands now.
    [[nodiscard]] static ArticulationDynamics3D::Wrench pushOf(const Hold& hold, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local);

    void addHoldRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float seconds);

    // Adds a row of the contact along the direction, at the point where the link stands now.
    std::size_t addRow(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, const Contact& contact, math::Vec3 point, math::Vec3 direction, const ArticulationSolver3D::Row& row) const;

    // The body of the solver that moves for a dynamic body, added the first time a contact meets it.
    [[nodiscard]] std::size_t stateOf(const Body& body, ArticulationSolver3D& solver);

    std::vector<Contact> contacts;
    std::vector<Hold> holds;
    std::vector<Simulation::JointRow> jointRows;
    std::vector<double> linkRow;
    std::vector<ShapeHit3D> hits;
    std::vector<Body> touched;
};

} // namespace haylen::physics3d
