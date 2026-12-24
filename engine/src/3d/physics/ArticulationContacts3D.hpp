#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/ArticulationDynamics3D.hpp"
#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The contacts of the links of the articulations of an island, and of the dynamic bodies that carry them, with each other and with the bodies of their world, and the joints that hold those bodies. Each step finds them once where the links stand, at up to four points of the faces of a link and of each part of a body that touch or lie within the speculative distance of the world, as the contacts of bodies hold them, so a flat link rests on a flat body without rocking, and each substep turns them into a row along the normal and two rows of friction from where the links stand then, so a link that leaves a body within the step stops pushing it. A static body holds still, a kinematic body moves at its own velocity, a link of another tree of the island moves back through the joints of its tree, so one contact pushes both trees, and a dynamic body moves back in the solve with its gravity and its contacts with the static and kinematic bodies that hold it up, so a link that rests on it does not sink, and takes the impulses of every substep once the step ends. The degrees that the joints of the body that carries the tree hold it at join the solve the same way, with their springs and motors, so a heavy tree on a body that a joint holds weighs on the joint at once, and the world leaves those joints out of its own step. It allocates nothing once its storage grew.
class ArticulationContacts3D final {
  public:
    // A tree of the island: its dynamics, its links, the joint of the dynamics that moves the first link, which the joints of the others follow, and the dynamic body that carries it, which follows the joint 0.
    struct Tree {
        const ArticulationDynamics3D* dynamics = nullptr;
        std::span<const Body3D> links{};
        std::size_t firstJoint = 0;
        std::optional<Body3D> base{};
    };

    // Forgets the trees and the contacts of the last island and the bodies of the solver, before an island adds its own.
    void clear(ArticulationSolver3D& solver);

    // Adds a tree, which the solver holds at the same place. Every tree of the island comes before the contacts of any.
    void addTree(const Tree& tree) {
        trees.push_back(tree);
    }

    // Finds the bodies that a link of a tree, or the dynamic body that carries the tree, overlaps and that its filter lets it meet, besides the ignored ones, such as the links and the parent of the articulation, gives the solver the dynamic ones and whose place follows the joint of the dynamics. Of two trees that touch, the one added first finds the contact.
    void collect(PhysicsWorld3D& world, std::size_t tree, const Body3D& body, std::size_t joint, std::span<const Body3D> ignored, const CollisionFilter3D& filter, ArticulationSolver3D& solver);

    // Takes the degrees that the joints of the dynamic body that carries a tree hold it at, as the world reads them where the bodies stand. A joint between the body and a link of the tree holds the two inside the tree.
    void collectJoints(PhysicsWorld3D& world, std::size_t tree, ArticulationSolver3D& solver);

    // Finds where the static and kinematic bodies that their filters meet, besides the links of the island, hold up the dynamic bodies that the contacts and joints brought into the solve, as `collect` finds the contacts of a link. The world solves the contacts of those bodies with other dynamic bodies.
    void collectSupports(PhysicsWorld3D& world);

    // Adds the gravity of a substep of `seconds` to the dynamic bodies of the solve, and the rows of every support, contact and joint to the solver. A contact deeper than the slop pushes the link out by a share of the rest of its depth in each substep, a less deep one holds the link where it is, and one that does not touch yet lets the link close in to the surface within the substep. A lock of a joint closes a share of its depth either way in each substep, a limit as a contact does without a slop, and a row with a spring through its spring.
    void addRows(ArticulationSolver3D& solver, float slop, float seconds);

    // Keeps the impulses that the solve of a substep of `seconds` gave the rows of the contacts and joints, and how far the bodies on the other side of the joints and on their supports moved in it.
    void gather(const ArticulationSolver3D& solver, float seconds);

    // Pushes the dynamic bodies back by the impulses of every substep of a step of `deltaSeconds`, at the points of their contacts and joints, and tells the world the load that each joint held a body that carries a tree with, so its step leaves the joint out.
    void push(PhysicsWorld3D& world, float deltaSeconds);

  private:
    // The share of the depth past the slop that each substep closes, which pushes a link out without a kick.
    static constexpr double kRecovery = 0.2;

    // A joint of the dynamics of a tree of the island.
    struct Node {
        std::size_t tree = 0;
        std::size_t joint = 0;
    };

    // The impulses that a contact held in the last substep along its normal and its two tangents, which the next substep starts from.
    struct Held {
        double normal = 0.0;
        double along = 0.0;
        double across = 0.0;
    };

    // A link, or the body that carries its tree, in a body: the joint that moves it, the point on the surface of the body and the same point in the space of the link, both where the step began, the normal that pushes the link out with two tangents, the depth, the friction of the pair, the velocity of a kinematic body at the point, the joint of the other tree that moves the body with the point in its space, or the dynamic body in the solver with its center of mass, the first row of the last substep with the impulses it held and the impulse that the link took so far.
    struct Contact {
        Node link{};
        Body3D body;
        math::Vec3 point{};
        math::Vec3 local{};
        math::Vec3 normal{};
        math::Vec3 tangent{};
        math::Vec3 bitangent{};
        float depth = 0.0F;
        double friction = 0.0;
        math::Vec3 velocity{};
        std::optional<Node> other{};
        math::Vec3 otherLocal{};
        std::optional<std::size_t> state{};
        math::Vec3 center{};
        std::size_t row = 0;
        Held held{};
        math::Vec3 impulse{};
    };

