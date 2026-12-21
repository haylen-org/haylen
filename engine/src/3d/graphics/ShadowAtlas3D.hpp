#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Hands out square tiles of power-of-two sides in a square region of the shadow atlas, as a tree of quarters: a tile takes a quarter of a larger free square, which splits as it needs, and a released tile joins its free neighbors back into the square they made. A tile keeps its place while it lives, so the depth it holds stays where the lookups of the shadows find it.
class ShadowAtlas3D final {
  public:
    // The region at its place in the atlas, `side` texels on a side, which hands out tiles from `side` down to `minSize`, both powers of 2.
    ShadowAtlas3D(int x, int y, int side, int minSize);

    // The pixels of a free tile of the side, filling the squares that are already split before it splits a free one, or nothing when no free square of the side is left.
    [[nodiscard]] std::optional<math::Rect2D> allocate(int size);

    // Frees the tile that `allocate` gave.
    void release(const math::Rect2D& pixels);

    // Frees every tile.
    void clear() noexcept;

    [[nodiscard]] int getSide() const noexcept {
        return side;
    }
    [[nodiscard]] int getMinSize() const noexcept {
        return minSize;
    }

  private:
    enum class Node : std::uint8_t {
        Free,
        Split,
        Used,
    };

    [[nodiscard]] static std::size_t getFirst(int level) noexcept;
    [[nodiscard]] int getLevel(int size) const noexcept;
    [[nodiscard]] std::optional<std::size_t> find(int level, int column, int row, int target, bool splits);
    [[nodiscard]] math::Rect2D getPixels(int level, int column, int row) const noexcept;

    int originX = 0;
    int originY = 0;
    int side = 0;
    int minSize = 0;
    int levels = 0;
    std::vector<Node> nodes;
};

} // namespace haylen::graphics3d
