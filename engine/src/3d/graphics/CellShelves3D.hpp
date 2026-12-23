#pragma once

#include <optional>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The room of a square image that cells of many sizes share: rows of cells as high as their first one, each cell in the first free part of the row that fits it best.
class CellShelves3D final {
  public:
    explicit CellShelves3D(int value) noexcept : side(value) {}

    // Takes the room of a cell and returns its corner, or nothing when no row holds it, and gives the room of a cell back.
    [[nodiscard]] std::optional<math::Vec2> take(int width, int height);
    void give(const math::Rect2D& area);

    [[nodiscard]] int getSide() const noexcept {
        return side;
    }

  private:
    struct Span {
        int x = 0;
        int width = 0;
        bool used = false;
    };

    struct Shelf {
        int y = 0;
        int height = 0;
        std::vector<Span> spans{};
    };

    [[nodiscard]] static std::optional<int> takeSpan(Shelf& shelf, int width);

    int side;
    std::vector<Shelf> shelves;
};

} // namespace haylen::graphics3d
