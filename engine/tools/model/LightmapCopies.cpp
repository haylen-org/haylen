#include "model/LightmapCopies.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/graphics/GltfMeshReader3D.hpp"
#include "3d/graphics/LightmapTexels3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "model/LightmapCoordinates.hpp"
#include "model/MeshRepacker.hpp"

namespace haylen::tools::model {

LightmapCopies::LightmapCopies(const gltf::GltfDocument3D& source, const graphics3d::ModelData3D& data, const StillNodes& stillNodes, const Options& settings) : document(source), model(data), options(settings) {
    std::vector<std::vector<Node>> users(document.meshes.size());
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const std::optional<std::size_t> mesh = document.nodes[index].mesh;
        if (!mesh || !stillNodes.isStill(index) || model.meshes[*mesh].data.positions.empty() || !isLit(*mesh)) {
            continue;
        }

        std::string reason = MeshRepacker::findNodeReason(document, index);
        if (reason.empty() && !readsLightmap(*mesh)) {
            reason = "the shader that draws its material reads no lightmap";
        }

        if (!reason.empty()) {
            skipped.push_back({.name = model.nodes[index].name, .reason = reason});
            continue;
        }

        Node node{.source = index};
        if (model.nodes[index].copies.empty()) {
            node.copies.push_back({.matrix = stillNodes.getMatrix(index)});
        }

        for (const math::Mat4& copy : model.nodes[index].copies) {
            node.copies.push_back({.matrix = stillNodes.getMatrix(index) * copy});
        }

        // A copy that a scale of 0 squashes flat, its own or one above it, leaves nothing that light falls on.
        if (std::ranges::any_of(node.copies, [](const Copy& copy) { return copy.matrix.isInvertible(); })) {
            users[*mesh].push_back(std::move(node));
        }
    }

    for (std::size_t mesh = 0; mesh < users.size(); ++mesh) {
        if (!users[mesh].empty()) {
            addMesh(mesh, std::move(users[mesh]));
        }
    }
}

void LightmapCopies::addMesh(std::size_t mesh, std::vector<Node> users) {
    graphics3d::MeshData3D data = graphics3d::GltfMeshReader3D::read(document, mesh, 0, {}).mesh.data;
    const bool own = LightmapCoordinates::isValid(data);
    const bool empty = LightmapCoordinates::getArea(data, math::Mat4::identity()) <= 0.0;
    if (empty || (!own && readsSecondSet(mesh))) {
        const std::string reason = empty ? "the triangles of its mesh have no area" : "a material of it reads its second set of texture coordinates, whose triangles overlap or leave the range from 0 to 1, so they serve no lightmap";
        for (const Node& user : users) {
            skipped.push_back({.name = model.nodes[user.source].name, .reason = reason});
        }

        return;
    }

    if (own) {
        measure(data, mesh, users);
    }

    const bool close = own && std::ranges::any_of(users, [&data](const Node& user) { return isCrowded(data, user); });
    if (close && readsSecondSet(mesh)) {
        std::ranges::transform(users, std::back_inserter(crowded), [this](const Node& user) { return model.nodes[user.source].name; });
    } else if (close || !own) {
        unwrap(data, mesh, users);
    }

    for (Node& user : users) {
        user.mesh = meshes.size();
        nodes.push_back(std::move(user));
    }

    meshes.push_back({.source = mesh, .data = std::move(data)});
}

std::vector<std::size_t> LightmapCopies::getMaterials(std::size_t mesh) const {
    std::vector<std::size_t> materials;
    for (const std::optional<std::size_t>& material : model.meshes[mesh].materials) {
        if (material) {
            materials.push_back(*material);
        }
    }

    for (const std::vector<std::optional<std::size_t>>& variant : model.meshes[mesh].variantMaterials) {
        for (const std::optional<std::size_t>& material : variant) {
            if (material) {
                materials.push_back(*material);
            }
        }
    }

    return materials;
}

// The default material of glTF takes light.
bool LightmapCopies::isLit(std::size_t mesh) const {
    const std::vector<std::size_t> materials = getMaterials(mesh);
    const bool plain = std::ranges::any_of(model.meshes[mesh].materials, [](const std::optional<std::size_t>& material) { return !material; });
    return plain || std::ranges::any_of(materials, [this](std::size_t material) { return model.materials[material].options.model != graphics3d::Material3D::Model::Unlit; });
}

