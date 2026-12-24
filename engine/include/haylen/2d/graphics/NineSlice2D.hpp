#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Scalable frame made of nine source regions: three corners and edges on top, three in the middle and three at the bottom.
struct NineSlice2D {
    static constexpr int kMaxCopies = 4096;

    // How the edges and the center cover their part of the area.
    enum class Fill : std::uint8_t {
        Stretch,
        Tile,
    };

    // One quad of a drawn frame: the part of the area it covers and the region of the texture it shows, in texture pixels.
    struct Patch {
        math::Rect2D area;
        math::Rect2D source;
    };

    graphics::Texture texture;
    std::array<math::Rect2D, 9> pieces{};
    Fill fill = Fill::Stretch;

    // Builds the nine regions by cutting one source rectangle, the whole texture when it is empty, with fixed borders. Throws `std::invalid_argument` when a border is negative or the borders of an axis do not fit inside the source.
    [[nodiscard]] static NineSlice2D fromBorders(graphics::Texture image, math::Rect2D source, math::Insets borders);
    [[nodiscard]] static NineSlice2D fromPieces(graphics::Texture image, const std::array<math::Rect2D, 9>& regions);

    // The width of the widest piece of each side column and the height of the tallest piece of each side row.
    [[nodiscard]] math::Insets getBorders() const noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return texture.isValid();
    }

    // Cuts an area into the quads that draw the frame and appends them to `patches`. Corners keep their size times the border scale, and when the area is smaller than the borders of an axis, every border shrinks by the same factor until those borders meet, so the corners keep their shape. Stretched edges and centers cover their part. Tiled edges repeat along their length, keeping the shape of their piece across the border, the tiled center repeats at the scaled size of its piece, and the last copy of a row or column is cropped. A row or column holds at most `kMaxCopies` copies, which grow to fill it, so an area squeezed far below its borders costs a bounded number of quads. An area without a positive width and height adds nothing, and a border scale that is not positive throws `std::invalid_argument`.
    void layout(const math::Rect2D& area, float borderScale, std::vector<Patch>& patches) const;

  private:
    // A last copy thinner than this fraction of a tile is a rounding error of the length, not a copy to draw.
    static constexpr float kSliver = 0.001F;

    static void tile(const math::Rect2D& area, const math::Rect2D& source, math::Vec2 tileSize, std::vector<Patch>& patches);
    [[nodiscard]] static int countCopies(float length, float size) noexcept;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::NineSlice2D::Fill> : EnumTable<haylen::graphics2d::NineSlice2D::Fill> {
    static constexpr std::array<Entry, 2> kNames{{{"stretch", Value::Stretch}, {"tile", Value::Tile}}};
};

} // namespace haylen::core
