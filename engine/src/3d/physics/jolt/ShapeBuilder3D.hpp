#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/CollisionShape3D.hpp"

namespace haylen::physics3d::jolt {

class CollisionShape3D;

// Builds the shapes of Jolt from settings that `CollisionShape3D::Settings::validate` checked, on any thread. Round shapes stand along `y` around their middle, and a tapered capsule around the middle between the centers of its caps.
class ShapeBuilder3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that says what to change when Jolt cannot hold the shape, such as a mesh too large for it.
    [[nodiscard]] static std::shared_ptr<const CollisionShape3D> build(const physics3d::CollisionShape3D::Settings& settings);

  private:
    // The tolerance of a hull in steps of the precision of its points.
    static constexpr float kHullTolerancePrecisions = 10.0F;

    // Makes the shape of the settings, or throws `std::invalid_argument` with the sentence.
    [[nodiscard]] static JPH::RefConst<JPH::Shape> make(const JPH::ShapeSettings& settings, std::string_view failure);

    [[nodiscard]] static JPH::RefConst<JPH::Shape> makeHull(const physics3d::CollisionShape3D::ConvexHull& hull, float density);
    [[nodiscard]] static JPH::RefConst<JPH::Shape> makeMesh(const physics3d::CollisionShape3D::Mesh& mesh);
    [[nodiscard]] static JPH::RefConst<JPH::Shape> makeHeightField(const physics3d::CollisionShape3D::HeightField& field);
    [[nodiscard]] static JPH::RefConst<JPH::Shape> makeStaticCompound(const std::vector<physics3d::CollisionShape3D::Child>& children);
    [[nodiscard]] static JPH::RefConst<JPH::Shape> makeMutableCompound(const std::vector<physics3d::CollisionShape3D::Child>& children);
};

} // namespace haylen::physics3d::jolt
