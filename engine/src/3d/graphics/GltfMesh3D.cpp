#include "3d/graphics/GltfMesh3D.hpp"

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
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"

namespace haylen::graphics3d {

GltfMesh3D::Result GltfMesh3D::read(const gltf::Document& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials) {
    const gltf::Mesh& source = document.meshes.at(mesh);
    const std::string owner = std::format("mesh {} of the glTF file \"{}\"", mesh, document.file);
    Result result;
    result.mesh.name = source.name;
    result.mesh.variantMaterials.resize(document.variants.size());

    const std::vector<Part> sources = listParts(document, mesh, materials, result);
    Influences influences;
    const bool wide = hasWideSkin(document, std::span(&mesh, 1), jointCount);
    std::vector<MeshData3D> parts;
    parts.reserve(sources.size());
    for (const Part& part : sources) {
        parts.push_back(readPart(document, part, jointCount, wide ? &influences : nullptr));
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
    placeInfluences(result.mesh, std::move(influences), kWideInfluences, jointCount);

    // The weights of the nodes start from those of the mesh, which are zero where the file names none.
    const std::size_t targets = result.mesh.data.morphTargets.size();
    result.mesh.weights = source.weights;
    result.mesh.weights.resize(targets, 0.0F);
    return result;
}

GltfMesh3D::Levels GltfMesh3D::planLevels(const gltf::Document& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::size_t jointCount, std::span<const ModelData3D::Material> materials, Result& into) {
    const gltf::Mesh& finest = document.meshes.at(meshes.front());
    into.mesh.name = finest.name;
    into.mesh.variantMaterials.resize(document.variants.size());
    into.mesh.weights = finest.weights;
    into.mesh.weights.resize(finest.getTargetCount(), 0.0F);

    Levels levels{.owner = std::format("levels of detail of node {} of the glTF file \"{}\"", node, document.file), .screenSizes = {screenSizes.begin(), screenSizes.end()}, .jointCount = jointCount, .wideSkin = hasWideSkin(document, meshes, jointCount)};
    for (const std::size_t mesh : meshes) {
        levels.parts.push_back(listParts(document, mesh, materials, into));
        if (levels.parts.back().empty()) {
            throw gltf::ReadError(gltf::ReadError::Problem::InvalidValue, std::format("The mesh {} of the {} draws no triangles, so its level draws nothing. Give every level a mesh of triangles.", mesh, levels.owner));
        }
    }

    for (std::size_t level = 1; level < levels.parts.size(); ++level) {
        lowerMaterials(document, level, into.mesh, levels.parts[level]);
    }

    levels.uv0 = anyHasSet(document, levels, 0);
    levels.uv1 = anyHasSet(document, levels, 1);
    return levels;
}

void GltfMesh3D::readLevels(const gltf::Document& document, const Levels& levels, std::size_t first, ModelData3D::Mesh& into) {
    std::vector<Part> sources;
    std::vector<std::size_t> firstParts;
    for (std::size_t level = first; level < levels.parts.size(); ++level) {
        firstParts.push_back(sources.size());
        sources.insert(sources.end(), levels.parts[level].begin(), levels.parts[level].end());
    }

    firstParts.push_back(sources.size());
    Influences influences;
    std::vector<MeshData3D> parts;
    parts.reserve(sources.size());
    for (const Part& part : sources) {
        parts.push_back(readPart(document, part, levels.jointCount, levels.wideSkin ? &influences : nullptr));
    }

    into.data = join(parts, sources, levels.uv0, levels.uv1, levels.owner);
    into.skinWeights.reset();
    placeInfluences(into, std::move(influences), kWideInfluences, levels.jointCount);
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

    dropUnusedVertices(into);
}

// A material with lower levels of `MSFT_lod` draws a level of detail of the node with its own level of the same place, or its lowest past its levels, so a far node draws with its lighter materials. Each lowered part takes a slot of its own, in every variant of the materials too.
void GltfMesh3D::lowerMaterials(const gltf::Document& document, std::size_t level, ModelData3D::Mesh& mesh, std::vector<Part>& parts) {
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
std::vector<GltfMesh3D::Part> GltfMesh3D::listParts(const gltf::Document& document, std::size_t mesh, std::span<const ModelData3D::Material> materials, Result& into) {
    std::vector<Part> parts;
    const std::vector<gltf::Mesh::Primitive>& primitives = document.meshes.at(mesh).primitives;
    for (std::size_t primitive = 0; primitive < primitives.size(); ++primitive) {
        const gltf::Mesh::Primitive& entry = primitives[primitive];
        if (entry.gaussianSplatting || !drawsTriangles(entry.mode)) {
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

bool GltfMesh3D::anyHasSet(const gltf::Document& document, const Levels& levels, std::size_t set) {
    // clang-format off
    return std::ranges::any_of(levels.parts | std::views::join, [&document, set](const Part& part) {
        const gltf::Mesh::Primitive& source = document.meshes[part.mesh].primitives[part.primitive];
        return source.findAttribute(std::format("TEXCOORD_{}", part.coordinateSets[set])).has_value();
    });
    // clang-format on
}

// The vertices keep their order, so a mesh whose triangles draw every vertex stays as it is.
void GltfMesh3D::dropUnusedVertices(ModelData3D::Mesh& mesh) {
    MeshData3D& data = mesh.data;
    const std::size_t count = data.getVertexCount();
    std::vector<bool> used(count, false);
    for (const std::uint32_t corner : data.indices) {
        used[corner] = true;
    }

    std::vector<std::uint32_t> places(count, 0);
    std::uint32_t kept = 0;
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        places[vertex] = kept;
        kept += used[vertex] ? 1U : 0U;
    }

    if (kept == count || kept == 0) {
        return;
    }

    // clang-format off
    const auto compact = [&used, kept](auto& values, std::size_t each) {
        if (values.empty()) {
            return;
        }

        auto target = values.begin();
        for (std::size_t vertex = 0; vertex < used.size(); ++vertex) {
            if (used[vertex]) {
                const auto source = values.begin() + static_cast<std::ptrdiff_t>(vertex * each);
                target = std::copy(source, source + static_cast<std::ptrdiff_t>(each), target);
            }
        }

        values.resize(kept * each);
    };
    // clang-format on
    compact(data.positions, 1);
    compact(data.normals, 1);
    compact(data.tangents, 1);
    compact(data.uv0, 1);
    compact(data.uv1, 1);
    compact(data.colors, 1);
    compact(data.joints, 1);
    compact(data.weights, 1);
    for (MeshData3D::MorphTarget& target : data.morphTargets) {
        compact(target.positions, 1);
        compact(target.normals, 1);
        compact(target.tangents, 1);
    }

    if (mesh.skinWeights) {
        const std::size_t influences = mesh.skinWeights->getInfluenceCount();
        std::vector<std::uint16_t> joints(mesh.skinWeights->getJoints().begin(), mesh.skinWeights->getJoints().end());
        std::vector<float> weights(mesh.skinWeights->getWeights().begin(), mesh.skinWeights->getWeights().end());
        compact(joints, influences);
        compact(weights, influences);
        mesh.skinWeights = animation3d::SkinWeights3D(influences, std::move(joints), std::move(weights), mesh.skinWeights->getJointCount());
    }

    for (std::uint32_t& corner : data.indices) {
        corner = places[corner];
    }

    data.recomputeBounds();
}

bool GltfMesh3D::hasWideSkin(const gltf::Document& document, std::span<const std::size_t> meshes, std::size_t jointCount) {
    // clang-format off
    return jointCount > 0 && std::ranges::any_of(meshes, [&document](std::size_t mesh) {
        return std::ranges::any_of(document.meshes.at(mesh).primitives, [](const gltf::Mesh::Primitive& primitive) { return drawsTriangles(primitive.mode) && primitive.findAttribute("JOINTS_1"); });
    });
    // clang-format on
}

// Weights of their own keep the count of the joints of the skin, which the vertices of one level alone may not all name.
void GltfMesh3D::separateSkin(ModelData3D::Mesh& mesh, std::size_t jointCount) {
    if (mesh.data.joints.empty()) {
        return;
    }

    Influences influences;
    influences.joints.reserve(mesh.data.joints.size() * kNarrowInfluences);
    influences.weights.reserve(mesh.data.joints.size() * kNarrowInfluences);
    for (std::size_t vertex = 0; vertex < mesh.data.joints.size(); ++vertex) {
        const math::Vec4& weight = mesh.data.weights[vertex];
        influences.joints.insert(influences.joints.end(), mesh.data.joints[vertex].begin(), mesh.data.joints[vertex].end());
        influences.weights.insert(influences.weights.end(), {weight.x, weight.y, weight.z, weight.w});
    }

    placeInfluences(mesh, std::move(influences), kNarrowInfluences, jointCount);
}

// The influences of every vertex take the place of the four that the vertices of the mesh hold.
void GltfMesh3D::placeInfluences(ModelData3D::Mesh& mesh, Influences influences, std::size_t count, std::size_t jointCount) {
    if (influences.joints.empty()) {
        return;
    }

    mesh.skinWeights.emplace(count, std::move(influences.joints), std::move(influences.weights), jointCount);
    mesh.data.joints.clear();
    mesh.data.weights.clear();
}

void GltfMesh3D::addInfluences(const gltf::Document& document, const Part& part, std::size_t jointCount, std::span<const std::uint32_t> corners, Influences& into) {
    const animation3d::SkinWeights3D skin = animation3d::SkinWeights3D::fromGltf(document, part.mesh, part.primitive, jointCount, kWideInfluences);
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    if (corners.empty()) {
        into.joints.insert(into.joints.end(), joints.begin(), joints.end());
        into.weights.insert(into.weights.end(), weights.begin(), weights.end());
        return;
    }

    for (const std::uint32_t vertex : corners) {
        const auto first = static_cast<std::ptrdiff_t>(vertex * kWideInfluences);
        const auto last = first + static_cast<std::ptrdiff_t>(kWideInfluences);
        into.joints.insert(into.joints.end(), joints.begin() + first, joints.begin() + last);
        into.weights.insert(into.weights.end(), weights.begin() + first, weights.begin() + last);
    }
}

std::array<std::uint32_t, 2> GltfMesh3D::findCoordinateSets(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::span<const ModelData3D::Material> materials) {
    const gltf::Mesh::Primitive& source = document.meshes[mesh].primitives[primitive];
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
            throw gltf::ReadError(gltf::ReadError::Problem::TextureCoordinates, std::format("The materials that draw the primitive {} of mesh {} of the glTF file \"{}\" in its variants and levels of detail read different sets of texture coordinates, while a mesh of Haylen holds two sets for all of them. Bring those materials to the same two sets in the tool that made the file.", primitive, mesh, document.file));
        }

        sets = taken;
    }

    return sets.value_or(std::array<std::uint32_t, 2>{0, 1});
}

// A primitive without normals is flat shaded, as glTF asks of a reader, so its triangles take the normals of their faces, and one whose vertices hold more than four influences gives each corner a vertex of its own first, so its influences follow its corners.
MeshData3D GltfMesh3D::readPart(const gltf::Document& document, const Part& from, std::size_t jointCount, Influences* influences) {
    const gltf::Mesh::Primitive& source = document.meshes[from.mesh].primitives[from.primitive];
    MeshData3D part;
    const std::optional<std::size_t> positions = source.findAttribute("POSITION");
    if (!positions) {
        throw gltf::ReadError(gltf::ReadError::Problem::MissingProperty, std::format("The primitive {} of mesh {} of the glTF file \"{}\" has no positions, so it draws nothing. Export the model again from the tool that made it, so it follows glTF 2.0.", from.primitive, from.mesh, document.file));
    }

    part.positions = readVec3(document, *positions);
    if (const std::optional<std::size_t> normals = source.findAttribute("NORMAL")) {
        part.normals = readVec3(document, *normals);
    }

    if (const std::optional<std::size_t> tangents = source.findAttribute("TANGENT")) {
        part.tangents = readVec4(document, *tangents);
    }

    if (const std::optional<std::size_t> uv0 = source.findAttribute(std::format("TEXCOORD_{}", from.coordinateSets[0]))) {
        part.uv0 = readVec2(document, *uv0);
    }

    if (const std::optional<std::size_t> uv1 = source.findAttribute(std::format("TEXCOORD_{}", from.coordinateSets[1]))) {
        part.uv1 = readVec2(document, *uv1);
    }

    if (const std::optional<std::size_t> colors = source.findAttribute("COLOR_0")) {
        part.colors = readColors(document, *colors);
    }

    readSkin(document, from.mesh, from.primitive, jointCount, part);
    part.indices = readTriangles(document, source, part.positions.size());
    readTargets(document, source, readTargetNames(document.meshes[from.mesh]), part);
    const bool flat = part.normals.empty();
    if (influences != nullptr) {
        addInfluences(document, from, jointCount, flat ? std::span<const std::uint32_t>(part.indices) : std::span<const std::uint32_t>(), *influences);
        if (flat) {
            part = MeshTools3D::deindex(part);
        }
    }

    if (flat) {
        part.generateNormals(0.0F);
    }

    return part;
}

// A skin bends the vertices by their four largest weights, which add up to one again.
void GltfMesh3D::readSkin(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::size_t jointCount, MeshData3D& part) {
    if (jointCount == 0) {
        return;
    }

    if (!document.meshes[mesh].primitives[primitive].findAttribute("JOINTS_0")) {
        throw gltf::ReadError(gltf::ReadError::Problem::SkinMesh, std::format("The primitive {} of mesh {} of the glTF file \"{}\" has no joints, while a skin bends its mesh. Export the model again from the tool that made it, so it follows glTF 2.0.", primitive, mesh, document.file));
    }

    const animation3d::SkinWeights3D skin = animation3d::SkinWeights3D::fromGltf(document, mesh, primitive, jointCount, kNarrowInfluences);
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    part.joints.resize(skin.getVertexCount());
    part.weights.resize(skin.getVertexCount());
    for (std::size_t vertex = 0; vertex < skin.getVertexCount(); ++vertex) {
        const std::size_t first = vertex * 4;
        part.joints[vertex] = {joints[first], joints[first + 1], joints[first + 2], joints[first + 3]};
        part.weights[vertex] = {weights[first], weights[first + 1], weights[first + 2], weights[first + 3]};
    }
}

void GltfMesh3D::readTargets(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::span<const std::string> names, MeshData3D& part) {
    for (std::size_t index = 0; index < primitive.targets.size(); ++index) {
        MeshData3D::MorphTarget target;
        target.name = index < names.size() ? names[index] : std::string{};
        for (const gltf::Mesh::Attribute& attribute : primitive.targets[index]) {
            if (attribute.name == "POSITION") {
                target.positions = readVec3(document, attribute.accessor);
            } else if (attribute.name == "NORMAL") {
                target.normals = readVec3(document, attribute.accessor);
            } else if (attribute.name == "TANGENT") {
                target.tangents = readVec3(document, attribute.accessor);
            }
        }

        part.morphTargets.push_back(std::move(target));
    }
}

// Strips and fans become lists of triangles that keep the winding of their first triangle, as glTF orders their corners.
std::vector<std::uint32_t> GltfMesh3D::readCorners(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices) {
    if (primitive.indices) {
        return gltf::AccessorReader::readUnsigned(document, *primitive.indices);
    }

    std::vector<std::uint32_t> corners(vertices);
    std::iota(corners.begin(), corners.end(), 0U);
    return corners;
}

std::vector<std::uint32_t> GltfMesh3D::readTriangles(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices) {
    std::vector<std::uint32_t> corners = readCorners(document, primitive, vertices);
    if (primitive.mode == gltf::Mesh::Primitive::Mode::Triangles) {
        corners.resize(corners.size() / 3 * 3);
        return corners;
    }

    std::vector<std::uint32_t> triangles;
    const std::size_t count = corners.size() < 3 ? 0 : corners.size() - 2;
    triangles.reserve(count * 3);
    for (std::size_t triangle = 0; triangle < count; ++triangle) {
        if (primitive.mode == gltf::Mesh::Primitive::Mode::TriangleFan) {
            triangles.insert(triangles.end(), {corners[triangle + 1], corners[triangle + 2], corners[0]});
        } else if (triangle % 2 == 0) {
            triangles.insert(triangles.end(), {corners[triangle], corners[triangle + 1], corners[triangle + 2]});
        } else {
            triangles.insert(triangles.end(), {corners[triangle + 1], corners[triangle], corners[triangle + 2]});
        }
    }

    return triangles;
}

// The vertices of every primitive follow one another, each primitive a submesh of its own slot. Tangents stay only when every primitive has them, since the renderer builds the frame of a normal map from the slopes of the texture coordinates of a mesh without them.
MeshData3D GltfMesh3D::join(std::vector<MeshData3D>& parts, std::span<const Part> sources, bool firstSet, bool secondSet, const std::string& owner) {
    const bool tangents = std::ranges::all_of(parts, [](const MeshData3D& part) { return part.has(MeshData3D::Semantic::Tangent); });
    const bool uv0 = firstSet || anyHas(parts, MeshData3D::Semantic::Uv0);
    const bool uv1 = secondSet || anyHas(parts, MeshData3D::Semantic::Uv1);
    const bool colors = anyHas(parts, MeshData3D::Semantic::Color);
    const bool skinned = anyHas(parts, MeshData3D::Semantic::Joints);
    const std::size_t targets = parts.front().morphTargets.size();
    if (!std::ranges::all_of(parts, [targets](const MeshData3D& part) { return part.morphTargets.size() == targets; })) {
        throw gltf::ReadError(gltf::ReadError::Problem::MorphTargets, std::format("The primitives of the {} hold different counts of morph targets. Export the model again from the tool that made it, so it follows glTF 2.0.", owner));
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
        MeshData3D& part = parts[place];
        const std::uint32_t slot = sources[place].slot;
        const std::size_t count = part.positions.size();
        const auto offset = static_cast<std::uint32_t>(joined.positions.size());
        const auto firstIndex = static_cast<std::uint32_t>(joined.indices.size());

        joined.positions.insert(joined.positions.end(), part.positions.begin(), part.positions.end());
        joined.normals.insert(joined.normals.end(), part.normals.begin(), part.normals.end());
        if (tangents) {
            joined.tangents.insert(joined.tangents.end(), part.tangents.begin(), part.tangents.end());
        }

        if (uv0) {
            part.uv0.resize(count);
            joined.uv0.insert(joined.uv0.end(), part.uv0.begin(), part.uv0.end());
        }

        if (uv1) {
            part.uv1.resize(count);
            joined.uv1.insert(joined.uv1.end(), part.uv1.begin(), part.uv1.end());
        }

        if (colors) {
            part.colors.resize(count, math::Color::white());
            joined.colors.insert(joined.colors.end(), part.colors.begin(), part.colors.end());
        }

        if (skinned) {
            if (!part.has(MeshData3D::Semantic::Joints)) {
                throw gltf::ReadError(gltf::ReadError::Problem::SkinMesh, std::format("The primitive of slot {} of the {} has no joints, while the other primitives of its skinned mesh have them. Export the model again from the tool that made it, so it follows glTF 2.0.", slot, owner));
            }

            joined.joints.insert(joined.joints.end(), part.joints.begin(), part.joints.end());
            joined.weights.insert(joined.weights.end(), part.weights.begin(), part.weights.end());
        }

        for (const std::uint32_t corner : part.indices) {
            joined.indices.push_back(offset + corner);
        }

        appendTargets(joined, part, targetNormals, targetTangents);
        joined.submeshes.push_back({.firstIndex = firstIndex, .indexCount = static_cast<std::uint32_t>(part.indices.size()), .material = slot});
    }

    joined.recomputeBounds();
    return joined;
}

// A target moves the vertices of a primitive that gives it no offsets by nothing.
void GltfMesh3D::appendTargets(MeshData3D& joined, const MeshData3D& part, const std::vector<bool>& normals, const std::vector<bool>& tangents) {
    const std::size_t count = part.positions.size();
    for (std::size_t target = 0; target < joined.morphTargets.size(); ++target) {
        const MeshData3D::MorphTarget& source = part.morphTargets[target];
        MeshData3D::MorphTarget& into = joined.morphTargets[target];
        appendOffsets(into.positions, source.positions, count);
        if (normals[target]) {
            appendOffsets(into.normals, source.normals, count);
        }

        if (tangents[target]) {
            appendOffsets(into.tangents, source.tangents, count);
        }
    }
}

void GltfMesh3D::appendOffsets(std::vector<math::Vec3>& values, const std::vector<math::Vec3>& added, std::size_t count) {
    const std::size_t start = values.size();
    values.insert(values.end(), added.begin(), added.end());
    values.resize(start + count, math::Vec3{});
}

bool GltfMesh3D::anyHas(std::span<const MeshData3D> parts, MeshData3D::Semantic semantic) noexcept {
    return std::ranges::any_of(parts, [semantic](const MeshData3D& part) { return part.has(semantic); });
}

// The names of the morph targets that the `extras` of a mesh give, as the tools that write glTF agree on, or none unless it names every target.
std::vector<std::string> GltfMesh3D::readTargetNames(const gltf::Mesh& mesh) {
    std::vector<std::string> names;
    const auto found = mesh.extras.is_object() ? mesh.extras.find("targetNames") : mesh.extras.end();
    if (found == mesh.extras.end() || !found->is_array() || found->size() != mesh.getTargetCount()) {
        return names;
    }

    for (const core::Json& name : *found) {
        if (!name.is_string()) {
            return {};
        }

        names.push_back(name.get<std::string>());
    }

    return names;
}

std::vector<math::Vec2> GltfMesh3D::readVec2(const gltf::Document& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader::readFloats(document, accessor);
    std::vector<math::Vec2> result(values.size() / 2);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = {values[index * 2], values[index * 2 + 1]};
    }

    return result;
}

std::vector<math::Vec3> GltfMesh3D::readVec3(const gltf::Document& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader::readFloats(document, accessor);
    std::vector<math::Vec3> result(values.size() / 3);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = {values[index * 3], values[index * 3 + 1], values[index * 3 + 2]};
    }

    return result;
}

std::vector<math::Vec4> GltfMesh3D::readVec4(const gltf::Document& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader::readFloats(document, accessor);
    std::vector<math::Vec4> result(values.size() / 4);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = {values[index * 4], values[index * 4 + 1], values[index * 4 + 2], values[index * 4 + 3]};
    }

    return result;
}

// The colors of the vertices are linear, with three numbers or four, and three leave them opaque.
std::vector<math::Color> GltfMesh3D::readColors(const gltf::Document& document, std::size_t accessor) {
    const std::vector<float> values = gltf::AccessorReader::readFloats(document, accessor);
    const std::size_t components = document.accessors.at(accessor).getComponentCount();
    std::vector<math::Color> result(values.size() / components);
    for (std::size_t index = 0; index < result.size(); ++index) {
        const float* color = values.data() + index * components;
        result[index] = {color[0], color[1], color[2], components == 4 ? color[3] : 1.0F};
    }

    return result;
}

bool GltfMesh3D::drawsTriangles(gltf::Mesh::Primitive::Mode mode) noexcept {
    return mode == gltf::Mesh::Primitive::Mode::Triangles || mode == gltf::Mesh::Primitive::Mode::TriangleStrip || mode == gltf::Mesh::Primitive::Mode::TriangleFan;
}

} // namespace haylen::graphics3d
