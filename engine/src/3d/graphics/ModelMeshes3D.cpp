#include "3d/graphics/ModelMeshes3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "3d/gltf/Quantizer3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::graphics3d {

ModelMeshes3D::ModelMeshes3D(ModelPlan3D& owner, std::size_t mesh, ModelAccessors3D& writer) : plan(owner), source(owner.meshes[mesh]), data(source.kept->data), target(owner.document.meshes[mesh]), accessors(writer), places(data.getVertexCount(), kNoVertex) {}

std::vector<MeshData3D::Submesh> ModelMeshes3D::getSubmeshes(const ModelPlan3D::Mesh& mesh) {
    const MeshData3D& data = mesh.kept->data;
    std::vector<MeshData3D::Submesh> submeshes = mesh.level == 0 ? data.getSubmeshes() : data.lods[mesh.level - 1].submeshes;
    if (mesh.drawRange) {
        const std::uint32_t rangeEnd = mesh.drawRange->firstIndex + mesh.drawRange->indexCount;
        for (MeshData3D::Submesh& submesh : submeshes) {
            const std::uint32_t end = std::min(submesh.firstIndex + submesh.indexCount, rangeEnd);
            submesh.firstIndex = std::max(submesh.firstIndex, mesh.drawRange->firstIndex);
            submesh.indexCount = end > submesh.firstIndex ? end - submesh.firstIndex : 0;
        }
    }

    std::erase_if(submeshes, [](const MeshData3D::Submesh& submesh) { return submesh.indexCount == 0; });
    return submeshes;
}

void ModelMeshes3D::write(ModelPlan3D& plan, std::size_t mesh, ModelAccessors3D& accessors) {
    ModelMeshes3D writer(plan, mesh, accessors);
    for (const MeshData3D::Submesh& submesh : getSubmeshes(writer.source)) {
        writer.writeSubmesh(submesh);
    }

    writer.addTargetNames();
}

// The attributes of a primitive go in the order of their names.
void ModelMeshes3D::writeSubmesh(const MeshData3D::Submesh& submesh) {
    using Semantic = MeshData3D::Semantic;
    using Type = gltf::GltfAccessor3D::Type;
    using Use = ModelAccessors3D::Use;
    collectVertices(submesh);

    // A submesh past the last material draws with the last one.
    gltf::GltfMesh3D::Primitive primitive;
    const std::size_t material = source.materials[std::min<std::size_t>(submesh.material, source.materials.size() - 1)];
    primitive.material = material;
    if (data.has(Semantic::Color)) {
        addAttribute(primitive, {.name = "COLOR_0", .semantic = Semantic::Color, .type = Type::Vec4, .use = Use::Fractions});
    }

    if (source.skinned) {
        addWeights(primitive);
    }

    if (data.has(Semantic::Normal)) {
        addAttribute(primitive, {.name = "NORMAL", .semantic = Semantic::Normal, .type = Type::Vec3, .use = Use::Directions});
    }

    addAttribute(primitive, {.name = "POSITION", .semantic = Semantic::Position, .type = Type::Vec3, .bounds = true});
    if (data.has(Semantic::Normal) && data.has(Semantic::Tangent)) {
        addAttribute(primitive, {.name = "TANGENT", .semantic = Semantic::Tangent, .type = Type::Vec4, .use = Use::Directions});
    }

    addCoordinates(primitive, material);
    std::ranges::sort(primitive.attributes, {}, &gltf::GltfMesh3D::Attribute::name);
    addTargets(primitive);
    primitive.indices = accessors.addIndices(indices, vertices.size());
    accessors.compressTriangles(primitive);
    target.primitives.push_back(std::move(primitive));
}

void ModelMeshes3D::collectVertices(const MeshData3D::Submesh& submesh) {
    for (const std::uint32_t vertex : vertices) {
        places[vertex] = kNoVertex;
    }

    vertices.clear();
    indices.clear();
    indices.reserve(submesh.indexCount);
    for (std::uint32_t corner = submesh.firstIndex; corner < submesh.firstIndex + submesh.indexCount; ++corner) {
        const std::uint32_t vertex = data.getCorner(corner);
        if (places[vertex] == kNoVertex) {
            places[vertex] = static_cast<std::uint32_t>(vertices.size());
            vertices.push_back(vertex);
        }

        indices.push_back(places[vertex]);
    }
}

