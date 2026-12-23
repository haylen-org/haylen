#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Solves one substep of an articulation in the space of its joints, with the degrees of a base that a body carries held at its motion: it factors the mass matrix of the tree with the terms that the joints take implicitly, finds the velocities that the forces give, and then the impulses of the rows of its contacts, limits and springs by projected Gauss-Seidel, which keeps each impulse within its bounds, with the dynamic bodies that the contacts touch moving back in the same solve. It works in double precision in a fixed order, so it gives the same bits on every platform, and it allocates nothing once its storage grew.
class ArticulationSolver3D final {
  public:
    // A dynamic body that rows push back: its velocities as the solve moves them, its inverse mass and its inverse inertia in the axes of the world.
    struct BodyState {
        math::Vec3 linear{};
        math::Vec3 angular{};
        float inverseMass = 0.0F;
        math::Mat3 inverseInertia{};
    };

    // The part of a row on a body: the body, the direction that the row pushes the articulation along, which pushes the body the other way, and the arm of the push from the center of mass of the body crossed with that direction. A row that only turns has no direction and its axis as its arm.
    struct BodyPart {
        std::size_t body = 0;
        math::Vec3 direction{};
        math::Vec3 arm{};
    };

    // A spring that softens a row, which closes `depth` through the spring over the substep of `seconds` instead of at once: with a frequency in hertz and the ratio of its damping, which take the mass that the row moves, so the whole tree and the bodies of the row count, or, without a frequency, with a stiffness and a damping of its own.
    struct Spring {
        double frequency = 0.0;
        double stiffness = 0.0;
        double damping = 0.0;
        double depth = 0.0;
        double seconds = 0.0;
    };

    // A row keeps the velocity along it at the target or above, with its impulse between the bounds. A row of friction takes its bounds from the impulse of its normal row times the friction instead, and a row with a spring adds the pull of the spring to its target and gives way as the spring does. The solve starts from the impulse `start`, such as the one that the row held in the substep before, which takes a heavy load through light bodies in few iterations.
    struct Row {
        double target = 0.0;
        double lower = 0.0;
        double upper = 0.0;
        std::optional<std::size_t> normal{};
        double friction = 0.0;
        std::optional<BodyPart> body{};
        std::optional<Spring> spring{};
        double start = 0.0;
    };

    // Starts a substep of a tree of the degrees of freedom, without rows.
    void reset(std::size_t count);

    // The matrix of the substep, stored by rows, which the caller fills before it factors it.
    [[nodiscard]] std::span<double> getMatrix() noexcept {
        return matrix;
    }

    // Holds the leading degrees at the values, as the base that a kinematic or static body carries with its own motion: the rest of the tree takes what the change of their velocities gives it, and no row moves them. Call it once the matrix and the momentum of the substep are filled, before `factor`.
    void prescribe(std::span<const double> values, std::span<double> momentum);

    // Factors the matrix in place. Throws `std::logic_error` with a sentence for a matrix that is not positive definite, which only a defect of the engine gives.
    void factor();

    // Replaces the vector with the product of the inverse of the factored matrix and the vector.
    void solve(std::span<double> vector) const;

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

    // Adds a row whose Jacobian starts at zero, and returns its index.
    std::size_t addRow(const Row& row);
    [[nodiscard]] std::span<double> getJacobian(std::size_t row) noexcept {
        return std::span<double>(jacobians).subspan(row * degrees, degrees);
    }

    // Moves the velocities of the tree, and those of the bodies, by the impulses of the rows.
    void solveRows(std::span<double> velocities, int iterations);

    [[nodiscard]] double getImpulse(std::size_t row) const noexcept {
        return impulses[row];
    }

  private:
    [[nodiscard]] static double dot(std::span<const double> first, std::span<const double> second) noexcept;
    [[nodiscard]] double bodyVelocity(const Row& row) const noexcept;
    [[nodiscard]] double bodyResponse(const Row& row) const noexcept;
    void prepareRows();

    // Changes the impulse of a row, and with it the velocities of the tree and of the body of the row.
    void push(std::size_t row, double change, std::span<double> velocities);

    std::size_t degrees = 0;
    std::size_t held = 0;
    std::vector<double> matrix;
    std::vector<Row> rows;
    std::vector<double> jacobians;
    std::vector<double> responses;
    std::vector<double> effectiveMasses;
    std::vector<double> targets;
    std::vector<double> softnesses;
    std::vector<double> impulses;
    std::vector<BodyState> bodies;
};

} // namespace haylen::physics3d
