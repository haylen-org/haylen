#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "2d/navigation/delaunay/ClearCell2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// Finds the region of a clear cell that a point inside its triangle belongs to, with the buffers it reuses.
class CellLocator2D final {
  public:
    // Returns the region of the point, `ClearCell2D::kNoRegion` for one that no opening leads to, and the region of the closest opening for a point nearer to a wall than the agent may be.
    [[nodiscard]] std::uint32_t find(const ClearCell2D& cell, math::Vec2 point);

    // Whether an agent gets from one point to the other without leaving the triangle, for two points that no opening leads to. A point nearer to a wall than the agent may be, such as the end of a link, is together with every other.
    [[nodiscard]] bool isTogether(const ClearCell2D& cell, math::Vec2 from, math::Vec2 to);

  private:
    // The three parts that a point cuts a triangle into, and the regions of the parts that the point reaches, each once.
    struct Cut {
        std::array<ClearCell2D, 3> parts;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> reached;
    };

    [[nodiscard]] static bool isTight(const ClearCell2D& cell, math::Vec2 point) noexcept;
    [[nodiscard]] static std::uint32_t find(const ClearCell2D& cell, math::Vec2 point, Cut& cut);
    static void visit(Cut& cut, std::uint32_t part, std::uint32_t region);

    Cut outer;
    Cut inner;
};

} // namespace haylen::navigation2d::delaunay
