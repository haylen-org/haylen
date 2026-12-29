#include "model/LevelBuilder.hpp"

#include <meshoptimizer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <tuple>
#include <utility>

#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/LevelPreview.hpp"

namespace haylen::tools::model {

// Every level simplifies the whole mesh, so its error is that of one step and never the sum of those before it.
std::vector<LevelBuilder::Level> LevelBuilder::build(const graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses) {
    std::vector<Level> levels;
    if (mesh.positions.empty() || mesh.getIndexCount() / 3 < kFewestTriangles) {
        return levels;
    }

    const Surface surface = read(mesh, poses);
    LevelPreview preview(mesh, surface.parts, poses);
    const auto whole = static_cast<float>(countTriangles(surface.parts));
    std::size_t before = countTriangles(surface.parts);
    float pixels = getCrowdedSize(before);
    while (surface.size > 0.0F && pixels >= kFewestPixels && levels.size() < kMostLevels) {
        // The triangles that suit the size come first, and more of them each time that the level still shows.
        const float crowded = getCrowdedSize(before);
        const float suited = static_cast<float>(before) * kWantedShare * std::min(pixels * pixels / (crowded * crowded), 1.0F);
        std::optional<Level> found;
        for (float target = std::max(suited, static_cast<float>(kFewestLevelTriangles)); !found && target < static_cast<float>(before) * kLeastGain; target *= kLargerSize) {
            std::vector<std::vector<std::uint32_t>> parts = simplify(mesh, surface, target / whole);
            const std::size_t triangles = countTriangles(parts);
            if (triangles < kFewestLevelTriangles / 2 || static_cast<float>(triangles) > static_cast<float>(before) * kLeastGain) {
                continue;
            }

            if (const std::optional<float> hidden = findHiddenSize(mesh, surface, preview, parts, pixels)) {
                const float error = std::max(1.0F / *hidden, levels.empty() ? 0.0F : levels.back().error);
                const float below = levels.empty() ? 0.99F : levels.back().screenSize * 0.99F;
                found = Level{.error = error, .screenSize = std::min(pixels / kViewPixels, below), .parts = std::move(parts)};
            }
        }

        if (found) {
            levels.push_back(std::move(*found));
            before = countTriangles(levels.back().parts);
            pixels = std::min(pixels * kNextSize, getCrowdedSize(before));
        } else {
            pixels *= kNextSize;
        }
    }

    return levels;
}

float LevelBuilder::getCrowdedSize(std::size_t triangles) noexcept {
    return std::sqrt(static_cast<float>(triangles) * kTrianglePixels / kCircleShare);
}

std::optional<float> LevelBuilder::findHiddenSize(const graphics3d::MeshData3D& mesh, const Surface& surface, LevelPreview& preview, const std::vector<std::vector<std::uint32_t>>& level, float pixels) {
    if (findMovedTextures(mesh, surface, makeShape(mesh, level), surface.size / pixels) > kMovedTextureShare) {
        return std::nullopt;
    }

    const float margin = surface.deforms ? kDeformationMargin : 1.0F;
    std::optional<float> hidden;
    float size = pixels;
    for (int step = 0; step <= kLargerSizes && preview.hides(level, size * margin); ++step) {
        hidden = size;
        size *= kLargerSize;
    }

    return hidden;
}

void LevelBuilder::add(graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses) {
    std::vector<Level> levels = build(mesh, poses);
    if (levels.empty()) {
        return;
    }

    if (mesh.indices.empty()) {
        mesh.indices.resize(mesh.getVertexCount());
        for (std::uint32_t vertex = 0; vertex < mesh.indices.size(); ++vertex) {
            mesh.indices[vertex] = vertex;
        }
    }

    mesh.submeshes = mesh.getSubmeshes();
    mesh.lods.clear();
    for (const Level& level : levels) {
        graphics3d::MeshData3D::Lod lod{.screenSize = level.screenSize, .submeshes = {}, .error = level.error};
        for (std::size_t part = 0; part < level.parts.size(); ++part) {
            const std::vector<std::uint32_t>& corners = level.parts[part];
            if (!corners.empty()) {
                lod.submeshes.push_back({static_cast<std::uint32_t>(mesh.indices.size()), static_cast<std::uint32_t>(corners.size()), mesh.submeshes[part].material});
                mesh.indices.insert(mesh.indices.end(), corners.begin(), corners.end());
            }
        }

        mesh.lods.push_back(std::move(lod));
    }
}

LevelBuilder::Surface LevelBuilder::read(const graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses) {
    const std::vector<std::uint32_t> joined = joinEqualVertices(mesh);
    std::vector<std::vector<std::uint32_t>> parts;
    for (const graphics3d::MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        std::vector<std::uint32_t>& part = parts.emplace_back();
        part.reserve(submesh.indexCount);
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            part.push_back(joined[mesh.getCorner(submesh.firstIndex + corner)]);
        }
    }