    // A dynamic body of the solve on a static or kinematic body that holds it up: the body in the solver with its center of mass, the point on its surface, the normal that pushes it out with two tangents, the depth, the friction of the pair and the velocity of a kinematic body at the point, all where the step began, the first row of the last substep with the impulses it held and how far the body moved out along the normal in the substeps so far.
    struct Support {
        std::size_t state = 0;
        math::Vec3 center{};
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 tangent{};
        math::Vec3 bitangent{};
        float depth = 0.0F;
        double friction = 0.0;
        math::Vec3 velocity{};
        std::size_t row = 0;
        Held held{};
        double moved = 0.0;
    };

    // A degree that a joint holds the body that carries a tree at: the tree, the row as the world read it, the point of the body in the space of the joint 0 and its rotation where the step began, the link of the tree on the other side with its point in its own space and its rotation then, or the body outside the tree with the velocity and spin of a kinematic one and the dynamic one in the solver with its center of mass, the row of the last substep with the impulse it held, the impulse that the other side took so far and how far a body outside the tree moved along the row in the substeps so far.
    struct Hold {
        std::size_t tree = 0;
        Simulation3D::JointRow row{};
        math::Vec3 local{};
        math::Quat rotation{};
        std::optional<std::size_t> link{};
        math::Vec3 linkLocal{};
        math::Quat linkRotation{};
        std::optional<Body3D> other{};
        math::Vec3 velocity{};
        math::Vec3 spin{};
        std::optional<std::size_t> state{};
        math::Vec3 center{};
        std::size_t index = 0;
        double held = 0.0;
        double impulse = 0.0;
        double moved = 0.0;
    };

    // The tangent across a normal, which crosses the normal with an axis of the world that stands well clear of it, so the same normal always gives the same tangent.
    [[nodiscard]] static math::Vec3 tangentOf(math::Vec3 normal);

    // The friction of a pair of bodies, by the rule of either that combines the most.
    [[nodiscard]] static double frictionOf(const Body3D& body, const Body3D& other);

    // The velocity along a row of a hold of the body outside the tree on its other side, as the solve moves a dynamic one.
    [[nodiscard]] static double otherVelocity(const Hold& hold, const ArticulationSolver3D& solver);

    // The arm of the push of a row of a hold on the dynamic body on its other side.
    [[nodiscard]] static math::Vec3 armOf(const Hold& hold);

    // How far a side of a hold, which moves its point along the direction or turns around it, moved since the step began, from its point at `start` or its rotation, by the joint of the dynamics that moves it.
    [[nodiscard]] static double movedAlong(bool turn, math::Vec3 direction, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local, const math::Quat& rotation, math::Vec3 start);

    // The joint of another tree of the island than the given one that moves the body, or nothing for a body that no tree moves.
    [[nodiscard]] std::optional<Node> findOther(std::size_t tree, const Body3D& body) const;

    // Where a point in the space of the link or body that a joint moves stands now.
    [[nodiscard]] math::Vec3 pointOf(const Node& node, math::Vec3 local) const;

    // The push that a side of a row of a hold gives the joint of the dynamics that moves it, at the point where that side stands now.
    [[nodiscard]] static ArticulationDynamics3D::Wrench pushOf(bool turn, math::Vec3 direction, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local);

    // The part of a row of a support on its body, which the row pushes along the direction.
    [[nodiscard]] static ArticulationSolver3D::BodyPart partOf(const Support& support, math::Vec3 direction);

    [[nodiscard]] static Held heldBy(const ArticulationSolver3D& solver, std::size_t row);

    // The least speed along the normal of a contact of the depth over a substep of `seconds`, which is negative while the contact does not touch yet.
    [[nodiscard]] static double separationOf(double depth, double slop, double seconds) noexcept;

    void addSupportRows(ArticulationSolver3D& solver, float slop, float seconds);
    void addHoldRows(ArticulationSolver3D& solver, float seconds);

    // Adds a row of the contact along the direction, at the point where the link stands now.
    std::size_t addRow(ArticulationSolver3D& solver, const Contact& contact, math::Vec3 point, math::Vec3 direction, const ArticulationSolver3D::Row& row) const;

    // The body of the solver that moves for a dynamic body, added with its gravity the first time a contact or a joint meets it.
    [[nodiscard]] std::size_t stateOf(const PhysicsWorld3D& world, const Body3D& body, ArticulationSolver3D& solver);

    std::vector<Tree> trees;
    std::vector<Contact> contacts;
    std::vector<Support> supports;
    std::vector<Hold> holds;
    std::vector<Simulation3D::JointRow> jointRows;
    std::vector<double> linkRow;
    std::vector<ShapeHit3D> hits;
    std::vector<Body3D> touched;
    std::vector<math::Vec3> gravities;
    std::vector<Body3D> skipped;
};

} // namespace haylen::physics3d
