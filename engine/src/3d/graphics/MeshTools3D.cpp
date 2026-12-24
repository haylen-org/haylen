#include "haylen/3d/graphics/MeshTools3D.hpp"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <map>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <unordered_map>

#include <meshoptimizer.h>
#include <xatlas.h>

#include "3d/graphics/LightmapSeams3D.hpp"
#include "3d/graphics/MeshTopology3D.hpp"
#include "3d/graphics/NormalTurn3D.hpp"
#include "3d/graphics/VertexCodec3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::graphics3d {

void MeshTools3D::checkCount(std::size_t vertices, const char* what) {
    if (vertices > kMaxVertices) {
        throw std::invalid_argument(std::format("The {} would make {} vertices, past the most of {} that a mesh tool makes.", what, vertices, kMaxVertices));
    }
}

bool MeshTools3D::anyHas(std::span<const PlacedMesh> meshes, MeshData3D::Semantic semantic) noexcept {
    for (const PlacedMesh& placed : meshes) {
        if (placed.mesh->has(semantic)) {
            return true;
        }
    }
    return false;
}

std::vector<std::uint32_t> MeshTools3D::getIndices(const MeshData3D& mesh) {
    if (!mesh.indices.empty()) {
        return mesh.indices;
    }

    std::vector<std::uint32_t> indices(mesh.positions.size());
    std::iota(indices.begin(), indices.end(), 0U);
    return indices;
}

// The ranges of the first level and of every level of detail, once each, which the tools that reorder triangles keep whole.
std::vector<MeshData3D::Submesh> MeshTools3D::getRanges(const MeshData3D& mesh) {
    std::vector<MeshData3D::Submesh> ranges = mesh.getSubmeshes();
    for (const MeshData3D::Lod& lod : mesh.lods) {
        ranges.insert(ranges.end(), lod.submeshes.begin(), lod.submeshes.end());
    }

    std::ranges::sort(ranges, {}, [](const MeshData3D::Submesh& range) { return std::pair(range.firstIndex, range.indexCount); });
    const auto [first, last] = std::ranges::unique(ranges, [](const MeshData3D::Submesh& lhs, const MeshData3D::Submesh& rhs) { return lhs.firstIndex == rhs.firstIndex && lhs.indexCount == rhs.indexCount; });
    ranges.erase(first, last);

    for (std::size_t range = 1; range < ranges.size(); ++range) {
        if (ranges[range].firstIndex < ranges[range - 1].firstIndex + ranges[range - 1].indexCount) {
            throw std::invalid_argument("The submeshes of a mesh overlap, so its triangles cannot be reordered. Give each submesh and level of detail a range of indices of its own.");
        }
    }
    return ranges;
}

void MeshTools3D::copyVertex(const MeshData3D& from, std::uint32_t vertex, MeshData3D& to) {
    // clang-format off
    const auto copy = [vertex](const auto& source, auto& target) {
        if (!source.empty()) {
            target.push_back(source[vertex]);
        }
    };
    // clang-format on

    copy(from.positions, to.positions);
    copy(from.normals, to.normals);
    copy(from.tangents, to.tangents);
    copy(from.uv0, to.uv0);
    copy(from.uv1, to.uv1);
    copy(from.colors, to.colors);
    copy(from.joints, to.joints);
    copy(from.weights, to.weights);
    copy(from.barycentrics, to.barycentrics);
    for (std::size_t target = 0; target < from.morphTargets.size(); ++target) {
        copy(from.morphTargets[target].positions, to.morphTargets[target].positions);
        copy(from.morphTargets[target].normals, to.morphTargets[target].normals);
        copy(from.morphTargets[target].tangents, to.morphTargets[target].tangents);
    }
}

void MeshTools3D::blendVertex(MeshData3D& mesh, std::span<const std::pair<std::uint32_t, float>> parts, math::Vec3 position) {
    // clang-format off
    const auto blend = [parts](auto& values) {
        if (values.empty()) {
            return;
        }
        auto sum = values[parts.front().first] * 0.0F;
        for (const auto& [vertex, weight] : parts) {
            sum = sum + values[vertex] * weight;
        }
        values.push_back(sum);
    };
    // clang-format on

    const auto heaviest = std::ranges::max_element(parts, {}, &std::pair<std::uint32_t, float>::second)->first;
    mesh.positions.push_back(position);
    blend(mesh.normals);
    if (!mesh.normals.empty()) {
        mesh.normals.back() = mesh.normals.back().isZero() ? mesh.normals[heaviest] : mesh.normals.back().getNormalized();
    }

    if (!mesh.tangents.empty()) {
        math::Vec3 direction{};
        for (const auto& [vertex, weight] : parts) {
            direction = direction + mesh.tangents[vertex].getXyz() * weight;
        }
        const math::Vec4 source = mesh.tangents[heaviest];
        direction = direction.isZero() ? source.getXyz() : direction.getNormalized();
        mesh.tangents.push_back(math::Vec4::fromVec3(direction, source.w));
    }

    blend(mesh.uv0);
    blend(mesh.uv1);
    if (!mesh.colors.empty()) {
        math::Color sum{0.0F, 0.0F, 0.0F, 0.0F};
        for (const auto& [vertex, weight] : parts) {
            const math::Color color = mesh.colors[vertex];
            sum = {sum.r + color.r * weight, sum.g + color.g * weight, sum.b + color.b * weight, sum.a + color.a * weight};
        }
        mesh.colors.push_back(sum);
    }

    if (!mesh.joints.empty()) {
        mesh.joints.push_back(mesh.joints[heaviest]);
        mesh.weights.push_back(mesh.weights[heaviest]);
    }

    for (MeshData3D::MorphTarget& target : mesh.morphTargets) {
        blend(target.positions);
        blend(target.normals);
        blend(target.tangents);
    }
}

MeshData3D MeshTools3D::gather(const MeshData3D& mesh, std::span<const std::uint32_t> vertices) {
    MeshData3D result{};
    result.morphTargets.resize(mesh.morphTargets.size());
    for (std::size_t target = 0; target < mesh.morphTargets.size(); ++target) {
        result.morphTargets[target].name = mesh.morphTargets[target].name;
    }

    result.positions.reserve(vertices.size());
    for (const std::uint32_t vertex : vertices) {
        copyVertex(mesh, vertex, result);
    }
    return result;
}

bool MeshTools3D::attributesMatch(const MeshData3D& mesh, std::uint32_t lhs, std::uint32_t rhs, float tolerance) noexcept {
    // clang-format off
    const auto near = [tolerance](const auto& values, std::uint32_t first, std::uint32_t second) {
        if (values.empty()) {
            return true;
        }
        const auto difference = values[first] - values[second];
        return difference.getLengthSquared() <= tolerance * tolerance;
    };
    // clang-format on

    if (!near(mesh.normals, lhs, rhs) || !near(mesh.tangents, lhs, rhs) || !near(mesh.uv0, lhs, rhs) || !near(mesh.uv1, lhs, rhs) || !near(mesh.weights, lhs, rhs) || !near(mesh.barycentrics, lhs, rhs)) {
        return false;
    }

    if (!mesh.colors.empty()) {
        const math::Color first = mesh.colors[lhs];
        const math::Color second = mesh.colors[rhs];
        const math::Vec4 difference{first.r - second.r, first.g - second.g, first.b - second.b, first.a - second.a};
        if (difference.getLengthSquared() > tolerance * tolerance) {
            return false;
        }
    }

    if (!mesh.joints.empty() && mesh.joints[lhs] != mesh.joints[rhs]) {
        return false;
    }

    for (const MeshData3D::MorphTarget& target : mesh.morphTargets) {
        if (!near(target.positions, lhs, rhs) || !near(target.normals, lhs, rhs) || !near(target.tangents, lhs, rhs)) {
            return false;
        }
    }
    return true;
}

MeshData3D MeshTools3D::merge(std::span<const MeshData3D> meshes, std::span<const math::Mat4> transforms) {
    if (transforms.size() > meshes.size()) {
        throw std::invalid_argument(std::format("Merging takes at most one transform for each mesh, but it has {} transforms for {} meshes.", transforms.size(), meshes.size()));
    }

    std::vector<PlacedMesh> placed;
    placed.reserve(meshes.size());
    for (std::size_t index = 0; index < meshes.size(); ++index) {
        placed.push_back({.mesh = &meshes[index], .transform = index < transforms.size() ? transforms[index] : math::Mat4::identity()});
    }

    return merge(placed);
}

MeshTools3D::MergedSlots MeshTools3D::placeSlots(std::span<const PlacedMesh> meshes) {
    MergedSlots placed;
    std::uint64_t next = 0;
    for (std::size_t place = 0; place < meshes.size(); ++place) {
        const std::span<const std::uint32_t> given = meshes[place].slots;
        const std::vector<MeshData3D::Submesh> submeshes = meshes[place].mesh->getSubmeshes();
        const std::uint64_t count = std::uint64_t{std::ranges::max(submeshes, {}, &MeshData3D::Submesh::material).material} + 1;
        if (!given.empty() && given.size() != count) {
            throw std::invalid_argument(std::format("The part {} of a merge, counted from 1, has {} material slots, but its list of slots holds {}. Give it one slot of the merged mesh for each of them, or no list.", place + 1, count, given.size()));
        }

        // The slots after the last one of a part count in 32 bits too.
        const std::uint64_t end = given.empty() ? next + count : std::uint64_t{std::ranges::max(given)} + 1;
        if (end > std::numeric_limits<std::uint32_t>::max()) {
            throw std::invalid_argument(std::format("The part {} of a merge, counted from 1, takes a material slot past the {} that a mesh has. Give it lower slots.", place + 1, std::numeric_limits<std::uint32_t>::max()));
        }

        for (const MeshData3D::Submesh& submesh : submeshes) {
            if (submesh.indexCount == 0) {
                continue;
            }

            const std::uint32_t slot = given.empty() ? static_cast<std::uint32_t>(next) + submesh.material : given[submesh.material];
            placed.slots.push_back(slot);
            placed.submeshes[slot].indexCount += submesh.indexCount;
            placed.indexCount += submesh.indexCount;
        }

        next = std::max(next, end);
    }

    if (placed.indexCount > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument(std::format("The merge would make {} indices, past the most of {} that a mesh takes.", placed.indexCount, std::numeric_limits<std::uint32_t>::max()));
    }

    std::uint32_t first = 0;
    for (auto& [slot, submesh] : placed.submeshes) {
        submesh.material = slot;
        submesh.firstIndex = first;
        first += submesh.indexCount;
    }

    return placed;
}

