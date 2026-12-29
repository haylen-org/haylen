#include "model/NavMeshBaker.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/gltf/NodeNames3D.hpp"
#include "3d/navigation/recast/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "model/OutputFile.hpp"

namespace haylen::tools::model {

void NavMeshBaker::Options::describe(core::TypeBuilder<Options>& type) {
    using Settings = navigation3d::NavMeshSettings3D;
    constexpr core::TypeDescriptor::Flags kFlags{.serialize = true, .inspect = true};
    constexpr core::TypeDescriptor::Range kCellRange{.min = 0.01, .max = 100.0};

    type.name("NavMeshBake");
    type.nested<&Options::settings, &Settings::cellSize>("cellSize", {.flags = kFlags, .range = kCellRange, .unit = "meters", .hint = "The side of a voxel on the ground. Smaller voxels follow the geometry closer and bake slower."});
    type.nested<&Options::settings, &Settings::cellHeight>("cellHeight", {.flags = kFlags, .range = kCellRange, .unit = "meters", .hint = "The height of a voxel."});
    type.nested<&Options::settings, &Settings::agentHeight>("agentHeight", {.flags = kFlags, .unit = "meters", .hint = "The height that the agent needs above the ground."});
    type.nested<&Options::settings, &Settings::agentRadius>("agentRadius", {.flags = kFlags, .unit = "meters", .hint = "The radius of the agent, which the mesh keeps from walls and ledges."});
    type.nested<&Options::settings, &Settings::agentMaxClimb>("agentMaxClimb", {.flags = kFlags, .unit = "meters", .hint = "The highest step that the agent climbs."});
    type.nested<&Options::settings, &Settings::agentMaxSlope>("agentMaxSlope", {.flags = kFlags, .range = core::TypeDescriptor::Range{.min = 0.0, .max = std::numbers::pi / 2.0}, .unit = "radians", .hint = "The steepest slope that the agent walks."});
    type.nested<&Options::settings, &Settings::regionMinArea>("regionMinArea", {.flags = kFlags, .unit = "square meters", .hint = "The smallest island of ground that stays."});
    type.nested<&Options::settings, &Settings::regionMergeArea>("regionMergeArea", {.flags = kFlags, .unit = "square meters", .hint = "Regions smaller than this merge into larger neighbors."});
    type.nested<&Options::settings, &Settings::edgeMaxLength>("edgeMaxLength", {.flags = kFlags, .unit = "meters", .hint = "The longest edge of a polygon along a wall, 0 for no limit."});
    type.nested<&Options::settings, &Settings::edgeMaxError>("edgeMaxError", {.flags = kFlags, .unit = "meters", .hint = "How far the outline of a polygon may stray from the voxels."});
    type.nested<&Options::settings, &Settings::polygonMaxVertices>("polygonMaxVertices", {.flags = kFlags, .range = core::TypeDescriptor::Range{.min = static_cast<double>(Settings::kMinPolygonVertices), .max = static_cast<double>(Settings::kMaxPolygonVertices), .step = 1.0}, .unit = "corners", .hint = "The most corners of a polygon."});
    type.nested<&Options::settings, &Settings::detailSampleDistance>("detailSampleDistance", {.flags = kFlags, .unit = "meters", .hint = "The spacing of the samples that follow the height of the ground inside a polygon."});
    type.nested<&Options::settings, &Settings::detailSampleMaxError>("detailSampleMaxError", {.flags = kFlags, .unit = "meters", .hint = "How far the detail of the ground may stray from the voxels in height."});
    type.nested<&Options::settings, &Settings::partition>("partition", {.flags = kFlags, .hint = "How the ground of a tile splits into regions."});
    type.nested<&Options::settings, &Settings::tileSize>("tileSize", {.flags = kFlags, .unit = "meters", .hint = "The side of a tile on the ground."});
    type.nested<&Options::settings, &Settings::obstacles>("obstacles", {.flags = kFlags, .hint = "Whether obstacles carve the mesh while the app runs."});
    type.nested<&Options::settings, &Settings::maxObstacles>("maxObstacles", {.flags = kFlags, .range = core::TypeDescriptor::Range{.min = 1.0, .max = static_cast<double>(Settings::kMaxObstacles), .step = 1.0}, .unit = "obstacles", .hint = "How many obstacles the mesh holds at once."});
    type.field<&Options::noFilterLowObstacles>("noFilterLowObstacles", {.flags = kFlags, .hint = "Whether obstacles lower than the climb, such as curbs, stop the agent."});
    type.field<&Options::noFilterLedges>("noFilterLedges", {.flags = kFlags, .hint = "Whether the ground at ledges higher than the climb stays."});
    type.field<&Options::noFilterLowCeilings>("noFilterLowCeilings", {.flags = kFlags, .hint = "Whether the ground under ceilings lower than the agent stays."});
    type.defaults();
}

NavMeshBaker::Result NavMeshBaker::bake(const Request& request) {
    const std::filesystem::path target = placeOutput(request);
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, request.model);
    const graphics3d::ModelData3D model = graphics3d::ModelData3D::fromGltfWithoutImages(document);
    const StillNodes still(document, model, request.moving);

