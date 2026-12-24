#include "haylen/3d/graphics/MeshBooleans3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <utility>

#include "3d/graphics/CornerKey3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics3d {

using procedural3d::Boolean3DClient;

MeshData3D MeshBooleans3D::combine(const MeshData3D& first, const MeshData3D& second, const Options& options, Boolean3DClient boolean) {
    const std::size_t firstCount = countTriangles(first);
    const std::size_t count = firstCount + countTriangles(second);
    if (count > kMaxTriangles) {
        throw std::invalid_argument(std::format("A boolean takes {} triangles at most for both meshes together, but these have {}. Simplify them first.", kMaxTriangles, count));
    }

    const float determinant = options.transform.getDeterminant();
    if (!std::isfinite(determinant) || determinant == 0.0F) {
        throw std::invalid_argument("The transform of the second mesh of a boolean flattens it, so it has no inside. Give every axis a scale other than 0.");
    }

    // The joined mesh holds the triangles of the first mesh and then those of the second one, so a triangle has one number in both and the vertices of the result blend within one mesh.
    const std::array<MeshData3D, 2> meshes{first, second};
    const std::array<math::Mat4, 2> transforms{math::Mat4::identity(), options.transform};
    MeshData3D mesh = MeshTools3D::merge(meshes, transforms);
    mesh.barycentrics.clear();
    mesh.validateVertices();
    if (options.operation == Operation::Subtract) {
        turnAround(mesh, first.getVertexCount());
    }

    const std::size_t firstSubmeshes = first.getSubmeshes().size();
    std::vector<std::uint32_t> materials;
    materials.reserve(count);
    for (std::size_t index = 0; index < mesh.submeshes.size(); ++index) {
        const MeshData3D::Submesh& submesh = mesh.submeshes[index];
        materials.insert(materials.end(), submesh.indexCount / 3, index < firstSubmeshes ? submesh.material : options.material.value_or(submesh.material));
    }

    const Solid base = makeSolid(mesh, 0, firstCount, "first");
    const Solid tool = makeSolid(mesh, firstCount, count, "second");
    Result result;
    // clang-format off
    core::ContractError::asInvalidArgument([&] {
        boolean.combine({.points = base.points, .corners = base.corners}, {.points = tool.points, .corners = tool.corners}, options.operation, {.write = &MeshBooleans3D::appendPoint, .user = &result}, {.write = &MeshBooleans3D::appendFace, .user = &result});
    });
    // clang-format on

    std::map<std::uint32_t, std::vector<std::uint32_t>> corners;
    for (const Boolean3DClient::Face& face : result.faces) {
        const std::array<std::uint32_t, 3> points{face.a, face.b, face.c};
        if (std::ranges::max(points) >= result.points.size() || face.source >= base.sources.size() + tool.sources.size()) {
            throw std::runtime_error("The boolean of a plugin answered with a face of a point or a triangle that does not exist.");
        }

        const math::Vec3 a = result.points[face.a];
        const math::Vec3 b = result.points[face.b];
        const math::Vec3 c = result.points[face.c];
        if (a == b || b == c || c == a) {
            continue;
        }

        const std::uint32_t source = face.source < base.sources.size() ? base.sources[face.source] : tool.sources[face.source - base.sources.size()];
        const std::array<std::uint32_t, 3> triangle{mesh.indices[source * 3], mesh.indices[source * 3 + 1], mesh.indices[source * 3 + 2]};
        std::vector<std::uint32_t>& range = corners[materials[source]];
        for (const math::Vec3 position : {a, b, c}) {
            range.push_back(placeVertex(mesh, triangle, position));
        }
    }

    if (corners.empty()) {
        return {};
    }

    mesh.indices.clear();
    mesh.submeshes.clear();
    for (const auto& [material, range] : corners) {
        mesh.submeshes.push_back({.firstIndex = static_cast<std::uint32_t>(mesh.indices.size()), .indexCount = static_cast<std::uint32_t>(range.size()), .material = material});
        mesh.indices.insert(mesh.indices.end(), range.begin(), range.end());
    }
    return MeshTools3D::reindex(mesh);
}

