#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::procedural3d {

// Balls that melt into each other where they come near, such as drops, slime or lava, as one closed surface of smooth normals and blended colors, which the task pool builds fast enough for balls that move in every frame. The balls live in a box, whose grid of cells gives the surface its detail, and the surface ends flat where a ball leaves the box. The same balls give the same surface to the bit on every platform.
class Metaballs3D final {
  public:
    // A ball in meters, which alone gives a sphere of its radius. A strength above 1 swells it and one below 0 carves the balls around it. The linear colors of the balls blend where they melt.
    struct Ball {
        math::Vec3 position{};
        float radius = 0.5F;
        float strength = 1.0F;
        math::Color color = math::Color::white();
    };

    // The box that holds the balls, the meters of a cell and how far a ball pulls at the others, in radii of its own, where a longer reach melts balls that lie farther apart.
    struct Options {
        math::Box3D box{.min = {-2.0F, -2.0F, -2.0F}, .max = {2.0F, 2.0F, 2.0F}};
        float spacing = 0.1F;
        float reach = 2.0F;
    };

    using Cells = DistanceField3D::Cells;

    // The most balls of a surface, the most cells of its box and the longest reach.
    static constexpr std::size_t kMaxBalls = 1024;
    static constexpr std::size_t kMaxCells = std::size_t{1} << 21;
    static constexpr float kMaxReach = 8.0F;

    // Throws `std::invalid_argument` for a box without room, a spacing that is not above zero, more than `kMaxCells` cells, a reach that is not above 1 or passes `kMaxReach` or a number that is not finite.
    explicit Metaballs3D(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The cells of the box from its smallest corner on, whose last ones may reach past the box by a part of a cell.
    [[nodiscard]] const Cells& getCells() const noexcept {
        return cells;
    }

    // The sum of the pulls of the balls at which the surface lies. A ball pulls with the square of one less the square of the distance over its reach.
    [[nodiscard]] float getThreshold() const noexcept {
        return threshold;
    }

    // The cells that the balls may put the surface into, or nothing when no ball reaches into the box. Throws `std::invalid_argument` for more than `kMaxBalls` balls, a radius that is not above zero or a number that is not finite.
    [[nodiscard]] std::optional<Cells> findCells(std::span<const Ball> balls) const;

    // Puts the surface of the balls into the geometry in place of what it holds, and leaves it empty without one. The geometry and the surface keep their memory for the next build. Throws as `findCells` does.
    void build(std::span<const Ball> balls, core::JobSystem& jobs, Geometry3D& surface);

  private:
    // The samples that the walk of marching cubes reads.
    class Samples;

    // The layers of cells that one job of the walk takes, the same on every machine, so the vertices come in the same order.
    static constexpr int kSlabLayers = 8;

    [[nodiscard]] float getReach(const Ball& ball) const noexcept {
        return ball.radius * options.reach;
    }
    [[nodiscard]] std::size_t getIndex(int x, int y, int z) const noexcept {
        return (static_cast<std::size_t>(z - active.first.z) * static_cast<std::size_t>(active.end.y - active.first.y + 1) + static_cast<std::size_t>(y - active.first.y)) * static_cast<std::size_t>(active.end.x - active.first.x + 1) + static_cast<std::size_t>(x - active.first.x);
    }

    // The first and the last number of a sample that a ball reaches along an axis, from the first cell to the one past the last.
    struct Range {
        int first = 0;
        int last = 0;
    };
    [[nodiscard]] Range findRange(float center, float distance, float origin, int first, int end) const noexcept;

    void sampleLayer(std::span<const Ball> balls, int z);
    void closeRim(int z);
    void buildSlab(std::span<const Ball> balls, int slab);

    // The colors of the balls at each vertex, weighted by their pulls.
    void paint(std::span<const Ball> balls, Geometry3D& slab) const;

    Options options;
    Cells cells{};
    float threshold = 0.0F;
    Cells active{};
    std::vector<float> values;
    std::vector<Geometry3D> slabs;
};

} // namespace haylen::procedural3d
