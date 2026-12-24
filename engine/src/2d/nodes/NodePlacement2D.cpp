#include "haylen/2d/nodes/NodePlacement2D.hpp"

#include "haylen/math/Math.hpp"

namespace haylen::nodes2d {

NodePlacement2D NodePlacement2D::of(const math::Transform2D& transform) noexcept {
    const float scaleX = math::Vec2{transform.a, transform.b}.getLength();
    const float scaleY = scaleX > 0.0F ? transform.getDeterminant() / scaleX : math::Vec2{transform.c, transform.d}.getLength();
    return {.position = transform.getTranslation(), .rotation = math::Math::atan2(transform.b, transform.a), .scale = {scaleX, scaleY}};
}

NodePlacement2D NodePlacement2D::lerp(const NodePlacement2D& from, const NodePlacement2D& to, float t) noexcept {
    return {
        .position = math::Vec2::lerp(from.position, to.position, t),
        .rotation = from.rotation + (math::Math::wrapAngle(to.rotation - from.rotation) * t),
        .scale = {from.scale.x * to.scale.x < 0.0F ? to.scale.x : math::Math::lerp(from.scale.x, to.scale.x, t), from.scale.y * to.scale.y < 0.0F ? to.scale.y : math::Math::lerp(from.scale.y, to.scale.y, t)},
    };
}

} // namespace haylen::nodes2d
