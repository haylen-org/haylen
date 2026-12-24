#include "3d/terrain/Tilesets3DService.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::terrain3d {

const std::shared_ptr<Tileset3D>& Tilesets3DService::get(HaylenHandle tileset) const {
    const std::shared_ptr<Tileset3D>* const found = tilesets.find(tileset);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The tileset {} was released or its owner ended.", tileset));
    }

    return *found;
}

HaylenHandle Tilesets3DService::add(std::shared_ptr<Tileset3D> tileset, HaylenOwner owner) {
    return tilesets.add(std::move(tileset), engine->getKernel().getLifetimes().toLifetime(owner));
}

Tilesets3DClient::Tile Tilesets3DService::getDefaults() noexcept {
    const Tileset3D::Tile tile;
    return {
        .transform = tile.transform,
        .castsShadows = tile.castsShadows,
        .friction = tile.friction,
        .restitution = tile.restitution,
        .navigable = tile.navigable,
        .area = "ground",
    };
}

HaylenHandle Tilesets3DService::create(HaylenOwner owner, const Tilesets3DClient::Options& options) {
    auto tileset = std::make_shared<Tileset3D>();
    for (const HaylenTerrain3DTilesets3DTile& given : options.tiles) {
        Tileset3D::Tile tile = toTile(Tilesets3DClient::Tile::fromC(given));
        core::ContractError::asInvalidResult([&] { static_cast<void>(tileset->addTile(std::move(tile))); });
    }

    return add(std::move(tileset), owner);
}

Tilesets3DClient::Description Tilesets3DService::describe(HaylenHandle tileset) {
    const Tileset3D& described = *get(tileset);
    return {.tileCount = static_cast<std::uint32_t>(described.size()), .revision = described.getRevision()};
}

std::int32_t Tilesets3DService::addTile(HaylenHandle tileset, const Tilesets3DClient::Tile& tile) {
    Tileset3D& changed = *get(tileset);
    Tileset3D::Tile added = toTile(tile);
    return core::ContractError::asInvalidResult([&] { return changed.addTile(std::move(added)); });
}

void Tilesets3DService::setTile(HaylenHandle tileset, std::int32_t number, const Tilesets3DClient::Tile& tile) {
    Tileset3D& changed = *get(tileset);
    requireTile(changed, number);
    Tileset3D::Tile given = toTile(tile);
    core::ContractError::asInvalidResult([&] { changed.setTile(number, std::move(given)); });
}

void Tilesets3DService::addModel(HaylenHandle tileset, HaylenHandle model, const Tilesets3DClient::Tile& values) {
    Tileset3D& changed = *get(tileset);
    const Tileset3D::Tile shared = toTile(values);
    const auto& tiles = *static_cast<const graphics3d::Model3D*>(models.getInstance(model).pointer);
    core::ContractError::asInvalidResult([&] { changed.addModel(tiles, shared); });
}

std::int32_t Tilesets3DService::findTile(HaylenHandle tileset, std::string_view name) {
    const std::optional<std::int32_t> tile = get(tileset)->findTile(name);
    if (!tile) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tileset has no tile named \"{}\".", name));
    }

    return *tile;
}

std::string_view Tilesets3DService::getTileName(HaylenHandle tileset, std::int32_t number) {
    const Tileset3D& read = *get(tileset);
    requireTile(read, number);
    return read.getTile(number).name;
}

HaylenInstance Tilesets3DService::getInstance(HaylenHandle tileset) {
    return {.type = engine->getTypes().get<Tileset3D>().getId(), .pointer = get(tileset).get()};
}

HaylenHandle Tilesets3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Tileset3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no tileset. Hand over an object of the registered type \"Tileset3D\".");
    }

    return add(static_cast<Tileset3D*>(instance.pointer)->shared_from_this(), owner);
}

void Tilesets3DService::release(HaylenHandle tileset) {
    tilesets.remove(tileset, std::format("The tileset {}", tileset));
}

Tileset3D::Tile Tilesets3DService::toTile(const Tilesets3DClient::Tile& tile) const {
    Tileset3D::Tile made{
        .name = std::string(tile.name),
        .transform = tile.transform,
        .castsShadows = tile.castsShadows,
        .collider = core::ContractEnums::convert<Tileset3D::Collider>(tile.collider, "collider of a tile"),
        .colliderMesh = readTriangles(tile.colliderMesh, tile.name),
        .friction = tile.friction,
        .restitution = tile.restitution,
        .navigable = tile.navigable,
        .navigationMesh = readTriangles(tile.navigationMesh, tile.name),
        .area = std::string(tile.area),
    };
    if (tile.mesh != 0) {
        made.mesh = *static_cast<const graphics3d::Mesh3D*>(meshes.getInstance(tile.mesh).pointer);
    }

    for (const HaylenHandle material : tile.materials) {
        made.materials.push_back(*static_cast<const graphics3d::Material3D*>(materials.getInstance(material).pointer));
    }

    return made;
}

std::shared_ptr<const graphics3d::MeshData3D> Tilesets3DService::readTriangles(HaylenHandle mesh, std::string_view tile) const {
    if (mesh == 0) {
        return nullptr;
    }

    const auto& given = *static_cast<const graphics3d::Mesh3D*>(meshes.getInstance(mesh).pointer);
    const std::shared_ptr<const graphics3d::Mesh3D::KeptData> kept = given.getKeptData();
    if (!kept) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The meshes of the tile \"{}\" for its collider and for navigation keep no triangles in memory. Make them with \"keepData\".", tile));
    }

    return {kept, &kept->data};
}

void Tilesets3DService::requireTile(const Tileset3D& tileset, std::int32_t number) {
    if (number < 0 || static_cast<std::size_t>(number) >= tileset.size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tileset has {} tiles, numbered from 0 on, so none has the number {}.", tileset.size(), number));
    }
}

} // namespace haylen::terrain3d
