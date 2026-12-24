#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Path2D;

// A line that text follows, as the lines of a polyline measured by their length, open or closed. The first line of the text sits on it with its baseline, from the start of the path toward its end, and every glyph turns by the direction of the path at its middle, so no glyph bends. The alignment places the text at the start, the middle or the end of the path, the offset moves it along the path, and the distance lifts it away from the path toward the tops of its glyphs, or below it when negative. Glyphs whose middle falls past the ends of an open path do not draw, while a closed path goes on around.
class TextPath2D final {
  public:
    enum class Alignment : std::uint8_t {
        Start,
        Center,
        End,
    };

    // A point of the path and the direction of the path there, of length 1.
    struct Frame {
        math::Vec2 point{};
        math::Vec2 tangent{1.0F, 0.0F};
    };

    // Takes the polyline through the points, which closes back to its first point when it is closed. Throws `std::invalid_argument` for a point that is not finite and for points that cover no length or one past the range of the numbers.
    explicit TextPath2D(std::span<const math::Vec2> polyline, bool closes = false);

    // Follow a spline or the one outline of a path, within the tolerance of their curves and arcs. Throw `std::invalid_argument` for a tolerance that is not positive and finite, and for a path without exactly one outline.
    [[nodiscard]] static TextPath2D fromSpline(const math::Spline2D& spline, float tolerance = kTolerance);
    [[nodiscard]] static TextPath2D fromPath(const Path2D& path, float tolerance = kTolerance);

    // The points of the polyline, where a closed path ends with its first point again.
    [[nodiscard]] std::span<const math::Vec2> getPoints() const noexcept {
        return points;
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }
    [[nodiscard]] float getLength() const noexcept {
        return lengths.back();
    }

    // The point and the direction at a distance along the path, around a closed path as often as the distance goes, and along the first or the last line past the ends of an open path.
    [[nodiscard]] Frame getFrame(float along) const noexcept;

    // The distance along the path where the straight line that holds the distance ends, past the distance on a closed path that goes around.
    [[nodiscard]] float getLineEnd(float along) const noexcept;

    // The distance from 0 to the length that a distance around a closed path stands for, and the distance itself on an open path.
    [[nodiscard]] float wrap(float along) const noexcept;

    // The distance along the path where text as wide as the width starts, by the alignment and the offset.
    [[nodiscard]] float getTextStart(float width) const noexcept;

    [[nodiscard]] Alignment getAlignment() const noexcept {
        return alignment;
    }
    void setAlignment(Alignment value) noexcept {
        alignment = value;
    }
    [[nodiscard]] float getOffset() const noexcept {
        return offset;
    }

    // Throw `std::invalid_argument` for a value that is not finite.
    void setOffset(float value);
    [[nodiscard]] float getDistance() const noexcept {
        return distance;
    }
    void setDistance(float value);

    // The lines of curves and arcs stay within a tenth of a unit of them by default.
    static constexpr float kTolerance = 0.1F;

  private:
    // Adds the line from the last point to the end and tells whether it made the path longer.
    bool addLine(math::Vec2 end);

    // The line that holds a distance of the path from 0 to its length.
    [[nodiscard]] std::size_t findLine(float along) const noexcept;
    static float requireFinite(float value);

    std::vector<math::Vec2> points;
    std::vector<float> lengths;
    bool closed = false;
    Alignment alignment = Alignment::Start;
    float offset = 0.0F;
    float distance = 0.0F;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::TextPath2D::Alignment> : EnumTable<haylen::graphics2d::TextPath2D::Alignment> {
    static constexpr std::array<Entry, 3> kNames{{{"start", Value::Start}, {"center", Value::Center}, {"end", Value::End}}};
};

} // namespace haylen::core
