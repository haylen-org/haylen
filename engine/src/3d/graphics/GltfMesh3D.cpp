#include "3d/graphics/GltfMesh3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/GltfSplats3D.hpp"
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

    std::vector<MeshData3D> parts;
    Influences influences;
    const bool wide = hasWideSkin(document, std::span(&mesh, 1), jointCount);
    result.skippedPrimitives = readParts(document, mesh, {.jointCount = jointCount, .materials = materials, .influences = wide ? &influences : nullptr}, result.mesh, parts);
    result.mesh.splats = GltfSplats3D::read(document, mesh);
    if (parts.empty()) {
        return result;
    }

    result.mesh.data = join(parts, owner);
    placeInfluences(result.mesh, std::move(influences), jointCount);

    // The weights of the nodes start from those of the mesh, which are zero where the file names none.
    const std::size_t targets = result.mesh.data.morphTargets.size();
    result.mesh.weights = source.weights;
    result.mesh.weights.resize(targets, 0.0F);
    return result;
}

GltfMesh3D::Result GltfMesh3D::readLevels(const gltf::Document& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::size_t jointCount, std::span<const ModelData3D::Material> materials) {
    const std::string owner = std::format("levels of detail of node {} of the glTF file \"{}\"", node, document.file);
    Result result;
    result.mesh.name = document.meshes.at(meshes.front()).name;
    result.mesh.variantMaterials.resize(document.variants.size());

    std::vector<MeshData3D> parts;
    std::vector<std::size_t> firstParts;
    Influences influences;
    const Source source{.jointCount = jointCount, .materials = materials, .influences = hasWideSkin(document, meshes, jointCount) ? &influences : nullptr};
    for (const std::size_t mesh : meshes) {
        firstParts.push_back(parts.size());
        result.skippedPrimitives += readParts(document, mesh, source, result.mesh, parts);
        if (parts.size() == firstParts.back()) {
            throw gltf::ReadError(gltf::ReadError::Problem::InvalidValue, std::format("The mesh {} of the {} draws no triangles, so its level draws nothing. Give every level a mesh of triangles.", mesh, owner));
        }
    }

    firstParts.push_back(parts.size());
    result.mesh.data = join(parts, owner);
    placeInfluences(result.mesh, std::move(influences), jointCount);

    // The submeshes of the joined parts split into the mesh and its levels, and the screen sizes past the meshes leave the lowest level for nothing.
    const std::vector<MeshData3D::Submesh> submeshes = std::move(result.mesh.data.submeshes);
    const auto first = submeshes.begin();
    result.mesh.data.submeshes.assign(first, first + static_cast<std::ptrdiff_t>(firstParts[1]));
    for (std::size_t level = 1; level <= screenSizes.size(); ++level) {
        MeshData3D::Lod lod{.screenSize = screenSizes[level - 1]};
        if (level < meshes.size()) {
            lod.submeshes.assign(first + static_cast<std::ptrdiff_t>(firstParts[level]), first + static_cast<std::ptrdiff_t>(firstParts[level + 1]));
        }

        lowerMaterials(document, level, result.mesh, lod.submeshes);
        result.mesh.data.lods.push_back(std::move(lod));
    }

    result.mesh.weights = document.meshes[meshes.front()].weights;
    result.mesh.weights.resize(result.mesh.data.morphTargets.size(), 0.0F);
    result.mesh.contourNormals = result.mesh.data.makeContourNormals();
    return result;
}

// A material with lower levels of `MSFT_lod` draws a level of detail of the node with its own level of the same place, or its lowest past its levels, so a far node draws with its lighter materials. Each lowered submesh takes a slot of its own, in every variant of the materials too.
void GltfMesh3D::lowerMaterials(const gltf::Document& document, std::size_t level, ModelData3D::Mesh& mesh, std::vector<MeshData3D::Submesh>& submeshes) {
    // clang-format off
    const auto lower = [&document, level](std::optional<std::size_t> material) -> std::optional<std::size_t> {
        if (!material || document.materials[*material].lods.empty()) {
            return material;
        }

        const std::vector<std::size_t>& levels = document.materials[*material].lods;
        return levels[std::min(level, levels.size()) - 1];
    };
    // clang-format on

    for (MeshData3D::Submesh& submesh : submeshes) {
        const std::optional<std::size_t> material = mesh.materials[submesh.material];
        if (lower(material) == material) {
            continue;
        }

        const auto slot = static_cast<std::uint32_t>(mesh.materials.size());
        mesh.materials.push_back(lower(material));
        for (std::vector<std::optional<std::size_t>>& variant : mesh.variantMaterials) {
            variant.push_back(lower(variant[submesh.material]));
        }

        submesh.material = slot;
    }
}

// Every primitive of triangles of a mesh becomes a part with the material of its slot, and the primitives of points and lines stay out, which the count returns besides the points of gaussian splats, which the cloud of the mesh draws.
std::size_t GltfMesh3D::readParts(const gltf::Document& document, std::size_t mesh, const Source& source, ModelData3D::Mesh& into, std::vector<MeshData3D>& parts) {
    std::size_t skipped = 0;
    const std::vector<gltf::Mesh::Primitive>& primitives = document.meshes.at(mesh).primitives;
    for (std::size_t primitive = 0; primitive < primitives.size(); ++primitive) {
        const gltf::Mesh::Primitive& entry = primitives[primitive];
        if (entry.gaussianSplatting) {
            continue;
        }

        if (!drawsTriangles(entry.mode)) {
            ++skipped;
            continue;
        }

        parts.push_back(readPrimitive(document, mesh, primitive, source));
        into.materials.push_back(entry.material);
        for (std::size_t variant = 0; variant < document.variants.size(); ++variant) {
            into.variantMaterials[variant].push_back(entry.findMaterial(variant));
        }
    }

    return skipped;
}