// Places that name one mesh after another check it once.
MeshData3D MeshTools3D::merge(std::span<const PlacedMesh> meshes) {
    if (meshes.empty()) {
        throw std::invalid_argument("Merging needs one mesh or more.");
    }

    std::size_t vertexCount = 0;
    const MeshData3D* checked = nullptr;
    for (const PlacedMesh& placed : meshes) {
        if (placed.mesh == nullptr) {
            throw std::invalid_argument("Merging needs a mesh in every place.");
        }

        const MeshData3D& mesh = *placed.mesh;
        if (&mesh != checked) {
            mesh.validate();
            checked = &mesh;
        }

        vertexCount += mesh.getVertexCount();
        if (mesh.joints.empty() != meshes.front().mesh->joints.empty()) {
            throw std::invalid_argument("Merging needs every mesh to have joints and weights, or none of them, since a skin cannot join a mesh without one.");
        }
    }
    checkCount(vertexCount, "merge");

    const MergedSlots merged = placeSlots(meshes);
    MeshData3D result{};
    result.indices.resize(merged.indexCount);
    std::map<std::uint32_t, std::size_t> ends;
    for (const auto& [slot, submesh] : merged.submeshes) {
        result.submeshes.push_back(submesh);
        ends.emplace(slot, submesh.firstIndex);
    }

    const bool normals = anyHas(meshes, MeshData3D::Semantic::Normal);
    const bool tangents = anyHas(meshes, MeshData3D::Semantic::Tangent);
    const bool uv0 = anyHas(meshes, MeshData3D::Semantic::Uv0);
    const bool uv1 = anyHas(meshes, MeshData3D::Semantic::Uv1);
    const bool colors = anyHas(meshes, MeshData3D::Semantic::Color);
    const bool barycentrics = anyHas(meshes, MeshData3D::Semantic::Barycentric);
    std::size_t joined = 0;
    for (const PlacedMesh& placed : meshes) {
        const MeshData3D& mesh = *placed.mesh;
        const math::Mat4& transform = placed.transform;
        const math::Mat3 normalMatrix = NormalTurn3D::of(transform);
        const bool mirrored = transform.getDeterminant() < 0.0F;
        const auto base = static_cast<std::uint32_t>(result.positions.size());
        const std::size_t count = mesh.getVertexCount();

        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            result.positions.push_back(transform.apply(mesh.positions[vertex]));
            if (normals) {
                const math::Vec3 normal = mesh.normals.empty() ? math::Vec3::up() : mesh.normals[vertex];
                const math::Vec3 turned = normalMatrix * normal;
                result.normals.push_back(turned.isZero() ? turned : turned.getNormalized());
            }
            if (tangents) {
                const math::Vec4 tangent = mesh.tangents.empty() ? math::Vec4{1.0F, 0.0F, 0.0F, 1.0F} : mesh.tangents[vertex];
                const math::Vec3 turned = transform.applyVector(tangent.getXyz());
                result.tangents.push_back(math::Vec4::fromVec3(turned.isZero() ? turned : turned.getNormalized(), mirrored ? -tangent.w : tangent.w));
            }
            if (uv0) {
                result.uv0.push_back(mesh.uv0.empty() ? math::Vec2{} : mesh.uv0[vertex]);
            }
            if (uv1) {
                result.uv1.push_back(mesh.uv1.empty() ? math::Vec2{} : mesh.uv1[vertex]);
            }
            if (colors) {
                result.colors.push_back(mesh.colors.empty() ? math::Color{} : mesh.colors[vertex]);
            }
            if (barycentrics) {
                result.barycentrics.push_back(mesh.barycentrics.empty() ? math::Vec3{1.0F, 1.0F, 1.0F} : mesh.barycentrics[vertex]);
            }
            if (!mesh.joints.empty()) {
                result.joints.push_back(mesh.joints[vertex]);
                result.weights.push_back(mesh.weights[vertex]);
            }
        }

        for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
            if (submesh.indexCount == 0) {
                continue;
            }

            std::size_t& end = ends.at(merged.slots[joined++]);
            for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
                const std::uint32_t a = base + mesh.getCorner(submesh.firstIndex + corner);
                const std::uint32_t b = base + mesh.getCorner(submesh.firstIndex + corner + 1);
                const std::uint32_t c = base + mesh.getCorner(submesh.firstIndex + corner + 2);
                result.indices[end++] = a;
                result.indices[end++] = mirrored ? c : b;
                result.indices[end++] = mirrored ? b : c;
            }
        }
    }

    result.recomputeBounds();
    return result;
}

MeshData3D MeshTools3D::weld(const MeshData3D& mesh, const WeldOptions& options) {
    mesh.validate();
    if (!(std::isfinite(options.tolerance) && options.tolerance >= 0.0F)) {
        throw std::invalid_argument("The tolerance of a weld must be a finite number of 0 or more.");
    }
    if (!(std::isfinite(options.attributeTolerance) && options.attributeTolerance >= 0.0F)) {
        throw std::invalid_argument("The attribute tolerance of a weld must be a finite number of 0 or more.");
    }

    // Each vertex looks for an earlier vertex to join in the cells of a grid around it. The cells are as wide as the tolerance, or a millionth of the farthest coordinate for a smaller one, so the place of every cell is a number that an integer holds.
    float farthest = 0.0F;
    for (const math::Vec3 position : mesh.positions) {
        farthest = std::max({farthest, std::abs(position.x), std::abs(position.y), std::abs(position.z)});
    }
    const float cell = std::max({options.tolerance, farthest * 1e-6F, std::numeric_limits<float>::min()});
    // clang-format off
    const auto cellOf = [cell](math::Vec3 position) {
        return std::array<std::int64_t, 3>{static_cast<std::int64_t>(std::floor(position.x / cell)), static_cast<std::int64_t>(std::floor(position.y / cell)), static_cast<std::int64_t>(std::floor(position.z / cell))};
    };
    const auto keyOf = [](const std::array<std::int64_t, 3>& place) {
        return static_cast<std::uint64_t>(place[0]) * 73856093ULL ^ static_cast<std::uint64_t>(place[1]) * 19349663ULL ^ static_cast<std::uint64_t>(place[2]) * 83492791ULL;
    };
    // clang-format on

    const std::size_t count = mesh.getVertexCount();
    std::unordered_multimap<std::uint64_t, std::uint32_t> grid{};
    grid.reserve(count);
    std::vector<std::uint32_t> remap(count);
    std::vector<std::uint32_t> kept{};
    for (std::uint32_t vertex = 0; vertex < count; ++vertex) {
        const math::Vec3 position = mesh.positions[vertex];
        const std::array<std::int64_t, 3> place = cellOf(position);
        std::optional<std::uint32_t> match{};
        for (std::int64_t x = -1; x <= 1 && !match; ++x) {
            for (std::int64_t y = -1; y <= 1 && !match; ++y) {
                for (std::int64_t z = -1; z <= 1 && !match; ++z) {
                    const auto [first, last] = grid.equal_range(keyOf({place[0] + x, place[1] + y, place[2] + z}));
                    for (auto entry = first; entry != last; ++entry) {
                        const std::uint32_t other = entry->second;
                        const bool close = math::Vec3::distanceSquared(mesh.positions[other], position) <= options.tolerance * options.tolerance;
                        if (close && attributesMatch(mesh, other, vertex, options.attributeTolerance)) {
                            match = other;
                            break;
                        }
                    }
                }
            }
        }

        if (match) {
            remap[vertex] = remap[*match];
            continue;
        }

        remap[vertex] = static_cast<std::uint32_t>(kept.size());
        kept.push_back(vertex);
        grid.emplace(keyOf(place), vertex);
    }

    MeshData3D result = gather(mesh, kept);
    result.indices.reserve(mesh.getIndexCount());
    for (std::size_t corner = 0; corner < mesh.getIndexCount(); ++corner) {
        result.indices.push_back(remap[mesh.getCorner(corner)]);
    }
    result.submeshes = mesh.submeshes;
    result.lods = mesh.lods;
    result.removeDegenerateTriangles();
    if (!result.positions.empty()) {
        result.recomputeBounds();
    }
    return result;
}

MeshData3D MeshTools3D::deindex(const MeshData3D& mesh) {
    mesh.validate();
    const std::vector<std::uint32_t> corners = getIndices(mesh);
    checkCount(corners.size(), "deindexed mesh");

    MeshData3D result = gather(mesh, corners);
    result.submeshes = mesh.submeshes;
    result.lods = mesh.lods;
    result.recomputeBounds();
    return result;
}

// Writes every attribute and morph target of each vertex into bytes of one size, so vertices compare by their bytes.
std::vector<std::byte> MeshTools3D::packVertices(const MeshData3D& mesh, std::size_t& stride) {
    const std::size_t count = mesh.getVertexCount();
    std::vector<std::span<const std::byte>> columns{};
    // clang-format off
    const auto add = [&columns](const auto& values) {
        if (!values.empty()) {
            columns.push_back(std::as_bytes(std::span(values)));
        }
    };
    // clang-format on

    add(mesh.positions);
    add(mesh.normals);
    add(mesh.tangents);
    add(mesh.uv0);
    add(mesh.uv1);
    add(mesh.colors);
    add(mesh.joints);
    add(mesh.weights);
    add(mesh.barycentrics);
    for (const MeshData3D::MorphTarget& target : mesh.morphTargets) {
        add(target.positions);
        add(target.normals);
        add(target.tangents);
    }

    stride = 0;
    for (const std::span<const std::byte> column : columns) {
        stride += column.size() / count;
    }

    std::vector<std::byte> bytes(stride * count);
    std::size_t offset = 0;
    for (const std::span<const std::byte> column : columns) {
        const std::size_t size = column.size() / count;
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            std::memcpy(bytes.data() + vertex * stride + offset, column.data() + vertex * size, size);
        }
        offset += size;
    }
    return bytes;
}

MeshData3D MeshTools3D::reindex(const MeshData3D& mesh) {
    mesh.validate();
    const std::vector<std::uint32_t> corners = getIndices(mesh);
    std::size_t stride = 0;
    const std::vector<std::byte> bytes = packVertices(mesh, stride);

    std::vector<std::uint32_t> remap(mesh.getVertexCount());
    const std::size_t unique = meshopt_generateVertexRemap(remap.data(), corners.data(), corners.size(), bytes.data(), mesh.getVertexCount(), stride);

    std::vector<std::uint32_t> kept(unique);
    for (std::uint32_t vertex = 0; vertex < remap.size(); ++vertex) {
        if (remap[vertex] != std::numeric_limits<std::uint32_t>::max()) {
            kept[remap[vertex]] = vertex;
        }
    }

    MeshData3D result = gather(mesh, kept);
    result.indices.resize(corners.size());
    meshopt_remapIndexBuffer(result.indices.data(), corners.data(), corners.size(), remap.data());
    result.submeshes = mesh.submeshes;
    result.lods = mesh.lods;
    result.recomputeBounds();
    return result;
}

std::vector<MeshData3D> MeshTools3D::splitSubmeshes(const MeshData3D& mesh) {
    mesh.validate();
    std::vector<MeshData3D> parts{};
    std::vector<std::uint32_t> remap(mesh.getVertexCount(), std::numeric_limits<std::uint32_t>::max());
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        std::vector<std::uint32_t> kept{};
        std::vector<std::uint32_t> indices{};
        indices.reserve(submesh.indexCount);
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            const std::uint32_t vertex = mesh.getCorner(submesh.firstIndex + corner);
            if (remap[vertex] == std::numeric_limits<std::uint32_t>::max()) {
                remap[vertex] = static_cast<std::uint32_t>(kept.size());
                kept.push_back(vertex);
            }
            indices.push_back(remap[vertex]);
        }

        MeshData3D part = gather(mesh, kept);
        part.indices = std::move(indices);
        part.submeshes.push_back({0, submesh.indexCount, submesh.material});
        if (!kept.empty()) {
            part.recomputeBounds();
        }
        parts.push_back(std::move(part));
        for (const std::uint32_t vertex : kept) {
            remap[vertex] = std::numeric_limits<std::uint32_t>::max();
        }
    }
    return parts;
}

// Each vertex leads to another one of its part until the one that leads to itself, which stands for the part. The walk shortens the way for the next one.
std::uint32_t MeshTools3D::findPart(std::span<std::uint32_t> parents, std::uint32_t vertex) noexcept {
    while (parents[vertex] != vertex) {
        parents[vertex] = parents[parents[vertex]];
        vertex = parents[vertex];
    }
    return vertex;
}

