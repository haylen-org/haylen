#include "haylen/2d/graphics/TextPath2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>

#include "haylen/2d/graphics/Path2D.hpp"

namespace haylen::graphics2d {

TextPath2D::TextPath2D(std::span<const math::Vec2> polyline, bool closes) : closed(closes) {
    for (const math::Vec2 point : polyline) {
        if (!point.isFinite()) {
            throw std::invalid_argument("The points of a text path must be finite numbers.");
        }

        addLine(point);
    }

    // A closed path ends with its first point again, in the place of a last point that lies on it already.
    if (closed && !points.empty() && !addLine(points.front())) {
        points.back() = points.front();
    }

    if (points.size() < 2) {
        throw std::invalid_argument("A text path needs at least two different points, so its text has a line to follow.");
    }

    if (!std::isfinite(getLength())) {
        throw std::invalid_argument("The points of a text path lie too far apart for a length.");
    }
}

// Every line makes the path longer, so each distance along it lies on one line with a direction. A point that repeats the point before it, or lies too near it to change the length, adds none.
bool TextPath2D::addLine(math::Vec2 end) {
    const float length = points.empty() ? 0.0F : lengths.back() + math::Vec2::distance(points.back(), end);
    if (!points.empty() && !(length > lengths.back())) {
        return false;
    }

    points.push_back(end);
    lengths.push_back(length);
    return true;
}

TextPath2D TextPath2D::fromSpline(const math::Spline2D& spline, float tolerance) {
    std::vector<math::Vec2> polyline;
    spline.flatten(tolerance, polyline);
    return TextPath2D(polyline, spline.isClosed());
}

TextPath2D TextPath2D::fromPath(const Path2D& path, float tolerance) {
    Path2D::Outlines outlines;
    path.flatten(tolerance, outlines);
    if (outlines.counts.size() != 1) {
        throw std::invalid_argument(std::format("A text path follows one outline of a path, and this path has {}.", outlines.counts.size()));
    }

    return TextPath2D(outlines.points, outlines.closed.front() != 0U);
}

TextPath2D::Frame TextPath2D::getFrame(float along) const noexcept {
    const float wrapped = wrap(along);
    const std::size_t line = findLine(wrapped);
    const math::Vec2 start = points[line];
    const math::Vec2 tangent = (points[line + 1] - start) / (lengths[line + 1] - lengths[line]);
    return {.point = start + tangent * (wrapped - lengths[line]), .tangent = tangent};
}

float TextPath2D::getLineEnd(float along) const noexcept {
    const float wrapped = wrap(along);
    return along + (lengths[findLine(wrapped) + 1] - wrapped);
}

float TextPath2D::getTextStart(float width) const noexcept {
    const float room = getLength() - width;
    const float aligned = alignment == Alignment::Start ? 0.0F : (alignment == Alignment::Center ? room * 0.5F : room);
    return aligned + offset;
}

void TextPath2D::setOffset(float value) {
    offset = requireFinite(value);
}

void TextPath2D::setDistance(float value) {
    distance = requireFinite(value);
}

// The first line holds the distances before the path and the last line those after it, so an open path goes on straight past its ends.
std::size_t TextPath2D::findLine(float along) const noexcept {
    const auto after = std::ranges::upper_bound(lengths, along);
    const auto line = static_cast<std::size_t>(std::max<std::ptrdiff_t>(std::distance(lengths.begin(), after) - 1, 0));
    return std::min(line, lengths.size() - 2);
}

float TextPath2D::wrap(float along) const noexcept {
    if (!closed) {
        return along;
    }

    // A small negative remainder may round to the length itself, which is the start of the path again.
    const float length = getLength();
    const float remainder = std::fmod(along, length);
    const float wrapped = remainder < 0.0F ? remainder + length : remainder;
    return wrapped < length ? wrapped : 0.0F;
}

float TextPath2D::requireFinite(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The offset and the distance of a text path must be finite numbers.");
    }

    return value;
}

} // namespace haylen::graphics2d
