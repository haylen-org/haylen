#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/DijkstraMap2D.hpp"
#include "haylen/2d/navigation/NavGrid2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// Steps toward the nearest of several goals for every cell of a navigation grid, computed once for any number of units, as in real-time strategy games and tower defense. Each unit reads the step of its cell in constant time. It keeps its buffers between computations.
class FlowField2D final {
  public:
    using Options = DijkstraMap2D::Options;

    void compute(const NavGrid2D& grid, std::span<const NavGrid2D::Cell> goals, const Options& options = {});

    using FieldCallback = std::function<void(core::Result<FlowField2D>)>;

    // Computes the field of the grid, such as the one of `NavGrid2D::getSnapshot`, on the task pool, and calls back on the frame thread with it. The end of the owner drops the callback.
    static core::TaskHandle computeAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, std::vector<NavGrid2D::Cell> goals, const Options& options, FieldCallback callback, core::Lifetime owner = {});

    // Returns the cell to step into along a cheapest path, or nothing at a goal and at blocked or unreachable cells.
    [[nodiscard]] std::optional<NavGrid2D::Cell> getNext(NavGrid2D::Cell cell) const;

    // Returns the unit direction from the cell toward its next cell in grid coordinates, which is the world direction on square grids, or zero where there is no next cell.
    [[nodiscard]] math::Vec2 getDirection(NavGrid2D::Cell cell) const;

    // Returns the cost of the cheapest walk from the cell to a goal, which is infinite when no goal can be reached.
    [[nodiscard]] float getDistance(NavGrid2D::Cell cell) const;

    [[nodiscard]] int getWidth() const noexcept {
        return distances.getWidth();
    }
    [[nodiscard]] int getHeight() const noexcept {
        return distances.getHeight();
    }

  private:
    [[nodiscard]] std::size_t indexOf(NavGrid2D::Cell cell) const;

    DijkstraMap2D distances;
    std::vector<DijkstraMap2D::Source> sources;
    std::vector<std::int32_t> next;
};

} // namespace haylen::navigation2d
