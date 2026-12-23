#include "haylen/3d/graphics/Pointer3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/graphics/NodePointers3D.hpp"
#include "3d/graphics/PointerComponent3D.hpp"
#include "3d/graphics/PointerTarget3D.hpp"

namespace haylen::graphics3d {

Pointer3D::Pointer3D(nodes::Component pointer) : component(std::move(pointer)) {
    if (dynamic_cast<const PointerComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A pointer handle needs a \"pointer3d\" component.");
    }
}

core::Connection Pointer3D::onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options) const {
    return PointerComponent3D::find(component).target->getSignal(kind).connect(std::move(slot), std::move(options));
}

bool Pointer3D::isHovered() const {
    const PointerComponent3D::Found found = PointerComponent3D::find(component);
    return found.pointers->isHovered(*found.target);
}

bool Pointer3D::isPressed() const {
    const PointerComponent3D::Found found = PointerComponent3D::find(component);
    return found.pointers->isPressed(*found.target);
}

bool Pointer3D::isDragging() const {
    const PointerComponent3D::Found found = PointerComponent3D::find(component);
    return found.pointers->isDragging(*found.target);
}

void Pointer3D::cancel() const {
    const PointerComponent3D::Found found = PointerComponent3D::find(component);
    found.pointers->cancel(*found.target);
}

} // namespace haylen::graphics3d
