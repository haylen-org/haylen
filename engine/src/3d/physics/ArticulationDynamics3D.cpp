#include "3d/physics/ArticulationDynamics3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

ArticulationDynamics3D::ArticulationDynamics3D(std::vector<Joint> built, const Body3D::Transform& root) : joints(std::move(built)) {
    std::size_t positionCount = 0;
    for (const Joint& joint : joints) {
        positionOffsets.push_back(positionCount);
        velocityOffsets.push_back(degrees);
        positionCount += positionsOf(joint.type);
        degrees += degreesOf(joint.type);
    }

    positions.assign(positionCount, 0.0F);
    velocities.assign(degrees, 0.0F);
    for (std::size_t link = 0; link < joints.size(); ++link) {
        if (joints[link].type == Articulation3D::JointType::Spherical) {
            writeQuat(positions, positionOffsets[link], math::Quat::identity());
        }
    }

    if (joints.front().type == Articulation3D::JointType::Free) {
        positions[0] = root.position.x;
        positions[1] = root.position.y;
        positions[2] = root.position.z;
        writeQuat(positions, 3, root.rotation);
    }

    targets = positions;
    loads.assign(joints.size(), {});
    poses.resize(joints.size());
    columns.resize(degrees);
    motions.resize(joints.size());
    accelerations.resize(joints.size());
    wrenches.resize(joints.size());
    composites.resize(joints.size());
    holds.resize(joints.size());
    tensions.resize(joints.size());
    update();
}

// The points and axes of a joint move into the spaces of the bodies, where they stay. A limit of a spherical joint keeps the sine and cosine of its half angle.
ArticulationDynamics3D::Joint ArticulationDynamics3D::describe(const Articulation3D::Link& link, std::optional<Body3D::Transform> parent, const Body3D& body) {
    const math::Quat rotation = link.rotation.getNormalized();
    const math::Quat parentRotation = parent ? parent->rotation.getNormalized() : math::Quat::identity();
    const math::Vec3 parentPosition = parent ? parent->position : math::Vec3{};
    Joint joint{.parent = link.parent, .type = link.joint, .mass = body.getMass(), .inertia = body.getInertia(), .centerOfMass = body.getCenterOfMass(), .damping = link.damping, .stiffness = link.stiffness};
    joint.anchorInParent = parentRotation.getInverse().rotate(link.point - parentPosition);
    joint.restInParent = (parentRotation.getInverse() * rotation).getNormalized();
    joint.anchorInLink = rotation.getInverse().rotate(link.point - link.position);
    joint.axis = rotation.getInverse().rotate(link.axis.getNormalized()).getNormalized();
    if (link.joint == Articulation3D::JointType::Spherical) {
        constexpr math::AngleLimit kHalfTurn = math::AngleLimit::halfTurn();
        joint.swingLimit = link.swingLimit ? std::optional(halfOf(*link.swingLimit)) : std::nullopt;
        joint.twistLower = link.lower ? std::optional(halfOf(kHalfTurn.toExact(*link.lower))) : std::nullopt;
        joint.twistUpper = link.upper ? std::optional(halfOf(kHalfTurn.toExact(*link.upper))) : std::nullopt;
        return joint;
    }

    joint.lower = link.lower;
    joint.upper = link.upper;
    return joint;
}

ArticulationDynamics3D::Joint ArticulationDynamics3D::describeBase(const Body3D& body) {
    return {.type = Articulation3D::JointType::Free, .mass = body.getMass(), .inertia = body.getInertia(), .centerOfMass = body.getCenterOfMass()};
}

ArticulationDynamics3D::HalfAngle ArticulationDynamics3D::halfOf(float angle) noexcept {
    return {.sine = math::Math::sin(angle * 0.5F), .cosine = math::Math::cos(angle * 0.5F)};
}

std::size_t ArticulationDynamics3D::positionsOf(Articulation3D::JointType type) noexcept {
    switch (type) {
    case Articulation3D::JointType::Free:
        return 7;
    case Articulation3D::JointType::Fixed:
        return 0;
    case Articulation3D::JointType::Revolute:
    case Articulation3D::JointType::Prismatic:
        return 1;
    case Articulation3D::JointType::Spherical:
        return 4;
    }

    return 0;
}

