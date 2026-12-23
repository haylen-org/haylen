#include "model/ModelPreparer.hpp"

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>

#include "3d/graphics/GltfMesh3D.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/io/Package.hpp"
#include "model/GltfFileWriter.hpp"

namespace haylen::tools::model {

void ModelPreparer::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("ModelPreparation");
    type.field<&Options::weld>("weld", {.flags = {.serialize = true, .inspect = true}, .hint = "Joins the vertices that hold the same values."});
    type.field<&Options::optimize>("optimize", {.flags = {.serialize = true, .inspect = true}, .hint = "Orders the triangles and vertices in the order that draws them fastest."});
    type.field<&Options::quantize>("quantize", {.flags = {.serialize = true, .inspect = true}, .hint = "Keeps the normals, tangents, texture coordinates, colors and weights in fewer bits."});
    type.field<&Options::compress>("compress", {.flags = {.serialize = true, .inspect = true}, .hint = "Compresses the buffers of the model."});
    type.field<&Options::tangents>("tangents", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the meshes that lack tangents the tangents of their normal maps."});
    type.field<&Options::lightmapUvs>("lightmapUvs", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the meshes that lack a second set of texture coordinates the coordinates of a lightmap."});
    type.defaults();
}

ModelPreparer::Result ModelPreparer::prepare(const std::filesystem::path& app, std::string_view model, std::string_view output, const Options& options, std::span<const double> levels) {
    if (std::filesystem::path(output).extension() != ".glb") {
        throw std::invalid_argument(std::format("The output \"{}\" is no GLB file. A preparation writes GLB files, such as \"models/ship.glb\".", output));
    }
    double previous = 1.0;
    for (const double share : levels) {
        if (!(share > 0.0 && share < previous)) {
            throw std::invalid_argument(std::format("The share {} of a level of detail must lie above 0 and below the share of the level before it, which is {}.", share, previous));
        }
        previous = share;
    }

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app);
    const gltf::Document document = gltf::Reader::read(*package, model);
    if (document.meshes.empty()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no meshes, so it has nothing to prepare.", document.file));
    }

    GltfFileWriter original(*package, model);
    GltfRepacker repacker(document, original.getJson());
    Result result{.meshes = {}, .bytesBefore = static_cast<std::size_t>(std::filesystem::file_size(app / "content" / std::filesystem::path(model))), .bytes = 0};
    std::set<std::size_t> written;
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        const std::string reason = findReason(document, mesh);
        if (!reason.empty()) {
            result.meshes.push_back({.mesh = mesh, .verticesBefore = 0, .vertices = 0, .trianglesBefore = 0, .triangles = 0, .levels = 0, .kept = reason});
            continue;
        }

        const graphics3d::MeshData3D before = graphics3d::GltfMesh3D::read(document, mesh, findJointCount(document, mesh), {}).mesh.data;
        const Prepared prepared{.mesh = mesh, .data = transform(before, options, levels, !hasLevels(document, mesh), document.meshes[mesh].manifold.has_value())};
        const std::vector<std::size_t> meshes = writeMesh(repacker, document, prepared, options);
        written.insert(meshes.begin(), meshes.end());

        std::size_t triangles = 0;
        for (const graphics3d::MeshData3D::Submesh& submesh : prepared.data.getSubmeshes()) {
            triangles += submesh.indexCount / 3;
        }
        result.meshes.push_back({.mesh = mesh, .verticesBefore = before.getVertexCount(), .vertices = prepared.data.getVertexCount(), .trianglesBefore = before.getIndexCount() / 3, .triangles = triangles, .levels = prepared.data.lods.size(), .kept = {}});
    }

    if (options.quantize && !written.empty()) {
        GltfRepacker::markExtension(repacker.getJson(), "KHR_mesh_quantization", true);
    }

    const std::vector<std::uint8_t> bytes = repacker.write(written, options.compress == Compression::Meshopt);
    GltfFileWriter::replace(app, output, bytes);
    result.bytes = bytes.size();
    return result;
}

