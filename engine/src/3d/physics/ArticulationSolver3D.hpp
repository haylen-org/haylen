#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Solves one substep of the articulations of an island in the space of their joints, with the degrees of a base that a body carries held at its motion: it factors the mass matrix of each tree with the terms that the joints take implicitly, finds the velocities that the forces give, and then the impulses of the rows of the contacts, limits and springs of every tree by projected Gauss-Seidel, which keeps each impulse within its bounds, with the trees and the dynamic bodies that the contacts touch pushing each other in the same solve. It works in double precision in a fixed order, so it gives the same bits on every platform, and it allocates nothing once its storage grew.
class ArticulationSolver3D final {
  public:
    // A dynamic body that rows push back: its velocities as the solve moves them, its inverse mass and its inverse inertia in the axes of the world.
    struct BodyState {
        math::Vec3 linear{};
        math::Vec3 angular{};
        float inverseMass = 0.0F;
        math::Mat3 inverseInertia{};
    };

    // The part of a row on a body: the body, the direction that the row pushes the tree along, which pushes the body the other way, and the arm of the push from the center of mass of the body crossed with that direction. A row that only turns has no direction and its axis as its arm.
    struct BodyPart {
        std::size_t body = 0;
        math::Vec3 direction{};
        math::Vec3 arm{};
    };

    // A spring that softens a row, which closes `depth` through the spring over the substep of `seconds` instead of at once: with a frequency in hertz and the ratio of its damping, which take the mass that the row moves, so the whole trees and the bodies of the row count, or, without a frequency, with a stiffness and a damping of its own.
    struct Spring {
        double frequency = 0.0;
        double stiffness = 0.0;
        double damping = 0.0;
        bool perMass = false;
        double depth = 0.0;
        double seconds = 0.0;
    };

    // A row moves the tree, the other tree of a contact between two and a body, and one without a tree moves its body alone. It keeps the velocity along it at the target or above, with its impulse between the bounds. A row of friction takes its bounds from the impulse of its normal row times the friction instead, and a row with a spring adds the pull of the spring to its target and gives way as the spring does. The solve starts from the impulse `start`, such as the one that the row held in the substep before, which takes a heavy load through light bodies in few iterations.
    struct Row {
        std::optional<std::size_t> tree{};
        std::optional<std::size_t> otherTree{};
        double target = 0.0;
        double lower = 0.0;
        double upper = 0.0;
        std::optional<std::size_t> normal{};
        double friction = 0.0;
        std::optional<BodyPart> body{};
        std::optional<Spring> spring{};
        double start = 0.0;
    };

    // Starts a substep without trees and rows. The bodies stay until `clearBodies`.
    void reset();

    // Adds a tree of the degrees of freedom and returns its index. The velocities of the trees follow each other in the order of the trees.
    std::size_t addTree(std::size_t count);

    // The velocities of a tree among those of every tree.
    [[nodiscard]] std::span<double> velocitiesOf(std::size_t tree, std::span<double> velocities) const noexcept {
        return velocities.subspan(trees[tree].offset, trees[tree].degrees);
    }

    // The matrix of a tree for the substep, stored by rows, which the caller fills before it factors it.
    [[nodiscard]] std::span<double> getMatrix(std::size_t tree) noexcept {
        return std::span<double>(matrices).subspan(trees[tree].matrix, trees[tree].degrees * trees[tree].degrees);
    }

    // Holds the leading degrees of a tree at the values, as the base that a kinematic or static body carries with its own motion: the rest of the tree takes what the change of their velocities gives it, and no row moves them. Call it once the matrix and the momentum of the substep are filled, before `factor`.
    void prescribe(std::size_t tree, std::span<const double> values, std::span<double> momentum);

    // Factors the matrix of a tree in place. Throws `std::logic_error` with a sentence for a matrix that is not positive definite, which only a defect of the engine gives.
    void factor(std::size_t tree);

    // Replaces the vector with the product of the inverse of the factored matrix of a tree and the vector.
    void solve(std::size_t tree, std::span<double> vector) const;

    void clearBodies() noexcept {
        bodies.clear();
    }
    [[nodiscard]] std::size_t addBody(const BodyState& state);
    [[nodiscard]] const BodyState& getBody(std::size_t index) const noexcept {
        return bodies[index];
    }
    [[nodiscard]] BodyState& changeBody(std::size_t index) noexcept {
        return bodies[index];
    }

    // Adds a row whose Jacobians start at zero, and returns its index.
    std::size_t addRow(const Row& row);

    // The Jacobian of a row on the degrees of its tree, or of its other tree, which is empty for a row without one.
    [[nodiscard]] std::span<double> getJacobian(std::size_t row) noexcept {
        return std::span<double>(jacobians).subspan(parts[row].offset, parts[row].count);
    }
    [[nodiscard]] std::span<double> getOtherJacobian(std::size_t row) noexcept {
        return std::span<double>(jacobians).subspan(parts[row].offset + parts[row].count, parts[row].otherCount);
    }

    // Moves the velocities of every tree, and those of the bodies, by the impulses of the rows.
    void solveRows(std::span<double> velocities, int iterations);

    [[nodiscard]] double getImpulse(std::size_t row) const noexcept {
        return impulses[row];
    }

  private:
    // Where a tree keeps its degrees among those of every tree, and its matrix, with the leading degrees that it holds.
    struct Tree {
        std::size_t offset = 0;
        std::size_t degrees = 0;
        std::size_t matrix = 0;
        std::size_t held = 0;
    };

    // Where a row keeps its Jacobians and responses, those of its tree and then those of its other tree, and where the velocities of the two trees start.
    struct Part {
        std::size_t offset = 0;
        std::size_t count = 0;
        std::size_t otherCount = 0;
        std::size_t first = 0;
        std::size_t otherFirst = 0;
    };

    [[nodiscard]] static double dot(std::span<const double> first, std::span<const double> second) noexcept;
    [[nodiscard]] double bodyVelocity(const Row& row) const noexcept;
    [[nodiscard]] double bodyResponse(const Row& row) const noexcept;
    [[nodiscard]] double velocityOf(std::size_t row, std::span<const double> velocities) const noexcept;

    // Turns a Jacobian on a tree into its response, and returns how fast the row moves for a unit impulse through the tree.
    double respond(std::size_t tree, std::span<const double> jacobian, std::span<double> response) const;
    void prepareRows();

    // Changes the impulse of a row, and with it the velocities of the trees and of the body of the row.
    void push(std::size_t row, double change, std::span<double> velocities);

    std::vector<Tree> trees;
    std::vector<double> matrices;
    std::vector<Row> rows;
    std::vector<Part> parts;
    std::vector<double> jacobians;
    std::vector<double> responses;
    std::vector<double> effectiveMasses;
    std::vector<double> targets;
    std::vector<double> softnesses;
    std::vector<double> impulses;
    std::vector<BodyState> bodies;
};

} // namespace haylen::physics3d
