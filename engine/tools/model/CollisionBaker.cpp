#include "model/CollisionBaker.hpp"

#include <VHACD.h>

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/physics/GltfGeometry3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::tools::model {

// The values that V-HACD takes have no upper bound of their own, so a bake asks for as much work as it names.
void CollisionBaker::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("CollisionBake");
    type.field<&Options::maxHulls>("maxHulls", {.flags = {.serialize = true, .inspect = true}, .unit = "hulls", .hint = "The most convex hulls of one collider."});
    type.field<&Options::resolution>("resolution", {.flags = {.serialize = true, .inspect = true}, .unit = "voxels", .hint = "The voxels that the mesh fills to find the hulls, which more detail needs."});
    type.field<&Options::maxVertices>("maxVertices", {.flags = {.serialize = true, .inspect = true}, .unit = "points", .hint = "The most points of one hull."});
    type.defaults();
}

std::vector<CollisionBaker::Split> CollisionBaker::bake(const std::filesystem::path& app, std::string_view model, std::string_view output, const Options& options) {
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app);
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, model);
    const Parser::Description description = Parser(document).parse();
    const std::vector<std::size_t> targets = findTargets(document, description);
    if (targets.empty()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no collider of a triangle mesh in a body that moves by itself, so it has nothing to bake.", document.file));
    }

    GltfFileWriter writer(*package, model);
    std::vector<Split> splits;
    for (const std::size_t node : targets) {
        const std::size_t mesh = *description.nodes[node]->collider->geometry.mesh;
        const std::vector<Hull> hulls = decompose(document, node, mesh, options);
        writeHulls(writer, node, hulls);
        splits.push_back({.node = node, .hulls = hulls.size()});
    }

    writer.write(app, output);
    return splits;
}

// A collider bakes when its geometry is the triangle mesh of a mesh and its node moves with a body of a motion that is not kinematic, itself or its nearest parent with a motion.
std::vector<std::size_t> CollisionBaker::findTargets(const gltf::GltfDocument3D& document, const Parser::Description& description) {
    std::vector<std::size_t> targets;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
        if (!physics || !physics->collider || !physics->collider->geometry.mesh || physics->collider->geometry.convexHull) {
            continue;
        }

        std::optional<std::size_t> mover = node;
        while (mover && !(description.nodes[*mover] && description.nodes[*mover]->motion)) {
            mover = document.nodes[*mover].parent;
        }

        if (mover && !description.nodes[*mover]->motion->kinematic) {
            targets.push_back(node);
        }
    }

    return targets;
}

// The hulls keep the space of the mesh, which the node scales as it scaled the mesh, and each hull passes the checks that the physics makes of a hull.
std::vector<CollisionBaker::Hull> CollisionBaker::decompose(const gltf::GltfDocument3D& document, std::size_t node, std::size_t mesh, const Options& options) {
    const gltf::GltfNode3D& owner = document.nodes[node];
    const std::vector<float>& own = owner.weights.empty() ? document.meshes[mesh].weights : owner.weights;
    const physics3d::GltfGeometry3D::Source source{.mesh = mesh, .weights = owner.mesh == mesh ? own : document.meshes[mesh].weights, .scale = {1.0F, 1.0F, 1.0F}, .subject = std::format("mesh {}", mesh)};
    const physics3d::GltfGeometry3D::Surface surface = physics3d::GltfGeometry3D::readTriangles(document, source);
    std::vector<float> positions;
    positions.reserve(surface.positions.size() * 3);
    for (const math::Vec3 position : surface.positions) {
        positions.insert(positions.end(), {position.x, position.y, position.z});
    }

    // V-HACD runs on this thread alone: its threaded mode numbers its regions with a static counter that its threads share without a lock, and one thread makes the same hulls of the same mesh in every bake.
    VHACD::IVHACD::Parameters parameters;
    parameters.m_asyncACD = false;
    parameters.m_maxConvexHulls = options.maxHulls;
    parameters.m_resolution = options.resolution;
    parameters.m_maxNumVerticesPerCH = options.maxVertices;
    const std::unique_ptr<VHACD::IVHACD, void (*)(VHACD::IVHACD*)> splitter(VHACD::CreateVHACD(), [](VHACD::IVHACD* each) { each->Release(); });
    const auto vertexCount = static_cast<std::uint32_t>(surface.positions.size());
    const auto triangleCount = static_cast<std::uint32_t>(surface.indices.size() / 3);
    if (!splitter->Compute(positions.data(), vertexCount, surface.indices.data(), triangleCount, parameters)) {
        throw std::invalid_argument(std::format("The collider of the node {} of the glTF file \"{}\" has a mesh that V-HACD could not split into convex hulls. Close the holes of the mesh, or raise the resolution.", node, document.file));
    }

    std::vector<Hull> hulls(splitter->GetNConvexHulls());
    for (std::uint32_t index = 0; index < hulls.size(); ++index) {
        VHACD::IVHACD::ConvexHull hull;
        splitter->GetConvexHull(index, hull);
        for (const VHACD::Vertex& corner : hull.m_points) {
            hulls[index].push_back({static_cast<float>(corner.mX), static_cast<float>(corner.mY), static_cast<float>(corner.mZ)});
        }

        try {
            physics3d::CollisionShape3D::Settings{.geometry = physics3d::CollisionShape3D::ConvexHull{.points = hulls[index]}}.validate("");
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::format("The hull {} of the collider of the node {} of the glTF file \"{}\" is one the physics does not take: {} Give a flat mesh a thickness, raise the resolution or lower the most hulls.", index, node, document.file, error.what()));
        }
    }

    return hulls;
}

// Each hull is a mesh of its points and a child of the node whose collider is the hull of that mesh, with the material and the filter of the collider that the node gives up.
void CollisionBaker::writeHulls(GltfFileWriter& writer, std::size_t node, const std::vector<Hull>& hulls) {
    core::Json& json = writer.getJson();
    core::Json& owner = json["nodes"][node];
    core::Json& physics = owner["extensions"][Parser::kRigidBodies];
    const core::Json collider = physics["collider"];
    physics.erase("collider");
    if (physics.empty()) {
        owner["extensions"].erase(Parser::kRigidBodies);
    }

    if (owner["extensions"].empty()) {
        owner.erase("extensions");
    }

    const std::string name = owner.value("name", std::format("Node {}", node));
    for (std::size_t index = 0; index < hulls.size(); ++index) {
        const std::size_t accessor = writer.addVectors(hulls[index]);
        const std::size_t mesh = json["meshes"].size();
        json["meshes"].push_back({{"name", std::format("{} hull {}", name, index)}, {"primitives", {{{"attributes", {{"POSITION", accessor}}}, {"mode", 0}}}}});
        core::Json part = collider;
        part["geometry"] = {{"mesh", mesh}, {"convexHull", true}};
        const std::size_t child = json["nodes"].size();
        json["nodes"].push_back({{"name", std::format("{} hull {}", name, index)}, {"extensions", {{Parser::kRigidBodies, {{"collider", part}}}}}});
        json["nodes"][node]["children"].push_back(child);
    }
}

} // namespace haylen::tools::model
