#include "model/MeshRepacker.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include "3d/gltf/Quantizer.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"

namespace haylen::tools::model {

// A mesh stays as it is when a part of it would not survive the meshes of Haylen, which draw triangles and keep one set of joints and two sets of texture coordinates.
std::string MeshRepacker::findReason(const gltf::Document& document, std::size_t mesh) {
    using Mode = gltf::Mesh::Primitive::Mode;
    const std::vector<gltf::Mesh::Primitive>& primitives = document.meshes[mesh].primitives;
    for (const gltf::Mesh::Primitive& primitive : primitives) {
        const bool same = std::ranges::equal(primitive.attributes, primitives.front().attributes, {}, &gltf::Mesh::Attribute::name, &gltf::Mesh::Attribute::name);
        if (!same) {
            return "its primitives hold different attributes, which one mesh of Haylen would give them all";
        }
        if (primitive.mode != Mode::Triangles && primitive.mode != Mode::TriangleStrip && primitive.mode != Mode::TriangleFan) {
            return "it draws points or lines";
        }
        for (const gltf::Mesh::Attribute& attribute : primitive.attributes) {
            if (std::ranges::find(kAttributes, attribute.name) == kAttributes.end()) {
                return std::format("it holds the attribute \"{}\", which the meshes of Haylen do not keep", attribute.name);
            }
        }
        for (const std::vector<gltf::Mesh::Attribute>& target : primitive.targets) {
            for (const gltf::Mesh::Attribute& attribute : target) {
                if (attribute.name != "POSITION" && attribute.name != "NORMAL" && attribute.name != "TANGENT") {
                    return std::format("a morph target of it moves the attribute \"{}\", which the meshes of Haylen do not keep", attribute.name);
                }
            }
        }
        if (primitive.material && document.materials[*primitive.material].impostor) {
            return "it holds the views of an impostor, whose flat mesh keeps the box of the model";
        }
        if (gltf::Mesh::Attribute::find(primitive.attributes, "JOINTS_0") && findJointCount(document, mesh) == 0) {
            return "its joints belong to no skin of a node";
        }
    }
    if (document.meshes[mesh].manifold && !joinsByPosition(document, document.meshes[mesh])) {
        return "its manifold keeps apart vertices at one position, which a preparation could not tell apart once it moves them";
    }
    return {};
}

std::string MeshRepacker::findNodeReason(const gltf::Document& document, std::size_t node) {
    const gltf::Node& source = document.nodes[node];
    if (source.skin) {
        return "a skin bends its mesh";
    }

    // clang-format off
    const bool level = std::ranges::any_of(document.nodes, [node](const gltf::Node& owner) {
        return std::ranges::find(owner.lods, node) != owner.lods.end();
    });
    // clang-format on
    if (level || !source.lods.empty()) {
        return "it has levels of detail, which the profiles of \"models\" of \"haylen.json\" make after the bake";
    }
    if (std::ranges::any_of(document.meshes[*source.mesh].primitives, [](const gltf::Mesh::Primitive& primitive) { return !primitive.targets.empty(); })) {
        return "its mesh has morph targets";
    }

    const std::string reason = findReason(document, *source.mesh);
    return reason.empty() ? reason : "a part of its mesh would get lost: " + reason;
}

// The manifold of a mesh joins its vertices by their positions when every vertex of one position becomes one vertex of the manifold, so a manifold that the prepared positions join again is the same solid.
bool MeshRepacker::joinsByPosition(const gltf::Document& document, const gltf::Mesh& mesh) {
    std::vector<std::uint32_t> corners;
    for (const gltf::Mesh::Primitive& primitive : mesh.primitives) {
        const std::vector<std::uint32_t> part = gltf::AccessorReader::readUnsigned(document, *primitive.indices);
        corners.insert(corners.end(), part.begin(), part.end());
    }

    const std::vector<std::uint32_t> solid = gltf::AccessorReader::readUnsigned(document, *mesh.manifold->primitive.indices);
    const std::vector<double> positions = gltf::AccessorReader::readDoubles(document, *mesh.manifold->primitive.findAttribute("POSITION"));
    std::map<std::array<double, 3>, std::uint32_t> joined;
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const std::size_t vertex = corners[corner] * std::size_t{3};
        const std::array<double, 3> position{positions[vertex], positions[vertex + 1], positions[vertex + 2]};
        const auto [entry, added] = joined.emplace(position, solid[corner]);
        if (!added && entry->second != solid[corner]) {
            return false;
        }
    }
    return true;
}