bool LightmapCopies::readsLightmap(std::size_t mesh) const {
    const std::vector<std::size_t> materials = getMaterials(mesh);
    return std::ranges::none_of(materials, [this](std::size_t material) { return document.materials[material].shader || document.materials[material].impostor; });
}

bool LightmapCopies::readsSecondSet(std::size_t mesh) const {
    // clang-format off
    return std::ranges::any_of(getMaterials(mesh), [this](std::size_t material) {
        const graphics3d::Material3D::Options& settings = model.materials[material].options;
        const bool texture = std::ranges::any_of(graphics3d::Material3D::getTransforms(settings), [](const graphics3d::Material3D::TextureTransform* transform) { return transform->texCoord != 0; });
        return texture || std::ranges::any_of(graphics3d::Material3D::getMaps(settings), [](const graphics3d::Material3D::Map* map) { return map->transform.texCoord != 0; });
    });
    // clang-format on
}

void LightmapCopies::unwrap(graphics3d::MeshData3D& mesh, std::size_t source, std::span<Node> users) const {
    const double area = LightmapCoordinates::getArea(mesh, math::Mat4::identity());
    // clang-format off
    const auto getScale = [&mesh, area](const Copy& copy) {
        return std::sqrt(LightmapCoordinates::getArea(mesh, copy.matrix) / area);
    };
    // clang-format on
    double smallest = std::numeric_limits<double>::max();
    for (const Node& user : users) {
        for (const Copy& copy : user.copies) {
            smallest = copy.matrix.isInvertible() ? std::min(smallest, getScale(copy)) : smallest;
        }
    }

    graphics3d::MeshTools3D::Unwrapped unwrapped;
    try {
        unwrapped = graphics3d::MeshTools3D::unwrap(mesh, {.resolution = options.size - 2 * LightmapPages::kBorder, .padding = kPadding, .density = static_cast<float>(options.density * smallest)});
    } catch (const std::invalid_argument&) {
        refuse(source);
    }

    mesh = std::move(unwrapped.mesh);
    for (Node& user : users) {
        for (Copy& copy : user.copies) {
            if (copy.matrix.isInvertible()) {
                const double scale = getScale(copy) / smallest;
                copy.size = getSize(unwrapped.width * scale, unwrapped.height * scale, source);
            }
        }
    }
}

void LightmapCopies::measure(const graphics3d::MeshData3D& mesh, std::size_t source, std::span<Node> users) const {
    for (Node& user : users) {
        for (Copy& copy : user.copies) {
            if (copy.matrix.isInvertible()) {
                const math::Vec2 meters = LightmapCoordinates::getScale(mesh, copy.matrix);
                copy.size = getSize(static_cast<double>(meters.x) * options.density, static_cast<double>(meters.y) * options.density, source);
            }
        }
    }
}

bool LightmapCopies::isCrowded(const graphics3d::MeshData3D& mesh, const Node& user) {
    return std::ranges::any_of(user.copies, [&mesh](const Copy& copy) { return copy.matrix.isInvertible() && graphics3d::LightmapTexels3D(mesh, copy.matrix, copy.size.width, copy.size.height).hasCloseCharts(); });
}

// A side that lies just past a whole number of texels by the rounding of its scale takes no texel more.
LightmapPages::Size LightmapCopies::getSize(double width, double height, std::size_t mesh) const {
    static constexpr double kRounding = 1.0e-3;
    const double longest = options.size - 2 * LightmapPages::kBorder;
    const double columns = std::max(std::ceil(width - kRounding), static_cast<double>(kMinSide));
    const double rows = std::max(std::ceil(height - kRounding), static_cast<double>(kMinSide));
    if (!(columns <= longest && rows <= longest)) {
        refuse(mesh);
    }

    return {.width = static_cast<int>(columns), .height = static_cast<int>(rows)};
}

std::string LightmapCopies::describe(std::size_t mesh) const {
    const std::string& name = document.meshes[mesh].name;
    return name.empty() ? std::format("mesh {}", mesh) : std::format("mesh \"{}\"", name);
}

void LightmapCopies::refuse(std::size_t mesh) const {
    throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" does not fit a page of {} texels on a side with {} texels for each meter. Raise \"--size\", lower \"--density\" or split the mesh.", describe(mesh), document.file, options.size, options.density));
}

} // namespace haylen::tools::model
