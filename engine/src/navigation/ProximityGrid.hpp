#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::navigation {

// A uniform grid that sorts the points of moving agents on their ground, which lie on the x and z axes in 3D, into square cells once per step, so the neighbors of an agent come from the cells around it instead of from every agent. The cells are at least as wide as the size a build names and grow when the points spread over a huge area, so the grid never holds many more cells than points, and a build allocates nothing once its buffers have grown.
class ProximityGrid final {
  public:
    // A neighbor that `findNearest` found, as its squared distance and its id.
    using Neighbor = std::pair<float, std::uint32_t>;

    // Starts the points of the next build.
    void clear() noexcept;
    void add(math::Vec2 position, std::uint32_t id);

    // Sorts the points added since `clear` into cells at least `cellSize` wide.
    void build(float cellSize);

    // Fills `neighbors` with up to `count` points closer than `range` to the point whose id `accepts` takes, closest first and then by id, so every step sees them in the same order, however many points crowd around it.
    template <typename Accepts> void findNearest(math::Vec2 point, float range, std::size_t count, std::vector<Neighbor>& neighbors, const Accepts& accepts) const {
        neighbors.clear();
        if (count == 0 || !(range > 0.0F) || items.empty()) {
            return;
        }

        const int left = clampColumn(point.x - range);
        const int right = clampColumn(point.x + range);
        const int top = clampRow(point.y - range);
        const int bottom = clampRow(point.y + range);
        for (int row = top; row <= bottom; ++row) {
            for (int column = left; column <= right; ++column) {
                const std::size_t cell = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column);
                for (std::uint32_t slot = starts[cell]; slot < starts[cell + 1]; ++slot) {
                    const Item& item = items[slot];
                    const Neighbor candidate{math::Vec2::distanceSquared(point, item.position), item.id};
                    const bool full = neighbors.size() == count;
                    if (candidate.first >= range * range || (full && !(candidate < neighbors.back())) || !accepts(item.id)) {
                        continue;
                    }

                    if (full) {
                        neighbors.pop_back();
                    }

                    neighbors.insert(std::ranges::upper_bound(neighbors, candidate), candidate);
                }
            }
        }
    }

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

} // namespace haylen::navigation