    Surface surface{.parts = parts, .attributes = {}, .weights = {}, .locks = {}, .shape = makeShape(mesh, parts), .samples = {}};

    // The normals and the colors carry the look of a surface, the coordinates of its textures keep their images from sliding, and the places in each pose, as shares of the size of the mesh, keep what a joint needs to bend it.
    const std::size_t vertices = mesh.getVertexCount();
    surface.size = graphics3d::MeshData3D::computeBounds(mesh.positions).second.radius * 2.0F;
    if (!mesh.normals.empty()) {
        surface.weights.insert(surface.weights.end(), {0.5F, 0.5F, 0.5F});
    }
    if (!mesh.colors.empty()) {
        surface.weights.insert(surface.weights.end(), {1.0F, 1.0F, 1.0F});
    }
    if (!mesh.uv0.empty()) {
        surface.weights.insert(surface.weights.end(), {0.5F, 0.5F});
    }
    surface.weights.insert(surface.weights.end(), poses.size() * 3, 1.0F);
    surface.attributes.reserve(vertices * surface.weights.size());
    for (std::size_t vertex = 0; vertex < vertices; ++vertex) {
        if (!mesh.normals.empty()) {
            surface.attributes.insert(surface.attributes.end(), {mesh.normals[vertex].x, mesh.normals[vertex].y, mesh.normals[vertex].z});
        }
        if (!mesh.colors.empty()) {
            surface.attributes.insert(surface.attributes.end(), {mesh.colors[vertex].r, mesh.colors[vertex].g, mesh.colors[vertex].b});
        }
        if (!mesh.uv0.empty()) {
            surface.attributes.insert(surface.attributes.end(), {mesh.uv0[vertex].x, mesh.uv0[vertex].y});
        }
        for (const SkinPoses::Pose& pose : poses) {
            const math::Vec3 place = surface.size > 0.0F ? pose.positions[vertex] / surface.size : math::Vec3{};
            surface.attributes.insert(surface.attributes.end(), {place.x, place.y, place.z});
        }
    }

    surface.deforms = !mesh.joints.empty() || !mesh.morphTargets.empty();
    lockVertices(mesh, surface);
    surface.samples = placeSamples(surface.shape);
    return surface;
}

// Many programs give every triangle vertices of its own, which hold the same values as those of its neighbors, and the simplification only joins triangles that share theirs. Each submesh keeps to its own vertices, since the primitives of a file hold theirs apart.
std::vector<std::uint32_t> LevelBuilder::joinEqualVertices(const graphics3d::MeshData3D& mesh) {
    std::vector<meshopt_Stream> streams;
    // clang-format off
    const auto addStream = [&streams](const auto& values) {
        if (!values.empty()) {
            streams.push_back({values.data(), sizeof(values.front()), sizeof(values.front())});
        }
    };
    // clang-format on
    addStream(mesh.positions);
    addStream(mesh.normals);
    addStream(mesh.tangents);
    addStream(mesh.uv0);
    addStream(mesh.uv1);
    addStream(mesh.colors);
    addStream(mesh.joints);
    addStream(mesh.weights);

    // A vertex that a morph target moves joins no other, so it holds a number of its own.
    const std::size_t vertices = mesh.getVertexCount();
    std::vector<std::uint32_t> moved(mesh.morphTargets.empty() ? 0 : vertices, 0);
    for (std::uint32_t vertex = 0; vertex < moved.size(); ++vertex) {
        moved[vertex] = morphs(mesh, vertex) ? vertex + 1 : 0;
    }
    addStream(moved);

    std::vector<std::uint32_t> owners(vertices, 0);
    const std::vector<graphics3d::MeshData3D::Submesh> submeshes = mesh.getSubmeshes();
    for (std::uint32_t part = 0; part < submeshes.size(); ++part) {
        for (std::uint32_t corner = 0; corner < submeshes[part].indexCount; ++corner) {
            std::uint32_t& owner = owners[mesh.getCorner(submeshes[part].firstIndex + corner)];
            owner = owner == 0 ? part + 1 : owner;
        }
    }
    addStream(owners);

    std::vector<std::uint32_t> remap(vertices);
    std::vector<std::uint32_t> first(meshopt_generateVertexRemapMulti(remap.data(), nullptr, vertices, vertices, streams.data(), streams.size()), static_cast<std::uint32_t>(vertices));
    for (std::uint32_t vertex = 0; vertex < vertices; ++vertex) {
        first[remap[vertex]] = std::min(first[remap[vertex]], vertex);
        remap[vertex] = first[remap[vertex]];
    }

    return remap;
}

