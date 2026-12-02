#include "3d/physics/jolt/CollisionShape3D.hpp"

#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/Collision/Shape/SubShapeID.h>
#include <Jolt/Physics/Collision/ShapeFilter.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

#include <array>
#include <cstddef>
#include <vector>

#include "3d/physics/jolt/Converter.hpp"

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
math::Box CollisionShape3D::getBounds() const {
    const JPH::AABox centered = shape->GetLocalBounds();
    const JPH::Vec3 center = shape->GetCenterOfMass();
    return Converter::fromJolt(JPH::AABox(centered.mMin + center, centered.mMax + center));
}

math::Vec3 CollisionShape3D::getCenterOfMass() const {
    return Converter::fromJolt(shape->GetCenterOfMass());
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

} // namespace haylen::physics3d::jolt
