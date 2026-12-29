#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// Boolean operations, offsets, simplification and convex decomposition of shapes. A shape is a list of closed outlines where any single outline is filled in either winding and an outline wound opposite to the one around it is a hole. Results wind outer outlines with a positive `Geometry2D::signedArea` and holes with a negative one, and keep three decimal places.
class Polygon2D final {
  public:
    using Outline = std::vector<Vec2>;

    // The rule `NonZero` fills every area the outlines wind around, so an outline wound opposite to the one around it cuts a hole, and `EvenOdd` fills the areas inside an odd count of outlines, so every overlap cuts a hole whatever the windings.
    enum class FillRule : std::uint8_t {
        NonZero,
        EvenOdd,
    };

    enum class Join : std::uint8_t {
        Miter,
        Round,
        Square,
        Bevel,
    };

    enum class Cap : std::uint8_t {
        Butt,
        Round,
        Square,
    };

    // The width of a stroked line, how it turns at its corners and how it ends, the most times half the width that a miter reaches, and whether the last point joins the first.
    struct Stroke {
        float width = 1.0F;
        Join join = Join::Miter;
        Cap cap = Cap::Butt;
        float miterLimit = 4.0F;
        bool closed = false;
    };

    // How a shape that grows turns at its corners, and the most times the distance that a miter reaches.
    struct Offset {
        Join join = Join::Round;
        float miterLimit = 2.0F;
    };

    [[nodiscard]] static std::vector<Outline> unite(std::span<const Outline> subjects, std::span<const Outline> clips = {});
    [[nodiscard]] static std::vector<Outline> subtract(std::span<const Outline> subjects, std::span<const Outline> clips);
    [[nodiscard]] static std::vector<Outline> intersect(std::span<const Outline> subjects, std::span<const Outline> clips);
    [[nodiscard]] static std::vector<Outline> exclude(std::span<const Outline> subjects, std::span<const Outline> clips);

    // Returns the shape that outlines which may cross themselves and each other fill by a rule, as outlines and holes that cross nothing.
    [[nodiscard]] static std::vector<Outline> resolve(std::span<const Outline> outlines, FillRule rule);

    // Grows the shape by `distance`, or shrinks it when `distance` is negative. Round joins follow the arc within one percent of the distance.
    [[nodiscard]] static std::vector<Outline> offset(std::span<const Outline> shape, float distance);
    [[nodiscard]] static std::vector<Outline> offset(std::span<const Outline> shape, float distance, const Offset& options);

    // The shape that a stroke along each of the lines covers. Round joins and caps follow the arc within one percent of the width, and a line of one point shows its caps alone. Throws `std::invalid_argument` for a width or a miter limit that is not a finite number above 0.
    [[nodiscard]] static std::vector<Outline> stroke(std::span<const Outline> lines, const Stroke& options);

    // Drops the points closer than `tolerance` to the simplified line with Ramer-Douglas-Peucker. Open lines keep both ends, and closed outlines keep at least three points.
    [[nodiscard]] static Outline simplify(std::span<const Vec2> points, float tolerance, bool closed = true);

    // Splits a shape into convex pieces of at most `maxVertices` points, each wound with a positive signed area, by merging the triangles of a constrained Delaunay triangulation. Throws `std::invalid_argument` when `maxVertices` is below 3 or the triangulation fails.
    [[nodiscard]] static std::vector<Outline> decompose(std::span<const Outline> shape, std::size_t maxVertices = 8);

    // Returns the filled area of a shape, where holes subtract.
    [[nodiscard]] static float getArea(std::span<const Outline> shape);

  private:
    class Clipper;
    class Merger;

    static constexpr int kPrecision = 3;
    static constexpr double kScale = 1000.0;
    static constexpr float kArcTolerance = 0.01F;

    enum class Operation : std::uint8_t {
        Union,
        Difference,
        Intersection,
        Xor,
    };

    [[nodiscard]] static std::vector<Outline> combine(Operation operation, std::span<const Outline> subjects, std::span<const Outline> clips);
    [[nodiscard]] static float distanceSquaredToSegment(Vec2 point, Vec2 start, Vec2 end) noexcept;
    static void simplifyRange(std::span<const Vec2> points, std::size_t first, std::size_t last, float toleranceSquared, std::vector<bool>& kept);
};

} // namespace haylen::math

namespace haylen::core {

template <> struct EnumNames<haylen::math::Polygon2D::FillRule> : EnumTable<haylen::math::Polygon2D::FillRule> {
    static constexpr std::array<Entry, 2> kNames{{{"nonZero", Value::NonZero}, {"evenOdd", Value::EvenOdd}}};
};

template <> struct EnumNames<haylen::math::Polygon2D::Join> : EnumTable<haylen::math::Polygon2D::Join> {
    static constexpr std::array<Entry, 4> kNames{{{"miter", Value::Miter}, {"round", Value::Round}, {"square", Value::Square}, {"bevel", Value::Bevel}}};
};

template <> struct EnumNames<haylen::math::Polygon2D::Cap> : EnumTable<haylen::math::Polygon2D::Cap> {
    static constexpr std::array<Entry, 3> kNames{{{"butt", Value::Butt}, {"round", Value::Round}, {"square", Value::Square}}};
};

} // namespace haylen::core
