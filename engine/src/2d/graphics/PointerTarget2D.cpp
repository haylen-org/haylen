#include "2d/graphics/PointerTarget2D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::graphics2d {

void PointerTarget2D::describe(core::TypeBuilder<PointerTarget2D>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("PointerComponent2D");
    type.defaults();
    type.field<&PointerTarget2D::interactive>("interactive", {.flags = saved});
    type.field<&PointerTarget2D::capture>("capture", {.flags = saved});
    type.field<&PointerTarget2D::shape>("shape", {.flags = saved});
    type.field<&PointerTarget2D::offset>("offset", {.flags = saved});
    type.field<&PointerTarget2D::size>("size", {.flags = saved});
    type.field<&PointerTarget2D::drag>("drag", {.flags = saved});
    type.field<&PointerTarget2D::direction>("direction", {.flags = saved});
    type.field<&PointerTarget2D::space>("space", {.flags = saved});
    type.field<&PointerTarget2D::snap>("snap", {.flags = saved});
    type.field<&PointerTarget2D::moves>("moves", {.flags = saved});
    type.field<&PointerTarget2D::pinch>("pinch", {.flags = saved});
}

void PointerTarget2D::check() const {
    if (!direction.isFinite() || direction.getLength() <= 0.0F) {
        throw std::invalid_argument("The direction of a \"pointer2d\" component must be a finite vector with a length.");
    }

    if (!std::isfinite(snap) || snap < 0.0F) {
        throw std::invalid_argument("The \"snap\" of a \"pointer2d\" component must be a finite number of units of 0 or more.");
    }

    if (!offset.isFinite()) {
        throw std::invalid_argument("The \"offset\" of a \"pointer2d\" component must be a finite vector.");
    }

    if (!size.isFinite() || size.x <= 0.0F || size.y <= 0.0F) {
        throw std::invalid_argument("The \"size\" of a \"pointer2d\" component must be a finite vector above 0 on both axes.");
    }
}

} // namespace haylen::graphics2d
