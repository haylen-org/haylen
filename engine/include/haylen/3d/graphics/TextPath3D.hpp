#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {
class CurvePath3D;
class ParametricCurve3D;
class Spline3D;
} // namespace haylen::math

namespace haylen::graphics3d {

// A curve of the world that a `Text3D` follows, open or closed, in meters of the space of the text. The first line of the text sits on it with its baseline, every glyph stands along the normal of the curve and turns by its tangent, and the lines after the first run below it. The text starts at the start of the curve, sits at its middle or ends at its end, moved along it by the offset and away from it along its normal by the distance. The glyphs past the ends of an open curve do not show, while a closed one goes around.
class TextPath3D final {
  public:
    enum class Alignment : std::uint8_t {
        Start,
        Center,
        End,
    };

    // The frames that `fromSpline`, `fromPath` and `fromCurve` measure a curve by.
    static constexpr std::size_t kFrames = 256;

    // Takes frames spread evenly along a curve of the length, as `math::Spline3D::getFrames` gives them, both ends included. Throws `std::invalid_argument` for fewer than two frames, frames that are not finite or have no direction and a length that is not a finite number above 0.
    TextPath3D(std::vector<math::CurveFrame3D> curveFrames, float curveLength, bool closes);

    // Follow a curve, with the normals of its frames turned toward `up`, as `math::Spline3D::getFrames` describes. Throw as `getFrames` does.
    [[nodiscard]] static TextPath3D fromSpline(const math::Spline3D& spline, math::Vec3 up = math::Vec3::up());
    [[nodiscard]] static TextPath3D fromPath(const math::CurvePath3D& path, math::Vec3 up = math::Vec3::up());
    [[nodiscard]] static TextPath3D fromCurve(const math::ParametricCurve3D& curve, math::Vec3 up = math::Vec3::up());

    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }
    [[nodiscard]] float getLength() const noexcept {
        return length;
    }

    // The frame at a distance in meters along the curve, around a closed curve as often as the distance goes, and the first or the last frame past the ends of an open one.
    [[nodiscard]] math::CurveFrame3D getFrame(float along) const noexcept;

    // The longest piece of a line of the text that lies straight on the curve, which the lines and the backgrounds of the text split into.
    [[nodiscard]] float getStep() const noexcept;

    // The distance along the curve where text as wide as the width in meters starts, by the alignment and the offset.
    [[nodiscard]] float getTextStart(float width) const noexcept;

    [[nodiscard]] Alignment getAlignment() const noexcept {
        return alignment;
    }
    void setAlignment(Alignment value) noexcept {
        alignment = value;
    }

    // The setters throw `std::invalid_argument` for a value that is not finite.
    [[nodiscard]] float getOffset() const noexcept {
        return offset;
    }
    void setOffset(float value);
    [[nodiscard]] float getDistance() const noexcept {
        return distance;
    }
    void setDistance(float value);

  private:
    // The least square of the cross product of the directions between two frames that still names a frame.
    static constexpr float kLeastTurn = 1e-12F;

    std::vector<math::CurveFrame3D> frames;
    float length = 0.0F;
    bool closed = false;
    Alignment alignment = Alignment::Start;
    float offset = 0.0F;
    float distance = 0.0F;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::TextPath3D::Alignment> : EnumTable<haylen::graphics3d::TextPath3D::Alignment> {
    static constexpr std::array<Entry, 3> kNames{{{"start", Value::Start}, {"center", Value::Center}, {"end", Value::End}}};
};

} // namespace haylen::core
