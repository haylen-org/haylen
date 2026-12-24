#include "3d/terrain/TileMapBatches3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::terrain3d {

void TileMapBatches3D::setMap(std::shared_ptr<const TileMap3D> value) {
    stale = stale || value != map;
    map = std::move(value);
}

// Another map, a tile that changed and another look of the shadows or the layers draw every chunk again, while a map that holds still costs a few comparisons.
void TileMapBatches3D::prepare(graphics3d::RenderWorld3D& world) {
    const std::shared_ptr<const Tileset3D> tileset = map ? map->getTileset() : nullptr;
    const std::uint64_t tiles = tileset ? tileset->getRevision() : 0;
    if (stale || tileset != shownTileset || tiles != shownTiles || look.layers != shownLook.layers || look.castsShadows != shownLook.castsShadows) {
        leave(world);
        stale = false;
        shownTileset = tileset;
        shownTiles = tiles;
        shownLook = look;
    }
    if (!map) {
        return;
    }

    const bool moves = shownTransform != map->getTransform();
    const bool switches = shownLook.visible != look.visible;
    shownTransform = map->getTransform();
    shownLook.visible = look.visible;
    for (const auto& [place, group] : groups) {
        for (const auto& [tile, instance] : group.instances) {
            if (moves) {
                world.setTransform(instance, shownTransform);
            }
            if (switches) {
                world.setVisible(instance, look.visible);
            }
        }
    }

    if (shownCells != map->getRevision()) {
        follow(world);
        shownCells = map->getRevision();
    }
}

void TileMapBatches3D::follow(graphics3d::RenderWorld3D& world) {
    const std::map<TileMap3D::ChunkPlace, TileMap3D::Chunk>& chunks = map->getChunks();
    // clang-format off
    std::erase_if(groups, [&](const auto& held) {
        if (chunks.contains(held.first)) {
            return false;
        }

        for (const auto& [tile, instance] : held.second.instances) {
            world.remove(instance);
        }

        return true;
    });
    // clang-format on

    for (const auto& [place, chunk] : chunks) {
        Group& group = groups[place];
        if (group.revision != chunk.getRevision()) {
            build(world, place, group);
            group.revision = chunk.getRevision();
        }
    }
}

// A batch whose copies changed takes a new instance, so no view takes the motion of a copy from another one that stood at its place in the list.
void TileMapBatches3D::build(graphics3d::RenderWorld3D& world, const TileMap3D::ChunkPlace& place, Group& group) const {
    std::map<std::int32_t, std::vector<math::Mat4>> copies;
    const Tileset3D& tileset = *map->getTileset();
    for (const TileMap3D::Entry& entry : map->getEntries(place)) {
        const Tileset3D::Tile& tile = tileset.getTile(entry.tile.tile);
        if (tile.mesh.isValid()) {
            copies[entry.tile.tile].push_back(map->getPlacement(entry.cell, entry.tile.orientation) * tile.transform);
        }
    }

    // clang-format off
    std::erase_if(group.instances, [&](const auto& held) {
        const auto wanted = copies.find(held.first);
        if (wanted != copies.end() && world.getBatch(held.second).copies.transforms == wanted->second) {
            copies.erase(wanted);
            return false;
        }

        world.remove(held.second);
        return true;
    });
    // clang-format on

    for (const auto& [number, transforms] : copies) {
        const Tileset3D::Tile& tile = tileset.getTile(number);
        const graphics3d::MeshInstance3D instance = world.add({.mesh = tile.mesh, .materials = tile.materials, .transform = shownTransform, .layers = shownLook.layers, .castsShadows = shownLook.castsShadows && tile.castsShadows, .visible = shownLook.visible});
        group.instances.emplace(number, instance);
        world.setBatch(instance, transforms);
    }
}

bool TileMapBatches3D::owns(graphics3d::MeshInstance3D instance) const noexcept {
    // clang-format off
    return std::ranges::any_of(groups, [instance](const auto& held) {
        return std::ranges::any_of(held.second.instances, [instance](const auto& item) { return item.second == instance; });
    });
    // clang-format on
}

void TileMapBatches3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    for (const auto& [place, group] : groups) {
        for (const auto& [tile, instance] : group.instances) {
            world.remove(instance);
        }
    }

    groups.clear();
    shownCells = 0;
}

} // namespace haylen::terrain3d
