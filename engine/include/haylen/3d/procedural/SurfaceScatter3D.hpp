#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/procedural/ScatterTypes.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// Places things such as trees, rocks and grass over the triangles of a mesh or over the heights of a ground, evenly by area, on slopes gentle enough, out of exclusion zones, each with a type, a turn and a scale. The same generator state always gives the same instances, to the bit on every platform.
class SurfaceScatter3D final {
  public:
    // The method `Random` places the area times the density in points, and `Poisson` keeps points at least `spacing` apart, in a straight line, until the surface has no room for another one.
    enum class Method : std::uint8_t {
        Random,
        Poisson,
    };

    // What the points stand on: the triangles of a mesh with a normal for each vertex or none, or a grid of heights, row by row from the smallest `z`. It keeps the lists of the caller, which outlive it.
    class Surface final {
      public:
        // Throws `std::invalid_argument` for indices that are no whole triangles or reach past the positions, or for normals of another count than the positions.
        [[nodiscard]] static Surface fromTriangles(std::span<const math::Vec3> positions, std::span<const math::Vec3> normals, std::span<const std::uint32_t> indices);

        // The origin is the place of the first height, when that height is 0. Throws `std::invalid_argument` for a side of fewer than 2 heights, a list of another length or a spacing that is not above 0 and finite.
        [[nodiscard]] static Surface fromHeights(std::span<const float> heights, int width, int depth, float spacing, math::Vec3 origin);

        [[nodiscard]] std::size_t getTriangleCount() const noexcept;
        [[nodiscard]] std::size_t getVertexCount() const noexcept;
        [[nodiscard]] std::array<std::uint32_t, 3> getCorners(std::size_t triangle) const noexcept;
        [[nodiscard]] math::Vec3 getPosition(std::uint32_t vertex) const noexcept;

        // The normal at a vertex, or zero for triangles without normals.
        [[nodiscard]] math::Vec3 getNormal(std::uint32_t vertex) const noexcept;

      private:
        [[nodiscard]] float getHeight(int x, int z) const noexcept;

        std::span<const math::Vec3> positions{};
        std::span<const math::Vec3> normals{};
        std::span<const std::uint32_t> indices{};
        std::span<const float> heights{};
        int width = 0;
        int depth = 0;
        float spacing = 1.0F;
        math::Vec3 origin{};
    };

    using Layer = procedural::ScatterTypes::Layer;
    using Exclusion = std::variant<math::Sphere3D, math::Box3D>;

    // The mask holds a share from 0 to 1 for each vertex, and the density map returns one at a point. Together they thin the points: `Random` keeps each one with that probability, and `Poisson` spaces points from `spacing` where the share is 1 to `maximumSpacing` where it is close to 0, or keeps them by it without a `maximumSpacing`. Nothing stands where the share is 0. The layers take their value from the biome function, or from the height of the point without one. The slope runs in radians from the ground that faces up, and an instance leans with the surface or stands up, moved along its own up axis by the offset in meters.
    struct Options {
        Method method = Method::Random;
        float density = 1.0F;
        float spacing = 1.0F;
        float maximumSpacing = 0.0F;
        int attempts = 30;
        std::span<const float> mask{};
        std::function<float(math::Vec3)> densityMap{};
        std::vector<Exclusion> exclusions{};
        std::vector<float> weights{};
        std::function<float(math::Vec3)> biome{};
        std::vector<Layer> layers{};
        float maxSlope = math::Math::kHalfPi;
        float minScale = 1.0F;
        float maxScale = 1.0F;
        bool alignToNormal = false;
        float offset = 0.0F;
    };

    struct Instance {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float scale = 1.0F;
        std::uint32_t type = 0;
    };

    // The matrices of the instances of one type in one region of the world.
    struct Batch {
        std::uint32_t type = 0;
        std::vector<math::Mat4> transforms{};
    };

    static constexpr double kMaxPoints = 16777216.0;
    static constexpr int kMaxAttempts = 1000;
    static constexpr double kMaxDraws = 1073741824.0;

    // Throws `std::invalid_argument` for a surface without area or with corners that are not finite, a mask of another count than the vertices, options out of their range or a surface that would need more than `kMaxPoints` points or `kMaxDraws` draws of the attempts.
    [[nodiscard]] static std::vector<Instance> generate(const Surface& surface, const Options& options, math::Random& random);

    // Groups the instances by type, in square columns of the world of `regionSize` meters on `x` and `z`, or in one region for 0, so a renderer skips the regions out of sight. No batch holds more than `limit` instances, and they come in the order of their regions and types. Throws `std::invalid_argument` for a size of the regions that is negative or not finite.
    [[nodiscard]] static std::vector<Batch> group(std::span<const Instance> instances, float regionSize, std::size_t limit);

  private:
    class Spots;
    class Neighbors;

    static void check(const Surface& surface, const Options& options);

    // The cell of a grid of the size that holds the coordinate. Cells farther away than a float tells apart share the last one.
    [[nodiscard]] static std::int64_t countCells(float coordinate, float size) noexcept;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::SurfaceScatter3D::Method> : EnumTable<haylen::procedural3d::SurfaceScatter3D::Method> {
    static constexpr std::array<Entry, 2> kNames{{{"random", Value::Random}, {"poisson", Value::Poisson}}};
};

} // namespace haylen::core