std::size_t ArticulationDynamics3D::degreesOf(Articulation3D::JointType type) noexcept {
    switch (type) {
    case Articulation3D::JointType::Free:
        return 6;
    case Articulation3D::JointType::Fixed:
        return 0;
    case Articulation3D::JointType::Revolute:
    case Articulation3D::JointType::Prismatic:
        return 1;
    case Articulation3D::JointType::Spherical:
        return 3;
    }

    return 0;
}

math::Quat ArticulationDynamics3D::readQuat(std::span<const float> values, std::size_t offset) noexcept {
    return {values[offset], values[offset + 1], values[offset + 2], values[offset + 3]};
}

void ArticulationDynamics3D::writeQuat(std::span<float> values, std::size_t offset, const math::Quat& value) noexcept {
    values[offset] = value.x;
    values[offset + 1] = value.y;
    values[offset + 2] = value.z;
    values[offset + 3] = value.w;
}

math::Quat ArticulationDynamics3D::exponential(math::Vec3 turn) {
    const float angle = turn.getLength();
    if (angle <= 0.0F) {
        return math::Quat::identity();
    }

    return math::Quat::fromAxisAngle(turn / angle, angle);
}

ArticulationDynamics3D::Twist ArticulationDynamics3D::cross(const Twist& motion, const Twist& other) noexcept {
    return {.angular = math::Vec3::cross(motion.angular, other.angular), .linear = math::Vec3::cross(motion.angular, other.linear) + math::Vec3::cross(motion.linear, other.angular)};
}

ArticulationDynamics3D::Wrench ArticulationDynamics3D::crossForce(const Twist& motion, const Wrench& force) noexcept {
    return {.moment = math::Vec3::cross(motion.angular, force.moment) + math::Vec3::cross(motion.linear, force.force), .force = math::Vec3::cross(motion.angular, force.force)};
}

float ArticulationDynamics3D::dot(const Twist& motion, const Wrench& force) noexcept {
    return math::Vec3::dot(motion.angular, force.moment) + math::Vec3::dot(motion.linear, force.force);
}

ArticulationDynamics3D::Wrench ArticulationDynamics3D::apply(const Inertia& inertia, const Twist& motion) noexcept {
    const math::Vec3 moment = inertia.rotational * motion.angular + math::Vec3::cross(inertia.moment, motion.linear);
    const math::Vec3 force = motion.linear * inertia.mass - math::Vec3::cross(inertia.moment, motion.angular);
    return {.moment = moment, .force = force};
}

ArticulationDynamics3D::Wrench ArticulationDynamics3D::add(const Wrench& first, const Wrench& second) noexcept {
    return {.moment = first.moment + second.moment, .force = first.force + second.force};
}

ArticulationDynamics3D::Twist ArticulationDynamics3D::add(const Twist& first, const Twist& second) noexcept {
    return {.angular = first.angular + second.angular, .linear = first.linear + second.linear};
}

void ArticulationDynamics3D::add(Inertia& total, const Inertia& part) noexcept {
    total.mass += part.mass;
    total.moment += part.moment;
    add(total.rotational, part.rotational);
}

void ArticulationDynamics3D::add(math::Mat3& total, const math::Mat3& part) noexcept {
    for (std::size_t index = 0; index < total.values.size(); ++index) {
        total.values[index] += part.values[index];
    }
}

// A link stands where its joint puts it on its parent: the point of the joint rides on the parent, the link turns from its rest by the joint, and a prismatic joint slides its point along its axis.
ArticulationDynamics3D::Pose ArticulationDynamics3D::place(std::size_t link) const {
    const Joint& joint = joints[link];
    const std::size_t offset = positionOffsets[link];
    if (joint.type == Articulation3D::JointType::Free) {
        const math::Vec3 origin{positions[offset], positions[offset + 1], positions[offset + 2]};
        const math::Quat rotation = readQuat(positions, offset + 3);
        return {.rotation = rotation, .origin = origin, .center = origin + rotation.rotate(joint.centerOfMass), .point = origin};
    }

    math::Quat parentRotation = math::Quat::identity();
    math::Vec3 parentOrigin{};
    if (joint.parent) {
        parentRotation = poses[*joint.parent].rotation;
        parentOrigin = poses[*joint.parent].origin;
    }

    const math::Vec3 point = parentOrigin + parentRotation.rotate(joint.anchorInParent);
    math::Quat rotation = parentRotation * joint.restInParent;
    math::Vec3 slide{};
    if (joint.type == Articulation3D::JointType::Revolute) {
        rotation = rotation * math::Quat::fromAxisAngle(joint.axis, positions[offset]);
    } else if (joint.type == Articulation3D::JointType::Spherical) {
        rotation = rotation * readQuat(positions, offset);
    } else if (joint.type == Articulation3D::JointType::Prismatic) {
        slide = joint.axis * positions[offset];
    }

    rotation = rotation.getNormalized();
    const math::Vec3 origin = point + rotation.rotate(slide - joint.anchorInLink);
    return {.rotation = rotation, .origin = origin, .center = origin + rotation.rotate(joint.centerOfMass), .point = point};
}

