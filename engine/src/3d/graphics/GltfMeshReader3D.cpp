#include "3d/graphics/GltfMeshReader3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/GltfClouds3D.hpp"
#include "3d/graphics/GltfSplats3D.hpp"
#include "3d/graphics/GltfStrokes3D.hpp"
#include "3d/graphics/GltfVertices3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::graphics3d {

GltfMeshReader3D::Result GltfMeshReader3D::read(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials) {
    GltfVertices3D vertices(document, std::span(&mesh, 1));
    return read(document, mesh, jointCount, materials, vertices);
}

GltfMeshReader3D::Result GltfMeshReader3D::read(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials, GltfVertices3D& vertices) {
    const gltf::GltfMesh3D& source = document.meshes.at(mesh);
    const std::string owner = std::format("mesh {} of the glTF file \"{}\"", mesh, document.file);
    Result result;
    result.mesh.name = source.name;
    result.mesh.variantMaterials.resize(document.variants.size());

    const std::vector<Part> sources = listParts(document, mesh, materials, result);
    GltfVertices3D::Influences influences;
    const bool wide = hasWideSkin(document, std::span(&mesh, 1), jointCount);
    std::vector<MeshData3D> parts;
    parts.reserve(sources.size());
    for (const Part& part : sources) {
        parts.push_back(vertices.read(part.mesh, part.primitive, part.coordinateSets, jointCount, wide ? &influences : nullptr));
    }

    GltfStrokes3D::Result strokes = GltfStrokes3D::read(document, mesh, jointCount > 0, materials);
    result.mesh.lines = std::move(strokes.lines);
    result.mesh.points = std::move(strokes.points);
    GltfClouds3D::Result clouds = GltfClouds3D::read(document, mesh, jointCount > 0, materials);
    result.clouds = std::move(clouds.clouds);
    result.skippedPrimitives = strokes.skipped + clouds.skipped;
    result.mesh.splats = GltfSplats3D::read(document, mesh);
    if (parts.empty()) {
        return result;
    }

    result.mesh.data = join(parts, sources, false, false, owner);
    placeInfluences(result.mesh, std::move(influences), GltfVertices3D::kWideInfluences, jointCount);

    // The weights of the nodes start from those of the mesh, which are zero where the file names none.
    const std::size_t targets = result.mesh.data.morphTargets.size();
    result.mesh.weights = source.weights;
    result.mesh.weights.resize(targets, 0.0F);
    return result;
}

GltfMeshReader3D::Levels GltfMeshReader3D::planLevels(const gltf::GltfDocument3D& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::size_t jointCount, std::span<const ModelData3D::Material> materials, Result& into) {
    const gltf::GltfMesh3D& finest = document.meshes.at(meshes.front());
    into.mesh.name = finest.name;
    into.mesh.variantMaterials.resize(document.variants.size());
    into.mesh.weights = finest.weights;
    into.mesh.weights.resize(finest.getTargetCount(), 0.0F);

    Levels levels{.owner = std::format("levels of detail of node {} of the glTF file \"{}\"", node, document.file), .screenSizes = {screenSizes.begin(), screenSizes.end()}, .jointCount = jointCount, .wideSkin = hasWideSkin(document, meshes, jointCount)};
    for (const std::size_t mesh : meshes) {
        levels.parts.push_back(listParts(document, mesh, materials, into));
        if (levels.parts.back().empty()) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The mesh {} of the {} draws no triangles, so its level draws nothing. Give every level a mesh of triangles.", mesh, levels.owner));
        }
    }

    for (std::size_t level = 1; level < levels.parts.size(); ++level) {
        lowerMaterials(document, level, into.mesh, levels.parts[level]);
    }

    levels.uv0 = anyHasSet(document, levels, 0);
    levels.uv1 = anyHasSet(document, levels, 1);
    return levels;
}

