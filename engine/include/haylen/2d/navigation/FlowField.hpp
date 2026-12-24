#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/DijkstraMap.hpp"
#include "haylen/2d/navigation/Grid.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// Steps toward the nearest of several goals for every cell of a navigation grid, computed once for any number of units, as in real-time strategy games and tower defense. Each unit reads the step of its cell in constant time. It keeps its buffers between computations.
class FlowField final {
  public:
    void compute(const Grid& grid, std::span<const Grid::Cell> goals, bool diagonal = true);

    using FieldCallback = std::function<void(core::Result<FlowField>)>;

    // Computes the field of the grid, such as the one of `Grid::getSnapshot`, on the task pool, and calls back on the frame thread with it. The end of the owner drops the callback.
    static core::TaskHandle computeAsync(core::JobSystem& jobs, std::shared_ptr<const Grid> grid, std::vector<Grid::Cell> goals, bool diagonal, FieldCallback callback, core::Lifetime owner = {});

    // Returns the cell to step into along a cheapest path, or nothing at a goal and at blocked or unreachable cells.
    [[nodiscard]] std::optional<Grid::Cell> getNext(Grid::Cell cell) const;

    // Returns the unit direction from the cell toward its next cell in grid coordinates, which is the world direction on square grids, or zero where there is no next cell.
    [[nodiscard]] math::Vec2 getDirection(Grid::Cell cell) const;

    // Returns the cost of the cheapest walk from the cell to a goal, which is infinite when no goal can be reached.
    [[nodiscard]] float getDistance(Grid::Cell cell) const;

    [[nodiscard]] int getWidth() const noexcept {
        return distances.getWidth();
    }
    [[nodiscard]] int getHeight() const noexcept {
        return distances.getHeight();
    }

  private:
    [[nodiscard]] std::size_t indexOf(Grid::Cell cell) const;

    DijkstraMap distances;
    std::vector<DijkstraMap::Source> sources;
    std::vector<std::int32_t> next;
};

} // namespace haylen::navigation2d
