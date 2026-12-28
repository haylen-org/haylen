#include "model/ModelPreparer.hpp"

#include <meshoptimizer.h>

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/gltf/Quantizer3D.hpp"
#include "3d/graphics/GltfMeshReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/math/Box3D.hpp"
#include "model/GltfFileWriter.hpp"
#include "model/LevelAppender.hpp"
#include "model/LevelBuilder.hpp"
#include "model/MeshRepacker.hpp"
#include "model/ModelMetadata.hpp"

namespace haylen::tools::model {

void ModelPreparer::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("ModelPreparation");
    type.field<&Options::weld>("weld", {.flags = {.serialize = true, .inspect = true}, .hint = "Joins the vertices that hold the same values."});
    type.field<&Options::optimize>("optimize", {.flags = {.serialize = true, .inspect = true}, .hint = "Orders the triangles and vertices in the order that draws them fastest."});
    type.field<&Options::quantize>("quantize", {.flags = {.serialize = true, .inspect = true}, .hint = "Keeps the normals, tangents, texture coordinates, colors and weights in fewer bits."});
    type.field<&Options::compress>("compress", {.flags = {.serialize = true, .inspect = true}, .hint = "Compresses the buffers of the model."});
    type.field<&Options::tangents>("tangents", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the meshes that lack tangents the tangents of their normal maps."});
    type.field<&Options::lightmapUvs>("lightmapUvs", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the meshes that lack a second set of texture coordinates the coordinates of a lightmap."});
    type.field<&Options::lightmapResolution>("lightmapResolution", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 64.0, .max = 8192.0, .step = 1.0}, .unit = "texels", .hint = "The longest side of the image of a lightmap."});
    type.field<&Options::lightmapPadding>("lightmapPadding", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 64.0, .step = 1.0}, .unit = "texels", .hint = "The space between the charts of a lightmap."});
    type.field<&Options::lightmapDensity>("lightmapDensity", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 4096.0, .step = 1.0}, .hint = "The texels of a lightmap that a meter of the surface takes, or 0 to fill a square image."});
    type.field<&Options::stream>("stream", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives each level of detail that the preparation adds vertices of its own, so a model that streams reads a coarse level alone."});
    type.field<&Options::proceduralShaders>("proceduralShaders", {.flags = {.serialize = true, .inspect = true}, .hint = "Turns the procedural graphs of the materials into surface shaders in place of painted textures."});
    type.defaults();
}

ModelPreparer::Result ModelPreparer::prepare(const Request& request) {
    const std::string extension = io::Path::lowercaseExtension(request.output.generic_string());
    if (extension != ".glb" && extension != ".gltf") {
        throw std::invalid_argument(std::format("The output \"{}\" is no glTF file. A preparation writes \".glb\" and \".gltf\" files, such as \"models/ship.glb\".", request.output.generic_string()));
    }
    checkLevels(request.levels);

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    if (isUnprepared(request)) {
        return addLevelsAlone(*package, request);
    }

    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, request.model);
    GltfFileWriter original(*package, request.model);
    GltfRepacker repacker(document, original.getJson());
    Result result{.meshes = {}, .clouds = {}, .images = {}, .materials = {}, .droppedExtensions = repacker.getDroppedExtensions(), .animations = 0, .bytesBefore = original.getSize(), .bytes = 0};
    for (const gltf::GltfBuffer3D& buffer : document.buffers) {
        result.bytesBefore += buffer.storage == gltf::GltfBuffer3D::Storage::File ? buffer.data.size() : 0;
    }

    if (request.octreeAbove) {
        result.clouds = PointPreparer::prepare(repacker, document, *request.octreeAbove);
    }

    const std::set<std::size_t> written = changesMeshes(request) ? prepareMeshes(repacker, document, request, result) : std::set<std::size_t>{};
    if (request.clips.changesClips()) {
        ClipPreparer::prepare(repacker, document, request.clips);
    }
    if (request.images) {
        result.images = ImagePreparer::prepare(repacker, document, *request.images);
    }
    if (request.options.proceduralShaders) {
        result.materials = MaterialShaderWriter::write(repacker.getJson(), document, request.output);
    }
    ModelMetadata::write(repacker.getJson(), request.source);

    GltfRepacker::File file = repacker.write(written, request.options.compress == Compression::Meshopt);
    result.animations = file.json.contains("animations") ? file.json["animations"].size() : 0;
    result.bytes = GltfRepacker::save(std::move(file), request.output);
    return result;
}