std::size_t MeshRepacker::findJointCount(const gltf::Document& document, std::size_t mesh) {
    for (const gltf::Node& node : document.nodes) {
        if (node.mesh == mesh && node.skin) {
            return document.skins[*node.skin].joints.size();
        }
    }
    return 0;
}

// The indices of the primitives of one level lie one after another in one buffer view, in 16 bits while the vertices fit in them.
core::Json MeshRepacker::writePrimitives(GltfRepacker& repacker, const core::Json& original, const graphics3d::MeshData3D& data, std::span<const graphics3d::MeshData3D::Submesh> submeshes, const core::Json& attributes, const core::Json& targets, GltfRepacker::Use use) {
    const auto highest = static_cast<std::uint32_t>(data.getVertexCount());
    std::vector<GltfRepacker::Data> parts;
    std::vector<std::uint32_t> materials;
    for (const graphics3d::MeshData3D::Submesh& submesh : submeshes) {
        if (submesh.indexCount == 0) {
            continue;
        }

        std::vector<std::uint32_t> corners(submesh.indexCount);
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            corners[corner] = data.getCorner(submesh.firstIndex + corner);
        }
        parts.push_back(writeIntegers(corners, highest, use));
        materials.push_back(submesh.material);
    }

    const std::vector<std::size_t> indices = repacker.addShared(std::move(parts));
    core::Json primitives = core::Json::array();
    for (std::size_t part = 0; part < materials.size(); ++part) {
        primitives.push_back(writePrimitive(original["primitives"][materials[part]], attributes, indices[part], targets));
    }
    return primitives;
}

// The manifold joins the prepared vertices of each position into the first of them, and its merges name each place of the indices of the primitives that the join changes, in order.
void MeshRepacker::writeManifold(GltfRepacker& repacker, core::Json& mesh, const graphics3d::MeshData3D& data, std::size_t positions) {
    std::map<std::array<float, 3>, std::uint32_t> firsts;
    std::vector<std::uint32_t> joined(data.getVertexCount());
    for (std::uint32_t vertex = 0; vertex < joined.size(); ++vertex) {
        const math::Vec3 position = data.positions[vertex];
        joined[vertex] = firsts.emplace(std::array{position.x, position.y, position.z}, vertex).first->second;
    }

    std::vector<std::uint32_t> solid;
    std::vector<std::uint32_t> places;
    std::vector<std::uint32_t> values;
    for (const graphics3d::MeshData3D::Submesh& submesh : data.getSubmeshes()) {
        for (std::uint32_t corner = submesh.firstIndex; corner < submesh.firstIndex + submesh.indexCount; ++corner) {
            const std::uint32_t vertex = data.getCorner(corner);
            if (joined[vertex] != vertex) {
                places.push_back(static_cast<std::uint32_t>(solid.size()));
                values.push_back(joined[vertex]);
            }
            solid.push_back(joined[vertex]);
        }
    }

    core::Json& manifold = mesh["extensions"]["EXT_mesh_manifold"];
    const auto highest = static_cast<std::uint32_t>(data.getVertexCount());
    manifold["manifoldPrimitive"]["attributes"] = {{"POSITION", positions}};
    manifold["manifoldPrimitive"]["indices"] = repacker.add(writeIntegers(solid, highest, GltfRepacker::Use::OrderedIndices));
    manifold.erase("mergeIndices");
    manifold.erase("mergeValues");
    if (!places.empty()) {
        manifold["mergeIndices"] = repacker.add(writeIntegers(places, static_cast<std::uint32_t>(solid.size()), GltfRepacker::Use::Other));
        manifold["mergeValues"] = repacker.add(writeIntegers(values, highest, GltfRepacker::Use::Other));
    }
}