// A turn of a joint moves its subtree around the point of the joint, and a slide moves it along the axis, both written about the reference point.
void ArticulationDynamics3D::findColumns(std::size_t link) {
    const Joint& joint = joints[link];
    const Pose& pose = poses[link];
    const std::size_t first = velocityOffsets[link];
    const math::Vec3 lever = reference - pose.point;
    switch (joint.type) {
    case Articulation3D::JointType::Free:
        for (std::size_t axis = 0; axis < kAxes.size(); ++axis) {
            columns[first + axis] = {.angular = kAxes[axis]};
            columns[first + 3 + axis] = {.linear = kAxes[axis]};
        }
        return;
    case Articulation3D::JointType::Fixed:
        return;
    case Articulation3D::JointType::Revolute: {
        const math::Vec3 axis = pose.rotation.rotate(joint.axis);
        columns[first] = {.angular = axis, .linear = math::Vec3::cross(axis, lever)};
        return;
    }
    case Articulation3D::JointType::Prismatic:
        columns[first] = {.linear = pose.rotation.rotate(joint.axis)};
        return;
    case Articulation3D::JointType::Spherical:
        for (std::size_t index = 0; index < kAxes.size(); ++index) {
            const math::Vec3 axis = pose.rotation.rotate(kAxes[index]);
            columns[first + index] = {.angular = axis, .linear = math::Vec3::cross(axis, lever)};
        }
        return;
    }
}

void ArticulationDynamics3D::update() {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        poses[link] = place(link);
    }

    reference = poses.front().origin;
    for (std::size_t link = 0; link < joints.size(); ++link) {
        findColumns(link);
    }
}

Body3D::Transform ArticulationDynamics3D::getTransform(std::size_t link) const {
    const Pose& pose = poses.at(link);
    return {.position = pose.origin, .rotation = pose.rotation};
}

ArticulationDynamics3D::Twist ArticulationDynamics3D::getMotion(std::size_t link) const {
    Twist motion;
    std::optional<std::size_t> above = link;
    while (above) {
        motion = add(motion, motionOf(*above));
        above = joints[*above].parent;
    }

    return motion;
}

math::Vec3 ArticulationDynamics3D::getPointVelocity(std::size_t link, math::Vec3 point) const {
    const Twist motion = getMotion(link);
    return motion.linear + math::Vec3::cross(motion.angular, point - reference);
}

void ArticulationDynamics3D::setFree(std::size_t link, const Body3D::Transform& transform, math::Vec3 angular, math::Vec3 linear) {
    const std::size_t position = positionOffsets.at(link);
    const std::size_t first = velocityOffsets.at(link);
    positions[position] = transform.position.x;
    positions[position + 1] = transform.position.y;
    positions[position + 2] = transform.position.z;
    writeQuat(positions, position + 3, transform.rotation.getNormalized());
    velocities[first] = angular.x;
    velocities[first + 1] = angular.y;
    velocities[first + 2] = angular.z;
    velocities[first + 3] = linear.x;
    velocities[first + 4] = linear.y;
    velocities[first + 5] = linear.z;
}

void ArticulationDynamics3D::setMass(std::size_t link, float mass, math::Vec3 inertia, math::Vec3 centerOfMass) {
    Joint& joint = joints.at(link);
    joint.mass = mass;
    joint.inertia = inertia;
    joint.centerOfMass = centerOfMass;
}

void ArticulationDynamics3D::clearVelocities() noexcept {
    std::ranges::fill(velocities, 0.0F);
}