std::vector<MeshData3D> MeshTools3D::separate(const MeshData3D& mesh) {
    mesh.validate();
    constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
    const std::vector<MeshData3D::Submesh> submeshes = mesh.getSubmeshes();

    // The vertices of one position start as one part, and every triangle joins the parts of its corners.
    std::vector<std::uint32_t> parents(mesh.getVertexCount());
    meshopt_generatePositionRemap(parents.data(), &mesh.positions.front().x, parents.size(), sizeof(math::Vec3));
    for (const MeshData3D::Submesh& submesh : submeshes) {
        for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
            const std::uint32_t first = findPart(parents, mesh.getCorner(submesh.firstIndex + corner));
            const std::uint32_t second = findPart(parents, mesh.getCorner(submesh.firstIndex + corner + 1));
            parents[std::max(first, second)] = std::min(first, second);
            const std::uint32_t third = findPart(parents, mesh.getCorner(submesh.firstIndex + corner + 2));
            const std::uint32_t joined = std::min(first, second);
            parents[std::max(joined, third)] = std::min(joined, third);
        }
    }

    struct Part {
        std::vector<std::uint32_t> vertices{};
        std::vector<std::uint32_t> indices{};
        std::vector<MeshData3D::Submesh> submeshes{};
        std::size_t lastSubmesh = 0;
    };

    std::vector<Part> parts{};
    std::vector<std::uint32_t> partOf(mesh.getVertexCount(), kNone);
    std::vector<std::uint32_t> remap(mesh.getVertexCount(), kNone);
    for (std::size_t place = 0; place < submeshes.size(); ++place) {
        const MeshData3D::Submesh& submesh = submeshes[place];
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            const std::uint32_t vertex = mesh.getCorner(submesh.firstIndex + corner);
            std::uint32_t& number = partOf[findPart(parents, vertex)];
            if (number == kNone) {
                number = static_cast<std::uint32_t>(parts.size());
                parts.emplace_back();
            }

            Part& part = parts[number];
            if (part.submeshes.empty() || part.lastSubmesh != place) {
                part.submeshes.push_back({static_cast<std::uint32_t>(part.indices.size()), 0, submesh.material});
                part.lastSubmesh = place;
            }
            if (remap[vertex] == kNone) {
                remap[vertex] = static_cast<std::uint32_t>(part.vertices.size());
                part.vertices.push_back(vertex);
            }
            part.indices.push_back(remap[vertex]);
            ++part.submeshes.back().indexCount;
        }
    }

    std::vector<MeshData3D> meshes{};
    meshes.reserve(parts.size());
    for (Part& part : parts) {
        MeshData3D& made = meshes.emplace_back(gather(mesh, part.vertices));
        made.indices = std::move(part.indices);
        made.submeshes = std::move(part.submeshes);
        made.recomputeBounds();
        part = {};
    }
    return meshes;
}

std::vector<std::uint32_t> MeshTools3D::stripToList(std::span<const std::uint32_t> strip) {
    if (strip.size() < 3) {
        throw std::invalid_argument(std::format("A strip of triangles needs 3 indices or more, but it has {}.", strip.size()));
    }

    std::vector<std::uint32_t> list{};
    list.reserve((strip.size() - 2) * 3);
    for (std::size_t corner = 0; corner + 2 < strip.size(); ++corner) {
        const std::uint32_t a = strip[corner];
        const std::uint32_t b = strip[corner + 1];
        const std::uint32_t c = strip[corner + 2];
        if (a == b || b == c || a == c) {
            continue;
        }

        // Every second triangle of a strip runs the other way, so it swaps its first two corners to face as the first one does.
        if (corner % 2 == 0) {
            list.insert(list.end(), {a, b, c});
        } else {
            list.insert(list.end(), {b, a, c});
        }
    }
    return list;
}

MeshTools3D::Interleaved MeshTools3D::interleave(const MeshData3D& mesh, std::span<const InterleavedAttribute> attributes) {
    mesh.validateVertices();
    if (attributes.empty()) {
        throw std::invalid_argument("Interleaving needs one attribute or more.");
    }

    Interleaved result{};
    for (const auto& [semantic, format] : attributes) {
        const std::string_view name = core::EnumNames<MeshData3D::Semantic>::name(semantic);
        if (!mesh.has(semantic)) {
            throw std::invalid_argument(std::format("The mesh has no attribute \"{}\" to interleave.", name));
        }
        if (std::ranges::any_of(result.streams, [semantic](const MeshData3D::VertexStream& stream) { return stream.semantic == semantic; })) {
            throw std::invalid_argument(std::format("The attribute \"{}\" is named twice to interleave.", name));
        }
        result.streams.push_back({.semantic = semantic, .offset = result.stride, .format = format});
        result.stride += MeshData3D::getValueSize(semantic, format);
    }

    const std::size_t count = mesh.getVertexCount();
    result.bytes.resize(result.stride * count);
    for (const MeshData3D::VertexStream& stream : result.streams) {
        const VertexCodec3D::Range range = VertexCodec3D::getRange(stream.semantic, stream.format);
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            const std::array<float, 4> value = mesh.getValue(stream.semantic, vertex);
            for (std::size_t place = 0; place < MeshData3D::getComponentCount(stream.semantic); ++place) {
                if (value[place] < range.least || value[place] > range.most) {
                    throw std::invalid_argument(std::format("The attribute \"{}\" of the mesh holds {} at vertex {}, but the format \"{}\" holds only numbers from {} to {}.", core::EnumNames<MeshData3D::Semantic>::name(stream.semantic), value[place], vertex + 1, core::EnumNames<MeshData3D::Format>::name(stream.format), range.least, range.most));
                }
            }

            VertexCodec3D::write(stream.semantic, stream.format, value, result.bytes.data() + vertex * result.stride + stream.offset);
        }
    }
    return result;
}

MeshTools3D::Simplified MeshTools3D::simplify(const MeshData3D& mesh, const SimplifyOptions& options) {
    mesh.validate();
    if (!(options.ratio >= 0.0F && options.ratio <= 1.0F)) {
        throw std::invalid_argument("The ratio of a simplification must be from 0 to 1.");
    }
    if (!(std::isfinite(options.maxError) && options.maxError >= 0.0F)) {
        throw std::invalid_argument("The error of a simplification must be a finite number of 0 or more.");
    }

    unsigned int flags = options.lockBorder ? static_cast<unsigned int>(meshopt_SimplifyLockBorder) : 0U;
    flags |= options.absoluteError ? static_cast<unsigned int>(meshopt_SimplifyErrorAbsolute) : 0U;
    const auto* positions = reinterpret_cast<const float*>(mesh.positions.data());
    const std::vector<std::uint32_t> corners = getIndices(mesh);

    // Each submesh simplifies alone, so no triangle moves to another material.
    Simplified result{};
    std::vector<std::uint32_t> indices{};
    std::vector<MeshData3D::Submesh> submeshes{};
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        const std::uint32_t* source = corners.data() + submesh.firstIndex;
        const std::size_t target = static_cast<std::size_t>(static_cast<float>(submesh.indexCount / 3) * options.ratio) * 3;
        std::vector<std::uint32_t> simplified(submesh.indexCount);
        float error = 0.0F;
        const std::size_t count = meshopt_simplify(simplified.data(), source, submesh.indexCount, positions, mesh.getVertexCount(), sizeof(math::Vec3), target, options.maxError, flags, &error);
        result.error = std::max(result.error, error);
        submeshes.push_back({static_cast<std::uint32_t>(indices.size()), static_cast<std::uint32_t>(count), submesh.material});
        indices.insert(indices.end(), simplified.begin(), simplified.begin() + static_cast<std::ptrdiff_t>(count));
    }

    // The simplified triangles keep only the vertices they name, in the order they first name them.
    std::vector<std::uint32_t> remap(mesh.getVertexCount(), std::numeric_limits<std::uint32_t>::max());
    std::vector<std::uint32_t> kept{};
    for (std::uint32_t& index : indices) {
        if (remap[index] == std::numeric_limits<std::uint32_t>::max()) {
            remap[index] = static_cast<std::uint32_t>(kept.size());
            kept.push_back(index);
        }
        index = remap[index];
    }

    if (kept.empty()) {
        throw std::invalid_argument("The simplification left no triangles. Ask for a larger ratio.");
    }

    result.mesh = gather(mesh, kept);
    result.mesh.indices = std::move(indices);
    result.mesh.barycentrics.clear();
    result.mesh.submeshes = std::move(submeshes);
    result.mesh.recomputeBounds();
    return result;
}

MeshData3D MeshTools3D::generateLods(const MeshData3D& mesh, const LodOptions& options) {
    mesh.validate();
    if (options.levels < 1 || options.levels > 8) {
        throw std::invalid_argument(std::format("A mesh takes 1 to 8 levels of detail, but {} were asked for.", options.levels));
    }
    if (!(options.ratio > 0.0F && options.ratio < 1.0F)) {
        throw std::invalid_argument("The ratio of the levels of detail must lie between 0 and 1.");
    }
    if (!(options.screenSize > 0.0F && options.screenSize < 1.0F)) {
        throw std::invalid_argument("The screen size of the first level of detail must lie between 0 and 1.");
    }
    if (!(std::isfinite(options.maxError) && options.maxError >= 0.0F)) {
        throw std::invalid_argument("The error of the levels of detail must be a finite number of 0 or more.");
    }

    MeshData3D result = mesh;
    result.indices = getIndices(mesh);
    result.submeshes = mesh.getSubmeshes();
    result.lods.clear();
    result.barycentrics.clear();
    const unsigned int flags = options.lockBorder ? static_cast<unsigned int>(meshopt_SimplifyLockBorder) : 0U;
    const auto* positions = reinterpret_cast<const float*>(mesh.positions.data());

    // Each level simplifies the level before it, so the levels nest and every level keeps the seams of the one before.
    std::vector<MeshData3D::Submesh> previous = result.submeshes;
    float screenSize = options.screenSize;
    for (int level = 0; level < options.levels; ++level) {
        MeshData3D::Lod lod{screenSize, {}};
        bool simpler = false;
        for (const MeshData3D::Submesh& submesh : previous) {
            const auto first = result.indices.begin() + static_cast<std::ptrdiff_t>(submesh.firstIndex);
            const std::vector<std::uint32_t> source(first, first + static_cast<std::ptrdiff_t>(submesh.indexCount));
            const std::size_t target = static_cast<std::size_t>(static_cast<float>(submesh.indexCount / 3) * options.ratio) * 3;
            std::vector<std::uint32_t> simplified(submesh.indexCount);
            const std::size_t count = meshopt_simplify(simplified.data(), source.data(), source.size(), positions, mesh.getVertexCount(), sizeof(math::Vec3), target, options.maxError, flags, nullptr);
            simpler = simpler || count < submesh.indexCount;
            lod.submeshes.push_back({static_cast<std::uint32_t>(result.indices.size()), static_cast<std::uint32_t>(count), submesh.material});
            result.indices.insert(result.indices.end(), simplified.begin(), simplified.begin() + static_cast<std::ptrdiff_t>(count));
        }

        if (!simpler) {
            result.indices.resize(lod.submeshes.front().firstIndex);
            break;
        }

        previous = lod.submeshes;
        result.lods.push_back(std::move(lod));
        screenSize *= 0.5F;
    }
    return result;
}

