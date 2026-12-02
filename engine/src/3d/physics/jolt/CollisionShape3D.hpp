#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"

namespace haylen::physics3d::jolt {

// A shape of Jolt behind the shape of the engine. The shape of Jolt never changes once made, so worlds on any thread share it.
class CollisionShape3D final : public physics3d::CollisionShape3D {
  public:
    CollisionShape3D(Kind shapeKind, JPH::RefConst<JPH::Shape> made, bool solidShape) noexcept : physics3d::CollisionShape3D(shapeKind), shape(std::move(made)), solid(solidShape) {}

    // Returns the shape of Jolt behind a shape that this backend made, which `CollisionShape3D::Settings::validate` and `World` check before.
    [[nodiscard]] static const JPH::Shape& of(const physics3d::CollisionShape3D& value);

    // A shape of Jolt is solid when it has a volume: a convex shape, a compound of solid shapes that holds one at least, or a solid shape that another moves, turns or scales.
    [[nodiscard]] static bool isSolid(const JPH::Shape& shape) noexcept;

    [[nodiscard]] std::string_view getBackendName() const noexcept override {
        return Backend::kName;
    }
    [[nodiscard]] math::Box getBounds() const override;
    [[nodiscard]] math::Vec3 getCenterOfMass() const override;
    [[nodiscard]] float getVolume() const override;
    [[nodiscard]] float getMass() const override;
    [[nodiscard]] bool isSolid() const noexcept override {
        return solid;
    }
    [[nodiscard]] std::vector<math::Vec3> getTriangles() const override;

    [[nodiscard]] const JPH::Shape& getShape() const noexcept {
        return *shape;
    }

  private:
    // The triangles that each call of Jolt hands over.
    static constexpr int kTriangleBatch = 64;

    JPH::RefConst<JPH::Shape> shape;
    bool solid = true;
};

} // namespace haylen::physics3d::jolt