ArticulationDynamics3D::Inertia ArticulationDynamics3D::inertiaOf(std::size_t link) const {
    const Joint& joint = joints[link];
    const Pose& pose = poses[link];
    const math::Mat3 turn = pose.rotation.toMatrix();
    const math::Mat3 local = turn * math::Mat3::scaling(joint.inertia) * turn.getTransposed();
    const math::Vec3 offset = pose.center - reference;
    const std::array<float, 3> parts{offset.x, offset.y, offset.z};
    const float squared = math::Vec3::dot(offset, offset);
    Inertia inertia{.mass = joint.mass, .moment = offset * joint.mass};
    for (std::size_t column = 0; column < 3; ++column) {
        for (std::size_t row = 0; row < 3; ++row) {
            const float shift = (row == column ? squared : 0.0F) - parts[row] * parts[column];
            inertia.rotational.values[column * 3 + row] = local.get(row, column) + joint.mass * shift;
        }
    }

    return inertia;
}

ArticulationDynamics3D::Twist ArticulationDynamics3D::motionOf(std::size_t link) const {
    Twist motion;
    const std::size_t first = velocityOffsets[link];
    const std::size_t count = degreesOf(joints[link].type);
    for (std::size_t degree = first; degree < first + count; ++degree) {
        motion.angular += columns[degree].angular * velocities[degree];
        motion.linear += columns[degree].linear * velocities[degree];
    }

    return motion;
}

// The acceleration that the velocities alone give a link: its joint moves with the link, so the motion of the joint turns with the link, while a free root moves its own origin, whose velocity turns against the reference point.
ArticulationDynamics3D::Twist ArticulationDynamics3D::biasOf(std::size_t link, const Twist& velocity) const {
    if (joints[link].type == Articulation3D::JointType::Free) {
        return {.linear = math::Vec3::cross(velocity.linear, velocity.angular)};
    }

    return cross(velocity, motionOf(link));
}

// The composite inertia of each subtree gives each column of the matrix in one product, which the columns of the joint and of every joint above it read.
void ArticulationDynamics3D::computeMassMatrix(std::span<double> matrix) {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        composites[link] = inertiaOf(link);
    }

    for (std::size_t link = joints.size(); link-- > 0;) {
        if (joints[link].parent) {
            add(composites[*joints[link].parent], composites[link]);
        }
    }

    for (std::size_t link = 0; link < joints.size(); ++link) {
        const std::size_t first = velocityOffsets[link];
        for (std::size_t degree = first; degree < first + degreesOf(joints[link].type); ++degree) {
            const Wrench force = apply(composites[link], columns[degree]);
            std::optional<std::size_t> above = link;
            while (above) {
                const std::size_t start = velocityOffsets[*above];
                for (std::size_t other = start; other < start + degreesOf(joints[*above].type); ++other) {
                    const double value = dot(columns[other], force);
                    matrix[degree * degrees + other] = value;
                    matrix[other * degrees + degree] = value;
                }

                above = joints[*above].parent;
            }
        }
    }
}

// One pass down the tree finds the velocity of each link and the acceleration that gravity and the velocities give it, one pass up gathers the forces that each subtree needs for that, and each joint takes what its subtree needs along its own motion.
void ArticulationDynamics3D::computeForces(math::Vec3 gravity, std::span<double> forces) {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        const Joint& joint = joints[link];
        Twist velocity = motionOf(link);
        Twist acceleration{.linear = -gravity};
        if (joint.parent) {
            velocity = add(motions[*joint.parent], velocity);
            acceleration = accelerations[*joint.parent];
        }

        motions[link] = velocity;
        accelerations[link] = add(acceleration, biasOf(link, velocity));
        const Inertia inertia = inertiaOf(link);
        const Wrench needed = add(apply(inertia, accelerations[link]), crossForce(velocity, apply(inertia, velocity)));
        const Load& load = loads[link];
        const math::Vec3 moment = load.torque + math::Vec3::cross(poses[link].center - reference, load.force);
        wrenches[link] = {.moment = needed.moment - moment, .force = needed.force - load.force};
    }

    for (std::size_t link = joints.size(); link-- > 0;) {
        const std::size_t first = velocityOffsets[link];
        for (std::size_t degree = first; degree < first + degreesOf(joints[link].type); ++degree) {
            forces[degree] = -static_cast<double>(dot(columns[degree], wrenches[link]));
        }

        if (joints[link].parent) {
            wrenches[*joints[link].parent] = add(wrenches[*joints[link].parent], wrenches[link]);
        }
    }

    for (std::size_t link = 0; link < joints.size(); ++link) {
        addSpring(link, forces);
    }
}

