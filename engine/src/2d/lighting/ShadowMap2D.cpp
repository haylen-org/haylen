#include "2d/lighting/ShadowMap2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Segment2D.hpp"

namespace haylen::lighting2d {

std::size_t ShadowMap2D::getSegmentCount(const Occluder2D& occluder) noexcept {
    return occluder.closed ? occluder.points.size() : occluder.points.size() - 1;
}

// Every frame draws its occluders again, so their points move into the world one by one, without a list of their own. A mirrored occluder shows its edges wound the other way around, so its cull mode turns with it.
void ShadowMap2D::appendSegments(const Occluder2D& occluder, std::vector<Segment>& segments) {
    const std::vector<math::Vec2>& points = occluder.points;
    const std::size_t count = getSegmentCount(occluder);
    Occluder2D::Cull cull = occluder.cull;
    if (cull != Occluder2D::Cull::Disabled && occluder.scale.x * occluder.scale.y < 0.0F) {
        cull = cull == Occluder2D::Cull::Clockwise ? Occluder2D::Cull::CounterClockwise : Occluder2D::Cull::Clockwise;
    }

    for (std::size_t index = 0; index < count; ++index) {
        segments.push_back({.from = occluder.toWorld(points[index]), .to = occluder.toWorld(points[(index + 1) % points.size()]), .mask = occluder.mask, .cull = cull});
    }
}

ShadowMap2D::Axis ShadowMap2D::cast(const Light2D& light, std::span<const Segment> segments, const math::Rect2D& bounds, std::span<float> row) {
    std::fill(row.begin(), row.end(), kClear);
    const std::span<float> map = row.first(kResolution);
    Axis axis;
    if (light.type == Light2D::Type::Directional) {
        axis = castParallel(light, segments, bounds, map);
    } else {
        castRadial(light, segments, map);
    }

    reduce(row);
    return axis;
}

// Each copy starts where the copy before it ends, and each of its texels keeps the nearer occluder of the two texels it covers, or the farther one in the copies that follow them.
void ShadowMap2D::reduce(std::span<float> row) noexcept {
    std::size_t from = 0;
    std::size_t width = kResolution;
    for (int level = 1; level < kLevels; ++level) {
        const std::size_t to = from + width;
        for (std::size_t texel = 0; texel < width / 2; ++texel) {
            row[to + texel] = std::min(row[from + texel * 2], row[from + texel * 2 + 1]);
        }

        from = to;
        width /= 2;
    }

    constexpr std::size_t kShare = kResolution / kFarTexels;
    const std::span<float> farthest = row.subspan(2 * kResolution);
    for (std::size_t texel = 0; texel < kFarTexels; ++texel) {
        farthest[texel] = std::ranges::max(row.subspan(texel * kShare, kShare));
    }

    std::size_t start = 0;
    for (std::size_t halved = kFarTexels / 2; halved > 0; halved /= 2) {
        const std::size_t to = start + halved * 2;
        for (std::size_t texel = 0; texel < halved; ++texel) {
            farthest[to + texel] = std::max(farthest[start + texel * 2], farthest[start + texel * 2 + 1]);
        }

        start = to;
    }
}

float ShadowMap2D::getBias(const Light2D& light, const Axis& axis) noexcept {
    return kBiasUnits / (light.type == Light2D::Type::Directional ? axis.alongSpan : getRange(light));
}

float ShadowMap2D::getRange(const Light2D& light) noexcept {
    return light.radius * std::max(light.scale.x, light.scale.y);
}

bool ShadowMap2D::blocks(const Light2D& light, std::span<const Segment> segments, math::Vec2 point) noexcept {
    // A directional light is blocked when a segment crosses the ray from the point back toward the light, and a point light when one crosses the path from the light to the point.
    const bool directional = light.type == Light2D::Type::Directional;
    const math::Vec2 origin = directional ? point : light.position;
    const math::Vec2 path = directional ? -math::Vec2::fromAngle(light.rotation) : point - light.position;
    const float length = path.getLength();
    if (length <= 0.0F) {
        return false;
    }

    const math::Vec2 unit = path / length;
    const float nearest = directional ? kBiasUnits : 0.0F;
    const float farthest = directional ? std::numeric_limits<float>::infinity() : length - kBiasUnits;
    for (const Segment& segment : segments) {
        const math::Vec2 edge = segment.to - segment.from;
        const float denominator = math::Vec2::cross(unit, edge);
        if (!casts(light, segment) || std::fabs(denominator) < 1.0e-6F || (!directional && isEdgeOn(segment.from - origin, segment.to - origin))) {
            continue;
        }

        const float along = math::Vec2::cross(segment.from - origin, edge) / denominator;
        const float across = math::Vec2::cross(segment.from - origin, unit) / denominator;
        if (across >= 0.0F && across <= 1.0F && along >= nearest && along <= farthest) {
            return true;
        }
    }

    return false;
}

math::Color ShadowMap2D::illuminate(math::Color ambient, std::span<const Light2D> lights, std::span<const Segment> segments, math::Vec2 point, std::uint8_t lightMask, int layer) noexcept {
    math::Color value = ambient;
    for (const Light2D& light : lights) {
        if (light.affects(lightMask, layer)) {
            value = light.apply(value, point, {.shadowed = light.castsShadows && blocks(light, segments, point)});
        }
    }

    return value;
}

bool ShadowMap2D::casts(const Light2D& light, const Segment& segment) noexcept {
    if ((segment.mask & light.shadowMask) == 0) {
        return false;
    }

    if (segment.cull == Occluder2D::Cull::Disabled) {
        return true;
    }

    // With y pointing down, a positive cross product means the light sees the edge turn clockwise on screen.
    const math::Vec2 toward = light.type == Light2D::Type::Directional ? -math::Vec2::fromAngle(light.rotation) : light.position - segment.from;
    const float winding = math::Vec2::cross(segment.to - segment.from, toward);
    return segment.cull == Occluder2D::Cull::Clockwise ? winding <= 0.0F : winding >= 0.0F;
}

bool ShadowMap2D::isEdgeOn(math::Vec2 from, math::Vec2 to) noexcept {
    const math::Vec2 edge = to - from;
    return std::fabs(math::Vec2::cross(from, edge)) <= kEdgeOnUnits * edge.getLength();
}

void ShadowMap2D::castRadial(const Light2D& light, std::span<const Segment> segments, std::span<float> row) {
    const auto width = static_cast<int>(row.size());
    const float texels = static_cast<float>(width);
    const float range = getRange(light);

    for (const Segment& segment : segments) {
        const math::Vec2 from = segment.from - light.position;
        const math::Vec2 to = segment.to - light.position;
        if (!casts(light, segment) || isEdgeOn(from, to) || math::Geometry2D::distanceToSegment(math::Segment2D{from, to}, math::Vec2{}) > range) {
            continue;
        }

        // A segment that does not pass through the light covers less than half a turn, from the angle of one end to the other the short way. Every texel it touches takes it, at the direction inside the texel closest to its center, so the silhouettes of overlapping occluders leave no texel open.
        const float fromAngle = std::atan2(from.y, from.x);
        const float sweep = math::Math::wrapAngle(std::atan2(to.y, to.x) - fromAngle);
        const float start = sweep >= 0.0F ? fromAngle : fromAngle + sweep;
        const float first = (start / math::Math::kTau + 0.5F) * texels;
        const float last = first + std::fabs(sweep) / math::Math::kTau * texels;

        const math::Vec2 edge = to - from;
        for (auto index = static_cast<int>(std::floor(first)); static_cast<float>(index) < last; ++index) {
            const float coordinate = std::clamp(static_cast<float>(index) + 0.5F, first, last);
            const math::Vec2 direction = math::Vec2::fromAngle(coordinate / texels * math::Math::kTau - math::Math::kPi);
            const float denominator = math::Vec2::cross(direction, edge);
            if (std::fabs(denominator) < 1.0e-6F) {
                continue;
            }

            const float distance = math::Vec2::cross(from, edge) / denominator;
            if (distance < 0.0F) {
                continue;
            }

            float& texel = row[static_cast<std::size_t>(((index % width) + width) % width)];
            texel = std::min(texel, distance / range);
        }
    }
}

ShadowMap2D::Axis ShadowMap2D::castParallel(const Light2D& light, std::span<const Segment> segments, const math::Rect2D& bounds, std::span<float> row) {
    const math::Vec2 direction = math::Vec2::fromAngle(light.rotation);
    const math::Vec2 across = direction.getPerpendicular();
    const std::array<math::Vec2, 4> corners{bounds.getMin(), math::Vec2{bounds.getRight(), bounds.getTop()}, bounds.getMax(), math::Vec2{bounds.getLeft(), bounds.getBottom()}};

    float acrossMin = std::numeric_limits<float>::max();
    float acrossMax = std::numeric_limits<float>::lowest();
    float alongMin = std::numeric_limits<float>::max();
    float alongMax = std::numeric_limits<float>::lowest();
    for (const math::Vec2 corner : corners) {
        acrossMin = std::min(acrossMin, math::Vec2::dot(corner, across));
        acrossMax = std::max(acrossMax, math::Vec2::dot(corner, across));
        alongMin = std::min(alongMin, math::Vec2::dot(corner, direction));
        alongMax = std::max(alongMax, math::Vec2::dot(corner, direction));
    }

    const Axis axis{.acrossStart = acrossMin, .acrossSpan = std::max(acrossMax - acrossMin, 1.0F), .alongStart = alongMin, .alongSpan = std::max(alongMax - alongMin, 1.0F)};

    const auto width = static_cast<int>(row.size());
    const float texels = static_cast<float>(width);
    for (const Segment& segment : segments) {
        const float fromAcross = math::Vec2::dot(segment.from, across);
        const float toAcross = math::Vec2::dot(segment.to, across);
        if (!casts(light, segment) || fromAcross == toAcross) {
            continue;
        }

        // Every texel the segment touches takes it, at the point inside the texel closest to its center.
        const float fromAlong = math::Vec2::dot(segment.from, direction);
        const float toAlong = math::Vec2::dot(segment.to, direction);
        const float first = (std::min(fromAcross, toAcross) - axis.acrossStart) / axis.acrossSpan * texels;
        const float last = (std::max(fromAcross, toAcross) - axis.acrossStart) / axis.acrossSpan * texels;
        const int begin = static_cast<int>(std::floor(std::clamp(first, 0.0F, texels)));
        const int end = static_cast<int>(std::ceil(std::clamp(last, 0.0F, texels))) - 1;
        for (int index = begin; index <= end; ++index) {
            const float coordinate = std::clamp(static_cast<float>(index) + 0.5F, first, last);
            const float position = axis.acrossStart + coordinate / texels * axis.acrossSpan;
            const float along = math::Math::lerp(fromAlong, toAlong, (position - fromAcross) / (toAcross - fromAcross));
            float& texel = row[static_cast<std::size_t>(index)];
            texel = std::min(texel, (along - axis.alongStart) / axis.alongSpan);
        }
    }

    return axis;
}

} // namespace haylen::lighting2d
