#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"

namespace haylen::physics3d::jolt {

// A shape of Jolt behind the shape of the engine. The shape of Jolt never changes once made, so worlds on any thread share it. Jolt builds a compound of one child as the child itself, rounds the grid of a heightfield up to its blocks and keeps its heights in steps, so a heightfield, a compound and a shape that scales or moves another keep the geometry they were made from, which holds the shapes of the engine they name.
class CollisionShape3D final : public physics3d::CollisionShape3D {
  public:
    CollisionShape3D(Kind shapeKind, JPH::RefConst<JPH::Shape> made, bool solidShape, std::optional<Geometry> madeFrom = std::nullopt) : physics3d::CollisionShape3D(shapeKind), shape(std::move(made)), solid(solidShape), source(std::move(madeFrom)) {}

    // Whether a shape of the kind keeps the geometry it was made from, which the constructor then takes.
    [[nodiscard]] static bool keepsSource(Kind shapeKind) noexcept;

    // Returns the shape of Jolt behind a shape that this backend made, which `CollisionShape3D::Settings::validate` and `PhysicsWorld3D` check before.
    [[nodiscard]] static const JPH::Shape& of(const physics3d::CollisionShape3D& value);

    // A shape of Jolt is solid when it has a volume: a convex shape, a compound of solid shapes that holds one at least, or a solid shape that another moves, turns or scales.
    [[nodiscard]] static bool isSolid(const JPH::Shape& shape) noexcept;

    [[nodiscard]] std::string_view getBackendName() const noexcept override {
        return Backend3D::kName;
    }
    [[nodiscard]] math::Box3D getBounds() const override;
    [[nodiscard]] math::Vec3 getCenterOfMass() const override;
    [[nodiscard]] float getVolume() const override;
    [[nodiscard]] float getMass() const override;
    [[nodiscard]] bool isSolid() const noexcept override {
        return solid;
    }
    [[nodiscard]] std::vector<math::Vec3> getTriangles() const override;
    [[nodiscard]] Geometry getGeometry() const override;

    [[nodiscard]] const JPH::Shape& getShape() const noexcept {
        return *shape;
    }

  private:
    // The triangles that each call of Jolt hands over.
    static constexpr int kTriangleBatch = 64;

    [[nodiscard]] ConvexHull readHull() const;

    JPH::RefConst<JPH::Shape> shape;
    bool solid = true;
    std::optional<Geometry> source;
};

} // namespace haylen::physics3d::jolt
