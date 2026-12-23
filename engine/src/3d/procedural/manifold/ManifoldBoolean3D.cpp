#include "3d/procedural/manifold/ManifoldBoolean3D.hpp"

#include <cstddef>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/DVec3.hpp"
#include "manifold/manifold.h"

namespace haylen::procedural3d::manifold {

void ManifoldBoolean3D::combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) {
    const ::manifold::Manifold base = take(first, 0);
    const ::manifold::Manifold tool = take(second, first.corners.size() / 3);
    const ::manifold::Manifold combined = apply(base, tool, operation);
    if (combined.Status() != ::manifold::Manifold::Error::NoError) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "These two meshes make more triangles together than a mesh holds. Simplify them before you combine them.");
    }

    const ::manifold::MeshGL64 mesh = combined.GetMeshGL64();
    for (std::size_t point = 0; point < mesh.NumVert(); ++point) {
        const auto position = mesh.GetVertPos(point);
        const math::DVec3 exact{position.x, position.y, position.z};
        const HaylenProcedural3DBoolean3DPoint item = Boolean3DClient::Point::toC({.position = exact.toVec3(), .next = nullptr});
        points.write(points.user, &item);
    }

    for (std::size_t triangle = 0; triangle < mesh.NumTri(); ++triangle) {
        const auto corners = mesh.GetTriVerts(triangle);
        const HaylenProcedural3DBoolean3DFace item = Boolean3DClient::Face::toC({.a = static_cast<std::uint32_t>(corners[0]), .b = static_cast<std::uint32_t>(corners[1]), .c = static_cast<std::uint32_t>(corners[2]), .source = static_cast<std::uint32_t>(mesh.faceID[triangle]), .next = nullptr});
        faces.write(faces.user, &item);
    }
}

// Points of 64 bits hold those of the solid as they are, so the library snaps none of them together.
::manifold::Manifold ManifoldBoolean3D::take(const Boolean3DClient::Solid& solid, std::uint64_t firstTriangle) {
    ::manifold::MeshGL64 mesh;
    mesh.vertProperties.reserve(solid.points.size() * 3);
    for (const HaylenVec3& point : solid.points) {
        mesh.vertProperties.insert(mesh.vertProperties.end(), {point.x, point.y, point.z});
    }

    mesh.triVerts.assign(solid.corners.begin(), solid.corners.end());
    mesh.faceID.reserve(solid.corners.size() / 3);
    for (std::size_t triangle = 0; triangle < solid.corners.size() / 3; ++triangle) {
        mesh.faceID.push_back(firstTriangle + triangle);
    }

    ::manifold::Manifold taken(mesh);
    if (taken.Status() != ::manifold::Manifold::Error::NoError) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A mesh of a boolean must be closed and finite, with each edge between triangles that run along it both ways.");
    }

    return taken;
}

::manifold::Manifold ManifoldBoolean3D::apply(const ::manifold::Manifold& first, const ::manifold::Manifold& second, Boolean3DClient::Operation operation) {
    switch (operation) {
    case Boolean3DClient::Operation::Union:
        return first.Boolean(second, ::manifold::OpType::Add);
    case Boolean3DClient::Operation::Subtract:
        return first.Boolean(second, ::manifold::OpType::Subtract);
    case Boolean3DClient::Operation::Intersect:
        return first.Boolean(second, ::manifold::OpType::Intersect);
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, "A boolean joins, subtracts or intersects two solids, and knows no other operation.");
}

} // namespace haylen::procedural3d::manifold
