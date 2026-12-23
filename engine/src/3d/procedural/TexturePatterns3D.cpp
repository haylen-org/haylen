#include "3d/procedural/TexturePatterns3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

float TexturePatterns3D::circle(math::Vec2 fromCenter, float radius) noexcept {
    return fromCenter.getLengthSquared() > radius * radius ? 0.0F : 1.0F;
}

// Four circles of half the radius around the center.
float TexturePatterns3D::cloverleaf(math::Vec2 fromCenter, float radius) noexcept {
    const math::Vec2 twice = fromCenter * 2.0F;
    const float sides = std::max(circle(twice + math::Vec2{radius, 0.0F}, radius), circle(twice - math::Vec2{radius, 0.0F}, radius));
    const float ends = std::max(circle(twice + math::Vec2{0.0F, radius}, radius), circle(twice - math::Vec2{0.0F, radius}, radius));
    return std::max(sides, ends);
}

// The point folds over the sides of the hexagon until one side is left to compare it with.
float TexturePatterns3D::hexagon(math::Vec2 fromCenter, float radius) noexcept {
    constexpr math::Vec2 kSide{-0.866025F, 0.5F};
    constexpr math::Vec2 kMirroredSide{0.866025F, 0.5F};
    constexpr float kHalfSide = 0.57735F;
    math::Vec2 point{std::abs(fromCenter.y), std::abs(fromCenter.x)};
    point -= kSide * (2.0F * std::min(math::Vec2::dot(kSide, point), 0.0F));
    point -= kMirroredSide * (2.0F * std::min(math::Vec2::dot(kMirroredSide, point), 0.0F));
    const float reach = kHalfSide * radius;
    point -= {std::min(std::max(point.x, -reach), reach), radius};
    return point.x + point.y > 0.0F ? 0.0F : 1.0F;
}

float TexturePatterns3D::line(math::Vec2 point, float radius, math::Vec2 from, math::Vec2 to) noexcept {
    const math::Vec2 along = to - from;
    const math::Vec2 fromStart = point - from;
    const float share = std::min(std::max(math::Vec2::dot(fromStart, along) / along.getLengthSquared(), 0.0F), 1.0F);
    return math::Vec2::distance(fromStart, along * share) > radius ? 0.0F : 1.0F;
}

float TexturePatterns3D::grid(const Tiling& tiling, float thickness) noexcept {
    const math::Vec2 place = findPlace(tiling);
    const float inside = 1.0F - thickness;
    return std::abs(place.x) > inside || std::abs(place.y) > inside ? 1.0F : 0.0F;
}

float TexturePatterns3D::crosshatch(const Tiling& tiling, float thickness) noexcept {
    const math::Vec2 place = findPlace(tiling);
    return std::max(line(place, thickness, {1.0F, 1.0F}, {-1.0F, -1.0F}), line(place, thickness, {-1.0F, 1.0F}, {1.0F, -1.0F}));
}

float TexturePatterns3D::tile(const Tiling& tiling, float size, Shape shape, float rowHeight) noexcept {
    const math::Vec2 point = tiling.coordinates;
    if (!tiling.staggered) {
        return shape(math::Vec2{modulo(point.x, 1.0F), modulo(point.y, 1.0F)} * 2.0F - math::Vec2{1.0F, 1.0F}, size);
    }

    // Each cell holds a shape at its two lower corners and one in the middle of its upper side.
    const float shift = modulo(point.y, rowHeight * 2.0F) > rowHeight ? 0.5F : 0.0F;
    const math::Vec2 cell{modulo(point.x + shift, 1.0F), modulo(point.y, rowHeight)};
    const float radius = size * 0.5F;
    const float corners = std::max(shape(cell, radius), shape({1.0F - cell.x, cell.y}, radius));
    return std::max(corners, shape({cell.x - 0.5F, rowHeight - cell.y}, radius));
}

float TexturePatterns3D::measureRamp(math::Vec2 coordinates, Direction direction) noexcept {
    const math::Vec2 fromMiddle = coordinates - math::Vec2{0.5F, 0.5F};
    switch (direction) {
    case Direction::Standard:
        return coordinates.x;
    case Direction::Radial:
        return std::atan2(fromMiddle.x, fromMiddle.y) / 6.28319F + 0.5F;
    case Direction::Circular:
        return (fromMiddle * 1.414F).getLength();
    case Direction::Box:
        return 2.0F * std::max(std::abs(fromMiddle.x), std::abs(fromMiddle.y));
    }

    return coordinates.x;
}

TexturePatterns3D::Color TexturePatterns3D::ramp(float place, std::span<const Stop> stops, Interpolation interpolation) noexcept {
    Color color = stops.front().color;
    for (std::size_t part = 0; part + 1 < stops.size(); ++part) {
        color = rampPart(place, stops[part], stops[part + 1], interpolation, color);
    }

    return color;
}

TexturePatterns3D::Color TexturePatterns3D::rampPart(float place, const Stop& first, const Stop& second, Interpolation interpolation, const Color& before) noexcept {
    if (!(place > first.place)) {
        return before;
    }

    if (interpolation == Interpolation::Step) {
        return second.place > place ? first.color : second.color;
    }

    // Two stops at one place change the color at once.
    float share = 1.0F;
    if (interpolation == Interpolation::Smooth) {
        share = smoothstep(place, first.place, second.place);
    } else if (place < second.place) {
        share = (place - first.place) / (second.place - first.place);
    }

    Color color{};
    for (std::size_t lane = 0; lane < color.size(); ++lane) {
        color[lane] = first.color[lane] + (second.color[lane] - first.color[lane]) * share;
    }

    return color;
}

float TexturePatterns3D::modulo(float value, float divisor) noexcept {
    return value - divisor * std::floor(value / divisor);
}

float TexturePatterns3D::smoothstep(float value, float low, float high) noexcept {
    if (value >= high) {
        return 1.0F;
    }

    if (value <= low) {
        return 0.0F;
    }

    const float share = (value - low) / (high - low);
    return share * share * (3.0F - 2.0F * share);
}

math::Vec2 TexturePatterns3D::findPlace(const Tiling& tiling) noexcept {
    const math::Vec2 point = tiling.coordinates;
    const float shift = tiling.staggered && modulo(point.y, 2.0F) > 1.0F ? 0.5F : 0.0F;
    return math::Vec2{modulo(point.x + shift, 1.0F), modulo(point.y, 1.0F)} * 2.0F - math::Vec2{1.0F, 1.0F};
}

} // namespace haylen::procedural3d