    NavMeshBaker baker(model, request, still);
    if (baker.geometry.isEmpty()) {
        throw std::invalid_argument(std::format("The scene of the model \"{}\" shows no mesh that stands still, so it has no ground to bake.", request.model));
    }

    const navigation3d::recast::Backend3D backend;
    const navigation3d::NavMesh3D mesh = navigation3d::NavMesh3D::build(backend, baker.geometry, makeSettings(request.options));
    if (mesh.getPolygonCount() == 0) {
        throw std::invalid_argument(std::format("The agent finds no ground to walk on in the model \"{}\". Its floors have to face up, be wider than the agent, hold its height and leave an island of at least {} square meters away from walls and ledges. Fix the model, give the agent a smaller radius or height, or lower \"--region-min-area\".", request.model, request.options.settings.regionMinArea));
    }

    const std::vector<std::uint8_t> bytes = mesh.encode();
    OutputFile::write(target, bytes);
    return {.triangles = baker.geometry.getTriangleCount(), .tiles = mesh.getTileCount(), .polygons = mesh.getPolygonCount(), .bytes = bytes.size(), .leftOut = std::move(baker.leftOut)};
}

// The geometry learns the areas in the order of the request first, so the one named later wins where two surfaces meet.
NavMeshBaker::NavMeshBaker(const graphics3d::ModelData3D& source, const Request& request, const StillNodes& nodes) : model(source), still(nodes), areas(source.nodes.size()) {
    for (const Area& area : request.areas) {
        areas[gltf::NodeNames3D::find(model.nodes, area.node, model.file)] = area.name;
        geometry.requireArea(area.name);
    }

    for (const std::size_t root : model.scenes.at(model.scene).roots) {
        visit(root, std::string(navigation3d::SourceGeometry3D::kGround));
    }
}

std::filesystem::path NavMeshBaker::placeOutput(const Request& request) {
    const std::filesystem::path name(request.output);
    if (io::Path::lowercaseExtension(request.output) != ".navmesh3d") {
        throw std::invalid_argument(std::format("The output \"{}\" is no navigation mesh. Name a \".navmesh3d\" file.", request.output));
    }

    return request.app / "content" / name;
}

navigation3d::NavMeshSettings3D NavMeshBaker::makeSettings(const Options& options) {
    navigation3d::NavMeshSettings3D settings = options.settings;
    settings.filterLowObstacles = !options.noFilterLowObstacles;
    settings.filterLedges = !options.noFilterLedges;
    settings.filterLowCeilings = !options.noFilterLowCeilings;
    return settings;
}

void NavMeshBaker::visit(std::size_t node, const std::string& area) {
    if (!still.isStill(node)) {
        if (showsMesh(node)) {
            leftOut.push_back(model.nodes[node].name);
        }

        return;
    }

    const std::string& own = areas[node] ? *areas[node] : area;
    addMesh(node, own);
    for (const std::size_t child : model.nodes[node].children) {
        visit(child, own);
    }
}

void NavMeshBaker::addMesh(std::size_t node, const std::string& area) {
    const graphics3d::ModelData3D::Node& source = model.nodes[node];
    if (!source.mesh) {
        return;
    }

    const graphics3d::MeshData3D& mesh = model.meshes[*source.mesh].data;
    std::vector<std::uint32_t> indices;
    for (const graphics3d::MeshData3D::Submesh& submesh : mesh.submeshes) {
        const std::span<const std::uint32_t> part = std::span(mesh.indices).subspan(submesh.firstIndex, submesh.indexCount);
        indices.insert(indices.end(), part.begin(), part.end());
    }

    // A mesh of splats, lines or points alone has no triangles to walk on.
    if (indices.empty()) {
        return;
    }

    if (source.copies.empty()) {
        geometry.addMesh(mesh.positions, indices, still.getMatrix(node), area);
    }

    for (const math::Mat4& copy : source.copies) {
        geometry.addMesh(mesh.positions, indices, still.getMatrix(node) * copy, area);
    }
}

bool NavMeshBaker::showsMesh(std::size_t node) const {
    const graphics3d::ModelData3D::Node& source = model.nodes[node];
    const bool shows = source.mesh && !model.meshes[*source.mesh].data.positions.empty();
    return shows || std::ranges::any_of(source.children, [this](std::size_t child) { return showsMesh(child); });
}

} // namespace haylen::tools::model