MeshData3D MeshTools3D::optimize(const MeshData3D& mesh) {
    mesh.validate();
    const std::vector<MeshData3D::Submesh> ranges = getRanges(mesh);
    std::vector<std::uint32_t> indices = getIndices(mesh);
    const auto* positions = reinterpret_cast<const float*>(mesh.positions.data());
    const std::size_t count = mesh.getVertexCount();

    std::vector<std::uint32_t> ordered{};
    for (const MeshData3D::Submesh& range : ranges) {
        const std::span<std::uint32_t> part(indices.data() + range.firstIndex, range.indexCount);
        ordered.resize(part.size());
        meshopt_optimizeVertexCache(ordered.data(), part.data(), part.size(), count);
        meshopt_optimizeOverdraw(part.data(), ordered.data(), part.size(), positions, count, sizeof(math::Vec3), 1.05F);
    }

    std::vector<std::uint32_t> remap(count);
    const std::size_t used = meshopt_optimizeVertexFetchRemap(remap.data(), indices.data(), indices.size(), count);
    std::vector<std::uint32_t> kept(used);
    for (std::uint32_t vertex = 0; vertex < count; ++vertex) {
        if (remap[vertex] != std::numeric_limits<std::uint32_t>::max()) {
            kept[remap[vertex]] = vertex;
        }
    }

    MeshData3D result = gather(mesh, kept);
    result.indices.resize(indices.size());
    meshopt_remapIndexBuffer(result.indices.data(), indices.data(), indices.size(), remap.data());
    result.submeshes = mesh.submeshes;
    result.lods = mesh.lods;
    result.recomputeBounds();
    return result;
}

MeshTools3D::Meshlets MeshTools3D::buildMeshlets(const MeshData3D& mesh, std::size_t maxVertices, std::size_t maxTriangles, float coneWeight) {
    mesh.validate();
    if (maxVertices <= 3 || maxVertices > 256 || maxTriangles < 1 || maxTriangles > 512) {
        throw std::invalid_argument(std::format("A meshlet takes 4 to 256 vertices and 1 to 512 triangles, but {} vertices and {} triangles were asked for.", maxVertices, maxTriangles));
    }
    if (!(coneWeight >= 0.0F && coneWeight <= 1.0F)) {
        throw std::invalid_argument("The cone weight of meshlets must be from 0 to 1.");
    }

    // The submeshes may lie in any order in the indices, with the levels of detail between them.
    std::vector<std::uint32_t> level{};
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            level.push_back(mesh.getCorner(submesh.firstIndex + corner));
        }
    }

    const auto* positions = reinterpret_cast<const float*>(mesh.positions.data());

    const std::size_t bound = meshopt_buildMeshletsBound(level.size(), maxVertices, maxTriangles);
    std::vector<meshopt_Meshlet> built(bound);
    Meshlets result{};
    result.vertices.resize(bound * maxVertices);
    result.triangles.resize(bound * maxTriangles * 3);
    const std::size_t count = meshopt_buildMeshlets(built.data(), result.vertices.data(), reinterpret_cast<unsigned char*>(result.triangles.data()), level.data(), level.size(), positions, mesh.getVertexCount(), sizeof(math::Vec3), maxVertices, maxTriangles, coneWeight);
    built.resize(count);

    result.meshlets.reserve(count);
    for (const meshopt_Meshlet& meshlet : built) {
        const meshopt_Bounds bounds = meshopt_computeMeshletBounds(&result.vertices[meshlet.vertex_offset], reinterpret_cast<const unsigned char*>(&result.triangles[meshlet.triangle_offset]), meshlet.triangle_count, positions, mesh.getVertexCount(), sizeof(math::Vec3));
        Meshlet entry{};
        entry.vertexOffset = meshlet.vertex_offset;
        entry.triangleOffset = meshlet.triangle_offset;
        entry.vertexCount = meshlet.vertex_count;
        entry.triangleCount = meshlet.triangle_count;
        entry.bounds = {{bounds.center[0], bounds.center[1], bounds.center[2]}, bounds.radius};
        entry.coneAxis = {bounds.cone_axis[0], bounds.cone_axis[1], bounds.cone_axis[2]};
        entry.coneCutoff = bounds.cone_cutoff;
        result.meshlets.push_back(entry);
    }

    if (!built.empty()) {
        const meshopt_Meshlet& tail = built.back();
        result.vertices.resize(tail.vertex_offset + tail.vertex_count);
        result.triangles.resize(tail.triangle_offset + static_cast<std::size_t>(tail.triangle_count) * 3);
    } else {
        result.vertices.clear();
        result.triangles.clear();
    }
    return result;
}

void MeshTools3D::refreshNormals(MeshData3D& mesh, bool tangents) {
    if (!mesh.normals.empty()) {
        mesh.generateNormals(math::Math::kPi);
    }
    if (tangents && !mesh.normals.empty() && !mesh.uv0.empty()) {
        mesh.generateTangents();
    }
    mesh.recomputeBounds();
}

MeshData3D MeshTools3D::subdivideOnce(const MeshData3D& mesh, Subdivision scheme) {
    // A triangle with two corners at one position, as the poles of many models hold, covers nothing and stays out, so its neighbors share their edge as if it were not there.
    std::vector<MeshData3D::Submesh> submeshes = mesh.getSubmeshes();
    std::vector<std::uint32_t> corners{};
    for (MeshData3D::Submesh& submesh : submeshes) {
        const auto firstCorner = static_cast<std::uint32_t>(corners.size());
        for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
            const std::uint32_t a = mesh.getCorner(submesh.firstIndex + corner);
            const std::uint32_t b = mesh.getCorner(submesh.firstIndex + corner + 1);
            const std::uint32_t c = mesh.getCorner(submesh.firstIndex + corner + 2);
            if (mesh.positions[a] != mesh.positions[b] && mesh.positions[b] != mesh.positions[c] && mesh.positions[c] != mesh.positions[a]) {
                corners.insert(corners.end(), {a, b, c});
            }
        }
        submesh.firstIndex = firstCorner;
        submesh.indexCount = static_cast<std::uint32_t>(corners.size()) - firstCorner;
    }

    if (corners.empty()) {
        throw std::invalid_argument("Every triangle of the mesh has two corners at one position, so there is no surface to subdivide.");
    }

    const MeshTopology3D topology(mesh, corners);
    const std::size_t triangleCount = topology.triangles.size();
    const std::size_t edgeCount = topology.edges.size();
    const bool loop = scheme == Subdivision::Loop;
    checkCount(mesh.getVertexCount() + 3 * triangleCount + (loop ? 0 : triangleCount) + edgeCount, "subdivision");

    // The face points of Catmull-Clark: the middle of each triangle.
    std::vector<math::Vec3> facePoints{};
    if (!loop) {
        facePoints.reserve(triangleCount);
        for (const std::array<std::uint32_t, 3>& triangle : topology.triangles) {
            facePoints.push_back((mesh.positions[triangle[0]] + mesh.positions[triangle[1]] + mesh.positions[triangle[2]]) * (1.0F / 3.0F));
        }
    }

    // The face points around each position, which the positions of Catmull-Clark move toward.
    std::vector<math::Vec3> faceSums(loop ? 0 : topology.positions.size());
    std::vector<float> faceCounts(loop ? 0 : topology.positions.size(), 0.0F);
    for (std::size_t triangle = 0; triangle < facePoints.size(); ++triangle) {
        const std::array<std::uint32_t, 3>& corners3 = topology.triangles[triangle];
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const std::uint32_t position = topology.positionIds[corners3[corner]];
            faceSums[position] = faceSums[position] + facePoints[triangle];
            faceCounts[position] += 1.0F;
        }
    }

    // Each position moves by the rule of its scheme, along its border when it lies on one.
    std::vector<math::Vec3> moved(topology.positions.size());
    for (std::uint32_t position = 0; position < topology.positions.size(); ++position) {
        const math::Vec3 point = topology.positions[position];
        const std::vector<std::uint32_t>& neighbors = topology.neighbors[position];
        const std::vector<std::uint32_t> border = topology.getBorderNeighbors(position);
        if (!border.empty() || neighbors.size() < 3) {
            moved[position] = border.size() == 2 ? point * 0.75F + (topology.positions[border[0]] + topology.positions[border[1]]) * 0.125F : point;
            continue;
        }

        const auto valence = static_cast<float>(neighbors.size());
        math::Vec3 around{};
        for (const std::uint32_t neighbor : neighbors) {
            around = around + topology.positions[neighbor];
        }

        if (loop) {
            const float beta = neighbors.size() == 3 ? 3.0F / 16.0F : 3.0F / (8.0F * valence);
            moved[position] = point * (1.0F - valence * beta) + around * beta;
            continue;
        }

        const math::Vec3 averageFace = faceSums[position] * (1.0F / faceCounts[position]);
        const math::Vec3 averageEdge = (point * valence + around) * (0.5F / valence);
        moved[position] = (averageFace + averageEdge * 2.0F + point * (valence - 3.0F)) * (1.0F / valence);
    }

    MeshData3D result = mesh;
    result.indices.clear();
    result.submeshes.clear();
    result.lods.clear();
    result.barycentrics.clear();
    for (std::uint32_t vertex = 0; vertex < result.positions.size(); ++vertex) {
        result.positions[vertex] = moved[topology.positionIds[vertex]];
    }

    // Each edge between two vertices takes one new vertex, which the triangles on both sides share, while a seam keeps a vertex on each side at the same position.
    std::unordered_map<std::uint64_t, std::uint32_t> edgeVertices{};
    // clang-format off
    const auto edgeVertex = [&](std::uint32_t a, std::uint32_t b) {
        const auto [found, added] = edgeVertices.try_emplace(MeshTopology3D::getEdgeKey(a, b), static_cast<std::uint32_t>(result.positions.size()));
        if (!added) {
            return found->second;
        }

        const std::uint32_t from = topology.positionIds[a];
        const std::uint32_t to = topology.positionIds[b];
        const MeshTopology3D::Edge& edge = topology.getEdge(from, to);
        const math::Vec3 middle = (topology.positions[from] + topology.positions[to]) * 0.5F;
        math::Vec3 position = middle;
        if (edge.count == 2 && loop) {
            const std::uint32_t left = topology.getOpposite(edge.triangles[0], from, to);
            const std::uint32_t right = topology.getOpposite(edge.triangles[1], from, to);
            position = middle * 0.75F + (topology.positions[left] + topology.positions[right]) * 0.125F;
        } else if (edge.count == 2) {
            position = (middle * 2.0F + facePoints[edge.triangles[0]] + facePoints[edge.triangles[1]]) * 0.25F;
        }

        const std::array<std::pair<std::uint32_t, float>, 2> parts{{{a, 0.5F}, {b, 0.5F}}};
        blendVertex(result, parts, position);
        return found->second;
    };
    // clang-format on

    std::size_t triangle = 0;
    for (const MeshData3D::Submesh& submesh : submeshes) {
        const auto firstIndex = static_cast<std::uint32_t>(result.indices.size());
        for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3, ++triangle) {
            const std::uint32_t a = topology.triangles[triangle][0];
            const std::uint32_t b = topology.triangles[triangle][1];
            const std::uint32_t c = topology.triangles[triangle][2];
            const std::uint32_t ab = edgeVertex(a, b);
            const std::uint32_t bc = edgeVertex(b, c);
            const std::uint32_t ca = edgeVertex(c, a);
            if (loop) {
                result.indices.insert(result.indices.end(), {a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca});
                continue;
            }

            const std::array<std::pair<std::uint32_t, float>, 3> parts{{{a, 1.0F / 3.0F}, {b, 1.0F / 3.0F}, {c, 1.0F / 3.0F}}};
            const auto face = static_cast<std::uint32_t>(result.positions.size());
            blendVertex(result, parts, facePoints[triangle]);
            result.indices.insert(result.indices.end(), {a, ab, face, a, face, ca, b, bc, face, b, face, ab, c, ca, face, c, face, bc});
        }
        result.submeshes.push_back({firstIndex, static_cast<std::uint32_t>(result.indices.size()) - firstIndex, submesh.material});
    }
    return result;
}

