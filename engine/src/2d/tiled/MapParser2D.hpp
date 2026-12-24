#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/tiled/Layer2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/2d/tiled/Tile2D.hpp"
#include "haylen/2d/tiled/Tileset2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// Reads maps in the current Tiled JSON format, loading external tilesets and templates through the reader of the map.
class MapParser2D final {
  public:
    [[nodiscard]] static Map2D parse(const core::Json& document, std::string_view file, const Map2D::FileReader& reader);

    // The files that the document of a map, a tileset or a template names and that the parser reads: the tilesets and the templates of the objects.
    [[nodiscard]] static std::vector<std::string> listFiles(const core::Json& document, std::string_view file);

    // Resolves a path relative to the file in `directory`, keeping an empty path empty.
    [[nodiscard]] static std::string resolve(std::string_view directory, std::string_view relative);

    // Names a blend mode as the `mode` of a Tiled layer, and throws `std::invalid_argument` for a mode Tiled lacks.
    [[nodiscard]] static std::string_view blendModeName(graphics::BlendMode::Type value);

    // The readers of the items of the list at a key that the object may lack, such as the layers of a map, with no items without the key.
    [[nodiscard]] static std::vector<core::JsonReader> listItems(const core::JsonReader& owner, std::string_view key);

  private:
    // A layer holds as many cells as a map does.
    static constexpr std::size_t kMaxCells = static_cast<std::size_t>(Map2D::kMaxCells);

    // Compressed data grows its output by this many bytes at a time, so a layer whose size claims more cells than its data holds never allocates them.
    static constexpr std::size_t kDecompressStep = std::size_t{1} << 16U;

    MapParser2D(const Map2D::FileReader& reader, Map2D& target) noexcept : read(reader), map(target) {}

    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> inflate(const std::vector<std::uint8_t>& compressed, bool gzip, std::size_t expected);
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> decompressZstd(const std::vector<std::uint8_t>& compressed, std::size_t expected);
    [[nodiscard]] static std::optional<math::Color> readOptionalColor(const core::JsonReader& object, std::string_view key);
    [[nodiscard]] static core::Json readValue(std::string_view type, const core::JsonReader& value, std::string_view directory, int depth);
    [[nodiscard]] static Properties2D readProperties(const core::JsonReader& owner, std::string_view directory);
    [[nodiscard]] static std::vector<math::Vec2> readPoints(const core::JsonReader& points);
    [[nodiscard]] static std::optional<core::JsonReader> findField(const core::JsonReader& instance, const std::optional<core::JsonReader>& base, std::string_view key);
    [[nodiscard]] static WangSet2D readWangSet(const core::JsonReader& entry, std::string_view directory);
    template <typename Value> [[nodiscard]] static Value readField(const core::JsonReader& instance, const std::optional<core::JsonReader>& base, std::string_view key, Value fallback);
    template <typename Names> [[nodiscard]] static typename Names::Value readTiledName(const core::JsonReader& value);

    [[nodiscard]] std::size_t countCells(int width, int height, std::string_view layer) const;
    [[nodiscard]] Layer2D::Chunk readChunkArea(const core::JsonReader& chunk, std::string_view layer) const;
    [[nodiscard]] std::vector<std::uint32_t> readTileData(const core::JsonReader& data, std::string_view compression, std::string_view layer, std::size_t cells) const;
    [[nodiscard]] graphics::BlendMode::Type readBlendMode(const std::string& mode, std::string_view layer) const;
    [[nodiscard]] Object2D readObject(const core::JsonReader& source, std::string_view directory) const;
    [[nodiscard]] std::uint32_t readTemplateGid(const core::JsonReader& document, std::string_view file, std::uint32_t gid) const;
    [[nodiscard]] std::shared_ptr<Tileset2D> readTileset(const core::JsonReader& document, std::string_view directory, std::string path) const;
    [[nodiscard]] Tile2D readTile(const core::JsonReader& entry, std::string_view directory) const;
    [[nodiscard]] Layer2D readLayer(const core::JsonReader& entry, std::string_view directory, int depth);
    void takeCells(std::size_t cells);

    const Map2D::FileReader& read;
    Map2D& map;
    std::size_t totalCells = 0;
};

} // namespace haylen::tiled