// The spring of a spherical joint pulls along the turn that takes it from its target to where it is, in the space of its link.
void ArticulationDynamics3D::addSpring(std::size_t link, std::span<double> forces) const {
    const Joint& joint = joints[link];
    if (joint.stiffness <= 0.0F) {
        return;
    }

    const std::size_t position = positionOffsets[link];
    const std::size_t first = velocityOffsets[link];
    if (joint.type == Articulation3D::JointType::Revolute || joint.type == Articulation3D::JointType::Prismatic) {
        forces[first] -= static_cast<double>(joint.stiffness * (positions[position] - targets[position]));
        return;
    }

    if (joint.type != Articulation3D::JointType::Spherical) {
        return;
    }

    math::Quat error = readQuat(targets, position).getInverse() * readQuat(positions, position);
    if (error.w < 0.0F) {
        error = {-error.x, -error.y, -error.z, -error.w};
    }

    const std::array<float, 3> turn{error.x, error.y, error.z};
    for (std::size_t axis = 0; axis < turn.size(); ++axis) {
        forces[first + axis] -= static_cast<double>(joint.stiffness * 2.0F * turn[axis]);
    }
}

// A pull along an arm turns the arm toward it, as gravity turns a pendulum, and the pull grows with the turn as a spring does. The matrix is at least that stiffness for any two directions and keeps the arm along the middle of them free, so it never takes less than zero from the mass of the tree, and no arm that a push turns away counts.
math::Mat3 ArticulationDynamics3D::tensionOf(math::Vec3 arm, math::Vec3 force) noexcept {
    const float reach = arm.getLength();
    const float pull = force.getLength();
    if (!(reach > 0.0F) || !(pull > 0.0F)) {
        return kNoStiffness;
    }

    const math::Vec3 middle = arm / reach + force / pull;
    const std::array<float, 3> parts{middle.x, middle.y, middle.z};
    const float diagonal = (reach * pull + math::Vec3::dot(arm, force)) * 0.5F;
    math::Mat3 stiffness = kNoStiffness;
    for (std::size_t column = 0; column < parts.size(); ++column) {
        for (std::size_t row = 0; row < parts.size(); ++row) {
            stiffness.values[column * 3 + row] = (row == column ? diagonal : 0.0F) - reach * pull * parts[row] * parts[column] * 0.25F;
        }
    }

    return stiffness;
}

// The forces that `computeForces` found hang each subtree on the point of its joint and each link on its own center of mass, and the stiffness that a link takes from them acts on its turn in the world, so it adds up along the tree as a rotational inertia does.
void ArticulationDynamics3D::addTensions(std::span<double> matrix, float seconds) {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        holds[link] = wrenches[link].force;
        tensions[link] = kNoStiffness;
    }

    for (std::size_t link = joints.size(); link-- > 1;) {
        holds[*joints[link].parent] -= wrenches[link].force;
    }

    for (std::size_t link = joints.size(); link-- > 0;) {
        add(tensions[link], tensionOf(poses[link].center - poses[link].point, -holds[link]));
        if (joints[link].parent) {
            const std::size_t parent = *joints[link].parent;
            add(tensions[parent], tensionOf(poses[link].point - poses[parent].point, -wrenches[link].force));
        }
    }

    const double share = static_cast<double>(seconds) * static_cast<double>(seconds);
    for (std::size_t link = joints.size(); link-- > 0;) {
        addTension(link, matrix, share);
        if (joints[link].parent) {
            add(tensions[*joints[link].parent], tensions[link]);
        }
    }
}

void ArticulationDynamics3D::addTension(std::size_t link, std::span<double> matrix, double share) const {
    const std::size_t first = velocityOffsets[link];
    for (std::size_t degree = first; degree < first + degreesOf(joints[link].type); ++degree) {
        const math::Vec3 moment = tensions[link] * columns[degree].angular;
        std::optional<std::size_t> above = link;
        while (above) {
            const std::size_t start = velocityOffsets[*above];
            for (std::size_t other = start; other < start + degreesOf(joints[*above].type); ++other) {
                const double value = share * static_cast<double>(math::Vec3::dot(columns[other].angular, moment));
                matrix[degree * degrees + other] += value;
                if (above != link) {
                    matrix[other * degrees + degree] += value;
                }
            }

            above = joints[*above].parent;
        }
    }
}

