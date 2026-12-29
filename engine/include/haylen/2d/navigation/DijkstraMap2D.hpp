#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/NavGrid2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace haylen::navigation2d {

// Measures how far every cell of a navigation grid is from the nearest of several sources, the Dijkstra map of roguelikes. Walking downhill from any cell follows a cheapest path to a source, and a flee map made from it leads away from the sources. It keeps its buffers between computations.
class DijkstraMap2D final {
  public:
    struct Source {
        spatial2d::Cell2D cell;
        float value = 0.0F;
    };

    // Whether the walks step diagonally between the cells.
    struct Options {
        bool diagonal = true;
    };

    // Stores for every cell the cost of the cheapest walk to a source plus the value of that source, so sources with lower values attract more. Blocked and unreachable cells get infinity, and so do sources on blocked cells.
    void compute(const NavGrid2D& grid, std::span<const Source> sources, const Options& options = kDefaultOptions);

    // Throws `std::invalid_argument` when a source value is not finite, which lets background computations reject bad sources before they start.
    static void requireValid(std::span<const Source> sources);

    using MapCallback = std::function<void(core::Result<DijkstraMap2D>)>;

    // Computes the map of the grid, such as the one of `NavGrid2D::getSnapshot`, on the task pool, and calls back on the frame thread with it. Sources that are not finite throw at once. The end of the owner drops the callback.
    static core::TaskHandle computeAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, std::vector<Source> sources, const Options& options, MapCallback callback, core::Lifetime owner = {});

    // Turns the map into a flee map. Every value is multiplied by the coefficient, which must be negative, and the walk runs again, so the cells farthest from the sources become the lowest while dead ends stay higher. Around -1.2 makes walkers prefer open escape routes to corners.
    void flee(const NavGrid2D& grid, float coefficient = -1.2F);

    [[nodiscard]] float getValue(spatial2d::Cell2D cell) const;

    // Returns the neighbor that leads downhill along a cheapest path, or nothing at a lowest point or outside the reachable cells.
    [[nodiscard]] std::optional<spatial2d::Cell2D> getNext(const NavGrid2D& grid, spatial2d::Cell2D cell) const;

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }

  private:
    static const Options kDefaultOptions;

    struct OpenNode {
        float value = 0.0F;
        std::int32_t cell = 0;
    };

    [[nodiscard]] static bool isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept;
    void requireGrid(const NavGrid2D& grid) const;

    // Lowers every value to the cheapest one reachable from the values already set, walking the steps backwards from each cell.
    void walk(const NavGrid2D& grid);

    std::vector<float> values;
    std::vector<OpenNode> open;
    int width = 0;
    int height = 0;
    bool diagonal = true;
};

} // namespace haylen::navigation2d