void ModelMeshes3D::addAttribute(gltf::GltfMesh3D::Primitive& primitive, const Attribute& attribute) {
    const std::size_t components = gltf::GltfAccessor3D::getComponentCount(attribute.type);
    std::vector<float> values;
    values.reserve(vertices.size() * components);
    for (const std::uint32_t vertex : vertices) {
        const std::array<float, 4> value = getValue(attribute.semantic, vertex);
        values.insert(values.end(), value.begin(), value.begin() + static_cast<std::ptrdiff_t>(components));
    }

    primitive.attributes.push_back({.name = attribute.name, .accessor = accessors.addFloats(values, attribute.type, attribute.use, attribute.bounds)});
}

// A mesh reads zeros for a set of texture coordinates that it lacks, while glTF needs every set that a material reads and no set without the ones before it.
void ModelMeshes3D::addCoordinates(gltf::GltfMesh3D::Primitive& primitive, std::size_t material) {
    std::size_t sets = data.has(MeshData3D::Semantic::Uv1) ? 2 : data.has(MeshData3D::Semantic::Uv0) ? 1 : 0;
    const gltf::GltfMaterial3D& read = plan.document.materials[material];
    const auto count = [&sets](const gltf::GltfMaterial3D::TextureInfo& texture) { sets = std::max<std::size_t>(sets, texture.texCoord + 1); };
    for (const gltf::GltfAnimationPointer3D::Texture slot : core::EnumNames<gltf::GltfAnimationPointer3D::Texture>::values()) {
        if (const gltf::GltfMaterial3D::TextureInfo* texture = gltf::GltfAnimationPointer3D::getTexture(read, slot)) {
            count(*texture);
        }
    }

    if (read.lightMap) {
        count(read.lightMap->texture);
        for (const std::optional<gltf::GltfMaterial3D::TextureInfo>* texture : {&read.lightMap->directionTexture, &read.lightMap->shadowMaskTexture}) {
            if (texture->has_value()) {
                count(**texture);
            }
        }
    }

    constexpr std::array<MeshData3D::Semantic, 2> kSets{MeshData3D::Semantic::Uv0, MeshData3D::Semantic::Uv1};
    for (std::size_t set = 0; set < std::min(sets, kSets.size()); ++set) {
        const std::string name = "TEXCOORD_" + std::to_string(set);
        if (data.has(kSets[set])) {
            addAttribute(primitive, {.name = name, .semantic = kSets[set], .type = gltf::GltfAccessor3D::Type::Vec2, .use = ModelAccessors3D::Use::Fractions});
            continue;
        }

        const std::vector<float> zeros(vertices.size() * 2, 0.0F);
        primitive.attributes.push_back({.name = name, .accessor = accessors.addFloats(zeros, gltf::GltfAccessor3D::Type::Vec2, ModelAccessors3D::Use::Fractions)});
    }
}

// The weights of a vertex add up to one, and a joint without weight is joint 0, as glTF asks.
void ModelMeshes3D::addWeights(gltf::GltfMesh3D::Primitive& primitive) {
    const std::optional<animation3d::SkinWeights3D>& packed = source.kept->skinWeights;
    const std::size_t influences = packed ? packed->getInfluenceCount() : 4;
    std::vector<std::uint16_t> joints;
    std::vector<float> weights;
    joints.reserve(vertices.size() * influences);
    weights.reserve(vertices.size() * influences);
    for (const std::uint32_t vertex : vertices) {
        const math::Vec4 held = packed ? math::Vec4{} : data.weights[vertex];
        const std::array<float, 4> own{held.x, held.y, held.z, held.w};
        const std::span<const float> all = packed ? packed->getWeights().subspan(vertex * influences, influences) : std::span<const float>(own);
        const std::span<const std::uint16_t> names = packed ? packed->getJoints().subspan(vertex * influences, influences) : std::span<const std::uint16_t>(data.joints[vertex]);
        float sum = 0.0F;
        for (const float weight : all) {
            sum += weight;
        }

        for (std::size_t place = 0; place < influences; ++place) {
            weights.push_back(sum > 0.0F ? all[place] / sum : (place == 0 ? 1.0F : 0.0F));
        }

        joints.insert(joints.end(), names.begin(), names.end());
    }

    const std::vector<std::uint8_t> bytes = accessors.isQuantized() ? gltf::Quantizer3D::toWeightBytes(weights, influences) : std::vector<std::uint8_t>();
    for (std::size_t place = 0; place < joints.size(); ++place) {
        const bool weighs = bytes.empty() ? weights[place] > 0.0F : bytes[place] > 0;
        joints[place] = weighs ? joints[place] : std::uint16_t{0};
    }

    for (std::size_t set = 0; set < influences / 4; ++set) {
        primitive.attributes.push_back({.name = "JOINTS_" + std::to_string(set), .accessor = accessors.addJoints(getSet<std::uint16_t>(joints, influences, set))});
        const std::size_t accessor = bytes.empty() ? accessors.addFloats(getSet<float>(weights, influences, set), gltf::GltfAccessor3D::Type::Vec4, ModelAccessors3D::Use::Vertices) : accessors.addWeights(getSet<std::uint8_t>(bytes, influences, set));
        primitive.attributes.push_back({.name = "WEIGHTS_" + std::to_string(set), .accessor = accessor});
    }
}