void ArticulationDynamics3D::addImplicitTerms(std::span<double> matrix, float seconds) {
    addTensions(matrix, seconds);
    for (std::size_t link = 0; link < joints.size(); ++link) {
        const Joint& joint = joints[link];
        const double term = static_cast<double>(seconds * joint.damping) + static_cast<double>(seconds * seconds * joint.stiffness);
        const std::size_t first = velocityOffsets[link];
        for (std::size_t degree = first; degree < first + degreesOf(joint.type); ++degree) {
            matrix[degree * degrees + degree] += term;
        }
    }
}

void ArticulationDynamics3D::computeRow(std::size_t link, const Wrench& wrench, std::span<double> row) const {
    std::ranges::fill(row, 0.0);
    std::optional<std::size_t> above = link;
    while (above) {
        const std::size_t start = velocityOffsets[*above];
        for (std::size_t degree = start; degree < start + degreesOf(joints[*above].type); ++degree) {
            row[degree] = dot(columns[degree], wrench);
        }

        above = joints[*above].parent;
    }
}

void ArticulationDynamics3D::addLimitRows(ArticulationSolver3D& solver, std::size_t tree, std::span<const double> predicted, float seconds) const {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        const Joint& joint = joints[link];
        if (joint.type == Articulation3D::JointType::Spherical) {
            addSphericalRows(link, solver, tree, predicted, seconds);
            continue;
        }

        if (joint.type != Articulation3D::JointType::Revolute && joint.type != Articulation3D::JointType::Prismatic) {
            continue;
        }

        const float value = positions[positionOffsets[link]];
        if (joint.lower) {
            addLimitRow(solver, tree, link, kAxes[0], value - *joint.lower, predicted, seconds);
        }

        if (joint.upper) {
            addLimitRow(solver, tree, link, -kAxes[0], *joint.upper - value, predicted, seconds);
        }
    }
}

// The swing is the angle between the axis of the link and where its joint turned it, and the twist the turn around that axis. Each limit compares the sines and cosines of half angles, whose difference is the angle left before the limit, near enough where a limit acts.
void ArticulationDynamics3D::addSphericalRows(std::size_t link, ArticulationSolver3D& solver, std::size_t tree, std::span<const double> predicted, float seconds) const {
    const Joint& joint = joints[link];
    const math::Quat turn = readQuat(positions, positionOffsets[link]);
    if (joint.swingLimit) {
        const math::Vec3 swung = turn.getInverse().rotate(joint.axis);
        const float cosine = std::clamp(math::Vec3::dot(joint.axis, swung), -1.0F, 1.0F);
        const math::Vec3 normal = math::Vec3::cross(joint.axis, swung);
        const float sine = normal.getLength();
        if (sine > kSmallestSine) {
            const float halfSine = std::sqrt(std::max(0.0F, (1.0F - cosine) * 0.5F));
            const float halfCosine = std::sqrt(std::max(0.0F, (1.0F + cosine) * 0.5F));
            const float gap = 2.0F * (joint.swingLimit->sine * halfCosine - joint.swingLimit->cosine * halfSine);
            addLimitRow(solver, tree, link, normal / sine, gap, predicted, seconds);
        }
    }

    float along = math::Vec3::dot({turn.x, turn.y, turn.z}, joint.axis);
    float scalar = turn.w;
    const float length = std::sqrt(along * along + scalar * scalar);
    if (length <= kSmallestSine) {
        return;
    }

    along /= length;
    scalar /= length;
    if (scalar < 0.0F) {
        along = -along;
        scalar = -scalar;
    }

    if (joint.twistUpper) {
        addLimitRow(solver, tree, link, -joint.axis, 2.0F * (joint.twistUpper->sine * scalar - joint.twistUpper->cosine * along), predicted, seconds);
    }

    if (joint.twistLower) {
        addLimitRow(solver, tree, link, joint.axis, 2.0F * (along * joint.twistLower->cosine - scalar * joint.twistLower->sine), predicted, seconds);
    }
}

