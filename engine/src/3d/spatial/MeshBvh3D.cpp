#include "haylen/3d/spatial/MeshBvh3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/math/Geometry3D.hpp"
#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial3d {

MeshBvh3D::MeshBvh3D(std::vector<float> vertexPositions, std::vector<std::uint32_t> triangleIndices) : positions(std::move(vertexPositions)), indices(std::move(triangleIndices)) {
    validate();

    const std::size_t triangleCount = indices.empty() ? getVertexCount() / 3 : indices.size() / 3;
    std::vector<math::Box3D> boxes;
    boxes.reserve(triangleCount);
    for (std::size_t triangle = 0; triangle < triangleCount; ++triangle) {
        const math::Triangle3D corners = getCorners(static_cast<std::uint32_t>(triangle));
        boxes.push_back(math::Box3D{corners.a, corners.a}.merged(corners.b).merged(corners.c));
    }

    tree.build(boxes, order);
}

void MeshBvh3D::validate() const {
    if (positions.size() % 3 != 0) {
        throw std::invalid_argument("The positions of a mesh need three numbers for each vertex.");
    }

    if (!std::ranges::all_of(positions, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("Every position of a mesh must be a finite number.");
    }

    const std::size_t vertexCount = getVertexCount();
    if (vertexCount > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A mesh holds at most 4294967295 vertices.");
    }

    if (indices.empty()) {
        if (vertexCount % 3 != 0) {
            throw std::invalid_argument("A mesh without indices needs three vertices for each triangle.");
        }

        return;
    }

    if (indices.size() % 3 != 0) {
        throw std::invalid_argument("The indices of a mesh need three vertices for each triangle.");
    }

    const auto outside = std::ranges::find_if(indices, [vertexCount](std::uint32_t index) { return index >= vertexCount; });
    if (outside != indices.end()) {
        throw std::invalid_argument(std::format("Index {} of the mesh names vertex {}, but the vertex count of the mesh is {}.", outside - indices.begin(), *outside, vertexCount));
    }
}

math::Triangle3D MeshBvh3D::getCorners(std::uint32_t triangle) const noexcept {
    const std::size_t base = static_cast<std::size_t>(triangle) * 3;
    if (indices.empty()) {
        return {getVertex(static_cast<std::uint32_t>(base)), getVertex(static_cast<std::uint32_t>(base + 1)), getVertex(static_cast<std::uint32_t>(base + 2))};
    }

    return {getVertex(indices[base]), getVertex(indices[base + 1]), getVertex(indices[base + 2])};
}

math::Triangle3D MeshBvh3D::getTriangle(std::uint32_t triangle) const {
    if (triangle >= getTriangleCount()) {
        throw std::invalid_argument(std::format("The triangle count of the mesh is {}, so it has no triangle {}.", getTriangleCount(), triangle));
    }

    return getCorners(triangle);
}

std::optional<MeshBvh3D::Hit> MeshBvh3D::raycast(const math::Ray3D& ray) const {
    std::optional<Hit> nearest;
    const auto settled = [&nearest](float distance) { return nearest && distance > nearest->distance; };
    // clang-format off
    tree.visitRay(ray, settled, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count; ++position) {
            const std::uint32_t triangle = order[position];
            const math::Triangle3D corners = getCorners(triangle);
            const std::optional<math::RayHit3D> hit = math::Geometry3D::raycast(ray, corners);
            if (!hit) {
                continue;
            }

            const bool closer = !nearest || hit->distance < nearest->distance || (hit->distance == nearest->distance && triangle < nearest->triangle);
            if (closer) {
                nearest = describe(triangle, corners, *hit, ray);
            }
        }
    });
    // clang-format on
    return nearest;
}

void MeshBvh3D::raycastAll(const math::Ray3D& ray, std::vector<Hit>& hits) const {
    hits.clear();
    const auto settled = [](float) { return false; };
    // clang-format off
    tree.visitRay(ray, settled, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count; ++position) {
            const math::Triangle3D corners = getCorners(order[position]);
            if (const std::optional<math::RayHit3D> hit = math::Geometry3D::raycast(ray, corners)) {
                hits.push_back(describe(order[position], corners, *hit, ray));
            }
        }
    });
    // clang-format on
    std::ranges::sort(hits, {}, [](const Hit& hit) { return std::pair(hit.distance, hit.triangle); });
}

MeshBvh3D::Hit MeshBvh3D::describe(std::uint32_t triangle, const math::Triangle3D& corners, const math::RayHit3D& hit, const math::Ray3D& ray) noexcept {
    const bool front = math::Vec3::dot(math::Vec3::cross(corners.b - corners.a, corners.c - corners.a), ray.direction) < 0.0F;
    return {.triangle = triangle, .point = hit.point, .normal = hit.normal, .barycentric = corners.getBarycentric(hit.point), .distance = hit.distance, .front = front};
}

bool MeshBvh3D::intersects(const math::Ray3D& ray) const {
    bool found = false;
    const auto settled = [&found](float) { return found; };
    // clang-format off
    tree.visitRay(ray, settled, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count && !found; ++position) {
            found = math::Geometry3D::raycast(ray, getCorners(order[position])).has_value();
        }
    });
    // clang-format on
    return found;
}

std::optional<MeshBvh3D::ClosestPoint> MeshBvh3D::closestPoint(math::Vec3 point, float maxDistance) const {
    spatial::SpatialHelper::requirePoint(point);
    spatial::SpatialHelper::requireRadius(maxDistance);
    std::optional<ClosestPoint> closest;
    const auto beyond = [&](float distance) { return distance > maxDistance || (closest && distance > closest->distance); };
    // clang-format off
    tree.visitNearest(point, beyond, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count; ++position) {
            const std::uint32_t triangle = order[position];
            const math::Vec3 onSurface = getCorners(triangle).getClosestPoint(point);
            const float distance = math::Vec3::distance(onSurface, point);
            const bool closer = !closest || distance < closest->distance || (distance == closest->distance && triangle < closest->triangle);
            if (distance <= maxDistance && closer) {
                closest = ClosestPoint{.triangle = triangle, .point = onSurface, .distance = distance};
            }
        }
    });
    // clang-format on
    return closest;
}

void MeshBvh3D::queryBox(const math::Box3D& area, std::vector<std::uint32_t>& triangles) const {
    Geometry::requireValid(area);
    triangles.clear();
    const auto reaches = [&area](const math::Box3D& box) { return box.intersects(area); };
    // clang-format off
    tree.visit(reaches, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count; ++position) {
            if (math::Geometry3D::intersects(getCorners(order[position]), area)) {
                triangles.push_back(order[position]);
            }
        }
    });
    // clang-format on
    std::ranges::sort(triangles);
}

void MeshBvh3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint32_t>& triangles) const {
    Geometry::requireBall(sphere);
    triangles.clear();
    const auto reaches = [&sphere](const math::Box3D& box) { return spatial::SpatialHelper::touches(box, sphere); };
    // clang-format off
    tree.visit(reaches, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t position = first; position < first + count; ++position) {
            if (sphere.contains(getCorners(order[position]).getClosestPoint(sphere.center))) {
                triangles.push_back(order[position]);
            }
        }
    });
    // clang-format on
    std::ranges::sort(triangles);
}

} // namespace haylen::spatial3d
