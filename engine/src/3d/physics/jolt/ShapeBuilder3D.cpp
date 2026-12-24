#include "3d/physics/jolt/ShapeBuilder3D.hpp"

#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"

namespace haylen::physics3d::jolt {

using Settings = physics3d::CollisionShape3D::Settings;

JPH::RefConst<JPH::Shape> ShapeBuilder3D::make(const JPH::ShapeSettings& settings, std::string_view failure) {
    const JPH::ShapeSettings::ShapeResult result = settings.Create();
    if (result.HasError()) {
        throw std::invalid_argument(std::string(failure));
    }

    return result.Get();
}

JPH::RefConst<JPH::Shape> ShapeBuilder3D::makeHull(const physics3d::CollisionShape3D::ConvexHull& hull, float density) {
    JPH::Array<JPH::Vec3> points;
    points.reserve(hull.points.size());
    JPH::Vec3 reach = JPH::Vec3::sZero();
    for (const math::Vec3 point : hull.points) {
        points.push_back(Converter3D::toJolt(point));
        reach = JPH::Vec3::sMax(reach, points.back().Abs());
    }

    // Jolt tells points on one plane apart within the precision of floats at the reach of the points, three float steps of their summed reach, and merges the points of faces within the tolerance of the hull. The tolerance stays ten times that precision, so building far points never mixes the two.
    const float precision = 3.0F * std::numeric_limits<float>::epsilon() * (reach.GetX() + reach.GetY() + reach.GetZ());
    JPH::ConvexHullShapeSettings settings(points, hull.convexRadius);
    settings.mHullTolerance = std::max(settings.mHullTolerance, kHullTolerancePrecisions * precision);
    settings.SetEmbedded();
    settings.SetDensity(density);
    return make(settings, "The points of a convex hull make no solid that the physics holds, such as points that nearly lie on one plane. Give it points that spread along every axis.");
}

// Making the settings leaves out the triangles without area and the triangles that repeat.
JPH::RefConst<JPH::Shape> ShapeBuilder3D::makeMesh(const physics3d::CollisionShape3D::Mesh& mesh) {
    JPH::VertexList vertices;
    vertices.reserve(mesh.positions.size() / 3);
    for (std::size_t base = 0; base < mesh.positions.size(); base += 3) {
        vertices.emplace_back(mesh.positions[base], mesh.positions[base + 1], mesh.positions[base + 2]);
    }

    const std::size_t corners = mesh.indices.empty() ? vertices.size() : mesh.indices.size();
    JPH::IndexedTriangleList triangles;
    triangles.reserve(corners / 3);
    for (std::size_t corner = 0; corner < corners; corner += 3) {
        if (mesh.indices.empty()) {
            const auto first = static_cast<JPH::uint32>(corner);
            triangles.emplace_back(first, first + 1, first + 2, 0);
        } else {
            triangles.emplace_back(mesh.indices[corner], mesh.indices[corner + 1], mesh.indices[corner + 2], 0);
        }
    }

    JPH::MeshShapeSettings settings(std::move(vertices), std::move(triangles));
    settings.SetEmbedded();
    if (settings.mIndexedTriangles.empty()) {
        throw std::invalid_argument("A triangle mesh needs at least one triangle with an area, and every triangle of this one has its corners on one line.");
    }

    return make(settings, "A triangle mesh holds more triangles than the physics takes in one shape. Split it into several bodies.");
}

JPH::RefConst<JPH::Shape> ShapeBuilder3D::makeHeightField(const physics3d::CollisionShape3D::HeightField& field) {
    std::vector<float> heights = field.heights;
    for (const std::uint32_t hole : field.holes) {
        heights[hole] = JPH::HeightFieldShapeConstants::cNoCollisionValue;
    }

    JPH::HeightFieldShapeSettings settings(heights.data(), Converter3D::toJolt(field.offset), Converter3D::toJolt(field.scale), static_cast<JPH::uint32>(field.sampleCount));
    settings.SetEmbedded();
    return make(settings, "A heightfield holds more samples than the physics takes in one shape. Split it into several bodies.");
}

JPH::RefConst<JPH::Shape> ShapeBuilder3D::makeStaticCompound(const std::vector<physics3d::CollisionShape3D::Child>& children) {
    JPH::StaticCompoundShapeSettings settings;
    settings.SetEmbedded();
    for (const physics3d::CollisionShape3D::Child& child : children) {
        settings.AddShape(Converter3D::toJolt(child.position), Converter3D::toJolt(child.rotation.getNormalized()), &CollisionShape3D::of(*child.shape));
    }

    return make(settings, "A static compound nests more compounds inside each other than the physics takes. Flatten the children into fewer levels.");
}

JPH::RefConst<JPH::Shape> ShapeBuilder3D::makeMutableCompound(const std::vector<physics3d::CollisionShape3D::Child>& children) {
    JPH::MutableCompoundShapeSettings settings;
    settings.SetEmbedded();
    for (const physics3d::CollisionShape3D::Child& child : children) {
        settings.AddShape(Converter3D::toJolt(child.position), Converter3D::toJolt(child.rotation.getNormalized()), &CollisionShape3D::of(*child.shape));
    }

    return make(settings, "A mutable compound nests more compounds inside each other than the physics takes. Flatten the children into fewer levels.");
}

std::shared_ptr<const CollisionShape3D> ShapeBuilder3D::build(const Settings& settings) {
    const float density = settings.density;

    // clang-format off
    const JPH::RefConst<JPH::Shape> made = std::visit([density](const auto& shape) -> JPH::RefConst<JPH::Shape> {
        using Alternative = std::decay_t<decltype(shape)>;
        if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Sphere>) {
            JPH::SphereShapeSettings sphere(shape.radius);
            sphere.SetEmbedded();
            sphere.SetDensity(density);
            return make(sphere, "A sphere of this radius makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Box>) {
            const float smallest = std::min({shape.size.x, shape.size.y, shape.size.z}) * 0.5F;
            JPH::BoxShapeSettings box(Converter3D::toJolt(shape.size * 0.5F), shape.convexRadius.value_or(std::min(physics3d::CollisionShape3D::kDefaultConvexRadius, smallest)));
            box.SetEmbedded();
            box.SetDensity(density);
            return make(box, "A box of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Capsule>) {
            JPH::CapsuleShapeSettings capsule(shape.height * 0.5F - shape.radius, shape.radius);
            capsule.SetEmbedded();
            capsule.SetDensity(density);
            return make(capsule, "A capsule of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::TaperedCapsule>) {
            JPH::TaperedCapsuleShapeSettings capsule((shape.height - shape.topRadius - shape.bottomRadius) * 0.5F, shape.topRadius, shape.bottomRadius);
            capsule.SetEmbedded();
            capsule.SetDensity(density);
            return make(capsule, "A tapered capsule of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Cylinder>) {
            const float smallest = std::min(shape.height * 0.5F, shape.radius);
            JPH::CylinderShapeSettings cylinder(shape.height * 0.5F, shape.radius, shape.convexRadius.value_or(std::min(physics3d::CollisionShape3D::kDefaultConvexRadius, smallest)));
            cylinder.SetEmbedded();
            cylinder.SetDensity(density);
            return make(cylinder, "A cylinder of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::TaperedCylinder>) {
            const float smallest = std::min({shape.height * 0.5F, shape.topRadius, shape.bottomRadius});
            JPH::TaperedCylinderShapeSettings cylinder(shape.height * 0.5F, shape.topRadius, shape.bottomRadius, shape.convexRadius.value_or(std::min(physics3d::CollisionShape3D::kDefaultConvexRadius, smallest)));
            cylinder.SetEmbedded();
            cylinder.SetDensity(density);
            return make(cylinder, "A tapered cylinder of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::ConvexHull>) {
            return makeHull(shape, density);
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Mesh>) {
            return makeMesh(shape);
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::HeightField>) {
            return makeHeightField(shape);
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Plane>) {
            const JPH::Vec3 normal = Converter3D::toJolt(shape.normal).Normalized();
            JPH::PlaneShapeSettings plane(JPH::Plane(normal, -shape.distance), nullptr, shape.halfExtent);
            plane.SetEmbedded();
            return make(plane, "A plane of this size makes no shape that the physics holds.");
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::StaticCompound>) {
            return makeStaticCompound(shape.children);
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::MutableCompound>) {
            return makeMutableCompound(shape.children);
        } else if constexpr (std::is_same_v<Alternative, physics3d::CollisionShape3D::Scaled>) {
            const JPH::Shape& inner = CollisionShape3D::of(*shape.shape);
            if (!inner.IsValidScale(Converter3D::toJolt(shape.scale))) {
                throw std::invalid_argument("The scale does not suit the shape it scales. Spheres and capsules take the same scale on every axis, cylinders the same scale on x and z, and the children of a compound the scales their own shapes take.");
            }

            JPH::ScaledShapeSettings scaled(&inner, Converter3D::toJolt(shape.scale));
            scaled.SetEmbedded();
            return make(scaled, "The scale makes no shape that the physics holds.");
        } else {
            JPH::OffsetCenterOfMassShapeSettings offset(Converter3D::toJolt(shape.offset), &CollisionShape3D::of(*shape.shape));
            offset.SetEmbedded();
            return make(offset, "The offset of the center of mass makes no shape that the physics holds.");
        }
    }, settings.geometry);
    // clang-format on

    const physics3d::CollisionShape3D::Kind kind = settings.getKind();
    if (!CollisionShape3D::keepsSource(kind)) {
        return std::make_shared<const CollisionShape3D>(kind, made, CollisionShape3D::isSolid(*made));
    }

    return std::make_shared<const CollisionShape3D>(kind, made, CollisionShape3D::isSolid(*made), settings.geometry);
}

} // namespace haylen::physics3d::jolt
