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
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class World;

// The contacts of the links of an articulation, and of the dynamic body that carries it, with the bodies of its world. Each step finds them once where the links stand, at up to four points of the faces of a link and of each part of a body that touch or lie within the speculative distance of the world, as the contacts of bodies hold them, so a flat link rests on a flat body without rocking, and each substep turns them into a row along the normal and two rows of friction from where the links stand then, so a link that leaves a body within the step stops pushing it. A static body holds still, a kinematic body moves at its own velocity, and a dynamic body moves back in the solve and takes the impulses of every substep once the step ends. It allocates nothing once its storage grew.
class ArticulationContacts3D final {
  public:
    // Forgets the contacts of the last step and the bodies of the solver, before the step collects its own.
    void clear(ArticulationSolver3D& solver);

    // Finds the bodies that a link, or the dynamic body that carries the tree, overlaps and that its filter lets it meet, besides the ignored ones, such as the links and the parent of the articulation, gives the solver the dynamic ones and whose place follows the joint of the dynamics.
    void collect(World& world, const ArticulationDynamics3D& dynamics, const Body& body, std::size_t joint, std::span<const Body> ignored, const CollisionFilter& filter, ArticulationSolver3D& solver);

    // Adds the rows of every contact to the solver. A contact deeper than the slop pushes the link out by a share of the rest of its depth in each substep, and one less deep, or one that does not touch yet, lets the link close in to the slop within the substep.
    void addRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float slop, float seconds);

    // Keeps the impulses that the solve of a substep gave the rows of the contacts.
    void gather(const ArticulationSolver3D& solver);

    // Pushes the dynamic bodies back by the impulses of every substep of the step, at the points of their contacts.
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

    // Adds a row of the contact along the direction, at the point where the link stands now.
    std::size_t addRow(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, const Contact& contact, math::Vec3 point, math::Vec3 direction, const ArticulationSolver3D::Row& row) const;

    // The body of the solver that moves for a dynamic body, added the first time a contact meets it.
    [[nodiscard]] std::size_t stateOf(const Body& body, ArticulationSolver3D& solver);

    std::vector<Contact> contacts;
    std::vector<ShapeHit3D> hits;
    std::vector<Body> touched;
};

} // namespace haylen::physics3d