void GltfMeshReader3D::readLevels(const gltf::GltfDocument3D& document, const Levels& levels, std::size_t first, ModelData3D::Mesh& into) {
    std::vector<Part> sources;
    std::vector<std::size_t> firstParts;
    std::vector<std::size_t> meshes;
    for (std::size_t level = first; level < levels.parts.size(); ++level) {
        meshes.push_back(levels.parts[level].front().mesh);
        firstParts.push_back(sources.size());
        sources.insert(sources.end(), levels.parts[level].begin(), levels.parts[level].end());
    }

    firstParts.push_back(sources.size());
    GltfVertices3D vertices(document, meshes);
    GltfVertices3D::Influences influences;
    std::vector<MeshData3D> parts;
    parts.reserve(sources.size());
    for (const Part& part : sources) {
        parts.push_back(vertices.read(part.mesh, part.primitive, part.coordinateSets, levels.jointCount, levels.wideSkin ? &influences : nullptr));
    }

    into.data = join(parts, sources, levels.uv0, levels.uv1, levels.owner);
    into.skinWeights.reset();
    placeInfluences(into, std::move(influences), GltfVertices3D::kWideInfluences, levels.jointCount);
    if (levels.separateSkin) {
        separateSkin(into, levels.jointCount);
    }

    // The submeshes of the joined parts split into the mesh and its levels, and the screen sizes past the meshes leave the lowest level for nothing.
    const std::vector<MeshData3D::Submesh> submeshes = std::move(into.data.submeshes);
    // clang-format off
    const auto draw = [&submeshes, &firstParts, first](std::size_t level) {
        const std::size_t place = std::max(level, first) - first;
        const auto begin = submeshes.begin();
        return std::vector<MeshData3D::Submesh>(begin + static_cast<std::ptrdiff_t>(firstParts[place]), begin + static_cast<std::ptrdiff_t>(firstParts[place + 1]));
    };
    // clang-format on
    into.data.submeshes = draw(0);
    for (std::size_t level = 1; level <= levels.screenSizes.size(); ++level) {
        into.data.lods.push_back({.screenSize = levels.screenSizes[level - 1], .submeshes = level < levels.parts.size() ? draw(level) : std::vector<MeshData3D::Submesh>{}});
    }
}

// A material with lower levels of `MSFT_lod` draws a level of detail of the node with its own level of the same place, or its lowest past its levels, so a far node draws with its lighter materials. Each lowered part takes a slot of its own, in every variant of the materials too.
void GltfMeshReader3D::lowerMaterials(const gltf::GltfDocument3D& document, std::size_t level, ModelData3D::Mesh& mesh, std::vector<Part>& parts) {
    // clang-format off
    const auto lower = [&document, level](std::optional<std::size_t> material) -> std::optional<std::size_t> {
        if (!material || document.materials[*material].lods.empty()) {
            return material;
        }

        const std::vector<std::size_t>& lods = document.materials[*material].lods;
        return lods[std::min(level, lods.size()) - 1];
    };
    // clang-format on

    for (Part& part : parts) {
        const std::optional<std::size_t> material = mesh.materials[part.slot];
        if (lower(material) == material) {
            continue;
        }

        const auto slot = static_cast<std::uint32_t>(mesh.materials.size());
        mesh.materials.push_back(lower(material));
        for (std::vector<std::optional<std::size_t>>& variant : mesh.variantMaterials) {
            variant.push_back(lower(variant[part.slot]));
        }

        part.slot = slot;
    }
}

// The cloud of the mesh draws the points of gaussian splats, which count as no primitive that stays out.
std::vector<GltfMeshReader3D::Part> GltfMeshReader3D::listParts(const gltf::GltfDocument3D& document, std::size_t mesh, std::span<const ModelData3D::Material> materials, Result& into) {
    std::vector<Part> parts;
    const std::vector<gltf::GltfMesh3D::Primitive>& primitives = document.meshes.at(mesh).primitives;
    for (std::size_t primitive = 0; primitive < primitives.size(); ++primitive) {
        const gltf::GltfMesh3D::Primitive& entry = primitives[primitive];
        if (!isPart(entry)) {
            continue;
        }

        parts.push_back({.mesh = mesh, .primitive = primitive, .slot = static_cast<std::uint32_t>(into.mesh.materials.size()), .coordinateSets = findCoordinateSets(document, mesh, primitive, materials)});
        into.mesh.materials.push_back(entry.material);
        for (std::size_t variant = 0; variant < document.variants.size(); ++variant) {
            into.mesh.variantMaterials[variant].push_back(entry.findMaterial(variant));
        }
    }

    return parts;
}

bool GltfMeshReader3D::anyHasSet(const gltf::GltfDocument3D& document, const Levels& levels, std::size_t set) {
    // clang-format off
    return std::ranges::any_of(levels.parts | std::views::join, [&document, set](const Part& part) {
        const gltf::GltfMesh3D::Primitive& source = document.meshes[part.mesh].primitives[part.primitive];
        return source.findAttribute(std::format("TEXCOORD_{}", part.coordinateSets[set])).has_value();
    });
    // clang-format on
}

bool GltfMeshReader3D::hasWideSkin(const gltf::GltfDocument3D& document, std::span<const std::size_t> meshes, std::size_t jointCount) {
    // clang-format off
    return jointCount > 0 && std::ranges::any_of(meshes, [&document](std::size_t mesh) {
        return std::ranges::any_of(document.meshes.at(mesh).primitives, [](const gltf::GltfMesh3D::Primitive& primitive) { return drawsTriangles(primitive.mode) && primitive.findAttribute("JOINTS_1"); });
    });
    // clang-format on
}