// A mesh stays as it is when a part of it would not survive the meshes of Haylen, which draw triangles and keep one set of joints and two sets of texture coordinates.
std::string ModelPreparer::findReason(const gltf::Document& document, std::size_t mesh) {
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
        if (gltf::Mesh::Attribute::find(primitive.attributes, "JOINTS_0") && findJointCount(document, mesh) == 0) {
            return "its joints belong to no skin of a node";
        }
    }
    if (document.meshes[mesh].manifold && !joinsByPosition(document, document.meshes[mesh])) {
        return "its manifold keeps apart vertices at one position, which a preparation could not tell apart once it moves them";
    }
    return {};
}

// The manifold of a mesh joins its vertices by their positions when every vertex of one position becomes one vertex of the manifold, so a manifold that the prepared positions join again is the same solid.
bool ModelPreparer::joinsByPosition(const gltf::Document& document, const gltf::Mesh& mesh) {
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

std::size_t ModelPreparer::findJointCount(const gltf::Document& document, std::size_t mesh) {
    for (const gltf::Node& node : document.nodes) {
        if (node.mesh == mesh && node.skin) {
            return document.skins[*node.skin].joints.size();
        }
    }
    return 0;
}

// A mesh of a node that already has levels of detail, or of a node that is a level of another, keeps the levels of the file.
bool ModelPreparer::hasLevels(const gltf::Document& document, std::size_t mesh) {
    std::set<std::size_t> levels;
    for (const gltf::Node& node : document.nodes) {
        levels.insert(node.lods.begin(), node.lods.end());
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (document.nodes[node].mesh == mesh && (!document.nodes[node].lods.empty() || levels.contains(node))) {
            return true;
        }
    }
    return false;
}

// The vertices of a manifold mesh weld only where every value is the same, since a weld within a tolerance could close a triangle of the solid into a line.
graphics3d::MeshData3D ModelPreparer::transform(graphics3d::MeshData3D data, const Options& options, std::span<const double> levels, bool levelsAllowed, bool manifold) {
    using graphics3d::MeshTools3D;
    if (options.weld) {
        data = manifold ? MeshTools3D::reindex(data) : MeshTools3D::weld(data, {});
    }
    if (options.tangents && data.tangents.empty() && !data.normals.empty() && !data.uv0.empty()) {
        data.generateTangents();
    }
    if (options.lightmapUvs && data.uv1.empty()) {
        data = MeshTools3D::unwrap(data, {});
    }
    if (options.optimize) {
        data = MeshTools3D::optimize(data);
    }
    if (!levels.empty() && levelsAllowed) {
        addLevels(data, levels);
    }
    return data;
}

// Each level simplifies the level before it toward its share of the triangles of the mesh, so the levels nest, orders its triangles for the cache of vertices, and draws while the mesh covers less than half the share of the screen of the level before it.
void ModelPreparer::addLevels(graphics3d::MeshData3D& data, std::span<const double> levels) {
    if (data.indices.empty()) {
        data.indices.resize(data.getVertexCount());
        for (std::uint32_t vertex = 0; vertex < data.indices.size(); ++vertex) {
            data.indices[vertex] = vertex;
        }
    }

    data.submeshes = data.getSubmeshes();
    data.lods.clear();
    const std::vector<graphics3d::MeshData3D::Submesh> base = data.submeshes;
    std::vector<graphics3d::MeshData3D::Submesh> previous = base;
    const auto* positions = reinterpret_cast<const float*>(data.positions.data());
    float screenSize = 0.5F;
    for (const double share : levels) {
        graphics3d::MeshData3D::Lod lod{.screenSize = screenSize, .submeshes = {}};
        bool simpler = false;
        for (std::size_t part = 0; part < previous.size(); ++part) {
            const graphics3d::MeshData3D::Submesh& from = previous[part];
            const std::vector<std::uint32_t> source(data.indices.begin() + from.firstIndex, data.indices.begin() + from.firstIndex + from.indexCount);
            const std::size_t target = static_cast<std::size_t>(static_cast<double>(base[part].indexCount / 3) * share) * 3;
            std::vector<std::uint32_t> simplified(source.size());
            const std::size_t count = meshopt_simplify(simplified.data(), source.data(), source.size(), positions, data.getVertexCount(), sizeof(math::Vec3), target, 0.05F, 0, nullptr);
            simpler = simpler || count < source.size();
            simplified.resize(count);
            meshopt_optimizeVertexCache(simplified.data(), simplified.data(), count, data.getVertexCount());
            lod.submeshes.push_back({static_cast<std::uint32_t>(data.indices.size()), static_cast<std::uint32_t>(count), from.material});
            data.indices.insert(data.indices.end(), simplified.begin(), simplified.end());
        }

        if (!simpler) {
            data.indices.resize(lod.submeshes.front().firstIndex);
            return;
        }

        previous = lod.submeshes;
        std::erase_if(lod.submeshes, [](const graphics3d::MeshData3D::Submesh& submesh) { return submesh.indexCount == 0; });
        data.lods.push_back(std::move(lod));
        screenSize *= 0.5F;
    }
}

// The submeshes keep the primitives of the mesh at the places of their material slots, which share the accessors of the vertices, and each level of detail becomes a mesh of its own on a node of its own, which every node of the mesh names through `MSFT_lod` with the share of the screen of the level, the square of its share of the side of the view. Returns the mesh and the meshes of its levels.
std::vector<std::size_t> ModelPreparer::writeMesh(GltfRepacker& repacker, const gltf::Document& document, const Prepared& prepared, const Options& options) {
    core::Json& json = repacker.getJson();
    const core::Json original = json["meshes"][prepared.mesh];
    const core::Json attributes = writeAttributes(repacker, prepared.data, options.quantize);
    const core::Json targets = writeTargets(repacker, prepared.data);
    const std::vector<graphics3d::MeshData3D::Submesh> submeshes = prepared.data.getSubmeshes();
    json["meshes"][prepared.mesh]["primitives"] = writePrimitives(repacker, original, prepared.data, submeshes, attributes, targets);
    if (document.meshes[prepared.mesh].manifold) {
        writeManifold(repacker, json["meshes"][prepared.mesh], prepared.data, attributes["POSITION"].get<std::size_t>());
    }

    std::vector<std::size_t> meshes{prepared.mesh};
    if (prepared.data.lods.empty()) {
        return meshes;
    }

    core::Json coverages = core::Json::array();
    for (std::size_t level = 0; level < prepared.data.lods.size(); ++level) {
        core::Json mesh = original;
        mesh["name"] = std::format("{} LOD {}", original.value("name", std::format("Mesh {}", prepared.mesh)), level + 1);
        mesh["primitives"] = writePrimitives(repacker, original, prepared.data, prepared.data.lods[level].submeshes, attributes, targets);
        if (mesh.contains("extensions")) {
            mesh["extensions"].erase("EXT_mesh_manifold");
            if (mesh["extensions"].empty()) {
                mesh.erase("extensions");
            }
        }
        meshes.push_back(json["meshes"].size());
        json["meshes"].push_back(std::move(mesh));
        const float side = prepared.data.lods[level].screenSize;
        coverages.push_back(side * side);
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (document.nodes[node].mesh != prepared.mesh) {
            continue;
        }

        core::Json ids = core::Json::array();
        for (std::size_t level = 1; level < meshes.size(); ++level) {
            core::Json lod{{"name", json["meshes"][meshes[level]]["name"]}, {"mesh", meshes[level]}};
            if (json["nodes"][node].contains("skin")) {
                lod["skin"] = json["nodes"][node]["skin"];
            }
            if (json["nodes"][node].contains("weights")) {
                lod["weights"] = json["nodes"][node]["weights"];
            }
            ids.push_back(json["nodes"].size());
            json["nodes"].push_back(std::move(lod));
        }
        json["nodes"][node]["extensions"]["MSFT_lod"] = {{"ids", std::move(ids)}};
        json["nodes"][node]["extras"]["MSFT_screencoverage"] = coverages;
    }
    GltfRepacker::markExtension(json, "MSFT_lod", false);
    return meshes;
}

// The indices of the primitives of one level lie one after another in one buffer view, in 16 bits while the vertices fit in them.
core::Json ModelPreparer::writePrimitives(GltfRepacker& repacker, const core::Json& original, const graphics3d::MeshData3D& data, std::span<const graphics3d::MeshData3D::Submesh> submeshes, const core::Json& attributes, const core::Json& targets) {
    const auto highest = static_cast<std::uint32_t>(data.getVertexCount());
    std::vector<GltfRepacker::Data> parts;
    for (const graphics3d::MeshData3D::Submesh& submesh : submeshes) {
        std::vector<std::uint32_t> corners(submesh.indexCount);
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            corners[corner] = data.getCorner(submesh.firstIndex + corner);
        }
        parts.push_back(writeIntegers(corners, highest, GltfRepacker::Use::Triangles));
    }

    const std::vector<std::size_t> indices = repacker.addShared(std::move(parts));
    core::Json primitives = core::Json::array();
    for (std::size_t part = 0; part < submeshes.size(); ++part) {
        primitives.push_back(writePrimitive(original["primitives"][submeshes[part].material], attributes, indices[part], targets));
    }
    return primitives;
}

