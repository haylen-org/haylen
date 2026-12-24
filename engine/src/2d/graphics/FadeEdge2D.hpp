#pragma once

#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// An edge of a fade, which covers a point of the canvas by the dot product of the slope with the point plus the offset, clamped to 0 and 1. The coverage grows from the strength left at the edge to 1 at the length of the fade inside it.
struct FadeEdge2D {
    math::Vec2 slope{};
    float offset = 1.0F;

    // Returns how much of a draw at the point the edge keeps, before the clamp.
    [[nodiscard]] float getCoverage(math::Vec2 point) const noexcept {
        return slope.x * point.x + slope.y * point.y + offset;
    }

    // Returns the edge that covers each point as this edge covers the point the transform moves it to.
    [[nodiscard]] FadeEdge2D through(const math::Transform2D& transform) const noexcept {
        return {.slope = {slope.x * transform.a + slope.y * transform.b, slope.x * transform.c + slope.y * transform.d}, .offset = getCoverage(transform.getTranslation())};
    }

    friend bool operator==(const FadeEdge2D&, const FadeEdge2D&) = default;
};

} // namespace haylen::graphics2d
