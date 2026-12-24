#include "3d/physics/jolt/CollisionShape3D.hpp"

#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/SubShapeID.h>
#include <Jolt/Physics/Collision/Shape/TaperedCapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>
#include <Jolt/Physics/Collision/ShapeFilter.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

#include <array>
#include <cstddef>
#include <vector>

#include "3d/physics/jolt/Converter3D.hpp"

namespace haylen::physics3d::jolt {

const JPH::Shape& CollisionShape3D::of(const physics3d::CollisionShape3D& value) {
    return dynamic_cast<const CollisionShape3D&>(value).getShape();
}

bool CollisionShape3D::isSolid(const JPH::Shape& shape) noexcept {
    switch (shape.GetType()) {
    case JPH::EShapeType::Convex:
        return true;
    case JPH::EShapeType::Compound: {
        const auto& compound = dynamic_cast<const JPH::CompoundShape&>(shape);
        bool solid = compound.GetNumSubShapes() > 0;
        for (JPH::uint index = 0; index < compound.GetNumSubShapes(); ++index) {
            solid = solid && isSolid(*compound.GetSubShape(index).mShape);
        }

        return solid;
    }
    case JPH::EShapeType::Decorated:
        return isSolid(*dynamic_cast<const JPH::DecoratedShape&>(shape).GetInnerShape());
    default:
        return false;
    }
}

// Jolt measures the bounds of a shape around its center of mass, so they move back by the center of mass into the space of the shape.
math::Box3D CollisionShape3D::getBounds() const {
    const JPH::AABox centered = shape->GetLocalBounds();
    const JPH::Vec3 center = shape->GetCenterOfMass();
    return Converter3D::fromJolt(JPH::AABox(centered.mMin + center, centered.mMax + center));
}

math::Vec3 CollisionShape3D::getCenterOfMass() const {
    return Converter3D::fromJolt(shape->GetCenterOfMass());
}

float CollisionShape3D::getVolume() const {
    return solid ? shape->GetVolume() : 0.0F;
}

float CollisionShape3D::getMass() const {
    return solid ? shape->GetMassProperties().mMass : 0.0F;
}

// Jolt hands the triangles of a shape placed with its center of mass at a position, so the center of mass of the shape keeps them in the space of the shape.
std::vector<math::Vec3> CollisionShape3D::getTriangles() const {
    // A compound shape holds no triangles of its own, so the triangles come from each leaf shape placed where the compound holds it.
    JPH::AllHitCollisionCollector<JPH::TransformedShapeCollector> leaves;
    shape->CollectTransformedShapes(JPH::AABox::sBiggest(), shape->GetCenterOfMass(), JPH::Quat::sIdentity(), JPH::Vec3::sReplicate(1.0F), JPH::SubShapeIDCreator(), leaves, JPH::ShapeFilter());

    std::array<JPH::Float3, static_cast<std::size_t>(kTriangleBatch) * 3> batch{};
    std::vector<math::Vec3> corners;
    for (const JPH::TransformedShape& leaf : leaves.mHits) {
        JPH::Shape::GetTrianglesContext context;
        leaf.GetTrianglesStart(context, JPH::AABox::sBiggest(), JPH::RVec3::sZero());
        for (int count = leaf.GetTrianglesNext(context, kTriangleBatch, batch.data()); count > 0; count = leaf.GetTrianglesNext(context, kTriangleBatch, batch.data())) {
            for (std::size_t corner = 0; corner < static_cast<std::size_t>(count) * 3; ++corner) {
                corners.push_back({batch[corner].x, batch[corner].y, batch[corner].z});
            }
        }
    }

    return corners;
}

bool CollisionShape3D::keepsSource(Kind shapeKind) noexcept {
    return shapeKind == Kind::HeightField || shapeKind == Kind::StaticCompound || shapeKind == Kind::MutableCompound || shapeKind == Kind::Scaled || shapeKind == Kind::OffsetCenterOfMass;
}

// Jolt keeps the points of a hull around its center of mass.
CollisionShape3D::ConvexHull CollisionShape3D::readHull() const {
    const auto& hull = static_cast<const JPH::ConvexHullShape&>(*shape);
    const JPH::Vec3 center = hull.GetCenterOfMass();
    ConvexHull geometry{.convexRadius = hull.GetConvexRadius()};
    geometry.points.reserve(hull.GetNumPoints());
    for (JPH::uint point = 0; point < hull.GetNumPoints(); ++point) {
        geometry.points.push_back(Converter3D::fromJolt(hull.GetPoint(point) + center));
    }

    return geometry;
}

CollisionShape3D::Geometry CollisionShape3D::getGeometry() const {
    switch (getKind()) {
    case Kind::Sphere:
        return Sphere{.radius = static_cast<const JPH::SphereShape&>(*shape).GetRadius()};
    case Kind::Box: {
        const auto& box = static_cast<const JPH::BoxShape&>(*shape);
        return Box{.size = Converter3D::fromJolt(box.GetHalfExtent() * 2.0F), .convexRadius = box.GetConvexRadius()};
    }
    case Kind::Capsule: {
        const auto& capsule = static_cast<const JPH::CapsuleShape&>(*shape);
        return Capsule{.height = (capsule.GetHalfHeightOfCylinder() + capsule.GetRadius()) * 2.0F, .radius = capsule.GetRadius()};
    }
    case Kind::TaperedCapsule: {
        const auto& capsule = static_cast<const JPH::TaperedCapsuleShape&>(*shape);
        return TaperedCapsule{.height = capsule.GetHalfHeight() * 2.0F + capsule.GetTopRadius() + capsule.GetBottomRadius(), .topRadius = capsule.GetTopRadius(), .bottomRadius = capsule.GetBottomRadius()};
    }
    case Kind::Cylinder: {
        const auto& cylinder = static_cast<const JPH::CylinderShape&>(*shape);
        return Cylinder{.height = cylinder.GetHalfHeight() * 2.0F, .radius = cylinder.GetRadius(), .convexRadius = cylinder.GetConvexRadius()};
    }
    case Kind::TaperedCylinder: {
        const auto& cylinder = static_cast<const JPH::TaperedCylinderShape&>(*shape);
        return TaperedCylinder{.height = cylinder.GetHalfHeight() * 2.0F, .topRadius = cylinder.GetTopRadius(), .bottomRadius = cylinder.GetBottomRadius(), .convexRadius = cylinder.GetConvexRadius()};
    }
    case Kind::ConvexHull:
        return readHull();
    case Kind::Mesh: {
        const std::vector<math::Vec3> corners = getTriangles();
        Mesh mesh;
        mesh.positions.reserve(corners.size() * 3);
        for (const math::Vec3 corner : corners) {
            mesh.positions.insert(mesh.positions.end(), {corner.x, corner.y, corner.z});
        }

        return mesh;
    }
    case Kind::Plane: {
        const auto& plane = static_cast<const JPH::PlaneShape&>(*shape);
        return Plane{.normal = Converter3D::fromJolt(plane.GetPlane().GetNormal()), .distance = -plane.GetPlane().GetConstant(), .halfExtent = plane.GetHalfExtent()};
    }
    case Kind::HeightField:
    case Kind::StaticCompound:
    case Kind::MutableCompound:
    case Kind::Scaled:
    case Kind::OffsetCenterOfMass:
        break;
    }

    return *source;
}

} // namespace haylen::physics3d::jolt