MeshData3D MeshTools3D::subdivide(const MeshData3D& mesh, Subdivision scheme, int iterations) {
    mesh.validate();
    if (iterations < 1 || iterations > 6) {
        throw std::invalid_argument(std::format("Subdivision takes 1 to 6 iterations, but {} were asked for.", iterations));
    }

    MeshData3D result = subdivideOnce(mesh, scheme);
    for (int iteration = 1; iteration < iterations; ++iteration) {
        result = subdivideOnce(result, scheme);
    }
    refreshNormals(result, !mesh.tangents.empty());
    return result;
}

MeshData3D MeshTools3D::tessellate(const MeshData3D& mesh, float maxEdgeLength) {
    mesh.validate();
    if (!(std::isfinite(maxEdgeLength) && maxEdgeLength > 0.0F)) {
        throw std::invalid_argument("The longest edge of a tessellation must be a finite number above 0.");
    }

    MeshData3D result = mesh;
    result.indices.clear();
    result.submeshes.clear();
    result.lods.clear();
    result.barycentrics.clear();
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        const auto firstIndex = static_cast<std::uint32_t>(result.indices.size());
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            result.indices.push_back(mesh.getCorner(submesh.firstIndex + corner));
        }
        result.submeshes.push_back({firstIndex, submesh.indexCount, submesh.material});
    }

    // Each pass splits every long edge at its middle, the same on both sides of the edge since only its length decides, until no edge is long.
    const float limit = maxEdgeLength * maxEdgeLength;
    std::unordered_map<std::uint64_t, std::uint32_t> middles{};
    std::vector<std::uint32_t> indices{};
    std::vector<MeshData3D::Submesh> submeshes{};
    bool split = true;
    while (split) {
        split = false;
        middles.clear();
        indices.clear();
        submeshes.clear();

        // clang-format off
        const auto middleOf = [&](std::uint32_t a, std::uint32_t b) -> std::optional<std::uint32_t> {
            if (math::Vec3::distanceSquared(result.positions[a], result.positions[b]) <= limit) {
                return std::nullopt;
            }
            const auto [found, added] = middles.try_emplace(MeshTopology3D::getEdgeKey(a, b), static_cast<std::uint32_t>(result.positions.size()));
            if (added) {
                checkCount(result.positions.size() + 1, "tessellation");
                const std::array<std::pair<std::uint32_t, float>, 2> parts{{{a, 0.5F}, {b, 0.5F}}};
                blendVertex(result, parts, (result.positions[a] + result.positions[b]) * 0.5F);
            }
            return found->second;
        };
        // clang-format on

        for (const MeshData3D::Submesh& submesh : result.submeshes) {
            const auto firstIndex = static_cast<std::uint32_t>(indices.size());
            for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
                std::array<std::uint32_t, 3> v{result.indices[submesh.firstIndex + corner], result.indices[submesh.firstIndex + corner + 1], result.indices[submesh.firstIndex + corner + 2]};
                std::array<std::optional<std::uint32_t>, 3> m{middleOf(v[0], v[1]), middleOf(v[1], v[2]), middleOf(v[2], v[0])};
                const auto splits = std::ranges::count_if(m, [](const std::optional<std::uint32_t>& middle) { return middle.has_value(); });
                split = split || splits > 0;

                // The corners turn so the split edges come first, which leaves one pattern for each count of splits.
                for (int turn = 0; turn < 3 && splits > 0 && splits < 3; ++turn) {
                    const bool ready = splits == 1 ? m[0].has_value() : !m[2].has_value();
                    if (ready) {
                        break;
                    }
                    std::ranges::rotate(v, v.begin() + 1);
                    std::ranges::rotate(m, m.begin() + 1);
                }

                if (splits == 0) {
                    indices.insert(indices.end(), {v[0], v[1], v[2]});
                } else if (splits == 1) {
                    indices.insert(indices.end(), {v[0], *m[0], v[2], *m[0], v[1], v[2]});
                } else if (splits == 2) {
                    indices.insert(indices.end(), {*m[0], v[1], *m[1], v[0], *m[0], *m[1], v[0], *m[1], v[2]});
                } else {
                    indices.insert(indices.end(), {v[0], *m[0], *m[2], *m[0], v[1], *m[1], *m[2], *m[1], v[2], *m[0], *m[1], *m[2]});
                }
            }
            submeshes.push_back({firstIndex, static_cast<std::uint32_t>(indices.size()) - firstIndex, submesh.material});
        }

        result.indices.swap(indices);
        result.submeshes.swap(submeshes);
    }

    result.recomputeBounds();
    return result;
}

// The sides of the triangles whose two faces meet within the angle, one bit for each side from a corner to the next. Each level of detail looks at its own triangles, since the levels lie over each other.
std::vector<std::uint8_t> MeshTools3D::findFlatEdges(const MeshData3D& mesh, float edgeAngle) {
    std::vector<std::uint8_t> flat(mesh.getIndexCount() / 3, 0);
    if (edgeAngle <= 0.0F) {
        return flat;
    }

    std::vector<std::vector<MeshData3D::Submesh>> levels{mesh.getSubmeshes()};
    for (const MeshData3D::Lod& lod : mesh.lods) {
        levels.push_back(lod.submeshes);
    }

    const float threshold = std::cos(edgeAngle);
    for (const std::vector<MeshData3D::Submesh>& level : levels) {
        std::vector<std::uint32_t> corners{};
        std::vector<std::uint32_t> places{};
        for (const MeshData3D::Submesh& submesh : level) {
            for (std::uint32_t corner = submesh.firstIndex; corner < submesh.firstIndex + submesh.indexCount; ++corner) {
                corners.push_back(mesh.getCorner(corner));
                places.push_back(corner / 3);
            }
        }

        const MeshTopology3D topology(mesh, corners);
        std::vector<math::Vec3> faces{};
        faces.reserve(topology.triangles.size());
        for (const std::array<std::uint32_t, 3>& triangle : topology.triangles) {
            const math::Vec3 from = mesh.positions[triangle[0]];
            const math::Vec3 face = math::Vec3::cross(mesh.positions[triangle[1]] - from, mesh.positions[triangle[2]] - from);
            faces.push_back(face.isZero() ? face : face.getNormalized());
        }

        for (std::size_t triangle = 0; triangle < topology.triangles.size(); ++triangle) {
            for (std::size_t side = 0; side < 3; ++side) {
                const std::uint32_t from = topology.positionIds[topology.triangles[triangle][side]];
                const std::uint32_t to = topology.positionIds[topology.triangles[triangle][(side + 1) % 3]];
                if (from == to) {
                    continue;
                }

                const MeshTopology3D::Edge& edge = topology.getEdge(from, to);
                if (edge.count == 2 && math::Vec3::dot(faces[edge.triangles[0]], faces[edge.triangles[1]]) > threshold) {
                    flat[places[triangle * 3]] |= static_cast<std::uint8_t>(1U << side);
                }
            }
        }
    }

    return flat;
}

// Each triangle takes the order of its three coordinates that splits the fewest vertices, since a vertex keeps one value for every triangle that agrees on it.
MeshTools3D::WithBarycentrics MeshTools3D::addBarycentrics(const MeshData3D& mesh, const BarycentricOptions& options) {
    mesh.validate();
    if (!math::AngleLimit::halfTurn().holds(options.edgeAngle)) {
        throw std::invalid_argument("The edge angle of the barycentric coordinates of a mesh must be an angle from 0 to pi radians.");
    }

    // The coordinate that is 1 at each corner of a triangle, in every order.
    static constexpr std::array<std::array<std::size_t, 3>, 6> kOrders{{{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {0, 2, 1}, {2, 1, 0}, {1, 0, 2}}};
    const std::vector<std::uint8_t> flat = findFlatEdges(mesh, options.edgeAngle);
    std::unordered_map<std::uint64_t, std::uint32_t> made{};
    made.reserve(mesh.getVertexCount());
    std::vector<bool> named(mesh.getVertexCount(), false);
    std::vector<std::uint32_t> indices{};
    indices.reserve(mesh.getIndexCount());
    std::vector<std::uint32_t> sources{};
    std::vector<math::Vec3> values{};
    for (std::size_t triangle = 0; triangle < flat.size(); ++triangle) {
        const std::array<std::uint32_t, 3> vertices{mesh.getCorner(triangle * 3), mesh.getCorner(triangle * 3 + 1), mesh.getCorner(triangle * 3 + 2)};
        std::array<std::uint32_t, 3> best{};
        int fewest = std::numeric_limits<int>::max();
        for (const std::array<std::size_t, 3>& order : kOrders) {
            const std::array<std::uint32_t, 3> bits = getCornerBits(order, flat[triangle]);
            int splits = 0;
            for (std::size_t corner = 0; corner < 3; ++corner) {
                splits += named[vertices[corner]] && !made.contains(getCornerKey(vertices[corner], bits[corner])) ? 1 : 0;
            }

            if (splits < fewest) {
                fewest = splits;
                best = bits;
            }
        }

        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto [found, added] = made.try_emplace(getCornerKey(vertices[corner], best[corner]), static_cast<std::uint32_t>(sources.size()));
            if (added) {
                named[vertices[corner]] = true;
                sources.push_back(vertices[corner]);
                values.push_back({static_cast<float>(best[corner] & 1U), static_cast<float>(best[corner] >> 1U & 1U), static_cast<float>(best[corner] >> 2U & 1U)});
            }

            indices.push_back(found->second);
        }
    }
    checkCount(sources.size(), "mesh with barycentric coordinates");

    WithBarycentrics result{.mesh = gather(mesh, sources), .sources = std::move(sources)};
    result.mesh.barycentrics = std::move(values);
    result.mesh.indices = std::move(indices);
    result.mesh.submeshes = mesh.submeshes;
    result.mesh.lods = mesh.lods;
    result.mesh.recomputeBounds();
    return result;
}

// The coordinates of the three corners of a triangle as bits. The coordinate of a corner is 0 along the side across from it, and 1 at every corner for a side that no line draws.
std::array<std::uint32_t, 3> MeshTools3D::getCornerBits(const std::array<std::size_t, 3>& order, std::uint8_t flatSides) noexcept {
    std::array<std::uint32_t, 3> bits{};
    for (std::size_t corner = 0; corner < 3; ++corner) {
        const std::uint32_t coordinate = 1U << order[corner];
        bits[corner] |= coordinate;
        const std::size_t next = (corner + 1) % 3;
        if ((flatSides >> next & 1U) != 0) {
            bits[next] |= coordinate;
            bits[(corner + 2) % 3] |= coordinate;
        }
    }

    return bits;
}

std::uint64_t MeshTools3D::getCornerKey(std::uint32_t vertex, std::uint32_t bits) noexcept {
    return static_cast<std::uint64_t>(vertex) << 3U | bits;
}

