#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/2d/tiled/Tile2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// A tileset embedded in a map or loaded from a .tsj file. Tiles are cut from one image, or each one has its own image in an image collection.
struct Tileset2D {
    // The point of the image of a tile object that sits on the position of the object. Unspecified is bottom left on most maps and bottom center on isometric ones.
    enum class ObjectAlignment : std::uint8_t {
        Unspecified,
        TopLeft,
        Top,
        TopRight,
        Left,
        Center,
        Right,
        BottomLeft,
        Bottom,
        BottomRight,
    };

    // The grid Tiled places tile objects on in the editor, isometric for tiles drawn for isometric maps, and the size of its cells.
    struct Grid {
        bool isometric = false;
        math::Vec2 size{};
    };

    // How Wang painting may turn the tiles of the tileset, and whether it keeps the tiles as they are when it can.
    struct Transformations {
        bool flipHorizontal = false;
        bool flipVertical = false;
        bool rotate = false;
        bool preferUntransformed = false;
    };

    std::string name{};
    std::string type{};
    std::string path{};
    std::string image;
    std::optional<math::Color> transparentColor{};
    math::Vec2 imageSize{};
    math::Vec2 tileSize{};
    int columns = 0;
    int tileCount = 0;
    int margin = 0;
    int spacing = 0;
    math::Vec2 tileOffset{};
    ObjectAlignment objectAlignment = ObjectAlignment::Unspecified;
    bool renderGridSize = false;
    bool preserveAspect = false;
    Grid grid{};
    Transformations transformations{};
    Properties2D properties{};
    std::map<std::uint32_t, Tile2D> tiles{};
    std::vector<WangSet2D> wangSets{};
    graphics::Texture texture{};

    // Tells whether each tile has an image of its own, instead of being cut from the one image or texture of the tileset.
    [[nodiscard]] bool isCollection() const noexcept;

    // Returns the source rectangle of a tile inside its texture.
    [[nodiscard]] math::Rect2D getSource(std::uint32_t tileId) const;
    [[nodiscard]] const graphics::Texture& getTexture(std::uint32_t tileId) const;
    [[nodiscard]] const Tile2D* findTile(std::uint32_t tileId) const noexcept;
};

} // namespace haylen::tiled

namespace haylen::core {

template <> struct EnumNames<haylen::tiled::Tileset2D::ObjectAlignment> : EnumTable<haylen::tiled::Tileset2D::ObjectAlignment> {
    static constexpr std::array<Entry, 10> kNames{{{"unspecified", Value::Unspecified}, {"topLeft", Value::TopLeft}, {"top", Value::Top}, {"topRight", Value::TopRight}, {"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"bottomLeft", Value::BottomLeft}, {"bottom", Value::Bottom}, {"bottomRight", Value::BottomRight}}};
};

} // namespace haylen::core
