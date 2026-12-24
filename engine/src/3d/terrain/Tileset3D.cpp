#include "haylen/3d/terrain/Tileset3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::terrain3d {

void Tileset3D::describe(core::TypeBuilder<Tileset3D>& type) {
    type.name("Tileset3D");
    type.property<&Tileset3D::size>("tileCount").property<&Tileset3D::getRevision>("revision");
}

void Tileset3D::check(const Tile& value, std::optional<std::int32_t> number) const {
    if (value.name.empty()) {
        throw std::invalid_argument("A tile of a tileset needs a name.");
    }
    if (const std::optional<std::int32_t> taken = findTile(value.name); taken && taken != number) {
        throw std::invalid_argument(std::format("The tileset already has a tile named \"{}\".", value.name));
    }
    if (value.mesh.isValid() && (value.materials.empty() || !std::ranges::all_of(value.materials, &graphics3d::Material3D::isValid))) {
        throw std::invalid_argument(std::format("The tile \"{}\" has a mesh, which needs one valid material or more.", value.name));
    }

    graphics3d::RenderWorld3D::checkTransform(value.transform);
    if (!value.transform.isInvertible()) {
        throw std::invalid_argument(std::format("The transform of the tile \"{}\" flattens its mesh. Give it a scale other than 0 on every axis.", value.name));
    }
    if (!(value.friction >= 0.0F) || !std::isfinite(value.friction) || !(value.restitution >= 0.0F) || !std::isfinite(value.restitution)) {
        throw std::invalid_argument(std::format("The friction and the restitution of the tile \"{}\" must be finite numbers from 0 on.", value.name));
    }
    if (value.area.empty()) {
        throw std::invalid_argument(std::format("The tile \"{}\" needs the name of an area, such as \"ground\", or \"none\" where nobody walks.", value.name));
    }

    for (const std::shared_ptr<const graphics3d::MeshData3D>& mesh : {value.colliderMesh, value.navigationMesh}) {
        if (mesh) {
            mesh->validate();
        }
    }
    if (value.collider == Collider::None || value.colliderMesh) {
        return;
    }
    if (!value.mesh.isValid()) {
        throw std::invalid_argument(std::format("The tile \"{}\" collides, but it has neither a mesh nor a mesh of its own for its collider.", value.name));
    }
    if (value.collider != Collider::Box && !findMeshData(value.mesh)) {
        throw std::invalid_argument(std::format("The tile \"{}\" collides with the triangles of its mesh, which keeps none in memory. Make the mesh, or load its model, with the option \"keepData\", or collide with a box.", value.name));
    }
}

std::int32_t Tileset3D::addTile(Tile value) {
    if (tiles.size() == kMaxTiles) {
        throw std::invalid_argument(std::format("A tileset holds at most {} tiles.", kMaxTiles));
    }

    check(value, std::nullopt);
    tiles.push_back(std::move(value));
    ++revision;
    return static_cast<std::int32_t>(tiles.size() - 1);
}

void Tileset3D::setTile(std::int32_t number, Tile value) {
    static_cast<void>(getTile(number));
    check(value, number);
    tiles[static_cast<std::size_t>(number)] = std::move(value);
    ++revision;
}

void Tileset3D::addModel(const graphics3d::Model3D& model, const Tile& values) {
    Tileset3D grown = *this;
    const std::span<const graphics3d::ModelData3D::Node> nodes = model.getNodes();
    for (std::size_t node = 0; node < nodes.size(); ++node) {
        if (nodes[node].mesh && model.getMeshes()[*nodes[node].mesh].isValid()) {
            static_cast<void>(grown.addTile(makeTile(model, node, values)));
        }
    }

    tiles = std::move(grown.tiles);
    revision = grown.revision;
}

std::size_t Tileset3D::findNode(const graphics3d::Model3D& model, std::string_view name) {
    const std::span<const graphics3d::ModelData3D::Node> nodes = model.getNodes();
    const auto found = std::ranges::find(nodes, name, &graphics3d::ModelData3D::Node::name);
    if (found == nodes.end()) {
        throw std::invalid_argument(std::format("The model \"{}\" has no node named \"{}\".", model.getFile(), name));
    }

    return static_cast<std::size_t>(std::distance(nodes.begin(), found));
}

std::size_t Tileset3D::requireMesh(const graphics3d::Model3D& model, std::size_t node) {
    const std::span<const graphics3d::ModelData3D::Node> nodes = model.getNodes();
    if (node >= nodes.size()) {
        throw std::invalid_argument(std::format("The model \"{}\" has {} nodes, so none has the number {}.", model.getFile(), nodes.size(), node));
    }
    if (!nodes[node].mesh || !model.getMeshes()[*nodes[node].mesh].isValid()) {
        throw std::invalid_argument(std::format("The node \"{}\" of the model \"{}\" draws no mesh, which a tile needs.", nodes[node].name, model.getFile()));
    }

    return *nodes[node].mesh;
}

math::Mat4 Tileset3D::getPlacement(const graphics3d::Model3D& model, std::size_t node) {
    const std::span<const graphics3d::ModelData3D::Node> nodes = model.getNodes();
    math::Mat4 placement = nodes[node].transform.toMatrix();
    for (std::optional<std::size_t> parent = nodes[node].parent; parent; parent = nodes[*parent].parent) {
        placement = nodes[*parent].transform.toMatrix() * placement;
    }

    return math::Mat4::fromLinear(placement.getLinear(), {});
}