std::vector<MeshTools3D::Sample> MeshTools3D::samplePoints(const MeshData3D& mesh, const SampleOptions& options) {
    mesh.validate();
    if (options.count > kMaxVertices) {
        throw std::invalid_argument(std::format("Sampling takes at most {} points, but {} were asked for.", kMaxVertices, options.count));
    }
    if (!options.weights.empty() && options.weights.size() != mesh.getVertexCount()) {
        throw std::invalid_argument(std::format("Sampling takes one weight for each of the {} vertices, but it has {}.", mesh.getVertexCount(), options.weights.size()));
    }
    if (std::ranges::any_of(options.weights, [](float weight) { return !(std::isfinite(weight) && weight >= 0.0F); })) {
        throw std::invalid_argument("The weights of sampling must be finite numbers of 0 or more.");
    }

    std::vector<std::array<std::uint32_t, 3>> triangles{};
    std::vector<std::uint32_t> places{};
    std::vector<double> cumulative{};
    double total = 0.0;
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
            const std::array<std::uint32_t, 3> triangle{mesh.getCorner(submesh.firstIndex + corner), mesh.getCorner(submesh.firstIndex + corner + 1), mesh.getCorner(submesh.firstIndex + corner + 2)};
            const math::Vec3 a = mesh.positions[triangle[0]];
            const math::Vec3 b = mesh.positions[triangle[1]];
            const math::Vec3 c = mesh.positions[triangle[2]];
            double weight = 0.5 * static_cast<double>(math::Vec3::cross(b - a, c - a).getLength());
            if (!options.weights.empty()) {
                weight *= static_cast<double>(options.weights[triangle[0]] + options.weights[triangle[1]] + options.weights[triangle[2]]) / 3.0;
            }
            total += weight;
            triangles.push_back(triangle);
            places.push_back((submesh.firstIndex + corner) / 3);
            cumulative.push_back(total);
        }
    }

    if (!(total > 0.0)) {
        throw std::invalid_argument("Sampling needs a surface with area and weight to place points on.");
    }

    math::Random random(options.seed);
    std::vector<Sample> samples{};
    samples.reserve(options.count);
    for (std::size_t point = 0; point < options.count; ++point) {
        const double pick = static_cast<double>(random.nextFloat()) * total;
        const auto found = std::ranges::upper_bound(cumulative, pick);
        const auto triangle = static_cast<std::size_t>(std::min<std::ptrdiff_t>(found - cumulative.begin(), static_cast<std::ptrdiff_t>(triangles.size()) - 1));
        const std::array<std::uint32_t, 3>& corners = triangles[triangle];

        // The square root spreads the points evenly over the triangle instead of crowding its first corner.
        const float root = std::sqrt(random.nextFloat());
        const float second = random.nextFloat();
        const float u = 1.0F - root;
        const float v = root * (1.0F - second);
        const float w = root * second;

        Sample sample{};
        sample.triangle = places[triangle];
        sample.position = mesh.positions[corners[0]] * u + mesh.positions[corners[1]] * v + mesh.positions[corners[2]] * w;
        const math::Vec3 face = math::Vec3::cross(mesh.positions[corners[1]] - mesh.positions[corners[0]], mesh.positions[corners[2]] - mesh.positions[corners[0]]);
        const math::Vec3 normal = mesh.normals.empty() ? face : mesh.normals[corners[0]] * u + mesh.normals[corners[1]] * v + mesh.normals[corners[2]] * w;
        sample.normal = normal.isZero() ? face.getNormalized() : normal.getNormalized();
        if (!mesh.uv0.empty()) {
            sample.uv = mesh.uv0[corners[0]] * u + mesh.uv0[corners[1]] * v + mesh.uv0[corners[2]] * w;
        }
        samples.push_back(sample);
    }
    return samples;
}

MeshData3D MeshTools3D::convexHull(std::span<const math::Vec3> points) {
    if (points.size() < 4) {
        throw std::invalid_argument(std::format("A convex hull needs 4 points or more that do not lie on one plane, but it has {}.", points.size()));
    }
    if (std::ranges::any_of(points, [](math::Vec3 point) { return !point.isFinite(); })) {
        throw std::invalid_argument("The points of a convex hull must be finite.");
    }
    checkCount(points.size(), "convex hull");

    const auto [box, sphere] = MeshData3D::computeBounds(points);
    const float epsilon = std::max(sphere.radius, 1e-6F) * 1e-5F;

    // The first tetrahedron takes the two points farthest apart along x, the point farthest from their line and the point farthest from their plane.
    // clang-format off
    const auto farthest = [points](const auto& distance) {
        std::size_t best = 0;
        for (std::size_t point = 1; point < points.size(); ++point) {
            if (distance(points[point]) > distance(points[best])) {
                best = point;
            }
        }
        return best;
    };
    // clang-format on

    const std::size_t a = farthest([](math::Vec3 point) { return -point.x; });
    const std::size_t b = farthest([&](math::Vec3 point) { return math::Vec3::distanceSquared(point, points[a]); });
    const math::Vec3 line = points[b] - points[a];
    const std::size_t c = farthest([&](math::Vec3 point) { return math::Vec3::cross(line, point - points[a]).getLengthSquared(); });
    const math::Vec3 planeNormal = math::Vec3::cross(line, points[c] - points[a]);
    const std::size_t d = farthest([&](math::Vec3 point) { return std::abs(math::Vec3::dot(planeNormal, point - points[a])); });
    if (planeNormal.isZero() || std::abs(math::Vec3::dot(planeNormal.getNormalized(), points[d] - points[a])) <= epsilon) {
        throw std::invalid_argument("The points of a convex hull lie on one plane, so they wrap no solid.");
    }

    struct Face {
        std::array<std::uint32_t, 3> corners{};
        math::Vec3 normal{};
        float offset = 0.0F;
        bool alive = true;
    };

    const math::Vec3 inside = (points[a] + points[b] + points[c] + points[d]) * 0.25F;
    std::vector<Face> faces{};
    // clang-format off
    const auto addFace = [&](std::uint32_t first, std::uint32_t second, std::uint32_t third) {
        math::Vec3 normal = math::Vec3::cross(points[second] - points[first], points[third] - points[first]);
        if (math::Vec3::dot(normal, inside - points[first]) > 0.0F) {
            std::swap(second, third);
            normal = normal * -1.0F;
        }
        normal = normal.getNormalized();
        faces.push_back({{first, second, third}, normal, math::Vec3::dot(normal, points[first]), true});
    };
    // clang-format on

    const auto ia = static_cast<std::uint32_t>(a);
    const auto ib = static_cast<std::uint32_t>(b);
    const auto ic = static_cast<std::uint32_t>(c);
    const auto id = static_cast<std::uint32_t>(d);
    addFace(ia, ib, ic);
    addFace(ia, ib, id);
    addFace(ia, ic, id);
    addFace(ib, ic, id);

    // Each point outside the hull removes the faces it sees and joins the edges of the hole they leave.
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> seen{};
    for (std::uint32_t point = 0; point < points.size(); ++point) {
        seen.clear();
        bool outside = false;
        for (Face& face : faces) {
            if (!face.alive || math::Vec3::dot(face.normal, points[point]) - face.offset <= epsilon) {
                continue;
            }
            outside = true;
            face.alive = false;
            for (std::size_t side = 0; side < 3; ++side) {
                ++seen[{face.corners[side], face.corners[(side + 1) % 3]}];
            }
        }

        if (!outside) {
            continue;
        }

        for (const auto& [edge, count] : seen) {
            if (!seen.contains({edge.second, edge.first})) {
                const math::Vec3 normal = math::Vec3::cross(points[edge.second] - points[edge.first], points[point] - points[edge.first]);
                if (normal.isZero()) {
                    continue;
                }
                const math::Vec3 unit = normal.getNormalized();
                faces.push_back({{edge.first, edge.second, point}, unit, math::Vec3::dot(unit, points[edge.first]), true});
            }
        }
        std::erase_if(faces, [](const Face& face) { return !face.alive; });
    }

    MeshData3D result{};
    for (const Face& face : faces) {
        for (const std::uint32_t corner : face.corners) {
            result.positions.push_back(points[corner]);
            result.normals.push_back(face.normal);
        }
    }
    result.recomputeBounds();
    return result;
}

MeshData3D MeshTools3D::bend(const MeshData3D& mesh, const math::Spline3D& curve, const BendOptions& options) {
    mesh.validate();
    if (!std::isfinite(options.offset)) {
        throw std::invalid_argument("The offset of a bend must be finite.");
    }

    const float length = curve.getLength();
    const std::size_t frameCount = std::clamp<std::size_t>(static_cast<std::size_t>(length * 32.0F), 64, 4096);
    const std::vector<math::CurveFrame3D> frames = curve.getFrames(frameCount);
    const float step = length / static_cast<float>(frameCount - 1);

    // The bounds of the data stay as they are until someone computes them again, so the length comes from the positions.
    const math::Box3D box = math::Box3D::bounds(mesh.positions);
    const float depth = std::max(box.max.z - box.min.z, std::numeric_limits<float>::min());

    MeshData3D result = mesh;
    for (std::size_t vertex = 0; vertex < mesh.getVertexCount(); ++vertex) {
        const math::Vec3 local = mesh.positions[vertex];
        float distance = options.offset + (options.stretch ? (box.max.z - local.z) / depth * (length - options.offset) : -local.z);
        if (curve.isClosed()) {
            distance = std::fmod(distance, length);
            distance = distance < 0.0F ? distance + length : distance;
        }

        // Past the ends of an open curve the mesh goes on along the tangent of the end.
        const float clamped = std::clamp(distance, 0.0F, length);
        const float place = clamped / step;
        const auto index = std::min(static_cast<std::size_t>(place), frameCount - 2);
        const float blend = place - static_cast<float>(index);
        const math::CurveFrame3D& first = frames[index];
        const math::CurveFrame3D& second = frames[index + 1];
        const math::Vec3 tangent = math::Vec3::lerp(first.tangent, second.tangent, blend).getNormalized();
        const math::Vec3 normal = math::Vec3::lerp(first.normal, second.normal, blend).getNormalized();
        const math::Vec3 binormal = math::Vec3::lerp(first.binormal, second.binormal, blend).getNormalized();
        const math::Vec3 origin = math::Vec3::lerp(first.position, second.position, blend) + tangent * (distance - clamped);

        result.positions[vertex] = origin + binormal * local.x + normal * local.y;
        if (!result.normals.empty()) {
            const math::Vec3 value = mesh.normals[vertex];
            const math::Vec3 turned = binormal * value.x + normal * value.y - tangent * value.z;
            result.normals[vertex] = turned.isZero() ? turned : turned.getNormalized();
        }
        if (!result.tangents.empty()) {
            const math::Vec4 value = mesh.tangents[vertex];
            const math::Vec3 turned = binormal * value.x + normal * value.y - tangent * value.z;
            result.tangents[vertex] = math::Vec4::fromVec3(turned.isZero() ? turned : turned.getNormalized(), value.w);
        }
    }
    result.recomputeBounds();
    return result;
}

