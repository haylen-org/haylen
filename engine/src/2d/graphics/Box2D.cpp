#include "haylen/2d/graphics/Box2D.hpp"

#include <algorithm>

namespace haylen::graphics2d {

void Box2D::setRadius(float value) noexcept {
    for (Corner& corner : corners) {
        corner.radius = {value, value};
    }
}

void Box2D::setBorder(float width, math::Color color) noexcept {
    for (Side& side : border.sides) {
        side = {.width = width, .color = color};
    }
}

} // namespace haylen::graphics2d
