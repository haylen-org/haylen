#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class PathTessellation2D;

// A shape of outlines made of lines, curves and arcs, which the renderer fills and strokes with edges that fade over one pixel of the destination. Outlines may cross themselves, overlap each other and cut holes, and the fill rule decides what lies inside. A path keeps its tessellation between draws, so a path that draws again at the same scale only copies its triangles, also when its commands are cleared and given again unchanged.
class Path2D final {
  public:
    // The commands of a path, which take the points that follow each other in `getPoints`: one for a move and a line, two for a quadratic curve, its control and its end, three for a cubic curve, and none for an arc, which takes the next entry of `getArcs`, and for a close.
    enum class Verb : std::uint8_t {
        Move,
        Line,
        Quadratic,
        Cubic,
        Arc,
        Close,
    };

    // A part of the circle around the center, from the start angle, measured clockwise from the x axis, turning clockwise by the sweep, or counterclockwise when the sweep is negative. A sweep of whole turns ends exactly at the first point.
    struct Arc {
        math::Vec2 center{};
        float radius = 0.0F;
        float startAngle = 0.0F;
        float sweep = 0.0F;

        [[nodiscard]] friend constexpr bool operator==(const Arc&, const Arc&) noexcept = default;
    };

    // How a path fills: its color, its rule and an image stretched over the bounds of the path under the color, such as a gradient, white when empty.
    struct Fill {
        math::Color color = math::Color::white();
        math::Polygon2D::FillRule rule = math::Polygon2D::FillRule::NonZero;
        graphics::Texture texture{};
    };

    // The outlines of a path as lines: the points of each outline follow each other in `points`, `counts` holds how many each outline has, and `closed` whether it closes.
    struct Outlines {
        std::vector<math::Vec2> points;
        std::vector<std::uint32_t> counts;
        std::vector<std::uint8_t> closed;
    };

    Path2D();
    ~Path2D();
    Path2D(const Path2D& other);
    Path2D& operator=(const Path2D& other);

    // Starts a new outline at the point. Lines and curves continue from the end of the command before them, and after a close from the start of the outline that closed, which starts a new outline there. Throws `std::invalid_argument` for a coordinate that is not finite.
    void moveTo(math::Vec2 point);

    // Throw `std::logic_error` when the path has no point to continue from, and `std::invalid_argument` for a coordinate that is not finite.
    void lineTo(math::Vec2 point);
    void quadraticTo(math::Vec2 control, math::Vec2 point);
    void cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 point);

    // Adds an arc, joined by a line to the end of the open outline, or starting a new outline at its first point when none is open. Throws `std::invalid_argument` for a radius that is negative or a value that is not finite.
    void arc(math::Vec2 center, float radius, float startAngle, float sweep);

    // Joins the end of the outline to its start. Throws `std::logic_error` when no outline is open.
    void close();
    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept {
        return verbs.empty();
    }
    [[nodiscard]] std::span<const Verb> getVerbs() const noexcept {
        return verbs;
    }
    [[nodiscard]] std::span<const math::Vec2> getPoints() const noexcept {
        return points;
    }
    [[nodiscard]] std::span<const Arc> getArcs() const noexcept {
        return arcs;
    }

    // Returns the smallest rectangle that holds every line, curve and arc of the path, without the width of a stroke, and an empty rectangle at the origin for a path without one.
    [[nodiscard]] math::Rect2D getBounds() const;

    // Replaces the outlines with the outlines of the path, whose lines stay within the tolerance of its curves and arcs. Points that repeat the point before them are dropped, and so is an outline without a line. Throws `std::invalid_argument` for a tolerance that is not positive and finite.
    void flatten(float tolerance, Outlines& outlines) const;

    // The triangles the renderer keeps for the path between draws.
    [[nodiscard]] PathTessellation2D& getTessellation() const noexcept {
        return *tessellation;
    }

  private:
    class Flattener;

    static void requireFinite(math::Vec2 point);
    void requireCurrent() const;

    std::vector<Verb> verbs;
    std::vector<math::Vec2> points;
    std::vector<Arc> arcs;

    // Whether there is a point to continue from, and whether an outline is open.
    bool hasCurrent = false;
    bool open = false;
    std::unique_ptr<PathTessellation2D> tessellation;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Path2D::Verb> : EnumTable<haylen::graphics2d::Path2D::Verb> {
    static constexpr std::array<Entry, 6> kNames{{{"move", Value::Move}, {"line", Value::Line}, {"quadratic", Value::Quadratic}, {"cubic", Value::Cubic}, {"arc", Value::Arc}, {"close", Value::Close}}};
};

} // namespace haylen::core