// Weights of their own keep the count of the joints of the skin, which the vertices of one level alone may not all name.
void GltfMeshReader3D::separateSkin(ModelData3D::Mesh& mesh, std::size_t jointCount) {
    if (mesh.data.joints.empty()) {
        return;
    }

    GltfVertices3D::Influences influences;
    influences.joints.reserve(mesh.data.joints.size() * GltfVertices3D::kNarrowInfluences);
    influences.weights.reserve(mesh.data.joints.size() * GltfVertices3D::kNarrowInfluences);
    for (std::size_t vertex = 0; vertex < mesh.data.joints.size(); ++vertex) {
        const math::Vec4& weight = mesh.data.weights[vertex];
        influences.joints.insert(influences.joints.end(), mesh.data.joints[vertex].begin(), mesh.data.joints[vertex].end());
        influences.weights.insert(influences.weights.end(), {weight.x, weight.y, weight.z, weight.w});
    }

    placeInfluences(mesh, std::move(influences), GltfVertices3D::kNarrowInfluences, jointCount);
}

// The influences of every vertex take the place of the four that the vertices of the mesh hold.
void GltfMeshReader3D::placeInfluences(ModelData3D::Mesh& mesh, GltfVertices3D::Influences influences, std::size_t count, std::size_t jointCount) {
    if (influences.joints.empty()) {
        return;
    }

    mesh.skinWeights.emplace(count, std::move(influences.joints), std::move(influences.weights), jointCount);
    mesh.data.joints.clear();
    mesh.data.weights.clear();
}

std::array<std::uint32_t, 2> GltfMeshReader3D::findCoordinateSets(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t primitive, std::span<const ModelData3D::Material> materials) {
    const gltf::GltfMesh3D::Primitive& source = document.meshes[mesh].primitives[primitive];
    std::vector<std::size_t> drawn;
    if (source.material) {
        drawn.push_back(*source.material);
    }

    for (std::size_t variant = 0; variant < document.variants.size(); ++variant) {
        if (const std::optional<std::size_t> material = source.findMaterial(variant)) {
            drawn.push_back(*material);
        }
    }

    for (std::size_t index = 0, count = drawn.size(); index < count; ++index) {
        const std::vector<std::size_t>& levels = document.materials[drawn[index]].lods;
        drawn.insert(drawn.end(), levels.begin(), levels.end());
    }

    std::optional<std::array<std::uint32_t, 2>> sets;
    for (const std::size_t material : drawn) {
        if (materials.empty()) {
            break;
        }

        const std::array<std::uint32_t, 2>& taken = materials[material].coordinateSets;
        if (sets && *sets != taken) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::TextureCoordinates, std::format("The materials that draw the primitive {} of mesh {} of the glTF file \"{}\" in its variants and levels of detail read different sets of texture coordinates, while a mesh of Haylen holds two sets for all of them. Bring those materials to the same two sets in the tool that made the file.", primitive, mesh, document.file));
        }

        sets = taken;
    }

    return sets.value_or(std::array<std::uint32_t, 2>{0, 1});
}

std::vector<std::uint32_t> GltfMeshReader3D::readCorners(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices) {
    if (primitive.indices) {
        return gltf::AccessorReader3D::readUnsigned(document, *primitive.indices);
    }

    std::vector<std::uint32_t> corners(vertices);
    std::iota(corners.begin(), corners.end(), 0U);
    return corners;
}

template <typename Value> void GltfMeshReader3D::append(std::vector<Value>& values, std::vector<Value> added) {
    if (values.empty()) {
        values = std::move(added);
    } else {
        values.insert(values.end(), added.begin(), added.end());
    }
}