std::size_t MeshBooleans3D::countTriangles(const MeshData3D& mesh) {
    std::size_t corners = 0;
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        corners += submesh.indexCount;
    }
    return corners / 3;
}

MeshBooleans3D::Solid MeshBooleans3D::makeSolid(const MeshData3D& mesh, std::size_t from, std::size_t to, std::string_view name) {
    Solid solid;
    solid.corners.reserve((to - from) * 3);
    solid.sources.reserve(to - from);
    std::unordered_map<CornerKey3D, std::uint32_t, CornerKey3D::Hash> places;
    for (std::size_t triangle = from; triangle < to; ++triangle) {
        std::array<std::uint32_t, 3> points{};
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const math::Vec3 position = mesh.positions[mesh.indices[triangle * 3 + corner]];
            const auto [found, added] = places.try_emplace(CornerKey3D::ofPosition(position), static_cast<std::uint32_t>(solid.points.size()));
            if (added) {
                solid.points.push_back(core::ContractValues::toC(position));
            }
            points[corner] = found->second;
        }

        // The triangles at the poles of a sphere have two corners at one position, and leaving them out opens nothing.
        if (points[0] != points[1] && points[1] != points[2] && points[2] != points[0]) {
            solid.corners.insert(solid.corners.end(), points.begin(), points.end());
            solid.sources.push_back(static_cast<std::uint32_t>(triangle));
        }
    }

    checkClosed(solid, name);
    checkFacesOut(solid, name);
    return solid;
}

// Every edge of a closed mesh runs as many times one way as the other.
void MeshBooleans3D::checkClosed(const Solid& solid, std::string_view name) {
    // clang-format off
    const auto keyOf = [](std::uint32_t from, std::uint32_t to) {
        return (static_cast<std::uint64_t>(std::min(from, to)) << 32U) | std::max(from, to);
    };
    // clang-format on

    std::unordered_map<std::uint64_t, int> balance;
    for (std::size_t corner = 0; corner < solid.corners.size(); ++corner) {
        const std::uint32_t from = solid.corners[corner];
        const std::uint32_t to = solid.corners[corner % 3 == 2 ? corner - 2 : corner + 1];
        balance[keyOf(from, to)] += from < to ? 1 : -1;
    }

    const auto open = std::ranges::count_if(balance, [](const auto& edge) { return edge.second != 0; });
    if (open == 0) {
        return;
    }

    for (std::size_t corner = 0; corner < solid.corners.size(); ++corner) {
        const std::uint32_t from = solid.corners[corner];
        const std::uint32_t to = solid.corners[corner % 3 == 2 ? corner - 2 : corner + 1];
        if (balance[keyOf(from, to)] != 0) {
            const HaylenVec3 start = solid.points[from];
            const HaylenVec3 end = solid.points[to];
            throw std::invalid_argument(std::format("The {} mesh of a boolean must be closed, but {} of its edges {} no triangle on the other side, such as the one from ({}, {}, {}) to ({}, {}, {}). Close its holes and turn its triangles so all of them face out.", name, open, open == 1 ? "has" : "have", start.x, start.y, start.z, end.x, end.y, end.z));
        }
    }
}

void MeshBooleans3D::checkFacesOut(const Solid& solid, std::string_view name) {
    if (solid.corners.empty()) {
        throw std::invalid_argument(std::format("The {} mesh of a boolean has no triangle with an area, so it has no inside.", name));
    }

    // clang-format off
    const auto pointAt = [&solid](std::size_t corner) {
        return math::DVec3::fromVec3(core::ContractValues::fromC(solid.points[solid.corners[corner]]));
    };
    // clang-format on

    const math::DVec3 origin = pointAt(0);
    double volume = 0.0;
    for (std::size_t corner = 0; corner < solid.corners.size(); corner += 3) {
        volume += dot(pointAt(corner) - origin, cross(pointAt(corner + 1) - origin, pointAt(corner + 2) - origin));
    }

    if (!(volume > 0.0)) {
        throw std::invalid_argument(std::format("The triangles of the {} mesh of a boolean must face out of a space that they close, but they {}.", name, volume < 0.0 ? "face into it. Turn them around" : "close none. Give the mesh a thickness"));
    }
}

