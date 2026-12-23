#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::terrain3d {

// Reads a tile map from a `.tilemap3d` file: a JSON document with what `TileMap3D::save` writes and the path of its tileset, relative to the file, under the key `tileset`. The tileset loads as an asset of its own before the map is made.
class TileMapFile3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that names the file for a document that is no object or names no tileset.
    [[nodiscard]] static TileMapFile3D read(std::span<const std::uint8_t> bytes, std::string_view path);

    [[nodiscard]] std::vector<assets::Manager::Dependency> getDependencies() const;

    // Makes the map on the frame thread from its tileset, which is loaded by then. Throws as `TileMap3D::restore` does, with sentences that name the file.
    [[nodiscard]] std::shared_ptr<TileMap3D> create(assets::Manager& assets, std::string_view path) const;

  private:
    std::string tileset;
    core::Json cells;
};

} // namespace haylen::terrain3d