// A vertex where two materials meet stays, since each of them simplifies alone and a moved edge would open a crack, and so does one that a morph target moves, whose shape no other vertex holds. A place where the colors or the coordinates of a texture change keeps that seam, while the normals of a hard edge may join, since the edge of a small shape hides in a pixel.
void LevelBuilder::lockVertices(const graphics3d::MeshData3D& mesh, Surface& surface) {
    struct Place {
        std::size_t part = 0;
        std::uint32_t vertex = 0;
        bool meets = false;
        bool seams = false;
    };

    const auto toKey = [&mesh](std::size_t vertex) { return std::tuple{mesh.positions[vertex].x, mesh.positions[vertex].y, mesh.positions[vertex].z}; };
    std::map<std::tuple<float, float, float>, Place> places;
    for (std::size_t part = 0; part < surface.parts.size(); ++part) {
        for (const std::uint32_t vertex : surface.parts[part]) {
            Place& place = places.try_emplace(toKey(vertex), Place{.part = part, .vertex = vertex}).first->second;
            place.meets = place.meets || place.part != part;
            place.seams = place.seams || !hasSameLook(mesh, place.vertex, vertex);
        }
    }

    surface.locks.assign(mesh.getVertexCount(), 0);
    for (std::size_t vertex = 0; vertex < surface.locks.size(); ++vertex) {
        const auto place = places.find(toKey(vertex));
        if (morphs(mesh, vertex) || (place != places.end() && place->second.meets)) {
            surface.locks[vertex] = static_cast<unsigned char>(meshopt_SimplifyVertex_Lock);
        } else if (place != places.end() && place->second.seams) {
            surface.locks[vertex] = static_cast<unsigned char>(meshopt_SimplifyVertex_Protect);
        }
    }
}

bool LevelBuilder::hasSameLook(const graphics3d::MeshData3D& mesh, std::size_t vertex, std::size_t other) {
    return (mesh.colors.empty() || mesh.colors[vertex] == mesh.colors[other]) && (mesh.uv0.empty() || mesh.uv0[vertex] == mesh.uv0[other]) && (mesh.uv1.empty() || mesh.uv1[vertex] == mesh.uv1[other]);
}

bool LevelBuilder::morphs(const graphics3d::MeshData3D& mesh, std::size_t vertex) {
    return std::ranges::any_of(mesh.morphTargets, [vertex](const graphics3d::MeshData3D::MorphTarget& target) { return !target.positions.empty() && target.positions[vertex] != math::Vec3{}; });
}

// The samples lie at even steps of the area of the triangles in their order, each at its own place in its triangle, so a large triangle takes many and the same mesh always takes the same.
std::vector<LevelBuilder::Sample> LevelBuilder::placeSamples(const Shape& shape) {
    float whole = 0.0F;
    for (std::uint32_t index = 0; index < shape.tree.getTriangleCount(); ++index) {
        whole += shape.tree.getTriangle(index).getArea();
    }

    std::vector<Sample> samples;
    if (!(whole > 0.0F)) {
        return samples;
    }

    const float step = whole / static_cast<float>(kSamples);
    float area = 0.0F;
    for (std::uint32_t index = 0; index < shape.tree.getTriangleCount(); ++index) {
        const math::Triangle3D triangle = shape.tree.getTriangle(index);
        area += triangle.getArea();
        while (samples.size() < kSamples && area >= (static_cast<float>(samples.size()) + 0.5F) * step) {
            constexpr float kFirstStep = 0.7548777F;
            constexpr float kSecondStep = 0.5698403F;
            const auto place = static_cast<float>(samples.size());
            const float side = std::sqrt(place * kFirstStep - std::floor(place * kFirstStep));
            const float along = place * kSecondStep - std::floor(place * kSecondStep);
            const math::Vec3 cross = math::Vec3::cross(triangle.b - triangle.a, triangle.c - triangle.a);
            samples.push_back({.point = triangle.a * (1.0F - side) + triangle.b * (side * (1.0F - along)) + triangle.c * (side * along), .normal = cross / cross.getLength()});
        }
    }

    return samples;
}