// A model that asks for nothing but the levels that every model gains keeps its file as it is around them.
bool ModelPreparer::isUnprepared(const Request& request) noexcept {
    const Options& options = request.options;
    const bool changes = options.weld || options.optimize || options.quantize || options.tangents || options.lightmapUvs || options.stream || options.proceduralShaders || options.compress != Compression::None;
    return request.automaticLevels && !changes && !request.octreeAbove && !request.images && !request.clips.changesClips();
}

ModelPreparer::Result ModelPreparer::addLevelsAlone(const io::Package& package, const Request& request) {
    Result result;
    result.bytesBefore = package.getAssetSize(request.model);
    for (const LevelAppender::Mesh& mesh : LevelAppender::append(package, request.model, request.output)) {
        const std::size_t triangles = mesh.triangles.empty() ? 0 : mesh.triangles.front();
        result.meshes.push_back({.mesh = mesh.mesh, .verticesBefore = mesh.vertices, .vertices = mesh.vertices, .trianglesBefore = triangles, .triangles = triangles, .levels = mesh.triangles.empty() ? 0 : mesh.triangles.size() - 1, .kept = mesh.kept, .heavy = mesh.isHeavy() ? mesh.triangles.back() : 0});
    }

    result.bytes = std::filesystem::file_size(request.output);
    return result;
}

void ModelPreparer::checkLevels(std::span<const double> levels) {
    double previous = 1.0;
    for (const double share : levels) {
        if (!(share > 0.0 && share < previous)) {
            throw std::invalid_argument(std::format("The share {} of a level of detail must lie above 0 and below the share of the level before it, which is {}.", share, previous));
        }
        previous = share;
    }
}

bool ModelPreparer::changesMeshes(const Request& request) noexcept {
    const Options& options = request.options;
    return options.weld || options.optimize || options.quantize || options.tangents || options.lightmapUvs || !request.levels.empty() || request.automaticLevels;
}

std::set<std::size_t> ModelPreparer::prepareMeshes(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Request& request, Result& result) {
    std::set<std::size_t> written;
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        // The clouds with an octree, those that gained one here and those that the file brings with one, are prepared, and a mesh that holds something else beside them says why that stays as it is.
        const std::vector<gltf::GltfMesh3D::Primitive>& primitives = document.meshes[mesh].primitives;
        const std::ptrdiff_t split = std::ranges::count(result.clouds, mesh, &PointPreparer::Cloud::mesh);
        const std::ptrdiff_t brought = std::ranges::count_if(primitives, [](const gltf::GltfMesh3D::Primitive& primitive) { return primitive.octree.has_value(); });
        if (!primitives.empty() && static_cast<std::size_t>(split + brought) == primitives.size()) {
            continue;
        }

        const std::string reason = MeshRepacker::findReason(document, mesh);
        if (!reason.empty()) {
            result.meshes.push_back({.mesh = mesh, .verticesBefore = 0, .vertices = 0, .trianglesBefore = 0, .triangles = 0, .levels = 0, .kept = reason});
            continue;
        }

        const graphics3d::MeshData3D before = graphics3d::GltfMeshReader3D::read(document, mesh, MeshRepacker::findJointCount(document, mesh), {}).mesh.data;
        const std::string label = std::format("mesh \"{}\" of the model \"{}\"", document.meshes[mesh].name.empty() ? std::to_string(mesh) : document.meshes[mesh].name, request.source.empty() ? request.model : request.source);
        const Prepared prepared = transform(mesh, before, request, SkinPoses(document, mesh), !LevelAppender::hasLevels(document, mesh), document.meshes[mesh].manifold.has_value(), label);
        if (prepared.data.positions.empty()) {
            result.meshes.push_back({.mesh = mesh, .verticesBefore = 0, .vertices = 0, .trianglesBefore = 0, .triangles = 0, .levels = 0, .kept = "none of its triangles has an area"});
            continue;
        }

        const std::vector<std::size_t> meshes = writeMesh(repacker, document, prepared, request.options);
        written.insert(meshes.begin(), meshes.end());

        std::size_t triangles = 0;
        for (const graphics3d::MeshData3D::Submesh& submesh : prepared.data.getSubmeshes()) {
            triangles += submesh.indexCount / 3;
        }
        result.meshes.push_back({.mesh = mesh, .verticesBefore = before.getVertexCount(), .vertices = prepared.data.getVertexCount(), .trianglesBefore = before.getIndexCount() / 3, .triangles = triangles, .levels = prepared.data.lods.size(), .lightmapWidth = prepared.lightmapWidth, .lightmapHeight = prepared.lightmapHeight, .kept = {}});
    }

    if (request.options.quantize && !written.empty()) {
        GltfRepacker::markExtension(repacker.getJson(), gltf::Quantizer3D::kExtension, true);
    }
    return written;
}