// A primitive keeps its material, its variants, its extras and its other extensions, while its data is the data of the prepared mesh and Draco no longer holds it.
core::Json MeshRepacker::writePrimitive(const core::Json& original, const core::Json& attributes, std::size_t indices, const core::Json& targets) {
    core::Json primitive = original;
    primitive["attributes"] = attributes;
    primitive["indices"] = indices;
    primitive.erase("mode");
    primitive.erase("targets");
    if (!targets.empty()) {
        primitive["targets"] = targets;
    }
    if (primitive.contains("extensions")) {
        primitive["extensions"].erase("KHR_draco_mesh_compression");
        if (primitive["extensions"].empty()) {
            primitive.erase("extensions");
        }
    }
    return primitive;
}

// Positions keep their floats with their bounds, which the format asks of them, and quantization keeps normals and tangents in bytes, texture coordinates that lie in 0 to 1 and colors in 16 bits, and weights in bytes that add up to one.
core::Json MeshRepacker::writeAttributes(GltfRepacker& repacker, const graphics3d::MeshData3D& data, bool quantize) {
    using Type = gltf::Accessor::Type;
    using Component = gltf::Accessor::ComponentType;
    const std::size_t count = data.getVertexCount();
    core::Json attributes{{"POSITION", repacker.add(writeFloats(asFloats(data.positions), Type::Vec3, count, true))}};
    if (!data.normals.empty()) {
        const std::span<const float> values = asFloats(data.normals);
        attributes["NORMAL"] = repacker.add(quantize ? writeNormalized(values, Type::Vec3, count, Component::Byte) : writeFloats(values, Type::Vec3, count, false));
    }
    if (!data.tangents.empty()) {
        const std::span<const float> values = asFloats(data.tangents);
        attributes["TANGENT"] = repacker.add(quantize ? writeNormalized(values, Type::Vec4, count, Component::Byte) : writeFloats(values, Type::Vec4, count, false));
    }

    // The sets of a primitive skip no number, so a mesh that has only the coordinates of its lightmap gets a first set of zeros, which is what its textures read without one.
    const std::vector<math::Vec2> zeros(data.uv0.empty() && !data.uv1.empty() ? count : 0);
    const std::array<std::pair<const char*, const std::vector<math::Vec2>*>, 2> sets{{{"TEXCOORD_0", zeros.empty() ? &data.uv0 : &zeros}, {"TEXCOORD_1", &data.uv1}}};
    for (const auto& [name, set] : sets) {
        if (set->empty()) {
            continue;
        }
        const std::span<const float> values = asFloats(*set);
        attributes[name] = repacker.add(quantize && gltf::Quantizer::isUnitRange(values) ? writeNormalized(values, Type::Vec2, count, Component::UnsignedShort) : writeFloats(values, Type::Vec2, count, false));
    }

    if (!data.colors.empty()) {
        const std::span<const float> values = asFloats(data.colors);
        attributes["COLOR_0"] = repacker.add(quantize && gltf::Quantizer::isUnitRange(values) ? writeNormalized(values, Type::Vec4, count, Component::UnsignedShort) : writeFloats(values, Type::Vec4, count, false));
    }
    if (!data.joints.empty()) {
        attributes["JOINTS_0"] = repacker.add(writeJoints(data.joints));
        attributes["WEIGHTS_0"] = repacker.add(quantize ? writeWeights(data.weights) : writeFloats(asFloats(data.weights), Type::Vec4, count, false));
    }
    return attributes;
}

core::Json MeshRepacker::writeTargets(GltfRepacker& repacker, const graphics3d::MeshData3D& data) {
    core::Json targets = core::Json::array();
    const std::size_t count = data.getVertexCount();
    for (const graphics3d::MeshData3D::MorphTarget& morph : data.morphTargets) {
        core::Json target = core::Json::object();
        const std::array<std::pair<const char*, const std::vector<math::Vec3>*>, 3> moved{{{"POSITION", &morph.positions}, {"NORMAL", &morph.normals}, {"TANGENT", &morph.tangents}}};
        for (const auto& [name, values] : moved) {
            if (!values->empty()) {
                target[name] = repacker.add(writeFloats(asFloats(*values), gltf::Accessor::Type::Vec3, count, std::string_view(name) == "POSITION"));
            }
        }
        targets.push_back(std::move(target));
    }
    return targets;
}

