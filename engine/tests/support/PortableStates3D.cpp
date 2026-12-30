#include "support/PortableStates3D.hpp"

#include <array>

#include "haylen/3d/physics/CollisionShape3D.hpp"

namespace haylen::test {

PortableStates3D::PortableStates3D() : world({}, backend) {
    using physics3d::Body3D;
    using physics3d::CollisionShape3D;
    using physics3d::Joint3D;

    const auto box = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}});
    const auto ball = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.2F}});
    const auto plate = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 2.0F, 0.1F}}});
    bodies.push_back(world.addBody({.type = Body3D::Type::Static, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}}), .position = {0.0F, -0.5F, 0.0F}}));
    for (int index = 0; index < 4; ++index) {
        bodies.push_back(world.addBody({.shape = box, .position = {0.05F * static_cast<float>(index % 2), 0.3F + 0.55F * static_cast<float>(index), 0.0F}}));
    }

    bodies.push_back(world.addBody({.type = Body3D::Type::Kinematic, .shape = box, .position = {-3.0F, 0.25F, 0.0F}, .linearVelocity = {0.0F, 0.5F, 0.0F}}));
    bodies.push_back(world.addBody({.type = Body3D::Type::Static, .shape = box, .position = {-3.0F, 2.0F, 2.0F}, .sensor = true}));

    const Body3D door = world.addBody({.shape = plate, .position = {3.0F, 1.0F, 0.0F}, .angularDamping = 0.0F});
    const Joint3D::Motor turning{.state = Joint3D::MotorState::Velocity, .targetVelocity = 2.0F};
    joints.push_back(world.addJoint(Joint3D::Type::Hinge, door, std::nullopt, {.point = {2.5F, 1.0F, 0.0F}, .lower = -1.2F, .upper = 1.2F, .limitSpring = {.frequency = 4.0F, .damping = 0.5F}, .motor = turning, .breakForce = 1.0e6F}));

    const Body3D pendulum = world.addBody({.shape = ball, .position = {5.0F, 3.0F, 0.0F}});
    const Body3D bob = world.addBody({.shape = ball, .position = {5.0F, 2.0F, 0.0F}});
    joints.push_back(world.addJoint(Joint3D::Type::SwingTwist, pendulum, std::nullopt, {.point = {5.0F, 4.0F, 0.0F}, .axis = {0.0F, -1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}, .lower = -0.3F, .upper = 0.3F, .halfConeAngle = 0.6F, .planeHalfConeAngle = 0.4F}));
    joints.push_back(world.addJoint(Joint3D::Type::Distance, pendulum, bob, {.point = {5.0F, 3.0F, 0.0F}, .secondPoint = math::Vec3{5.0F, 2.0F, 0.0F}, .lower = 0.9F, .upper = 1.1F}));

    std::array<Joint3D::AxisSettings, 6> axes{};
    axes[0] = {.mode = Joint3D::AxisMode::Limited, .lower = -0.5F, .upper = 0.5F};
    for (std::size_t axis = 2; axis < axes.size(); ++axis) {
        axes[axis] = {.mode = Joint3D::AxisMode::Fixed};
    }

    const Body3D sliding = world.addBody({.shape = box, .position = {8.0F, 1.0F, 0.0F}});
    joints.push_back(world.addJoint(Joint3D::Type::SixDof, sliding, std::nullopt, {.point = {8.0F, 1.0F, 0.0F}, .axis = {1.0F, 0.0F, 0.0F}, .normal = {0.0F, 1.0F, 0.0F}, .axes = axes}));

    const Body3D carriage = world.addBody({.shape = box, .position = {-6.0F, 0.25F, 0.0F}});
    const Joint3D::Motor pushing{.state = Joint3D::MotorState::Velocity, .targetVelocity = 0.5F};
    joints.push_back(world.addJoint(Joint3D::Type::Slider, carriage, std::nullopt, {.point = {-6.0F, 0.25F, 0.0F}, .axis = {1.0F, 0.0F, 0.0F}, .normal = {0.0F, 1.0F, 0.0F}, .lower = -1.0F, .upper = 1.0F, .motor = pushing}));

    bodies.insert(bodies.end(), {door, pendulum, bob, sliding, carriage});
}

void PortableStates3D::run(int steps) {
    for (int step = 0; step < steps; ++step) {
        world.step(kStep);
    }
}

std::vector<std::byte> PortableStates3D::makeState() {
    PortableStates3D scene;
    scene.run(60);
    std::vector<std::byte> bytes;
    scene.world.encode(bytes);
    return bytes;
}

const std::vector<std::byte>& PortableStates3D::getState() {
    static const std::vector<std::byte>& state = *new std::vector<std::byte>(makeState());
    return state;
}

std::vector<std::byte> PortableStates3D::damage(std::span<const std::uint8_t> input) {
    if (input.empty()) {
        return {};
    }

    if (input.size() < 3 || (input[0] & 1U) != 0) {
        const std::span<const std::byte> rest = std::as_bytes(input.subspan(1));
        return {rest.begin(), rest.end()};
    }

    std::vector<std::byte> state = getState();
    const std::size_t offset = (static_cast<std::size_t>(input[1]) | (static_cast<std::size_t>(input[2]) << 8U)) % state.size();
    for (std::size_t index = 3; index < input.size(); ++index) {
        state[(offset + index - 3) % state.size()] ^= static_cast<std::byte>(input[index]);
    }

    return state;
}

std::optional<physics3d::PortableStateError3D::Problem> PortableStates3D::restore(std::span<const std::byte> bytes) {
    try {
        world.decode(bytes);
    } catch (const physics3d::PortableStateError3D& error) {
        return error.getProblem();
    }

    return std::nullopt;
}

} // namespace haylen::test
