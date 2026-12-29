#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// A smooth curve built from control points and measured by arc length, so it can be walked at a steady speed or sampled at even distances. Parameters run from 0 at the start to 1 at the end of the whole curve.
class Spline2D final {
  public:
    // Catmull-Rom curves pass through every point with centripetal parameterization. Bezier curves chain cubic segments whose points go end, control, control, end and so on, so open curves take 3n + 1 points and closed ones 3n. B-splines stay inside the hull of the points without passing through them, except for the ends of open curves.
    enum class Kind : std::uint8_t {
        CatmullRom,
        Bezier,
        BSpline,
    };

    struct Options {
        Kind kind = Kind::CatmullRom;

        // Whether the curve goes on from its last point to the first.
        bool closed = false;
    };

    // Throws `std::invalid_argument` when the kind needs more points or a different count.
    explicit Spline2D(std::vector<Vec2> controlPoints, const Options& options);
    explicit Spline2D(std::vector<Vec2> controlPoints);

    [[nodiscard]] const std::vector<Vec2>& getPoints() const noexcept {
        return points;
    }
    [[nodiscard]] Kind getKind() const noexcept {
        return kind;
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }
    [[nodiscard]] std::size_t getSegmentCount() const noexcept {
        return segmentCount;
    }
    [[nodiscard]] float getLength() const noexcept {
        return lengths.back();
    }

    [[nodiscard]] Vec2 getPoint(float t) const noexcept;
    // Returns the unit direction of travel. Throws `std::invalid_argument` where the curve stands still, such as on points that repeat, so it has no direction.
    [[nodiscard]] Vec2 getTangent(float t) const;
    [[nodiscard]] Vec2 getPointAtDistance(float distance) const noexcept;
    [[nodiscard]] Vec2 getTangentAtDistance(float distance) const;
    [[nodiscard]] float getParameterAtDistance(float distance) const noexcept;
    // Returns the distance from the start to the point at a parameter, which undoes `getParameterAtDistance`. A parameter past an end of an open curve gives the distance of that end, and a closed curve wraps it around. Every parameter of a stretch without length, such as points that repeat, gives the distance of that place.
    [[nodiscard]] float getDistanceAtParameter(float t) const noexcept;

    // Returns `count` points spread evenly over the parameter, both ends included. Throws `std::invalid_argument` for more than 16777216 points.
    [[nodiscard]] std::vector<Vec2> sample(std::size_t count) const;
    // Returns points `spacing` apart along the curve from its start, plus the end point of open curves. Throws `std::invalid_argument` for a spacing that is not finite and above 0 or that would take more than 16777216 steps along the curve.
    [[nodiscard]] std::vector<Vec2> sampleByDistance(float spacing) const;

    // Replaces the points of `target` with points along the curve whose straight lines stay within `tolerance` of it, closer together where it bends, from its start to its end without repeating the start of a closed curve, so a stroke draws the curve smooth at any size. Throws `std::invalid_argument` for a tolerance that is not finite and above 0.
    void flatten(float tolerance, std::vector<Vec2>& target) const;

  private:
    static constexpr std::size_t kStepsPerSegment = 32;
    // The least difference of parameters that tells a direction, several steps of a float beside 1.
    static constexpr float kLeastTangentStep = 1e-6F;

    // Every segment splits at least this many times and at most that many, so a curve that crosses its chord at the middle still bends and no tolerance splits forever.
    static constexpr int kFlattenMinimumDepth = 2;
    static constexpr int kFlattenMaximumDepth = 10;

    [[nodiscard]] static std::size_t countSegments(std::size_t pointCount, Kind curveKind, bool loop);
    [[nodiscard]] Vec2 controlPoint(std::ptrdiff_t index) const noexcept;
    [[nodiscard]] Vec2 evaluate(std::size_t segment, float u) const noexcept;
    [[nodiscard]] Vec2 catmullRom(std::size_t segment, float u) const noexcept;
    [[nodiscard]] Vec2 bezier(std::size_t segment, float u) const noexcept;
    [[nodiscard]] Vec2 bSpline(std::size_t segment, float u) const noexcept;
    void subdivide(std::size_t segment, float from, float to, Vec2 start, Vec2 end, float tolerance, int depth, std::vector<Vec2>& target) const;
    void measure();

    std::vector<Vec2> points;
    Kind kind;
    bool closed;
    std::size_t segmentCount;
    std::vector<float> lengths;
};

} // namespace haylen::math

namespace haylen::core {

template <> struct EnumNames<haylen::math::Spline2D::Kind> : EnumTable<haylen::math::Spline2D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"catmullRom", Value::CatmullRom}, {"bezier", Value::Bezier}, {"bSpline", Value::BSpline}}};
};

} // namespace haylen::core
