#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/2d/tiled/Layer2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/2d/tiled/Property2D.hpp"
#include "haylen/2d/tiled/Tile2D.hpp"
#include "haylen/2d/tiled/Tileset2D.hpp"

namespace haylen::test {

// Finds the layers, tilesets, tiles and properties that a test expects a Tiled map to hold, and throws when one is missing, so a test never reads through an empty pointer.
class TiledHelper final {
  public:
    [[nodiscard]] static const tiled::Layer2D& layer(const tiled::Map2D& map, std::string_view name) {
        const tiled::Layer2D* found = map.findLayer(name);
        if (found == nullptr) {
            throw std::runtime_error("The map has no layer named \"" + std::string(name) + "\".");
        }

        return *found;
    }

    [[nodiscard]] static const tiled::Map2D::TilesetReference& tileset(const tiled::Map2D& map, std::uint32_t gid) {
        const tiled::Map2D::TilesetReference* found = map.findTileset(gid);
        if (found == nullptr) {
            throw std::runtime_error("No tileset of the map holds the tile " + std::to_string(gid) + ".");
        }

        return *found;
    }

    [[nodiscard]] static const tiled::Tile2D& tile(const tiled::Tileset2D& tileset, std::uint32_t id) {
        const tiled::Tile2D* found = tileset.findTile(id);
        if (found == nullptr) {
            throw std::runtime_error("The tileset has no tile " + std::to_string(id) + ".");
        }

        return *found;
    }

    [[nodiscard]] static const tiled::Property2D& property(const tiled::Properties2D& properties, std::string_view name) {
        const tiled::Property2D* found = properties.find(name);
        if (found == nullptr) {
            throw std::runtime_error("The properties have no \"" + std::string(name) + "\".");
        }

        return *found;
    }
};

} // namespace haylen::test