MeshTools3D::SculptUndo MeshTools3D::sculpt(MeshData3D& mesh, const Stroke& stroke) {
    mesh.validate();
    if (!stroke.center.isFinite()) {
        throw std::invalid_argument("The center of a stroke must be finite.");
    }
    if (!(std::isfinite(stroke.radius) && stroke.radius > 0.0F) || !(std::isfinite(stroke.strength) && stroke.strength > 0.0F)) {
        throw std::invalid_argument("The radius and the strength of a stroke must be finite numbers above 0.");
    }
    if (stroke.direction && (!stroke.direction->isFinite() || stroke.direction->isZero())) {
        throw std::invalid_argument("The direction of a stroke must be finite and longer than 0.");
    }

    const MeshTopology3D topology(mesh, getIndices(mesh));
    const std::size_t positionCount = topology.positions.size();

    // The normal of each position adds the normals of the faces around it, weighted by their areas.
    std::vector<math::Vec3> normals(positionCount);
    for (const std::array<std::uint32_t, 3>& triangle : topology.triangles) {
        const math::Vec3 face = math::Vec3::cross(mesh.positions[triangle[1]] - mesh.positions[triangle[0]], mesh.positions[triangle[2]] - mesh.positions[triangle[0]]);
        for (const std::uint32_t vertex : triangle) {
            normals[topology.positionIds[vertex]] = normals[topology.positionIds[vertex]] + face;
        }
    }

    // The brush reaches the positions within its radius, with a falloff that eases to 0 at its edge.
    std::vector<std::pair<std::uint32_t, float>> reached{};
    math::Vec3 meanNormal{};
    math::Vec3 meanPosition{};
    float total = 0.0F;
    for (std::uint32_t position = 0; position < positionCount; ++position) {
        const float distance = math::Vec3::distance(topology.positions[position], stroke.center);
        if (distance >= stroke.radius) {
            continue;
        }
        const float ratio = distance / stroke.radius;
        const float falloff = (1.0F - ratio * ratio) * (1.0F - ratio * ratio);
        reached.emplace_back(position, falloff);
        meanNormal = meanNormal + normals[position] * falloff;
        meanPosition = meanPosition + topology.positions[position] * falloff;
        total += falloff;
    }

    SculptUndo undo{};
    if (reached.empty()) {
        return undo;
    }

    meanPosition = meanPosition * (1.0F / total);
    const math::Vec3 axis = meanNormal.isZero() ? math::Vec3::up() : meanNormal.getNormalized();
    const math::Vec3 pull = stroke.direction ? stroke.direction->getNormalized() : axis;

    // clang-format off
    const auto toward = [](math::Vec3 from, math::Vec3 to, float travel) {
        const math::Vec3 offset = to - from;
        const float distance = offset.getLength();
        return distance <= travel ? to : from + offset * (travel / distance);
    };
    // clang-format on

    std::vector<math::Vec3> moved(topology.positions);
    for (const auto& [position, falloff] : reached) {
        const math::Vec3 point = topology.positions[position];
        const float travel = stroke.strength * falloff;
        switch (stroke.brush) {
        case Brush::Pull:
            moved[position] = point + pull * travel;
            break;
        case Brush::Inflate:
            moved[position] = point + (normals[position].isZero() ? axis : normals[position].getNormalized()) * travel;
            break;
        case Brush::Smooth: {
            math::Vec3 around{};
            for (const std::uint32_t neighbor : topology.neighbors[position]) {
                around = around + topology.positions[neighbor];
            }
            const auto count = static_cast<float>(topology.neighbors[position].size());
            moved[position] = count > 0.0F ? toward(point, around * (1.0F / count), travel) : point;
            break;
        }
        case Brush::Flatten:
            moved[position] = toward(point, point - axis * math::Vec3::dot(point - meanPosition, axis), travel);
            break;
        case Brush::Pinch: {
            const math::Vec3 center = stroke.center + axis * math::Vec3::dot(point - stroke.center, axis);
            moved[position] = toward(point, center, travel);
            break;
        }
        }
    }

    // Every vertex of a moved position moves, and the normals around it follow when the mesh has normals.
    std::vector<bool> touched(positionCount, false);
    for (const auto& [position, falloff] : reached) {
        touched[position] = true;
        for (const std::uint32_t neighbor : topology.neighbors[position]) {
            touched[neighbor] = true;
        }
    }

    std::vector<math::Vec3> newNormals(positionCount);
    if (!mesh.normals.empty()) {
        for (const std::array<std::uint32_t, 3>& triangle : topology.triangles) {
            const std::array<std::uint32_t, 3> ids{topology.positionIds[triangle[0]], topology.positionIds[triangle[1]], topology.positionIds[triangle[2]]};
            if (!touched[ids[0]] && !touched[ids[1]] && !touched[ids[2]]) {
                continue;
            }
            const math::Vec3 face = math::Vec3::cross(moved[ids[1]] - moved[ids[0]], moved[ids[2]] - moved[ids[0]]);
            for (const std::uint32_t id : ids) {
                newNormals[id] = newNormals[id] + face;
            }
        }
    }

    for (std::uint32_t vertex = 0; vertex < mesh.getVertexCount(); ++vertex) {
        const std::uint32_t position = topology.positionIds[vertex];
        if (!touched[position]) {
            continue;
        }

        undo.vertices.push_back(vertex);
        undo.positions.push_back(mesh.positions[vertex]);
        mesh.positions[vertex] = moved[position];
        if (!mesh.normals.empty()) {
            undo.normals.push_back(mesh.normals[vertex]);
            if (!newNormals[position].isZero()) {
                mesh.normals[vertex] = newNormals[position].getNormalized();
            }
        }
        if (!mesh.tangents.empty()) {
            const math::Vec4 tangent = mesh.tangents[vertex];
            undo.tangents.push_back(tangent);
            if (!mesh.normals.empty()) {
                const math::Vec3 flat = math::Vec3::projectOnPlane(tangent.getXyz(), mesh.normals[vertex]);
                mesh.tangents[vertex] = flat.isZero() ? tangent : math::Vec4::fromVec3(flat.getNormalized(), tangent.w);
            }
        }
    }

    mesh.recomputeBounds();
    return undo;
}

void MeshTools3D::undo(MeshData3D& mesh, const SculptUndo& undo) {
    const bool sized = undo.positions.size() == undo.vertices.size() && (undo.normals.empty() || undo.normals.size() == undo.vertices.size()) && (undo.tangents.empty() || undo.tangents.size() == undo.vertices.size());
    const bool fits = std::ranges::all_of(undo.vertices, [&mesh](std::uint32_t vertex) { return vertex < mesh.getVertexCount(); });
    if (!sized || !fits || (!undo.normals.empty() && mesh.normals.empty()) || (!undo.tangents.empty() && mesh.tangents.empty())) {
        throw std::invalid_argument("The undo of a stroke belongs to another mesh, so it cannot put that mesh back.");
    }

    for (std::size_t entry = 0; entry < undo.vertices.size(); ++entry) {
        const std::uint32_t vertex = undo.vertices[entry];
        mesh.positions[vertex] = undo.positions[entry];
        if (!undo.normals.empty()) {
            mesh.normals[vertex] = undo.normals[entry];
        }
        if (!undo.tangents.empty()) {
            mesh.tangents[vertex] = undo.tangents[entry];
        }
    }
    mesh.recomputeBounds();
}

MeshData3D MeshTools3D::pose(const MeshData3D& mesh, std::span<const float> morphWeights, std::span<const math::Mat4> palette) {
    if (palette.empty()) {
        return poseVertices(mesh, morphWeights, nullptr, palette);
    }

    mesh.validate();
    if (mesh.joints.empty()) {
        throw std::invalid_argument("Posing takes a palette only for a mesh with joints and weights.");
    }

    const std::size_t count = mesh.getVertexCount();
    std::vector<std::uint16_t> joints{};
    std::vector<float> weights{};
    joints.reserve(count * 4);
    weights.reserve(count * 4);
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        const std::array<std::uint16_t, 4>& set = mesh.joints[vertex];
        const math::Vec4 weight = mesh.weights[vertex];
        if (std::ranges::any_of(set, [&palette](std::uint16_t joint) { return joint >= palette.size(); })) {
            throw std::invalid_argument(std::format("Vertex {} of the mesh names a joint past the {} matrices of the palette.", vertex, palette.size()));
        }
        joints.insert(joints.end(), set.begin(), set.end());
        const float sum = weight.x + weight.y + weight.z + weight.w;
        const float scale = sum > 0.0F ? 1.0F / sum : 0.0F;
        weights.insert(weights.end(), {weight.x * scale, weight.y * scale, weight.z * scale, weight.w * scale});
    }

    const animation3d::SkinWeights3D skin(4, std::move(joints), std::move(weights), palette.size());
    return poseVertices(mesh, morphWeights, &skin, palette);
}

MeshData3D MeshTools3D::pose(const MeshData3D& mesh, std::span<const float> morphWeights, const animation3d::SkinWeights3D& skin, std::span<const math::Mat4> palette) {
    if (skin.getVertexCount() != mesh.getVertexCount()) {
        throw std::invalid_argument(std::format("The skin weights hold {} vertices, while the mesh has {}.", skin.getVertexCount(), mesh.getVertexCount()));
    }

    return poseVertices(mesh, morphWeights, &skin, palette);
}

MeshData3D MeshTools3D::poseVertices(const MeshData3D& mesh, std::span<const float> morphWeights, const animation3d::SkinWeights3D* skin, std::span<const math::Mat4> palette) {
    mesh.validate();
    if (morphWeights.size() != mesh.morphTargets.size()) {
        throw std::invalid_argument(std::format("Posing takes one weight for each of the {} morph targets, but it has {}.", mesh.morphTargets.size(), morphWeights.size()));
    }

    MeshData3D result = mesh;
    result.morphTargets.clear();
    result.joints.clear();
    result.weights.clear();
    const std::size_t count = mesh.getVertexCount();
    for (std::size_t target = 0; target < mesh.morphTargets.size(); ++target) {
        const MeshData3D::MorphTarget& morph = mesh.morphTargets[target];
        const float weight = morphWeights[target];
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            if (!morph.positions.empty()) {
                result.positions[vertex] = result.positions[vertex] + morph.positions[vertex] * weight;
            }
            if (!morph.normals.empty() && !result.normals.empty()) {
                result.normals[vertex] = result.normals[vertex] + morph.normals[vertex] * weight;
            }
            if (!morph.tangents.empty() && !result.tangents.empty()) {
                const math::Vec4 tangent = result.tangents[vertex];
                result.tangents[vertex] = math::Vec4::fromVec3(tangent.getXyz() + morph.tangents[vertex] * weight, tangent.w);
            }
        }
    }

    for (math::Vec3& normal : result.normals) {
        normal = normal.isZero() ? normal : normal.getNormalized();
    }

    if (skin != nullptr) {
        const std::vector<math::Vec3> positions = result.positions;
        const std::vector<math::Vec3> normals = result.normals;
        animation3d::Skinning3D::applyLinear(*skin, palette, {positions, normals, result.positions, result.normals});

        // The tangents turn as normals do, through a second pass whose positions go to scratch.
        if (!result.tangents.empty()) {
            std::vector<math::Vec3> directions(count);
            std::vector<math::Vec3> scratch(count);
            for (std::size_t vertex = 0; vertex < count; ++vertex) {
                directions[vertex] = result.tangents[vertex].getXyz();
            }
            animation3d::Skinning3D::applyLinear(*skin, palette, {positions, directions, scratch, directions});
            for (std::size_t vertex = 0; vertex < count; ++vertex) {
                result.tangents[vertex] = math::Vec4::fromVec3(directions[vertex], result.tangents[vertex].w);
            }
        }
    }

    for (math::Vec4& tangent : result.tangents) {
        const math::Vec3 direction = tangent.getXyz();
        tangent = math::Vec4::fromVec3(direction.isZero() ? direction : direction.getNormalized(), tangent.w);
    }
    result.recomputeBounds();
    return result;
}