// Many models keep their meshes tiny and scale them up in their nodes, so the tolerance of a weld follows the size of a mesh up to the one that hides in a mesh of a meter or more. The vertices of a manifold mesh weld only where every value is the same, since a weld within a tolerance could close a triangle of the solid into a line.
ModelPreparer::Prepared ModelPreparer::transform(std::size_t mesh, graphics3d::MeshData3D data, const Request& request, const SkinPoses& poses, bool levelsAllowed, bool manifold, std::string_view label) {
    using graphics3d::MeshTools3D;
    const Options& options = request.options;
    Prepared prepared{.mesh = mesh};
    if (options.weld) {
        constexpr MeshTools3D::WeldOptions kLargest;
        const float size = math::Box3D::bounds(data.positions).getSize().getLength();
        data = manifold ? MeshTools3D::reindex(data) : MeshTools3D::weld(data, {.tolerance = kLargest.tolerance * std::min(size, 1.0F)});
        if (data.positions.empty()) {
            return prepared;
        }
    }
    if (options.tangents && data.tangents.empty() && !data.normals.empty() && !data.uv0.empty()) {
        data.generateTangents();
    }
    if (options.lightmapUvs && data.uv1.empty()) {
        graphics3d::MeshTools3D::Unwrapped unwrapped = unwrap(data, options, label);
        data = std::move(unwrapped.mesh);
        prepared.lightmapWidth = unwrapped.width;
        prepared.lightmapHeight = unwrapped.height;
    }
    if (options.optimize) {
        data = MeshTools3D::optimize(data);
    }
    if (levelsAllowed && request.automaticLevels) {
        LevelBuilder::add(data, poses.bend(data));
    } else if (levelsAllowed && !request.levels.empty()) {
        addLevels(data, request.levels);
    }

    prepared.data = std::move(data);
    return prepared;
}

graphics3d::MeshTools3D::Unwrapped ModelPreparer::unwrap(const graphics3d::MeshData3D& data, const Options& options, std::string_view label) {
    try {
        return graphics3d::MeshTools3D::unwrap(data, {.resolution = options.lightmapResolution, .padding = options.lightmapPadding, .density = options.lightmapDensity});
    } catch (const std::invalid_argument&) {
        const std::string_view change = options.lightmapDensity > 0.0F ? "Raise \"resolution\" or lower \"density\"" : "Raise \"resolution\" or lower \"padding\"";
        throw std::invalid_argument(std::format("The {} does not fit a lightmap of {} texels on a side. {} of \"lightmapUvs\" in the profile of the model in \"haylen.json\", or give the mesh a second set of texture coordinates in the program that made it.", label, options.lightmapResolution, change));
    }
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

        const bool empty = data.indices.size() == lod.submeshes.front().firstIndex;
        if (!simpler || empty) {
            data.indices.resize(lod.submeshes.front().firstIndex);
            return;
        }

        previous = lod.submeshes;
        std::erase_if(lod.submeshes, [](const graphics3d::MeshData3D::Submesh& submesh) { return submesh.indexCount == 0; });
        data.lods.push_back(std::move(lod));
        screenSize *= 0.5F;
    }
}

