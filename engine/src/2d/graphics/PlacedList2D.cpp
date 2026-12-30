#include "2d/graphics/PlacedList2D.hpp"

namespace haylen::graphics2d {

void PlacedList2D::draw(Renderer2D& renderer, const DrawList2D& list, const math::Transform2D& transform, math::Color tint, const DrawOrder2D& order) {
    renderer.pushTransform(transform);
    renderer.pushTint(tint);
    try {
        renderer.drawList(list, order);
    } catch (...) {
        renderer.popTint();
        renderer.popTransform();
        throw;
    }

    renderer.popTint();
    renderer.popTransform();
}

} // namespace haylen::graphics2d