// The vertices of every primitive follow one another, each primitive a submesh of its own slot. Tangents stay only when every primitive has them, since the renderer builds the frame of a normal map from the slopes of the texture coordinates of a mesh without them.
MeshData3D GltfMeshReader3D::join(std::vector<MeshData3D>& parts, std::span<const Part> sources, bool firstSet, bool secondSet, const std::string& owner) {
    const bool tangents = std::ranges::all_of(parts, [](const MeshData3D& part) { return part.has(MeshData3D::Semantic::Tangent); });
    const bool uv0 = firstSet || anyHas(parts, MeshData3D::Semantic::Uv0);
    const bool uv1 = secondSet || anyHas(parts, MeshData3D::Semantic::Uv1);
    const bool colors = anyHas(parts, MeshData3D::Semantic::Color);
    const bool skinned = anyHas(parts, MeshData3D::Semantic::Joints);
    const std::size_t targets = parts.front().morphTargets.size();
    if (!std::ranges::all_of(parts, [targets](const MeshData3D& part) { return part.morphTargets.size() == targets; })) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::MorphTargets, std::format("The primitives of the {} hold different counts of morph targets. Export the model again from the tool that made it, so it follows glTF 2.0.", owner));
    }

    std::vector<bool> targetNormals(targets, false);
    std::vector<bool> targetTangents(targets, false);
    for (const MeshData3D& part : parts) {
        for (std::size_t target = 0; target < targets; ++target) {
            targetNormals[target] = targetNormals[target] || !part.morphTargets[target].normals.empty();
            targetTangents[target] = targetTangents[target] || (tangents && !part.morphTargets[target].tangents.empty());
        }
    }

    MeshData3D joined;
    joined.morphTargets.resize(targets);
    for (std::size_t target = 0; target < targets; ++target) {
        joined.morphTargets[target].name = parts.front().morphTargets[target].name;
    }

    for (std::size_t place = 0; place < parts.size(); ++place) {
        MeshData3D part = std::move(parts[place]);
        const std::uint32_t slot = sources[place].slot;
        const std::size_t count = part.positions.size();
        const auto offset = static_cast<std::uint32_t>(joined.positions.size());
        joined.submeshes.push_back({.firstIndex = static_cast<std::uint32_t>(joined.indices.size()), .indexCount = static_cast<std::uint32_t>(part.indices.size()), .material = slot});

        append(joined.positions, std::move(part.positions));
        append(joined.normals, std::move(part.normals));
        if (tangents) {
            append(joined.tangents, std::move(part.tangents));
        }

        if (uv0) {
            part.uv0.resize(count);
            append(joined.uv0, std::move(part.uv0));
        }

        if (uv1) {
            part.uv1.resize(count);
            append(joined.uv1, std::move(part.uv1));
        }

        if (colors) {
            part.colors.resize(count, math::Color::white());
            append(joined.colors, std::move(part.colors));
        }

        if (skinned) {
            if (part.joints.empty()) {
                throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::SkinMesh, std::format("The primitive of slot {} of the {} has no joints, while the other primitives of its skinned mesh have them. Export the model again from the tool that made it, so it follows glTF 2.0.", slot, owner));
            }

            append(joined.joints, std::move(part.joints));
            append(joined.weights, std::move(part.weights));
        }

        for (std::uint32_t& corner : part.indices) {
            corner += offset;
        }

        append(joined.indices, std::move(part.indices));
        appendTargets(joined, part.morphTargets, count, targetNormals, targetTangents);
    }

    joined.recomputeBounds();
    return joined;
}

// A target moves the vertices of a primitive that gives it no offsets by nothing.
void GltfMeshReader3D::appendTargets(MeshData3D& joined, std::span<MeshData3D::MorphTarget> sources, std::size_t count, const std::vector<bool>& normals, const std::vector<bool>& tangents) {
    for (std::size_t target = 0; target < joined.morphTargets.size(); ++target) {
        MeshData3D::MorphTarget& source = sources[target];
        MeshData3D::MorphTarget& into = joined.morphTargets[target];
        source.positions.resize(count);
        append(into.positions, std::move(source.positions));
        if (normals[target]) {
            source.normals.resize(count);
            append(into.normals, std::move(source.normals));
        }

        if (tangents[target]) {
            source.tangents.resize(count);
            append(into.tangents, std::move(source.tangents));
        }
    }
}

bool GltfMeshReader3D::anyHas(std::span<const MeshData3D> parts, MeshData3D::Semantic semantic) noexcept {
    return std::ranges::any_of(parts, [semantic](const MeshData3D& part) { return part.has(semantic); });
}

std::vector<math::Vec3> GltfMeshReader3D::readVec3(const gltf::GltfDocument3D& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader3D::readFloats(document, accessor);
    std::vector<math::Vec3> result(values.size() / 3);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = {values[index * 3], values[index * 3 + 1], values[index * 3 + 2]};
    }

    return result;
}

// The colors of the vertices are linear, with three numbers or four, and three leave them opaque.
std::vector<math::Color> GltfMeshReader3D::readColors(const gltf::GltfDocument3D& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader3D::readFloats(document, accessor);
    const std::size_t components = document.accessors.at(accessor).getComponentCount();
    std::vector<math::Color> result(values.size() / components);
    for (std::size_t index = 0; index < result.size(); ++index) {
        const float* color = values.data() + index * components;
        result[index] = {color[0], color[1], color[2], components == 4 ? color[3] : 1.0F};
    }

    return result;
}

bool GltfMeshReader3D::isPart(const gltf::GltfMesh3D::Primitive& primitive) noexcept {
    return !primitive.gaussianSplatting && drawsTriangles(primitive.mode);
}

bool GltfMeshReader3D::drawsTriangles(gltf::GltfMesh3D::Primitive::Mode mode) noexcept {
    return mode == gltf::GltfMesh3D::Primitive::Mode::Triangles || mode == gltf::GltfMesh3D::Primitive::Mode::TriangleStrip || mode == gltf::GltfMesh3D::Primitive::Mode::TriangleFan;
}

} // namespace haylen::graphics3d
