#include "3d/physics/ArticulationSolver3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace haylen::physics3d {

void ArticulationSolver3D::reset() {
    trees.clear();
    matrices.clear();
    rows.clear();
    parts.clear();
    jacobians.clear();
}

std::size_t ArticulationSolver3D::addTree(std::size_t count) {
    const std::size_t offset = trees.empty() ? 0 : trees.back().offset + trees.back().degrees;
    trees.push_back({.offset = offset, .degrees = count, .matrix = matrices.size()});
    matrices.resize(matrices.size() + count * count, 0.0);
    return trees.size() - 1;
}

// Each row of the rest moves by what the held degrees take, and the held rows and columns turn into those of the identity, which keeps the matrix positive definite.
void ArticulationSolver3D::prescribe(std::size_t tree, std::span<const double> values, std::span<double> momentum) {
    const std::size_t degrees = trees[tree].degrees;
    const std::span<double> matrix = getMatrix(tree);
    const std::size_t held = values.size();
    trees[tree].held = held;
    for (std::size_t row = held; row < degrees; ++row) {
        for (std::size_t column = 0; column < held; ++column) {
            momentum[row] -= matrix[row * degrees + column] * values[column];
            matrix[row * degrees + column] = 0.0;
            matrix[column * degrees + row] = 0.0;
        }
    }

    for (std::size_t row = 0; row < held; ++row) {
        for (std::size_t column = 0; column < held; ++column) {
            matrix[row * degrees + column] = row == column ? 1.0 : 0.0;
        }

        momentum[row] = values[row];
    }
}

// The Cholesky factor of the lower triangle replaces the matrix in place, row by row.
void ArticulationSolver3D::factor(std::size_t tree) {
    const std::size_t degrees = trees[tree].degrees;
    const std::span<double> matrix = getMatrix(tree);
    for (std::size_t row = 0; row < degrees; ++row) {
        for (std::size_t column = 0; column <= row; ++column) {
            double sum = matrix[row * degrees + column];
            for (std::size_t inner = 0; inner < column; ++inner) {
                sum -= matrix[row * degrees + inner] * matrix[column * degrees + inner];
            }

            if (column < row) {
                matrix[row * degrees + column] = sum / matrix[column * degrees + column];
                continue;
            }

            if (!(sum > 0.0)) {
                throw std::logic_error("Haylen hit an internal error while it solved a 3D articulation. Please report it.");
            }

            matrix[row * degrees + row] = std::sqrt(sum);
        }
    }
}

void ArticulationSolver3D::solve(std::size_t tree, std::span<double> vector) const {
    const std::size_t degrees = trees[tree].degrees;
    const std::span<const double> matrix = std::span<const double>(matrices).subspan(trees[tree].matrix, degrees * degrees);
    for (std::size_t row = 0; row < degrees; ++row) {
        double sum = vector[row];
        for (std::size_t inner = 0; inner < row; ++inner) {
            sum -= matrix[row * degrees + inner] * vector[inner];
        }

        vector[row] = sum / matrix[row * degrees + row];
    }

    for (std::size_t row = degrees; row-- > 0;) {
        double sum = vector[row];
        for (std::size_t inner = row + 1; inner < degrees; ++inner) {
            sum -= matrix[inner * degrees + row] * vector[inner];
        }

        vector[row] = sum / matrix[row * degrees + row];
    }
}

std::size_t ArticulationSolver3D::addBody(const BodyState& state) {
    bodies.push_back(state);
    return bodies.size() - 1;
}

std::size_t ArticulationSolver3D::addRow(const Row& row) {
    Part part{.offset = jacobians.size()};
    if (row.tree) {
        part.count = trees[*row.tree].degrees;
        part.first = trees[*row.tree].offset;
    }

    if (row.otherTree) {
        part.otherCount = trees[*row.otherTree].degrees;
        part.otherFirst = trees[*row.otherTree].offset;
    }

    rows.push_back(row);
    parts.push_back(part);
    jacobians.resize(part.offset + part.count + part.otherCount, 0.0);
    return rows.size() - 1;
}

double ArticulationSolver3D::dot(std::span<const double> first, std::span<const double> second) noexcept {
    double sum = 0.0;
    for (std::size_t index = 0; index < first.size(); ++index) {
        sum += first[index] * second[index];
    }

    return sum;
}

double ArticulationSolver3D::bodyVelocity(const Row& row) const noexcept {
    if (!row.body) {
        return 0.0;
    }

    const BodyState& state = bodies[row.body->body];
    return static_cast<double>(math::Vec3::dot(row.body->direction, state.linear)) + static_cast<double>(math::Vec3::dot(row.body->arm, state.angular));
}