// Integers below `highest` take 16 bits while it fits in them, and 32 bits otherwise.
GltfRepacker::Data MeshRepacker::writeIntegers(std::span<const std::uint32_t> values, std::uint32_t highest, GltfRepacker::Use use) {
    const bool small = highest <= std::numeric_limits<std::uint16_t>::max();
    const std::size_t width = small ? 2 : 4;
    GltfRepacker::Data data{.componentType = small ? gltf::Accessor::ComponentType::UnsignedShort : gltf::Accessor::ComponentType::UnsignedInt, .type = gltf::Accessor::Type::Scalar, .normalized = false, .count = values.size(), .bytes = {}, .min = {}, .max = {}, .use = use};
    data.bytes.reserve(values.size() * width);
    for (const std::uint32_t value : values) {
        for (std::size_t byte = 0; byte < width; ++byte) {
            data.bytes.push_back(static_cast<std::uint8_t>((value >> (8U * byte)) & 0xFFU));
        }
    }
    return data;
}

GltfRepacker::Data MeshRepacker::writeFloats(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, bool bounds) {
    const std::size_t components = gltf::Accessor::getComponentCount(type);
    GltfRepacker::Data data{.componentType = gltf::Accessor::ComponentType::Float, .type = type, .normalized = false, .count = count, .bytes = std::vector<std::uint8_t>(values.size() * sizeof(float)), .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
    std::memcpy(data.bytes.data(), values.data(), data.bytes.size());
    if (!bounds) {
        return data;
    }

    data.min.assign(components, std::numeric_limits<double>::max());
    data.max.assign(components, std::numeric_limits<double>::lowest());
    for (std::size_t value = 0; value < values.size(); ++value) {
        data.min[value % components] = std::min(data.min[value % components], static_cast<double>(values[value]));
        data.max[value % components] = std::max(data.max[value % components], static_cast<double>(values[value]));
    }
    return data;
}

GltfRepacker::Data MeshRepacker::writeNormalized(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, gltf::Accessor::ComponentType componentType) {
    std::vector<std::uint8_t> bytes = componentType == gltf::Accessor::ComponentType::Byte ? asBytes(std::span<const std::int8_t>(gltf::Quantizer::toSignedBytes(values))) : asBytes(std::span<const std::uint16_t>(gltf::Quantizer::toShorts(values)));
    return {.componentType = componentType, .type = type, .normalized = true, .count = count, .bytes = std::move(bytes), .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
}

GltfRepacker::Data MeshRepacker::writeWeights(std::span<const math::Vec4> weights) {
    const std::span<const float> values(reinterpret_cast<const float*>(weights.data()), weights.size() * 4);
    return {.componentType = gltf::Accessor::ComponentType::UnsignedByte, .type = gltf::Accessor::Type::Vec4, .normalized = true, .count = weights.size(), .bytes = gltf::Quantizer::toWeightBytes(values, 4), .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
}

// Joints take bytes when every joint fits in one, and 16 bits otherwise, as the format allows both.
GltfRepacker::Data MeshRepacker::writeJoints(std::span<const std::array<std::uint16_t, 4>> joints) {
    const std::span<const std::uint16_t> values(reinterpret_cast<const std::uint16_t*>(joints.data()), joints.size() * 4);
    std::optional<std::vector<std::uint8_t>> small = gltf::Quantizer::toJointBytes(values);
    const gltf::Accessor::ComponentType componentType = small ? gltf::Accessor::ComponentType::UnsignedByte : gltf::Accessor::ComponentType::UnsignedShort;
    return {.componentType = componentType, .type = gltf::Accessor::Type::Vec4, .normalized = false, .count = joints.size(), .bytes = small ? std::move(*small) : asBytes(values), .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
}

} // namespace haylen::tools::model