// The manifold joins the prepared vertices of each position into the first of them, and its merges name each place of the indices of the primitives that the join changes, in order.
void ModelPreparer::writeManifold(GltfRepacker& repacker, core::Json& mesh, const graphics3d::MeshData3D& data, std::size_t positions) {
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
    manifold["manifoldPrimitive"]["indices"] = repacker.add(writeIntegers(solid, highest, GltfRepacker::Use::Triangles));
    manifold.erase("mergeIndices");
    manifold.erase("mergeValues");
    if (!places.empty()) {
        manifold["mergeIndices"] = repacker.add(writeIntegers(places, static_cast<std::uint32_t>(solid.size()), GltfRepacker::Use::Other));
        manifold["mergeValues"] = repacker.add(writeIntegers(values, highest, GltfRepacker::Use::Other));
    }
}

// A primitive keeps its material, its variants, its extras and its other extensions, while its data is the data of the prepared mesh and Draco no longer holds it.
core::Json ModelPreparer::writePrimitive(const core::Json& original, const core::Json& attributes, std::size_t indices, const core::Json& targets) {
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
core::Json ModelPreparer::writeAttributes(GltfRepacker& repacker, const graphics3d::MeshData3D& data, bool quantize) {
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

    const std::array<std::pair<const char*, const std::vector<math::Vec2>*>, 2> sets{{{"TEXCOORD_0", &data.uv0}, {"TEXCOORD_1", &data.uv1}}};
    for (const auto& [name, set] : sets) {
        if (set->empty()) {
            continue;
        }
        const std::span<const float> values = asFloats(*set);
        attributes[name] = repacker.add(quantize && isUnitRange(values) ? writeNormalized(values, Type::Vec2, count, Component::UnsignedShort) : writeFloats(values, Type::Vec2, count, false));
    }

    if (!data.colors.empty()) {
        const std::span<const float> values = asFloats(data.colors);
        attributes["COLOR_0"] = repacker.add(quantize && isUnitRange(values) ? writeNormalized(values, Type::Vec4, count, Component::UnsignedShort) : writeFloats(values, Type::Vec4, count, false));
    }
    if (!data.joints.empty()) {
        attributes["JOINTS_0"] = repacker.add(writeJoints(data.joints));
        attributes["WEIGHTS_0"] = repacker.add(quantize ? writeWeights(data.weights) : writeFloats(asFloats(data.weights), Type::Vec4, count, false));
    }
    return attributes;
}

core::Json ModelPreparer::writeTargets(GltfRepacker& repacker, const graphics3d::MeshData3D& data) {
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
GltfRepacker::Data ModelPreparer::writeIntegers(std::span<const std::uint32_t> values, std::uint32_t highest, GltfRepacker::Use use) {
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

GltfRepacker::Data ModelPreparer::writeFloats(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, bool bounds) {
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

GltfRepacker::Data ModelPreparer::writeNormalized(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, gltf::Accessor::ComponentType componentType) {
    const bool signedBytes = componentType == gltf::Accessor::ComponentType::Byte;
    GltfRepacker::Data data{.componentType = componentType, .type = type, .normalized = true, .count = count, .bytes = {}, .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
    data.bytes.reserve(values.size() * (signedBytes ? 1 : 2));
    for (const float value : values) {
        if (signedBytes) {
            data.bytes.push_back(static_cast<std::uint8_t>(static_cast<std::int8_t>(std::lround(std::clamp(value, -1.0F, 1.0F) * 127.0F))));
            continue;
        }
        const auto stored = static_cast<std::uint16_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 65535.0F));
        data.bytes.push_back(static_cast<std::uint8_t>(stored & 0xFFU));
        data.bytes.push_back(static_cast<std::uint8_t>(stored >> 8U));
    }
    return data;
}

// The weights of each vertex round to bytes, and the largest takes what the rounding lost, so they still add up to one.
GltfRepacker::Data ModelPreparer::writeWeights(std::span<const math::Vec4> weights) {
    GltfRepacker::Data data{.componentType = gltf::Accessor::ComponentType::UnsignedByte, .type = gltf::Accessor::Type::Vec4, .normalized = true, .count = weights.size(), .bytes = {}, .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
    data.bytes.reserve(weights.size() * 4);
    for (const math::Vec4 weight : weights) {
        const std::array<float, 4> values{weight.x, weight.y, weight.z, weight.w};
        std::array<int, 4> stored{};
        int sum = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            stored[index] = static_cast<int>(std::lround(std::clamp(values[index], 0.0F, 1.0F) * 255.0F));
            sum += stored[index];
        }
        const auto largest = static_cast<std::size_t>(std::ranges::max_element(stored) - stored.begin());
        stored[largest] = std::clamp(stored[largest] + 255 - sum, 0, 255);
        for (const int value : stored) {
            data.bytes.push_back(static_cast<std::uint8_t>(value));
        }
    }
    return data;
}

// Joints take bytes when every joint fits in one, and 16 bits otherwise, as the format allows both.
GltfRepacker::Data ModelPreparer::writeJoints(std::span<const std::array<std::uint16_t, 4>> joints) {
    std::uint16_t highest = 0;
    for (const std::array<std::uint16_t, 4>& joint : joints) {
        highest = std::max(highest, std::ranges::max(joint));
    }

    const bool bytes = highest <= std::numeric_limits<std::uint8_t>::max();
    GltfRepacker::Data data{.componentType = bytes ? gltf::Accessor::ComponentType::UnsignedByte : gltf::Accessor::ComponentType::UnsignedShort, .type = gltf::Accessor::Type::Vec4, .normalized = false, .count = joints.size(), .bytes = {}, .min = {}, .max = {}, .use = GltfRepacker::Use::Vertices};
    for (const std::array<std::uint16_t, 4>& joint : joints) {
        for (const std::uint16_t value : joint) {
            data.bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
            if (!bytes) {
                data.bytes.push_back(static_cast<std::uint8_t>(value >> 8U));
            }
        }
    }
    return data;
}

bool ModelPreparer::isUnitRange(std::span<const float> values) noexcept {
    return std::ranges::all_of(values, [](float value) { return value >= 0.0F && value <= 1.0F; });
}

} // namespace haylen::tools::model
