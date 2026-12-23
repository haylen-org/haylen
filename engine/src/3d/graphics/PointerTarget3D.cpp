#include "3d/graphics/PointerTarget3D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

void PointerTarget3D::describe(core::TypeBuilder<PointerTarget3D>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("PointerComponent3D");
    type.defaults();
    type.field<&PointerTarget3D::interactive>("interactive", {.flags = saved});
    type.field<&PointerTarget3D::capture>("capture", {.flags = saved});
    type.field<&PointerTarget3D::drag>("drag", {.flags = saved});
    type.field<&PointerTarget3D::direction>("direction", {.flags = saved});
    type.field<&PointerTarget3D::space>("space", {.flags = saved});
    type.field<&PointerTarget3D::snap>("snap", {.flags = saved, .unit = "meters"});
    type.field<&PointerTarget3D::moves>("moves", {.flags = saved});
    type.field<&PointerTarget3D::pinch>("pinch", {.flags = saved});
    type.field<&PointerTarget3D::feedsBehavior>("feedsBehavior", {.flags = saved});
}

void PointerTarget3D::check() const {
    if (!direction.isFinite() || direction.getLength() <= 0.0F) {
        throw std::invalid_argument("The direction of a \"pointer3d\" component must be a finite vector with a length.");
    }

    if (!std::isfinite(snap) || snap < 0.0F) {
        throw std::invalid_argument("The \"snap\" of a \"pointer3d\" component must be a finite number of meters of 0 or more.");
    }
}

} // namespace haylen::graphics3d