double ArticulationSolver3D::bodyResponse(const Row& row) const noexcept {
    if (!row.body) {
        return 0.0;
    }

    const BodyState& state = bodies[row.body->body];
    const math::Vec3 turn = state.inverseInertia * row.body->arm;
    return static_cast<double>(state.inverseMass * row.body->direction.getLengthSquared()) + static_cast<double>(math::Vec3::dot(row.body->arm, turn));
}

double ArticulationSolver3D::velocityOf(std::size_t row, std::span<const double> velocities) const noexcept {
    const Part& part = parts[row];
    const std::span<const double> jacobian = std::span<const double>(jacobians).subspan(part.offset, part.count + part.otherCount);
    double velocity = dot(jacobian.first(part.count), velocities.subspan(part.first, part.count));
    if (part.otherCount > 0) {
        velocity += dot(jacobian.last(part.otherCount), velocities.subspan(part.otherFirst, part.otherCount));
    }

    return velocity - bodyVelocity(rows[row]);
}

double ArticulationSolver3D::respond(std::size_t tree, std::span<const double> jacobian, std::span<double> response) const {
    solve(tree, response);
    std::fill_n(response.begin(), trees[tree].held, 0.0);
    return dot(jacobian, response);
}

// The response of a row is how the velocities of its trees move for a unit impulse along it, which never moves the held degrees, and its effective mass turns a missing velocity into the impulse that makes it up. A spring turns its depth into a pull on the target and into a softness that gives way to the impulse that the row holds already, from its stiffness and its damping, which a frequency or a spring that counts for each unit of mass gives the mass of the row.
void ArticulationSolver3D::prepareRows() {
    responses.assign(jacobians.begin(), jacobians.end());
    effectiveMasses.assign(rows.size(), 0.0);
    targets.assign(rows.size(), 0.0);
    softnesses.assign(rows.size(), 0.0);
    impulses.assign(rows.size(), 0.0);
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const Row& row = rows[index];
        const Part& part = parts[index];
        const std::span<double> response = std::span<double>(responses).subspan(part.offset, part.count + part.otherCount);
        double inverse = 0.0;
        if (row.tree) {
            inverse += respond(*row.tree, getJacobian(index), response.first(part.count));
        }

        if (row.otherTree) {
            inverse += respond(*row.otherTree, getOtherJacobian(index), response.last(part.otherCount));
        }

        inverse += bodyResponse(row);
        targets[index] = row.target;
        if (!(inverse > 0.0)) {
            continue;
        }

        if (row.spring) {
            const Spring& spring = *row.spring;
            const double mass = 1.0 / inverse;
            double stiffness = spring.perMass ? mass * spring.stiffness : spring.stiffness;
            double damping = spring.perMass ? mass * spring.damping : spring.damping;
            if (spring.frequency > 0.0) {
                const double omega = 2.0 * std::numbers::pi * spring.frequency;
                stiffness = mass * omega * omega;
                damping = 2.0 * mass * spring.damping * omega;
            }

            const double softness = 1.0 / (spring.seconds * (damping + spring.seconds * stiffness));
            softnesses[index] = softness;
            targets[index] += spring.depth * spring.seconds * stiffness * softness;
            inverse += softness;
        }

        effectiveMasses[index] = 1.0 / inverse;
    }
}

void ArticulationSolver3D::push(std::size_t row, double change, std::span<double> velocities) {
    impulses[row] += change;
    const Part& moved = parts[row];
    const std::span<const double> response = std::span<const double>(responses).subspan(moved.offset, moved.count + moved.otherCount);
    for (std::size_t degree = 0; degree < moved.count; ++degree) {
        velocities[moved.first + degree] += response[degree] * change;
    }

    for (std::size_t degree = 0; degree < moved.otherCount; ++degree) {
        velocities[moved.otherFirst + degree] += response[moved.count + degree] * change;
    }

    if (const std::optional<BodyPart>& part = rows[row].body) {
        BodyState& state = bodies[part->body];
        const auto given = static_cast<float>(change);
        state.linear -= part->direction * (state.inverseMass * given);
        state.angular -= state.inverseInertia * (part->arm * given);
    }
}

void ArticulationSolver3D::solveRows(std::span<double> velocities, int iterations) {
    prepareRows();
    for (std::size_t index = 0; index < rows.size(); ++index) {
        push(index, rows[index].start, velocities);
    }

    for (int iteration = 0; iteration < iterations; ++iteration) {
        for (std::size_t index = 0; index < rows.size(); ++index) {
            const Row& row = rows[index];
            const double velocity = velocityOf(index, velocities);
            double lower = row.lower;
            double upper = row.upper;
            if (row.normal) {
                upper = row.friction * impulses[*row.normal];
                lower = -upper;
            }

            const double previous = impulses[index];
            const double solved = std::clamp(previous + (targets[index] - velocity - softnesses[index] * previous) * effectiveMasses[index], lower, upper);
            push(index, solved - previous, velocities);
        }
    }
}

} // namespace haylen::physics3d