// A limit that still has room lets the joint close it within the substep, and one that is passed pulls the joint back by a share of the depth.
void ArticulationDynamics3D::addLimitRow(ArticulationSolver3D& solver, std::size_t tree, std::size_t link, math::Vec3 direction, float gap, std::span<const double> predicted, float seconds) const {
    const std::size_t first = velocityOffsets[link];
    const std::size_t count = degreesOf(joints[link].type);
    const std::array<float, 3> parts{direction.x, direction.y, direction.z};
    double rate = 0.0;
    for (std::size_t axis = 0; axis < count; ++axis) {
        rate += static_cast<double>(parts[axis]) * predicted[first + axis];
    }

    const double room = static_cast<double>(gap);
    if (room + static_cast<double>(seconds) * rate >= 0.0) {
        return;
    }

    const double target = room < 0.0 ? -kLimitRecovery * room / static_cast<double>(seconds) : -room / static_cast<double>(seconds);
    const std::size_t row = solver.addRow({.tree = tree, .target = target, .lower = 0.0, .upper = std::numeric_limits<double>::infinity()});
    const std::span<double> jacobian = solver.getJacobian(row);
    for (std::size_t axis = 0; axis < count; ++axis) {
        jacobian[first + axis] = static_cast<double>(parts[axis]);
    }
}

void ArticulationDynamics3D::integrate(std::span<const double> solved, float seconds) {
    for (std::size_t degree = 0; degree < degrees; ++degree) {
        velocities[degree] = static_cast<float>(solved[degree]);
    }

    for (std::size_t link = 0; link < joints.size(); ++link) {
        const std::size_t position = positionOffsets[link];
        const std::size_t first = velocityOffsets[link];
        switch (joints[link].type) {
        case Articulation3D::JointType::Free: {
            const math::Vec3 angular{velocities[first], velocities[first + 1], velocities[first + 2]};
            const math::Vec3 linear{velocities[first + 3], velocities[first + 4], velocities[first + 5]};
            positions[position] += linear.x * seconds;
            positions[position + 1] += linear.y * seconds;
            positions[position + 2] += linear.z * seconds;
            writeQuat(positions, position + 3, (exponential(angular * seconds) * readQuat(positions, position + 3)).getNormalized());
            break;
        }
        case Articulation3D::JointType::Fixed:
            break;
        case Articulation3D::JointType::Revolute:
        case Articulation3D::JointType::Prismatic:
            positions[position] += velocities[first] * seconds;
            break;
        case Articulation3D::JointType::Spherical: {
            const math::Vec3 angular{velocities[first], velocities[first + 1], velocities[first + 2]};
            writeQuat(positions, position, (readQuat(positions, position) * exponential(angular * seconds)).getNormalized());
            break;
        }
        }
    }
}

void ArticulationDynamics3D::applyForce(std::size_t link, math::Vec3 force, std::optional<math::Vec3> point) {
    Load& load = loads.at(link);
    load.force += force;
    if (point) {
        load.torque += math::Vec3::cross(*point - poses[link].center, force);
    }
}

void ArticulationDynamics3D::applyTorque(std::size_t link, math::Vec3 torque) {
    loads.at(link).torque += torque;
}

void ArticulationDynamics3D::clearForces() noexcept {
    std::ranges::fill(loads, Load{});
}

void ArticulationDynamics3D::shiftOrigin(math::Vec3 offset) {
    if (joints.front().type == Articulation3D::JointType::Free) {
        positions[0] -= offset.x;
        positions[1] -= offset.y;
        positions[2] -= offset.z;
    } else {
        joints.front().anchorInParent -= offset;
    }

    update();
}

void ArticulationDynamics3D::saveState(WorldState3D::Writer& state) const {
    state.writeList(std::span<const float>(positions));
    state.writeList(std::span<const float>(velocities));
    state.writeList(std::span<const float>(targets));
    state.writeList(std::span<const Load>(loads));
    state.write(joints.front().anchorInParent);
}

bool ArticulationDynamics3D::restoreState(WorldState3D::Reader& state) {
    if (!state.readList(positions) || !state.readList(velocities) || !state.readList(targets) || !state.readList(loads) || !state.read(joints.front().anchorInParent)) {
        return false;
    }

    update();
    return true;
}

void ArticulationDynamics3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    for (const std::span<const float> values : {getPositions(), getVelocities(), getTargets()}) {
        for (const float value : values) {
            physics::StateBytes::mix(hash, {value});
        }
    }

    for (const auto& [force, torque] : loads) {
        physics::StateBytes::mix(hash, {force.x, force.y, force.z, torque.x, torque.y, torque.z});
    }

    const math::Vec3 root = joints.front().anchorInParent;
    physics::StateBytes::mix(hash, {root.x, root.y, root.z});
}

} // namespace haylen::physics3d