// The normals of a hard edge may join, without which a model of boards and boxes stops far above its target. No loose part of the mesh, such as a board of a crate, ever leaves for it, since what lies behind it would show.
std::vector<std::vector<std::uint32_t>> LevelBuilder::simplify(const graphics3d::MeshData3D& mesh, const Surface& surface, float share) {
    std::vector<std::vector<std::uint32_t>> parts;
    const auto* positions = reinterpret_cast<const float*>(mesh.positions.data());
    const std::size_t stride = surface.weights.size() * sizeof(float);
    for (const std::vector<std::uint32_t>& part : surface.parts) {
        const std::size_t target = static_cast<std::size_t>(static_cast<float>(part.size() / 3) * share) * 3;
        std::vector<std::uint32_t> simplified(part.size());
        const std::size_t count = meshopt_simplifyWithAttributes(simplified.data(), part.data(), part.size(), positions, mesh.getVertexCount(), sizeof(math::Vec3), surface.attributes.data(), stride, surface.weights.data(), surface.weights.size(), surface.locks.data(), target, 1.0F, meshopt_SimplifyPermissive, nullptr);
        simplified.resize(count);
        meshopt_optimizeVertexCache(simplified.data(), simplified.data(), count, mesh.getVertexCount());
        parts.push_back(std::move(simplified));
    }

    return parts;
}

// The coordinates of a texture may slide as far as the surface moved, which a surface that takes its color from a small field of a palette never does by more than that field.
float LevelBuilder::findMovedTextures(const graphics3d::MeshData3D& mesh, const Surface& surface, const Shape& level, float distance) {
    if (mesh.uv0.empty()) {
        return 0.0F;
    }

    constexpr float kSlide = 0.01F;
    std::size_t moved = 0;
    for (const Sample& sample : surface.samples) {
        const std::optional<Look> before = look(mesh, surface.shape, sample, distance);
        const std::optional<Look> after = look(mesh, level, sample, distance);
        moved += before && after && before->part == after->part && math::Vec2::distance(before->uv, after->uv) > kSlide + before->uvPerMeter * distance * 4.0F ? 1U : 0U;
    }

    return static_cast<float>(moved) / static_cast<float>(std::max<std::size_t>(surface.samples.size(), 1));
}

// The ray starts over the sample by twice the distance that a surface may have moved, and ends as far below it.
std::optional<LevelBuilder::Look> LevelBuilder::look(const graphics3d::MeshData3D& mesh, const Shape& shape, const Sample& sample, float distance) {
    const float reach = std::max(distance, 1.0e-6F) * 2.0F;
    const std::optional<spatial3d::MeshBvh3D::Hit> hit = shape.tree.raycast({.origin = sample.point + sample.normal * reach, .direction = sample.normal * -1.0F, .length = reach * 2.0F});
    if (!hit) {
        return std::nullopt;
    }

    const std::size_t first = static_cast<std::size_t>(hit->triangle) * 3;
    const std::array<float, 3> weights{hit->barycentric.x, hit->barycentric.y, hit->barycentric.z};
    Look seen{.part = shape.parts[hit->triangle], .uv = {}};
    for (std::size_t corner = 0; corner < weights.size(); ++corner) {
        const std::uint32_t vertex = shape.corners[first + corner];
        const std::uint32_t next = shape.corners[first + (corner + 1) % weights.size()];
        const float length = math::Vec3::distance(mesh.positions[vertex], mesh.positions[next]);
        seen.uv += mesh.uv0[vertex] * weights[corner];
        seen.uvPerMeter = std::max(seen.uvPerMeter, length > 0.0F ? math::Vec2::distance(mesh.uv0[vertex], mesh.uv0[next]) / length : 0.0F);
    }

    return seen;
}

LevelBuilder::Shape LevelBuilder::makeShape(const graphics3d::MeshData3D& mesh, const std::vector<std::vector<std::uint32_t>>& parts) {
    std::vector<float> positions;
    positions.reserve(mesh.positions.size() * 3);
    for (const math::Vec3& position : mesh.positions) {
        positions.insert(positions.end(), {position.x, position.y, position.z});
    }

    std::vector<std::uint32_t> corners;
    std::vector<std::uint32_t> owners;
    for (std::uint32_t part = 0; part < parts.size(); ++part) {
        corners.insert(corners.end(), parts[part].begin(), parts[part].end());
        owners.insert(owners.end(), parts[part].size() / 3, part);
    }

    return {.corners = corners, .parts = std::move(owners), .tree = spatial3d::MeshBvh3D(std::move(positions), corners)};
}

std::size_t LevelBuilder::countTriangles(const std::vector<std::vector<std::uint32_t>>& parts) noexcept {
    std::size_t corners = 0;
    for (const std::vector<std::uint32_t>& part : parts) {
        corners += part.size();
    }

    return corners / 3;
}

} // namespace haylen::tools::model