void MeshBooleans3D::turnAround(MeshData3D& mesh, std::size_t firstVertex) {
    for (std::size_t vertex = firstVertex; vertex < mesh.normals.size(); ++vertex) {
        mesh.normals[vertex] = -mesh.normals[vertex];
    }

    for (std::size_t vertex = firstVertex; vertex < mesh.tangents.size(); ++vertex) {
        mesh.tangents[vertex].w = -mesh.tangents[vertex].w;
    }
}

std::uint32_t MeshBooleans3D::placeVertex(MeshData3D& mesh, const std::array<std::uint32_t, 3>& triangle, math::Vec3 position) {
    for (const std::uint32_t vertex : triangle) {
        if (mesh.positions[vertex] == position) {
            return vertex;
        }
    }

    // The share of a corner is the area that the point spans with the two others.
    const math::DVec3 point = math::DVec3::fromVec3(position);
    const std::array<math::DVec3, 3> sides{math::DVec3::fromVec3(mesh.positions[triangle[0]]) - point, math::DVec3::fromVec3(mesh.positions[triangle[1]]) - point, math::DVec3::fromVec3(mesh.positions[triangle[2]]) - point};
    const math::DVec3 face = cross(sides[1] - sides[0], sides[2] - sides[0]);
    const double area = dot(face, face);
    std::array<double, 3> shares{};
    for (std::size_t corner = 0; corner < 3; ++corner) {
        shares[corner] = dot(cross(sides[(corner + 1) % 3], sides[(corner + 2) % 3]), face);
    }

    const auto smallest = static_cast<std::size_t>(std::ranges::min_element(shares) - shares.begin());
    const auto added = static_cast<std::uint32_t>(mesh.positions.size());
    if (shares[smallest] > area * kEdgeShare) {
        const double sum = shares[0] + shares[1] + shares[2];
        const std::array<std::pair<std::uint32_t, float>, 3> parts{{{triangle[0], static_cast<float>(shares[0] / sum)}, {triangle[1], static_cast<float>(shares[1] / sum)}, {triangle[2], static_cast<float>(shares[2] / sum)}}};
        MeshTools3D::blendVertex(mesh, parts, position);
        return added;
    }

    // The share along an edge counts from its lower vertex, so both triangles of the edge compute the same one.
    const auto [from, to] = std::minmax(triangle[(smallest + 1) % 3], triangle[(smallest + 2) % 3]);
    const math::DVec3 start = math::DVec3::fromVec3(mesh.positions[from]);
    const math::DVec3 along = math::DVec3::fromVec3(mesh.positions[to]) - start;
    const auto amount = static_cast<float>(std::clamp(dot(point - start, along) / dot(along, along), 0.0, 1.0));
    const std::array<std::pair<std::uint32_t, float>, 2> parts{{{from, 1.0F - amount}, {to, amount}}};
    MeshTools3D::blendVertex(mesh, parts, position);
    return added;
}

void MeshBooleans3D::appendPoint(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        static_cast<Result*>(user)->points.push_back(Boolean3DClient::Point::fromC(*static_cast<const HaylenProcedural3DBoolean3DPoint*>(item)).position);
    });
    // clang-format on
}

void MeshBooleans3D::appendFace(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        static_cast<Result*>(user)->faces.push_back(Boolean3DClient::Face::fromC(*static_cast<const HaylenProcedural3DBoolean3DFace*>(item)));
    });
    // clang-format on
}

double MeshBooleans3D::dot(math::DVec3 lhs, math::DVec3 rhs) noexcept {
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

math::DVec3 MeshBooleans3D::cross(math::DVec3 lhs, math::DVec3 rhs) noexcept {
    return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z, lhs.x * rhs.y - lhs.y * rhs.x};
}

} // namespace haylen::graphics3d
