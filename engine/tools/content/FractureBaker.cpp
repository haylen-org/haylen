#include "content/FractureBaker.hpp"

#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::tools::content {

void FractureBaker::Options::describe(core::TypeBuilder<Options>& type) {
    const auto most = static_cast<double>(physics3d::Fracture3D::kMaxVoronoiPieces);
    type.name("FractureBake");
    type.field<&Options::pieces>("pieces", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 2.0, .max = most, .step = 1.0}, .unit = "pieces", .hint = "The pieces to split the node into."});
    type.field<&Options::seed>("seed", {.flags = {.serialize = true, .inspect = true}, .hint = "The seed of the points of the pieces, which another seed places another way."});
    type.field<&Options::minPieceMillimeters>("minPieceMillimeters", {.flags = {.serialize = true, .inspect = true}, .unit = "millimeters", .hint = "The thinnest piece, below which a cell gives no piece."});
    type.defaults();
}

FractureBaker::Result FractureBaker::bake(const std::filesystem::path& app, std::string_view model, std::string_view output, std::string_view node, const Options& options) {
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app);
    const gltf::Document document = gltf::Reader::read(*package, model);
    const std::size_t target = findNode(document, node);
    for (const gltf::Scene& scene : document.scenes) {
        if (scene.extras.is_object() && scene.extras.contains("fracture") && scene.extras["fracture"].is_object() && scene.extras["fracture"].value("node", std::numeric_limits<std::size_t>::max()) == target) {
            throw std::invalid_argument(std::format("The glTF file \"{}\" already holds the pieces of the node \"{}\". Bake the file as it was before its pieces.", document.file, node));
        }
    }

    const physics3d::jolt::Backend backend;
    const std::shared_ptr<const physics3d::CollisionShape3D> hull = backend.createShape({.geometry = physics3d::CollisionShape3D::ConvexHull::fromGltf(document, target), .density = 1000.0F});
    const float thinnest = static_cast<float>(options.minPieceMillimeters) / 1000.0F;
    const std::vector<physics3d::Fracture3D::Piece> pieces = physics3d::Fracture3D::splitVoronoi(backend, *hull, options.pieces, options.seed, thinnest);
    if (pieces.size() < 2) {
        throw std::invalid_argument(std::format("The mesh of the node \"{}\" of the glTF file \"{}\" is too thin to split into pieces of {} millimeters. Lower the thinnest piece.", node, document.file, options.minPieceMillimeters));
    }

    GltfFileWriter writer(*package, model);
    writePieces(writer, document, target, pieces);
    writer.write(app, output);
    return {.node = target, .pieces = pieces.size()};
}

std::size_t FractureBaker::findNode(const gltf::Document& document, std::string_view name) {
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        if (document.nodes[index].name == name) {
            if (!document.nodes[index].mesh) {
                throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" has no mesh to break into pieces.", name, document.file));
            }

            return index;
        }
    }

    throw std::invalid_argument(std::format("The glTF file \"{}\" has no node named \"{}\".", document.file, name));
}

// Each triangle of a piece takes three vertices of its own with the normal of its face, so the faces of the cuts look flat.
void FractureBaker::writePieces(GltfFileWriter& writer, const gltf::Document& document, std::size_t node, const std::vector<physics3d::Fracture3D::Piece>& pieces) {
    core::Json& json = writer.getJson();
    const std::string& name = document.nodes[node].name;
    const gltf::Mesh& mesh = document.meshes[*document.nodes[node].mesh];
    const std::optional<std::size_t> material = mesh.primitives.empty() ? std::nullopt : mesh.primitives.front().material;
    core::Json roots = core::Json::array();
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        const std::vector<math::Vec3> corners = pieces[index].shape->getTriangles();
        std::vector<math::Vec3> normals;
        normals.reserve(corners.size());
        for (std::size_t first = 0; first + 2 < corners.size(); first += 3) {
            const math::Vec3 facing = math::Vec3::cross(corners[first + 1] - corners[first], corners[first + 2] - corners[first]).getNormalized();
            normals.insert(normals.end(), {facing, facing, facing});
        }

        const std::size_t positions = writer.addVectors(corners);
        const std::size_t directions = writer.addVectors(normals);
        core::Json primitive = {{"attributes", {{"POSITION", positions}, {"NORMAL", directions}}}};
        if (material) {
            primitive["material"] = *material;
        }

        const std::size_t made = json["meshes"].size();
        json["meshes"].push_back({{"name", std::format("{} piece {}", name, index)}, {"primitives", {primitive}}});
        const math::Vec3 place = pieces[index].position;
        roots.push_back(json["nodes"].size());
        json["nodes"].push_back({{"name", std::format("{} piece {}", name, index)}, {"mesh", made}, {"translation", {place.x, place.y, place.z}}});
    }

    json["scenes"].push_back({{"name", std::format("{} pieces", name)}, {"nodes", roots}, {"extras", {{"fracture", {{"node", node}}}}}});
}

} // namespace haylen::tools::content
