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

// A polygon whose corners round into arcs, which describes the shapes of an interface: a regular polygon, a star, a circle, a rectangle, a pill and any polygon of its own vertices. It has no size of its own and traces its outline as cubic curves for the area it fills, so one description serves every size.
class RoundedPolygon2D final {
  public:
    // The kind `Regular` is a polygon of equal sides and `Star` one whose corners alternate between two circles, each with a corner at the top. They and a circle lie centered in the largest square of the area, while a rectangle, a pill and the vertices of `Custom` fill the area.
    enum class Kind : std::uint8_t {
        Regular,
        Star,
        Circle,
        Rectangle,
        Pill,
        Custom,
    };

    // A corner of a custom polygon at its share of the width and the height of the area, with a rounding and a smoothing of its own or those of the polygon.
    struct Vertex {
        Vec2 position{};
        std::optional<float> rounding{};
        std::optional<float> smoothing{};

        [[nodiscard]] friend constexpr bool operator==(const Vertex&, const Vertex&) noexcept = default;
    };

    // The rounding is the radius of the corners as a share of half the shorter side of the area, which shrinks where two corners do not fit the side between them, and the smoothing, from 0 to 1, is the share of each arc that turns into a curve that leaves the sides without a kink. A star has points corners on its outer circle and as many on its inner one, whose radius is the share `innerRadius` of the outer one and whose corners take `innerRounding`, or the rounding without one. The rotation turns the outline clockwise around the middle of the area, in radians. A circle and a pill leave the rounding out.
    struct Description {
        Kind kind = Kind::Regular;
        int points = 6;
        float innerRadius = 0.5F;
        float rounding = 0.0F;
        std::optional<float> innerRounding{};
        float smoothing = 0.0F;
        float rotation = 0.0F;
        std::vector<Vertex> vertices{};

        [[nodiscard]] friend bool operator==(const Description&, const Description&) = default;
    };

    // A cubic curve from its start to its end, where a side of the polygon is a curve whose controls lie on it.
    struct Curve {
        Vec2 start{};
        Vec2 first{};
        Vec2 second{};
        Vec2 end{};

        [[nodiscard]] Vec2 evaluate(float t) const noexcept;

        // Returns the part of the curve between two of its parameters as a curve.
        [[nodiscard]] Curve cut(float from, float to) const noexcept;
        [[nodiscard]] static Curve makeLine(Vec2 from, Vec2 to) noexcept;
        [[nodiscard]] static Curve lerp(const Curve& from, const Curve& to, float t) noexcept;
    };

    // A corner of an outline: the vertex it rounds, the curves that round it, none for a sharp corner, and whether it points out of the polygon.
    struct Corner {
        Vec2 vertex{};
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        bool convex = true;
    };

    // The curves of a closed outline, each starting where the one before it ends, clockwise as the screen shows them, with its corners in their order.
    struct Outline {
        std::vector<Curve> curves;
        std::vector<Corner> corners;
    };

    static constexpr int kMinPoints = 3;
    static constexpr int kMaxPoints = 128;

    // Throws `std::invalid_argument` for a count of points or vertices outside `kMinPoints` to `kMaxPoints`, an inner radius outside 0 to 1, a negative rounding, a smoothing outside 0 to 1, a value that is not finite, and vertices whose sides cross or enclose no area.
    explicit RoundedPolygon2D(Description value);

    [[nodiscard]] const Description& getDescription() const noexcept {
        return description;
    }

    // Replaces the outline with the one of the polygon in an area of the size whose top-left corner is the origin. The storage of the outline stays, so tracing again allocates nothing once it has grown.
    void trace(Vec2 size, Outline& outline) const;

  private:
    // A corner before it rounds, with its radius in the units of the area.
    struct Bend {
        Vec2 position{};
        float radius = 0.0F;
        float smoothing = 0.0F;
    };

    // How a corner rounds: the unit directions from its vertex along the sides before and after it, the radius of its arc, the length that the arc takes of each of them, and the smoothing on each of them.
    struct Rounding {
        Vec2 before{};
        Vec2 after{};
        float radius = 0.0F;
        float cut = 0.0F;
        float smoothBefore = 0.0F;
        float smoothAfter = 0.0F;
    };

    // The curve that leads from a side into the arc of a corner, and the unit direction from the center of the arc to where they meet.
    struct Flank {
        Curve curve{};
        Vec2 outward{};
    };

    static constexpr std::size_t kMaxCorners = static_cast<std::size_t>(kMaxPoints) * 2;

    // A circle is a polygon of this many corners whose arcs take its whole sides.
    static constexpr int kCircleCorners = 8;

    // The least side that keeps a line between two corners, as a share of the longer side of the area, and the least sine of a turn that rounds.
    static constexpr float kLeastSide = 1.0e-5F;
    static constexpr float kLeastTurn = 1.0e-4F;

    static void requireRounding(float value);
    static void requireSmoothing(float value);
    static void requireSimple(std::span<const Vertex> vertices);
    [[nodiscard]] static float getArea(std::span<const Vertex> vertices) noexcept;
    [[nodiscard]] static bool touch(Vec2 a, Vec2 b, Vec2 c, Vec2 d) noexcept;

    // Lists the corners of the polygon clockwise and returns their count.
    [[nodiscard]] std::size_t collect(Vec2 size, std::span<Bend, kMaxCorners> bends) const noexcept;

    // Shares every side out between the two corners it joins: the arcs take their length first and the smoothing what they leave.
    static void fit(std::span<const Bend> bends, std::span<Rounding, kMaxCorners> roundings) noexcept;
    static void round(const Bend& bend, const Rounding& rounding, Outline& outline);
    [[nodiscard]] static Flank makeFlank(Vec2 vertex, Vec2 side, const Rounding& rounding, float smoothing, Vec2 normal, Vec2 inward) noexcept;
    static void addArc(Vec2 center, float radius, const Flank& arrival, const Flank& departure, std::vector<Curve>& curves);

    Description description;
};

} // namespace haylen::math

namespace haylen::core {

template <> struct EnumNames<haylen::math::RoundedPolygon2D::Kind> : EnumTable<haylen::math::RoundedPolygon2D::Kind> {
    static constexpr std::array<Entry, 6> kNames{{{"regular", Value::Regular}, {"star", Value::Star}, {"circle", Value::Circle}, {"rectangle", Value::Rectangle}, {"pill", Value::Pill}, {"custom", Value::Custom}}};
};

} // namespace haylen::core
