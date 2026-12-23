#include "model/BooleanBaker.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "3d/graphics/GltfMesh3D.hpp"
#include "3d/procedural/manifold/ManifoldBoolean3D.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/io/Package.hpp"
#include "model/GltfFileWriter.hpp"
#include "model/GltfRepacker.hpp"
#include "model/MeshRepacker.hpp"

namespace haylen::tools::model {

void BooleanBaker::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("BooleanBake");
    type.field<&Options::operation>("operation", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the meshes join, the second one cuts the first or only what both share stays."});
    type.defaults();
}

BooleanBaker::Result BooleanBaker::bake(const Request& request) {
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const gltf::Document document = gltf::Reader::read(*package, request.model);
    const std::size_t target = findNode(document, request.node);
    const std::size_t other = findNode(document, request.with);
    if (target == other) {
        throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" cannot combine with itself. Name two nodes.", request.node, document.file));
    }

    const std::size_t firstMesh = *document.nodes[target].mesh;
    const std::size_t secondMesh = *document.nodes[other].mesh;
    const graphics3d::MeshData3D first = graphics3d::GltfMesh3D::read(document, firstMesh, 0, {}).mesh.data;
    const graphics3d::MeshData3D second = graphics3d::GltfMesh3D::read(document, secondMesh, 0, {}).mesh.data;
    const math::Mat4 place = getPlace(document, target);
    if (place.getDeterminant() == 0.0F) {
        throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" has a scale of 0, so nothing combines with it. Give every axis a scale other than 0.", request.node, document.file));
    }

    const graphics3d::MeshData3D combined = combine(document, request, first, second, place.getInverse() * getPlace(document, other));

    GltfFileWriter original(*package, request.model);
    GltfRepacker repacker(document, original.getJson());
    core::Json& json = repacker.getJson();
    core::Json mesh = json["meshes"][firstMesh];
    const core::Json primitives = joinPrimitives(mesh, first, json["meshes"][secondMesh]);
    const core::Json attributes = MeshRepacker::writeAttributes(repacker, combined, false);
    mesh["primitives"] = MeshRepacker::writePrimitives(repacker, primitives, combined, combined.getSubmeshes(), attributes, core::Json::array(), GltfRepacker::Use::Triangles);
    if (mesh.contains("extensions")) {
        mesh["extensions"].erase("EXT_mesh_manifold");
        if (mesh["extensions"].empty()) {
            mesh.erase("extensions");
        }
    }

    const bool shared = std::ranges::count(document.nodes, document.nodes[target].mesh, &gltf::Node::mesh) > 1;
    const std::size_t written = shared ? json["meshes"].size() : firstMesh;
    json["meshes"][written] = std::move(mesh);
    json["nodes"][target]["mesh"] = written;
    json["nodes"][other].erase("mesh");

    static_cast<void>(GltfRepacker::save(repacker.write({written}, false), request.app / "content" / std::filesystem::path(request.output)));
    return {.trianglesBefore = (first.getIndexCount() + second.getIndexCount()) / 3, .triangles = combined.getIndexCount() / 3};
}

std::size_t BooleanBaker::findNode(const gltf::Document& document, std::string_view name) {
    const auto found = std::ranges::find(document.nodes, name, &gltf::Node::name);
    if (found == document.nodes.end()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no node named \"{}\".", document.file, name));
    }

    const auto index = static_cast<std::size_t>(found - document.nodes.begin());
    const std::string reason = findReason(document, index);
    if (!reason.empty()) {
        throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" cannot combine with another, since {}.", name, document.file, reason));
    }

    return index;
}

std::string BooleanBaker::findReason(const gltf::Document& document, std::size_t node) {
    const gltf::Node& source = document.nodes[node];
    if (!source.mesh) {
        return "it has no mesh";
    }
    if (source.skin) {
        return "a skin bends its mesh";
    }
    if (!source.instanceAttributes.empty()) {
        return "it places copies of its mesh";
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

    const std::string reason = MeshRepacker::findReason(document, *source.mesh);
    return reason.empty() ? reason : "a part of its mesh would get lost: " + reason;
}

math::Mat4 BooleanBaker::getPlace(const gltf::Document& document, std::size_t node) {
    math::Mat4 place = document.nodes[node].getLocalMatrix();
    for (std::optional<std::size_t> parent = document.nodes[node].parent; parent; parent = document.nodes[*parent].parent) {
        place = document.nodes[*parent].getLocalMatrix() * place;
    }

    return place;
}

graphics3d::MeshData3D BooleanBaker::combine(const gltf::Document& document, const Request& request, const graphics3d::MeshData3D& first, const graphics3d::MeshData3D& second, const math::Mat4& transform) {
    procedural3d::manifold::ManifoldBoolean3D boolean;
    try {
        graphics3d::MeshData3D combined = graphics3d::MeshBooleans3D::combine(first, second, {.operation = request.options.operation, .transform = transform}, boolean.getClient());
        if (combined.positions.empty()) {
            throw std::invalid_argument("Nothing is left of them. Name another operation, or move one of them.");
        }

        return combined;
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(std::format("The nodes \"{}\" and \"{}\" of the glTF file \"{}\" do not combine. {}", request.node, request.with, document.file, error.what()));
    }
}

// The slots of the second mesh follow the highest slot that the triangles of the first one name.
core::Json BooleanBaker::joinPrimitives(const core::Json& first, const graphics3d::MeshData3D& data, const core::Json& second) {
    core::Json primitives = core::Json::array();
    for (const graphics3d::MeshData3D::Submesh& submesh : data.getSubmeshes()) {
        while (primitives.size() <= submesh.material) {
            primitives.push_back(first["primitives"][primitives.size()]);
        }
    }

    for (const core::Json& primitive : second["primitives"]) {
        primitives.push_back(primitive);
    }

    return {{"primitives", std::move(primitives)}};
}

} // namespace haylen::tools::model
