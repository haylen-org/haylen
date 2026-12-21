#include "haylen/2d/nodes/Placement2D.hpp"

#include <cmath>

namespace haylen::nodes2d {

Placement2D Placement2D::of(const math::Transform2D& transform) noexcept {
    const float scaleX = std::hypot(transform.a, transform.b);
    const float scaleY = scaleX > 0.0F ? transform.getDeterminant() / scaleX : std::hypot(transform.c, transform.d);
    return {.position = transform.getTranslation(), .rotation = std::atan2(transform.b, transform.a), .scale = {scaleX, scaleY}};
}

} // namespace haylen::nodes2d