bool GltfMesh3D::hasWideSkin(const gltf::Document& document, std::span<const std::size_t> meshes, std::size_t jointCount) {
    // clang-format off
    return jointCount > 0 && std::ranges::any_of(meshes, [&document](std::size_t mesh) {
        return std::ranges::any_of(document.meshes.at(mesh).primitives, [](const gltf::Mesh::Primitive& primitive) { return drawsTriangles(primitive.mode) && primitive.findAttribute("JOINTS_1"); });
    });
    // clang-format on
}

// The influences of every vertex take the place of the four that the vertices of the mesh hold.
void GltfMesh3D::placeInfluences(ModelData3D::Mesh& mesh, Influences influences, std::size_t jointCount) {
    if (influences.joints.empty()) {
        return;
    }

    mesh.skinWeights.emplace(kWideInfluences, std::move(influences.joints), std::move(influences.weights), jointCount);
    mesh.data.joints.clear();
    mesh.data.weights.clear();
}

void GltfMesh3D::addInfluences(const gltf::Document& document, std::size_t mesh, std::size_t primitive, const Source& source, std::span<const std::uint32_t> corners) {
    const animation3d::SkinWeights3D skin = animation3d::SkinWeights3D::fromGltf(document, mesh, primitive, source.jointCount, kWideInfluences);
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    if (corners.empty()) {
        source.influences->joints.insert(source.influences->joints.end(), joints.begin(), joints.end());
        source.influences->weights.insert(source.influences->weights.end(), weights.begin(), weights.end());
        return;
    }

    for (const std::uint32_t vertex : corners) {
        const auto first = static_cast<std::ptrdiff_t>(vertex * kWideInfluences);
        const auto last = first + static_cast<std::ptrdiff_t>(kWideInfluences);
        source.influences->joints.insert(source.influences->joints.end(), joints.begin() + first, joints.begin() + last);
        source.influences->weights.insert(source.influences->weights.end(), weights.begin() + first, weights.begin() + last);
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
MeshData3D GltfMesh3D::readPrimitive(const gltf::Document& document, std::size_t mesh, std::size_t primitive, const Source& against) {
    const gltf::Mesh::Primitive& source = document.meshes[mesh].primitives[primitive];
    const std::array<std::uint32_t, 2> sets = findCoordinateSets(document, mesh, primitive, against.materials);
    MeshData3D part;
    const std::optional<std::size_t> positions = source.findAttribute("POSITION");
    if (!positions) {
        throw gltf::ReadError(gltf::ReadError::Problem::MissingProperty, std::format("The primitive {} of mesh {} of the glTF file \"{}\" has no positions, so it draws nothing. Export the model again from the tool that made it, so it follows glTF 2.0.", primitive, mesh, document.file));
    }

    part.positions = readVec3(document, *positions);
    if (const std::optional<std::size_t> normals = source.findAttribute("NORMAL")) {
        part.normals = readVec3(document, *normals);
    }

    if (const std::optional<std::size_t> tangents = source.findAttribute("TANGENT")) {
        part.tangents = readVec4(document, *tangents);
    }

    if (const std::optional<std::size_t> uv0 = source.findAttribute(std::format("TEXCOORD_{}", sets[0]))) {
        part.uv0 = readVec2(document, *uv0);
    }

    if (const std::optional<std::size_t> uv1 = source.findAttribute(std::format("TEXCOORD_{}", sets[1]))) {
        part.uv1 = readVec2(document, *uv1);
    }

    if (const std::optional<std::size_t> colors = source.findAttribute("COLOR_0")) {
        part.colors = readColors(document, *colors);
    }

    readSkin(document, mesh, primitive, against.jointCount, part);
    part.indices = readTriangles(document, source, part.positions.size());
    readTargets(document, source, readTargetNames(document.meshes[mesh]), part);
    const bool flat = part.normals.empty();
    if (against.influences != nullptr) {
        addInfluences(document, mesh, primitive, against, flat ? std::span<const std::uint32_t>(part.indices) : std::span<const std::uint32_t>());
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

    const animation3d::SkinWeights3D skin = animation3d::SkinWeights3D::fromGltf(document, mesh, primitive, jointCount, 4);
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
std::vector<std::uint32_t> GltfMesh3D::readTriangles(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices) {
    std::vector<std::uint32_t> corners;
    if (primitive.indices) {
        corners = gltf::AccessorReader::readUnsigned(document, *primitive.indices);
    } else {
        corners.resize(vertices);
        for (std::size_t vertex = 0; vertex < vertices; ++vertex) {
            corners[vertex] = static_cast<std::uint32_t>(vertex);
        }
    }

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
MeshData3D GltfMesh3D::join(std::vector<MeshData3D>& parts, const std::string& owner) {
    const bool tangents = std::ranges::all_of(parts, [](const MeshData3D& part) { return part.has(MeshData3D::Semantic::Tangent); });
    const bool uv0 = anyHas(parts, MeshData3D::Semantic::Uv0);
    const bool uv1 = anyHas(parts, MeshData3D::Semantic::Uv1);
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

    for (std::uint32_t slot = 0; slot < parts.size(); ++slot) {
        MeshData3D& part = parts[slot];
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
