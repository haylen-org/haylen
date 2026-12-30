#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/PortableStateError3D.hpp"

namespace haylen::test {

// A 3D world of a floor, a stack of crates, a kinematic lift, a sensor and a joint of each type that holds settings of its own, a door on a hinge with a motor, a pendulum on a swing twist joint with a bob on a distance joint, a block on six axes and a block on a slider, which the tests of portable states and their fuzzer build in the same order. It damages portable states as the fuzzer does, so a test replays an input that the fuzzer found.
class PortableStates3D final {
  public:
    static constexpr float kStep = 1.0F / 60.0F;

    PortableStates3D();

    void run(int steps);

    [[nodiscard]] physics3d::PhysicsWorld3D& getWorld() noexcept {
        return world;
    }
    [[nodiscard]] const std::vector<physics3d::Body3D>& getBodies() const noexcept {
        return bodies;
    }
    [[nodiscard]] const std::vector<physics3d::Joint3D>& getJoints() const noexcept {
        return joints;
    }

    // An odd first byte keeps the rest of the input as a state. An even one flips the bits of the rest of the input into the state of the world after a second of steps, from the offset that its next two bytes name.
    [[nodiscard]] static std::vector<std::byte> damage(std::span<const std::uint8_t> input);

    // Restores the bytes into the world, which may refuse them only as a portable state that it does not take, and returns the problem of a refusal, or nothing once the world took them.
    [[nodiscard]] std::optional<physics3d::PortableStateError3D::Problem> restore(std::span<const std::byte> bytes);

  private:
    // The portable state of the world after a second of steps, made once.
    [[nodiscard]] static std::vector<std::byte> makeState();
    [[nodiscard]] static const std::vector<std::byte>& getState();

    static inline std::shared_ptr<physics3d::jolt::Backend3D> backend = std::make_shared<physics3d::jolt::Backend3D>();

    physics3d::PhysicsWorld3D world;
    std::vector<physics3d::Body3D> bodies;
    std::vector<physics3d::Joint3D> joints;
};

} // namespace haylen::test
