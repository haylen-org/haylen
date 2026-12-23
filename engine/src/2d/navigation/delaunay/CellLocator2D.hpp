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

  private:
    void visit(std::uint32_t part, std::uint32_t region);

    std::array<ClearCell2D, 3> parts;

    // The regions of the parts that the point reaches, each once.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> reached;
};

} // namespace haylen::navigation2d::delaunay