Tileset3D::Tile Tileset3D::makeTile(const graphics3d::Model3D& model, std::size_t node, Tile values) {
    const std::size_t mesh = requireMesh(model, node);
    const std::span<const graphics3d::Material3D> materials = model.getMeshMaterials(mesh);
    values.name = model.getNodes()[node].name;
    values.mesh = model.getMeshes()[mesh];
    values.materials.assign(materials.begin(), materials.end());
    values.transform = getPlacement(model, node);
    return values;
}

std::shared_ptr<const graphics3d::MeshData3D> Tileset3D::makeMesh(const graphics3d::Model3D& model, std::size_t node) {
    const std::shared_ptr<const graphics3d::MeshData3D> kept = findMeshData(model.getMeshes()[requireMesh(model, node)]);
    if (!kept) {
        throw std::invalid_argument(std::format("The node \"{}\" of the model \"{}\" keeps no triangles in memory. Load the model with the option \"keepData\".", model.getNodes()[node].name, model.getFile()));
    }

    Surface surface = makeSurface(*kept, getPlacement(model, node));
    auto made = std::make_shared<graphics3d::MeshData3D>();
    made->positions = std::move(surface.positions);
    made->indices = std::move(surface.indices);
    made->recomputeBounds();
    return made;
}

void Tileset3D::assign(const Tileset3D& other) {
    Tileset3D merged = *this;
    for (Tile& tile : merged.tiles) {
        if (!other.findTile(tile.name)) {
            tile = {.name = std::move(tile.name), .navigable = false};
        }
    }
    for (const Tile& tile : other.tiles) {
        if (const std::optional<std::int32_t> number = merged.findTile(tile.name)) {
            merged.setTile(*number, tile);
        } else {
            static_cast<void>(merged.addTile(tile));
        }
    }

    tiles = std::move(merged.tiles);
    revision = merged.revision + 1;
}

const Tileset3D::Tile& Tileset3D::getTile(std::int32_t number) const {
    if (number < 0 || static_cast<std::size_t>(number) >= tiles.size()) {
        throw std::out_of_range(std::format("The tileset has {} tiles, numbered from 0 on, so none has the number {}.", tiles.size(), number));
    }

    return tiles[static_cast<std::size_t>(number)];
}

std::optional<std::int32_t> Tileset3D::findTile(std::string_view name) const noexcept {
    const auto found = std::ranges::find(tiles, name, &Tile::name);
    return found == tiles.end() ? std::nullopt : std::optional(static_cast<std::int32_t>(std::distance(tiles.begin(), found)));
}

std::int32_t Tileset3D::requireTile(std::string_view name) const {
    const std::optional<std::int32_t> number = findTile(name);
    if (!number) {
        throw std::invalid_argument(std::format("The tileset has no tile named \"{}\".", name));
    }

    return *number;
}

std::shared_ptr<const graphics3d::MeshData3D> Tileset3D::findMeshData(const graphics3d::Mesh3D& mesh) {
    const std::shared_ptr<const graphics3d::Mesh3D::KeptData> kept = mesh.isValid() ? mesh.getKeptData() : nullptr;
    return kept ? std::shared_ptr<const graphics3d::MeshData3D>(kept, &kept->data) : nullptr;
}

std::shared_ptr<const graphics3d::MeshData3D> Tileset3D::getMeshData(std::int32_t number) const {
    const Tile& tile = getTile(number);
    std::shared_ptr<const graphics3d::MeshData3D> data = findMeshData(tile.mesh);
    if (!data) {
        throw std::invalid_argument(std::format("The mesh of the tile \"{}\" keeps no triangles in memory. Make the mesh, or load its model, with the option \"keepData\".", tile.name));
    }

    return data;
}

// The surface takes the triangles of the first level of detail, and turns them over under a placement that mirrors, so they keep facing out.
Tileset3D::Surface Tileset3D::makeSurface(const graphics3d::MeshData3D& mesh, const math::Mat4& placement) {
    const bool mirrored = placement.getDeterminant() < 0.0F;
    Surface surface;
    surface.positions.reserve(mesh.positions.size());
    for (const math::Vec3 position : mesh.positions) {
        surface.positions.push_back(placement.apply(position));
    }

    for (const graphics3d::MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        for (std::uint32_t corner = 0; corner < submesh.indexCount; corner += 3) {
            const std::size_t first = submesh.firstIndex + corner;
            const std::array<std::uint32_t, 3> corners{mesh.getCorner(first), mesh.getCorner(first + (mirrored ? 2 : 1)), mesh.getCorner(first + (mirrored ? 1 : 2))};
            surface.indices.insert(surface.indices.end(), corners.begin(), corners.end());
        }
    }

    return surface;
}

Tileset3D::Surface Tileset3D::getColliderSurface(std::int32_t number) const {
    const Tile& tile = getTile(number);
    if (tile.collider == Collider::None || tile.collider == Collider::Box) {
        return {};
    }

    return tile.colliderMesh ? makeSurface(*tile.colliderMesh, math::Mat4::identity()) : makeSurface(*getMeshData(number), tile.transform);
}

Tileset3D::Surface Tileset3D::getNavigationSurface(std::int32_t number) const {
    const Tile& tile = getTile(number);
    if (!tile.navigable || (!tile.navigationMesh && !tile.mesh.isValid())) {
        return {};
    }

    return tile.navigationMesh ? makeSurface(*tile.navigationMesh, math::Mat4::identity()) : makeSurface(*getMeshData(number), tile.transform);
}

math::Box3D Tileset3D::getColliderBox(std::int32_t number) const {
    const Tile& tile = getTile(number);
    if (tile.colliderMesh) {
        return math::Box3D::bounds(tile.colliderMesh->positions);
    }

    return tile.mesh.isValid() ? tile.mesh.getBox().transformed(tile.transform) : math::Box3D{};
}

} // namespace haylen::terrain3d