// A target moves only attributes that the primitive holds.
void ModelMeshes3D::addTargets(gltf::GltfMesh3D::Primitive& primitive) {
    using Type = gltf::GltfAccessor3D::Type;
    const bool hasNormals = primitive.findAttribute("NORMAL").has_value();
    const bool hasTangents = primitive.findAttribute("TANGENT").has_value();
    for (const MeshData3D::MorphTarget& morph : data.morphTargets) {
        std::vector<gltf::GltfMesh3D::Attribute> attributes;
        if (hasNormals && !morph.normals.empty()) {
            attributes.push_back({.name = "NORMAL", .accessor = accessors.addFloats(getDifferences(morph.normals), Type::Vec3, ModelAccessors3D::Use::Differences)});
        }

        attributes.push_back({.name = "POSITION", .accessor = accessors.addFloats(getDifferences(morph.positions), Type::Vec3, ModelAccessors3D::Use::Differences, true)});
        if (hasTangents && !morph.tangents.empty()) {
            attributes.push_back({.name = "TANGENT", .accessor = accessors.addFloats(getDifferences(morph.tangents), Type::Vec3, ModelAccessors3D::Use::Differences)});
        }

        primitive.targets.push_back(std::move(attributes));
    }
}

void ModelMeshes3D::addTargetNames() {
    const bool named = std::ranges::any_of(data.morphTargets, [](const MeshData3D::MorphTarget& morph) { return !morph.name.empty(); });
    if (!named) {
        return;
    }

    core::Json names = core::Json::array();
    for (const MeshData3D::MorphTarget& morph : data.morphTargets) {
        names.push_back(morph.name);
    }

    target.extras = core::Json{{"targetNames", std::move(names)}};
}

std::array<float, 4> ModelMeshes3D::getValue(MeshData3D::Semantic semantic, std::uint32_t vertex) {
    std::array<float, 4> value = data.getValue(semantic, vertex);
    switch (semantic) {
    case MeshData3D::Semantic::Normal:
        normalize(value, {0.0F, 1.0F, 0.0F});
        break;
    case MeshData3D::Semantic::Tangent:
        normalize(value, {1.0F, 0.0F, 0.0F});
        value[3] = value[3] < 0.0F ? -1.0F : 1.0F;
        break;
    case MeshData3D::Semantic::Color:
        for (float& channel : value) {
            const float clamped = std::clamp(channel, 0.0F, 1.0F);
            if (clamped != channel) {
                plan.warnings.insert("The colors of the vertices of a glTF file go from 0 to 1, so the export takes the nearest end for a color outside them.");
            }

            channel = clamped;
        }
        break;
    default:
        break;
    }

    return value;
}

void ModelMeshes3D::normalize(std::array<float, 4>& value, std::array<float, 3> fallback) noexcept {
    const float length = std::hypot(value[0], value[1], value[2]);
    for (std::size_t axis = 0; axis < fallback.size(); ++axis) {
        value[axis] = length > 0.0F ? value[axis] / length : fallback[axis];
    }
}

std::vector<float> ModelMeshes3D::getDifferences(std::span<const math::Vec3> differences) const {
    std::vector<float> values;
    values.reserve(vertices.size() * 3);
    for (const std::uint32_t vertex : vertices) {
        const math::Vec3 difference = differences.empty() ? math::Vec3{} : differences[vertex];
        values.insert(values.end(), {difference.x, difference.y, difference.z});
    }

    return values;
}

} // namespace haylen::graphics3d
