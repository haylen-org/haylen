#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// A tile, object, image or group layer. Each kind uses its own fields, and group layers hold their child layers.
struct Layer2D {
    enum class Kind : std::uint8_t {
        Tile,
        Object,
        Image,
        Group,
    };

    struct Chunk {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        std::vector<std::uint32_t> gids{};
    };

    // Every cell of a chunk lies within this many cells of the origin, so the sums and spans of chunk cells never leave the range of `int`.
    static constexpr std::int64_t kMaxChunkReach = std::int64_t{1} << 24U;

    std::uint32_t id = 0;
    std::string name{};
    std::string type{};
    Kind kind = Kind::Tile;
    bool visible = true;
    float opacity = 1.0F;
    graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
    math::Vec2 offset{};
    math::Vec2 parallax{1.0F, 1.0F};
    math::Color tint = math::Color::white();
    Properties2D properties{};

    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> gids{};
    std::vector<Chunk> chunks{};

    // Whether the layer keeps its cells in chunks, as every tile layer of an infinite map does, which holds even while it has none.
    bool infinite = false;

    std::vector<Object2D> objects{};
    bool indexDrawOrder = false;

    // The color Tiled shows the objects of an object layer in, which apps may use for their own drawings of the layer.
    std::optional<math::Color> color{};

    std::string image{};
    std::optional<math::Color> transparentColor{};
    math::Vec2 imageSize{};
    bool repeatX = false;
    bool repeatY = false;
    graphics::Texture texture{};

    std::vector<Layer2D> layers{};

    // Whether a chunk at the cell `x`, `y` of the size `width` by `height` lies within `kMaxChunkReach` of the origin.
    [[nodiscard]] static bool isChunkInReach(std::int64_t x, std::int64_t y, std::int64_t width, std::int64_t height) noexcept;

    // Returns the global tile id at a cell, including flip flags, or zero outside the layer.
    [[nodiscard]] std::uint32_t getGid(int column, int row) const noexcept;

    // Tells whether a cell lies inside the layer, or inside one of its chunks on an infinite map.
    [[nodiscard]] bool contains(int column, int row) const noexcept;

    // Throws `std::out_of_range` for a cell that the layer does not hold.
    void requireCell(int column, int row) const;
    void setGid(int column, int row, std::uint32_t value);
};

} // namespace haylen::tiled

namespace haylen::core {

template <> struct EnumNames<haylen::tiled::Layer2D::Kind> : EnumTable<haylen::tiled::Layer2D::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"tile", Value::Tile}, {"object", Value::Object}, {"image", Value::Image}, {"group", Value::Group}}};
};

} // namespace haylen::core
