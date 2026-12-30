#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::test {

// Turns bytes into a query of a 3D world that holds a body of every kind of shape, by the first byte, with the floats that follow as its points, directions, lengths, rotations, motions and sizes, so the queries meet every value a script could hand them. It returns the sentence that refuses the query, or nothing once the query answered, and anything else, a crash, a trap of the physics or another exception, is a bug. The fuzzer of the queries and the tests of hostile queries both drive it.
class PhysicsQuery3DInputs final {
  public:
    [[nodiscard]] static std::optional<std::string> run(std::span<const std::uint8_t> input);

  private:
    // The world and the shapes that every input queries, made once.
    struct Scene {
        std::shared_ptr<physics3d::jolt::Backend3D> backend = std::make_shared<physics3d::jolt::Backend3D>();
        std::unique_ptr<physics3d::PhysicsWorld3D> world;
        std::vector<std::shared_ptr<const physics3d::CollisionShape3D>> probes;
    };

    [[nodiscard]] static Scene& getScene();
    [[nodiscard]] static Scene* makeScene();
    [[nodiscard]] static std::shared_ptr<const physics3d::CollisionShape3D> make(Scene& scene, physics3d::CollisionShape3D::Geometry geometry);
    static void runQuery(Scene& scene, std::uint8_t kind, std::span<const float> values);
    [[nodiscard]] static std::vector<float> readFloats(std::span<const std::uint8_t> body);
};

} // namespace haylen::test
