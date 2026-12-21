#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// A uniform grid that sorts the points of moving agents into square cells once per step, so the neighbors of an agent come from the cells around it instead of from every agent. The cells are at least as wide as the size a build names and grow when the points spread over a huge area, so the grid never holds many more cells than points, and a build allocates nothing once its buffers have grown.
class ProximityGrid2D final {
  public:
    // A neighbor that `findNearest` found, as its squared distance and its id.
    using Neighbor = std::pair<float, std::uint32_t>;

    // Starts the points of the next build.
    void clear() noexcept;
    void add(math::Vec2 position, std::uint32_t id);

    // Sorts the points added since `clear` into cells at least `cellSize` wide.
    void build(float cellSize);

    // Fills `neighbors` with up to `count` points closer than `range` to the point, besides the point of the id `self`, closest first and then by id, so every step sees them in the same order.
    void findNearest(math::Vec2 point, float range, std::size_t count, std::uint32_t self, std::vector<Neighbor>& neighbors) const;

  private:
    struct Item {
        math::Vec2 position;
        std::uint32_t id = 0;
    };

    [[nodiscard]] int clampColumn(float x) const noexcept;
    [[nodiscard]] int clampRow(float y) const noexcept;
    [[nodiscard]] std::size_t cellOf(math::Vec2 point) const noexcept;

    math::Vec2 origin;
    float side = 1.0F;
    int columns = 0;
    int rows = 0;
    std::vector<Item> added;
    std::vector<Item> items;
    std::vector<std::uint32_t> starts;
    std::vector<std::uint32_t> fill;
};

} // namespace haylen::navigation2d
