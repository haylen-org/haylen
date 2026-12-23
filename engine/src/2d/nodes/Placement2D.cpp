#include "haylen/2d/nodes/Placement2D.hpp"

#include "haylen/math/Math.hpp"

namespace haylen::nodes2d {

Placement2D Placement2D::of(const math::Transform2D& transform) noexcept {
    const float scaleX = math::Vec2{transform.a, transform.b}.getLength();
    const float scaleY = scaleX > 0.0F ? transform.getDeterminant() / scaleX : math::Vec2{transform.c, transform.d}.getLength();
    return {.position = transform.getTranslation(), .rotation = math::Math::atan2(transform.b, transform.a), .scale = {scaleX, scaleY}};
}

} // namespace haylen::nodes2d
