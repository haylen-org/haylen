#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

struct Layer2D;
struct Object2D;
struct Tileset2D;
class Properties2D;

// Writes a map as the Tiled JSON that the map loader and the Tiled editor read, with every tileset embedded and every path relative to the folder of the file it will be saved as, a package path such as `maps/cave.tmj`.
class MapWriter2D final {
  public:
    [[nodiscard]] static core::Json write(const Map2D& map, std::string_view file);

  private:
    [[nodiscard]] static std::vector<std::string_view> split(std::string_view path);
    [[nodiscard]] static core::Json writePoints(const std::vector<math::Vec2>& points);

    // Returns the path of a package file relative to a folder of the package.
    [[nodiscard]] static std::string relative(std::string_view directory, std::string_view path);
    [[nodiscard]] static core::Json writeValue(std::string_view type, core::Json value, std::string_view directory);
    [[nodiscard]] static core::Json writeProperties(const Properties2D& properties, std::string_view directory);
    [[nodiscard]] static core::Json writeObject(const Object2D& object, std::string_view directory);
    [[nodiscard]] static core::Json writeTileset(const Tileset2D& tileset, std::uint32_t firstGid, std::string_view directory);
    [[nodiscard]] static core::Json writeChunks(const Layer2D& layer);
    [[nodiscard]] static core::Json writeLayer(const Layer2D& layer, std::string_view directory);
    static void collectIds(const Layer2D& layer, std::uint32_t& layerId, std::uint32_t& objectId) noexcept;
};

} // namespace haylen::tiled