MeshTools3D::Unwrapped MeshTools3D::unwrap(const MeshData3D& mesh, const UnwrapOptions& options) {
    mesh.validate();
    if (options.resolution < 64 || options.resolution > 8192) {
        throw std::invalid_argument(std::format("The resolution of a lightmap must be from 64 to 8192, but it is {}.", options.resolution));
    }
    if (options.padding < 0 || options.padding > 64) {
        throw std::invalid_argument(std::format("The padding of a lightmap must be from 0 to 64, but it is {}.", options.padding));
    }
    if (!(options.density >= 0.0F && std::isfinite(options.density))) {
        throw std::invalid_argument("The density of a lightmap must be a finite number of texels for each meter, or 0 to fill its resolution.");
    }

    // An image with a density grows with its charts, so charts whose area alone passes the resolution stop before they pack.
    const std::vector<std::uint32_t> corners = getIndices(mesh);
    double area = 0.0;
    for (std::size_t corner = 0; options.density > 0.0F && corner + 2 < corners.size(); corner += 3) {
        const math::Vec3 first = mesh.positions[corners[corner]];
        area += static_cast<double>(math::Vec3::cross(mesh.positions[corners[corner + 1]] - first, mesh.positions[corners[corner + 2]] - first).getLength()) * 0.5;
    }

    const std::string crowded = std::format("The charts of the mesh do not fit one lightmap of {} texels. Ask for a larger resolution, a lower density or less padding.", options.resolution);
    const double texels = area * static_cast<double>(options.density) * static_cast<double>(options.density);
    if (texels > static_cast<double>(options.resolution) * static_cast<double>(options.resolution)) {
        throw std::invalid_argument(crowded);
    }

    const std::unique_ptr<xatlas::Atlas, decltype(&xatlas::Destroy)> atlas(xatlas::Create(), &xatlas::Destroy);
    xatlas::MeshDecl declaration{};
    declaration.vertexPositionData = mesh.positions.data();
    declaration.vertexPositionStride = sizeof(math::Vec3);
    declaration.vertexCount = static_cast<std::uint32_t>(mesh.getVertexCount());
    if (!mesh.normals.empty()) {
        declaration.vertexNormalData = mesh.normals.data();
        declaration.vertexNormalStride = sizeof(math::Vec3);
    }
    if (!mesh.uv0.empty()) {
        declaration.vertexUvData = mesh.uv0.data();
        declaration.vertexUvStride = sizeof(math::Vec2);
    }
    declaration.indexData = corners.data();
    declaration.indexCount = static_cast<std::uint32_t>(corners.size());
    declaration.indexFormat = xatlas::IndexFormat::UInt32;

    const xatlas::AddMeshError added = xatlas::AddMesh(atlas.get(), declaration);
    if (added != xatlas::AddMeshError::Success) {
        throw std::invalid_argument("The mesh cannot be unwrapped, since its triangles or indices are damaged.");
    }

    xatlas::PackOptions pack{};
    const auto side = static_cast<std::uint32_t>(options.resolution);
    pack.resolution = options.density > 0.0F ? 0 : side;
    pack.texelsPerUnit = options.density;
    pack.padding = static_cast<std::uint32_t>(options.padding);
    pack.bilinear = true;
    xatlas::ComputeCharts(atlas.get());
    xatlas::PackCharts(atlas.get(), pack);

    // Charts packed freely tell how many texels a meter takes in the square of the resolution, and fewer do where they do not pack as tightly inside it.
    if (options.density == 0.0F && atlas->width > 0 && atlas->height > 0) {
        pack.texelsPerUnit = atlas->texelsPerUnit * static_cast<float>(side) / static_cast<float>(std::max(atlas->width, atlas->height));
        xatlas::PackCharts(atlas.get(), pack);
        for (int attempt = 0; atlas->atlasCount > 1 && attempt < kPackAttempts; ++attempt) {
            pack.texelsPerUnit *= atlas->atlasCount > 2 ? 0.8F : 0.95F;
            xatlas::PackCharts(atlas.get(), pack);
        }
    }

    if (atlas->atlasCount > 1 || atlas->meshCount != 1 || atlas->width == 0 || atlas->height == 0 || std::max(atlas->width, atlas->height) > side) {
        throw std::invalid_argument(crowded);
    }

    const xatlas::Mesh& output = atlas->meshes[0];
    std::vector<std::uint32_t> sources(output.vertexCount);
    for (std::uint32_t vertex = 0; vertex < output.vertexCount; ++vertex) {
        sources[vertex] = output.vertexArray[vertex].xref;
    }

    MeshData3D result = gather(mesh, sources);
    result.uv1.resize(output.vertexCount);
    const auto width = static_cast<float>(atlas->width);
    const auto height = static_cast<float>(atlas->height);
    for (std::uint32_t vertex = 0; vertex < output.vertexCount; ++vertex) {
        result.uv1[vertex] = {output.vertexArray[vertex].uv[0] / width, output.vertexArray[vertex].uv[1] / height};
    }
    result.indices.assign(output.indexArray, output.indexArray + output.indexCount);
    result.submeshes = mesh.submeshes;
    result.lods = mesh.lods;
    result.recomputeBounds();
    return {.mesh = std::move(result), .width = static_cast<int>(atlas->width), .height = static_cast<int>(atlas->height)};
}

void MeshTools3D::checkLightmap(int width, int height, std::span<const float> texels) {
    if (width < 1 || width > 8192 || height < 1 || height > 8192) {
        throw std::invalid_argument(std::format("The sides of a lightmap must be from 1 to 8192 texels, but they are {} and {}.", width, height));
    }

    const std::size_t needed = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    if (texels.size() != needed) {
        throw std::invalid_argument(std::format("A lightmap of {} by {} texels holds {} numbers, four for each texel, not {}.", width, height, needed, texels.size()));
    }
}

void MeshTools3D::checkLightmap(const MeshData3D& mesh, const Lightmap& lightmap) {
    mesh.validate();
    if (mesh.uv1.empty()) {
        throw std::invalid_argument("A lightmap lies on the second texture coordinates of its mesh, which this mesh lacks. Unwrap the mesh first.");
    }

    checkLightmap(lightmap.width, lightmap.height, lightmap.texels);
}

void MeshTools3D::dilateLightmap(const MeshData3D& mesh, const Lightmap& lightmap, int distance) {
    checkLightmap(mesh, lightmap);
    if (distance < 1 || distance > 64) {
        throw std::invalid_argument(std::format("The dilation of a lightmap reaches from 1 to 64 texels, but it is {}.", distance));
    }

    LightmapSeams3D::dilate(mesh, getIndices(mesh), lightmap, distance);
}

void MeshTools3D::stitchLightmap(const MeshData3D& mesh, const Lightmap& lightmap, const StitchOptions& options) {
    checkLightmap(mesh, lightmap);
    if (options.iterations < 1 || options.iterations > 1024) {
        throw std::invalid_argument(std::format("The stitch of a lightmap takes from 1 to 1024 iterations, but it is {}.", options.iterations));
    }
    if (!math::AngleLimit::halfTurn().holds(options.smoothingAngle)) {
        throw std::invalid_argument("The smoothing angle of the stitch of a lightmap must be from 0 to pi radians.");
    }

    // Each level of detail has charts of its own, so its seams lie among its own triangles.
    std::vector<std::vector<MeshData3D::Submesh>> levels{mesh.getSubmeshes()};
    for (const MeshData3D::Lod& lod : mesh.lods) {
        levels.push_back(lod.submeshes);
    }

    std::vector<LightmapSeams3D::Seam> seams;
    for (const std::vector<MeshData3D::Submesh>& ranges : levels) {
        std::vector<std::uint32_t> corners;
        for (const MeshData3D::Submesh& range : ranges) {
            for (std::uint32_t corner = 0; corner < range.indexCount; ++corner) {
                corners.push_back(mesh.getCorner(range.firstIndex + corner));
            }
        }

        const MeshTopology3D topology(mesh, corners);
        for (std::uint32_t triangle = 0; triangle < topology.triangles.size(); ++triangle) {
            for (std::size_t side = 0; side < 3; ++side) {
                const std::array<std::uint32_t, 2> first{topology.triangles[triangle][side], topology.triangles[triangle][(side + 1) % 3]};
                const std::optional<std::array<std::uint32_t, 2>> second = topology.findOtherSide(triangle, first);
                if (second && isLightmapSeam(mesh, first, *second, math::Math::cos(options.smoothingAngle))) {
                    seams.push_back({.first = {mesh.uv1[first[0]], mesh.uv1[first[1]]}, .second = {mesh.uv1[(*second)[0]], mesh.uv1[(*second)[1]]}});
                }
            }
        }
    }

    LightmapSeams3D::stitch(seams, lightmap, options.iterations);
}

// Whether the two sides of an edge lie apart in the lightmap while their normals say that the surface goes on smoothly over it.
bool MeshTools3D::isLightmapSeam(const MeshData3D& mesh, const std::array<std::uint32_t, 2>& first, const std::array<std::uint32_t, 2>& second, float leastCosine) noexcept {
    bool apart = false;
    for (std::size_t end = 0; end < 2; ++end) {
        apart = apart || mesh.uv1[first[end]] != mesh.uv1[second[end]];
        if (!mesh.normals.empty() && math::Vec3::dot(mesh.normals[first[end]], mesh.normals[second[end]]) < leastCosine) {
            return false;
        }
    }
    return apart;
}

graphics::Image MeshTools3D::encodeLightmap(int width, int height, std::span<const float> texels, float range) {
    checkLightmap(width, height, texels);
    if (!(std::isfinite(range) && range > 0.0F)) {
        throw std::invalid_argument("The range of a lightmap must be a finite number above 0.");
    }

    // The alpha rounds up, so the colors that it scales never pass 1. Its fourth power reaches from the glow beside a lamp to the dark end of a room in steps so small that the blend of two texels stays close to the blend of their light, and the colors keep the fine steps of each texel.
    std::vector<std::uint8_t> pixels(texels.size());
    for (std::size_t texel = 0; texel < pixels.size(); texel += 4) {
        std::array<float, 3> light{};
        for (std::size_t channel = 0; channel < light.size(); ++channel) {
            light[channel] = std::clamp(texels[texel + channel] / range, 0.0F, 1.0F);
        }

        const float alpha = std::ceil(std::sqrt(std::sqrt(std::max({light[0], light[1], light[2]}))) * 255.0F);
        const float square = alpha * alpha / (255.0F * 255.0F);
        pixels[texel + 3] = static_cast<std::uint8_t>(alpha);
        for (std::size_t channel = 0; channel < light.size() && alpha > 0.0F; ++channel) {
            pixels[texel + channel] = static_cast<std::uint8_t>(std::lround(std::min(light[channel] / (square * square), 1.0F) * 255.0F));
        }
    }

    return {width, height, std::move(pixels)};
}

MeshTools3D::ByteSize MeshTools3D::getByteSize(const MeshData3D& mesh) {
    // clang-format off
    const auto bytes = [](const auto& values) { return values.size() * sizeof(values.front()); };
    // clang-format on

    ByteSize size{};
    size.cpu = bytes(mesh.positions) + bytes(mesh.normals) + bytes(mesh.tangents) + bytes(mesh.uv0) + bytes(mesh.uv1) + bytes(mesh.colors) + bytes(mesh.joints) + bytes(mesh.weights) + bytes(mesh.barycentrics) + bytes(mesh.indices) + bytes(mesh.submeshes);
    for (const MeshData3D::MorphTarget& target : mesh.morphTargets) {
        size.cpu += bytes(target.positions) + bytes(target.normals) + bytes(target.tangents);
    }
    for (const MeshData3D::Lod& lod : mesh.lods) {
        size.cpu += bytes(lod.submeshes);
    }

    // The GPU takes the attributes that the renderer reads and the indices in 16 bits while every vertex fits them.
    for (const MeshData3D::Semantic semantic : Mesh3D::kAttributes) {
        if (mesh.has(semantic)) {
            size.gpu += MeshData3D::getValueSize(semantic) * mesh.getVertexCount();
        }
    }
    const std::size_t indexSize = mesh.getVertexCount() <= Mesh3D::kNarrowVertices ? sizeof(std::uint16_t) : sizeof(std::uint32_t);
    size.gpu += mesh.getIndexCount() * indexSize;
    return size;
}

} // namespace haylen::graphics3d
