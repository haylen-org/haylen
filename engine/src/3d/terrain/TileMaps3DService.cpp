#include "3d/terrain/TileMaps3DService.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "core/ContractViews.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/spatial/Cell.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "nodes/NodeKeys.hpp"

namespace haylen::terrain3d {

HaylenHandle TileMaps3DService::getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) {
    std::shared_ptr<TileMap3D> shown = plugin.getTileMap(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getTileMapType()));
    if (!shown) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component of the node {} holds no tile map. Give it one or the path of its file.", node));
    }

    return add(std::move(shown), owner);
}

TileMaps3DClient::Description TileMaps3DService::describe(HaylenHandle map) {
    const TileMap3D& described = *find(map);
    TileMaps3DClient::Description description{.cellSize = described.getCellSize(), .tileCount = static_cast<std::uint32_t>(described.getTileset()->size()), .revision = described.getRevision()};
    if (const std::optional<std::pair<spatial3d::Cell, spatial3d::Cell>> extent = described.getExtent()) {
        const auto& [lowest, highest] = *extent;
        description.extent = {.x = lowest.x, .y = lowest.y, .z = lowest.z, .width = static_cast<std::uint32_t>(highest.x - lowest.x + 1), .height = static_cast<std::uint32_t>(highest.y - lowest.y + 1), .depth = static_cast<std::uint32_t>(highest.z - lowest.z + 1)};
    }

    return description;
}

std::int32_t TileMaps3DService::findTile(HaylenHandle map, std::string_view name) {
    const std::optional<std::int32_t> tile = find(map)->getTileset()->findTile(name);
    if (!tile) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tileset has no tile named \"{}\".", name));
    }

    return *tile;
}

void TileMaps3DService::readCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) {
    const TileMap3D& read = *find(map);
    core::ContractError::asInvalidResult([&] { read.readCells(toRegion(region), held); });
    const Views views = readViews(cells, held.size());
    for (std::size_t index = 0; index < held.size(); ++index) {
        views.tiles[index] = held[index].tile;
        if (!views.orientations.empty()) {
            views.orientations[index] = static_cast<std::uint8_t>(held[index].orientation.getIndex());
        }
    }
}

void TileMaps3DService::writeCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) {
    TileMap3D& written = *find(map);
    const Views views = readViews(cells, {});
    held.clear();
    for (std::size_t index = 0; index < views.tiles.size(); ++index) {
        TileMap3D::Tile tile{.tile = views.tiles[index]};
        if (!views.orientations.empty()) {
            tile.orientation = core::ContractError::asInvalidResult([&] { return TileOrientation3D::fromIndex(views.orientations[index]); });
        }

        held.push_back(tile);
    }

    try {
        core::ContractError::asInvalidResult([&] { written.writeCells(toRegion(region), held); });
    } catch (const std::out_of_range& refusal) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
    }
}

HaylenInstance TileMaps3DService::getInstance(HaylenHandle map) {
    return {.type = engine->getTypes().get<TileMap3D>().getId(), .pointer = find(map).get()};
}

HaylenHandle TileMaps3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<TileMap3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no tile map. Hand over an object of the registered type \"TileMap3D\".");
    }

    return add(static_cast<TileMap3D*>(instance.pointer)->shared_from_this(), owner);
}

void TileMaps3DService::release(HaylenHandle map) {
    maps.remove(map, std::format("The tile map {}", map));
}

HaylenHandle TileMaps3DService::add(std::shared_ptr<TileMap3D> map, HaylenOwner owner) {
    return maps.add(std::move(map), engine->getKernel().getLifetimes().toLifetime(owner));
}

const std::shared_ptr<TileMap3D>& TileMaps3DService::find(HaylenHandle map) const {
    const std::shared_ptr<TileMap3D>* const found = maps.find(map);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The tile map {} was released or its owner ended.", map));
    }

    return *found;
}

TileMap3D::Region TileMaps3DService::toRegion(const TileMaps3DClient::Region& region) noexcept {
    return {.corner = {region.x, region.y, region.z}, .width = graphics::DeviceCalls::toInt(region.width), .height = graphics::DeviceCalls::toInt(region.height), .depth = graphics::DeviceCalls::toInt(region.depth)};
}

TileMaps3DService::Views TileMaps3DService::readViews(const TileMaps3DClient::Cells& cells, std::optional<std::size_t> count) {
    Views views{.tiles = core::ContractViews::getIntegers(cells.tiles, "The tiles of a region")};
    checkSize(views.tiles.size(), count.value_or(views.tiles.size()), "tiles");
    if (cells.orientations != nullptr) {
        views.orientations = core::ContractViews::getBytes(cells.orientations, "The orientations of a region");
        checkSize(views.orientations.size(), views.tiles.size(), "orientations");
    }

    return views;
}

void TileMaps3DService::checkSize(std::size_t given, std::size_t expected, std::string_view what) {
    if (given != expected) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} of this region of the tile map take {} values, and the view holds {}.", what, expected, given));
    }
}

} // namespace haylen::terrain3d
