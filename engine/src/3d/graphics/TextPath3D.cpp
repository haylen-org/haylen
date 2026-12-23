#include "haylen/3d/graphics/TextPath3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/CurvePath3D.hpp"
#include "haylen/math/ParametricCurve3D.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::graphics3d {

TextPath3D::TextPath3D(std::vector<math::CurveFrame3D> curveFrames, float curveLength, bool closes) : frames(std::move(curveFrames)), length(curveLength), closed(closes) {
    if (frames.size() < 2) {
        throw std::invalid_argument("The path of a text of 3D needs at least two frames.");
    }

    // clang-format off
    const bool turned = std::ranges::all_of(frames, [](const math::CurveFrame3D& frame) {
        const float room = math::Vec3::cross(frame.tangent, frame.normal).getLengthSquared();
        return frame.position.isFinite() && std::isfinite(room) && room > kLeastTurn;
    });
    // clang-format on
    if (!turned) {
        throw std::invalid_argument("Every frame of the path of a text of 3D needs a finite position, and a tangent and a normal that point in different directions.");
    }

    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The path of a text of 3D must cover a finite length above 0.");
    }
}

TextPath3D TextPath3D::fromSpline(const math::Spline3D& spline, math::Vec3 up) {
    return {spline.getFrames(kFrames, up), spline.getLength(), spline.isClosed()};
}

TextPath3D TextPath3D::fromPath(const math::CurvePath3D& path, math::Vec3 up) {
    return {path.getFrames(kFrames, up), path.getLength(), path.isClosed()};
}

TextPath3D TextPath3D::fromCurve(const math::ParametricCurve3D& curve, math::Vec3 up) {
    return {curve.getFrames(kFrames, up), curve.getLength(), curve.isClosed()};
}

math::CurveFrame3D TextPath3D::getFrame(float along) const noexcept {
    const std::size_t spans = frames.size() - 1;
    const float place = along / length;
    const float share = closed ? place - std::floor(place) : std::clamp(place, 0.0F, 1.0F);
    const float scaled = share * static_cast<float>(spans);
    const std::size_t span = std::min(static_cast<std::size_t>(scaled), spans - 1);
    const float blend = scaled - static_cast<float>(span);
    const math::CurveFrame3D& from = frames[span];
    const math::CurveFrame3D& to = frames[span + 1];
    const math::Vec3 position = math::Vec3::lerp(from.position, to.position, blend);
    math::Vec3 tangent = math::Vec3::lerp(from.tangent, to.tangent, blend);
    math::Vec3 across = math::Vec3::cross(tangent, math::Vec3::lerp(from.normal, to.normal, blend));
    if (across.getLengthSquared() <= kLeastTurn) {
        // Two frames that turn right around leave no direction between them, so the nearer one holds.
        const math::CurveFrame3D& nearer = blend < 0.5F ? from : to;
        tangent = nearer.tangent;
        across = math::Vec3::cross(nearer.tangent, nearer.normal);
    }

    tangent = tangent / tangent.getLength();
    const math::Vec3 binormal = across / across.getLength();
    return {.position = position, .tangent = tangent, .normal = math::Vec3::cross(binormal, tangent), .binormal = binormal};
}

float TextPath3D::getStep() const noexcept {
    return length / static_cast<float>(frames.size() - 1);
}

float TextPath3D::getTextStart(float width) const noexcept {
    const float room = length - width;
    const float aligned = alignment == Alignment::Start ? 0.0F : (alignment == Alignment::Center ? room * 0.5F : room);
    return aligned + offset;
}

void TextPath3D::setOffset(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The offset of the path of a text of 3D must be a finite number of meters.");
    }

    offset = value;
}

void TextPath3D::setDistance(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The distance of a text of 3D from its path must be a finite number of meters.");
    }

    distance = value;
}

} // namespace haylen::graphics3d