// A mesh of the triangles of one level with only the vertices that they name.
graphics3d::MeshData3D ModelPreparer::extractLevel(const graphics3d::MeshData3D& data, std::size_t level) {
    graphics3d::MeshData3D own = data;
    own.indices.clear();
    own.submeshes.clear();
    own.lods.clear();
    for (const graphics3d::MeshData3D::Submesh& submesh : data.lods[level].submeshes) {
        const auto first = data.indices.begin() + submesh.firstIndex;
        own.submeshes.push_back({static_cast<std::uint32_t>(own.indices.size()), submesh.indexCount, submesh.material});
        own.indices.insert(own.indices.end(), first, first + submesh.indexCount);
    }
    return graphics3d::MeshTools3D::optimize(own);
}

// The submeshes keep the primitives of the mesh at the places of their material slots, which share the accessors of the vertices, and each level of detail becomes a mesh of its own over the same vertices, or over its own for a model that streams, on a node of its own, which every node of the mesh names through `MSFT_lod` with the share of the screen of the level, the square of its share of the side of the view. Returns the mesh and the meshes of its levels.
std::vector<std::size_t> ModelPreparer::writeMesh(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Prepared& prepared, const Options& options) {
    core::Json& json = repacker.getJson();
    const core::Json original = json["meshes"][prepared.mesh];
    const core::Json attributes = MeshRepacker::writeAttributes(repacker, prepared.data, options.quantize);
    const core::Json targets = MeshRepacker::writeTargets(repacker, prepared.data);
    const std::vector<graphics3d::MeshData3D::Submesh> submeshes = prepared.data.getSubmeshes();
    const bool manifold = document.meshes[prepared.mesh].manifold.has_value();
    json["meshes"][prepared.mesh]["primitives"] = MeshRepacker::writePrimitives(repacker, original, prepared.data, submeshes, attributes, targets, manifold ? GltfRepacker::Use::OrderedIndices : GltfRepacker::Use::Triangles);
    if (manifold) {
        MeshRepacker::writeManifold(repacker, json["meshes"][prepared.mesh], prepared.data, attributes["POSITION"].get<std::size_t>());
    }

    std::vector<std::size_t> meshes{prepared.mesh};
    if (prepared.data.lods.empty()) {
        return meshes;
    }

    core::Json coverages = core::Json::array();
    core::Json errors = core::Json::array();
    for (std::size_t level = 0; level < prepared.data.lods.size(); ++level) {
        core::Json mesh = original;
        mesh["name"] = std::format("{} LOD {}", original.value("name", std::format("Mesh {}", prepared.mesh)), level + 1);
        if (options.stream) {
            const graphics3d::MeshData3D own = extractLevel(prepared.data, level);
            mesh["primitives"] = MeshRepacker::writePrimitives(repacker, original, own, own.submeshes, MeshRepacker::writeAttributes(repacker, own, options.quantize), MeshRepacker::writeTargets(repacker, own), GltfRepacker::Use::Triangles);
        } else {
            mesh["primitives"] = MeshRepacker::writePrimitives(repacker, original, prepared.data, prepared.data.lods[level].submeshes, attributes, targets, GltfRepacker::Use::Triangles);
        }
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
        if (prepared.data.lods[level].error > 0.0F) {
            errors.push_back(prepared.data.lods[level].error);
        }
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
        if (!errors.empty()) {
            json["nodes"][node]["extensions"]["HAYLEN_lod_errors"] = {{"errors", errors}};
        }
    }
    GltfRepacker::markExtension(json, "MSFT_lod", false);
    if (!errors.empty()) {
        GltfRepacker::markExtension(json, "HAYLEN_lod_errors", false);
    }
    return meshes;
}

} // namespace haylen::tools::model
