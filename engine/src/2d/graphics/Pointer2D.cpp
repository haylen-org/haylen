#include "haylen/2d/graphics/Pointer2D.hpp"

#include <stdexcept>
#include <utility>

#include "2d/graphics/NodePointers2D.hpp"
#include "2d/graphics/PointerComponent2D.hpp"
#include "2d/graphics/PointerTarget2D.hpp"

namespace haylen::graphics2d {

Pointer2D::Pointer2D(nodes::Component pointer) : component(std::move(pointer)) {
    if (dynamic_cast<const PointerComponent2D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A pointer handle needs a \"pointer2d\" component.");
    }
}

core::Connection Pointer2D::onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options) const {
    return PointerComponent2D::find(component).target->getSignal(kind).connect(std::move(slot), std::move(options));
}

bool Pointer2D::isHovered() const {
    const PointerComponent2D::Found found = PointerComponent2D::find(component);
    return found.pointers->isHovered(*found.target);
}

bool Pointer2D::isPressed() const {
    const PointerComponent2D::Found found = PointerComponent2D::find(component);
    return found.pointers->isPressed(*found.target);
}

bool Pointer2D::isDragging() const {
    const PointerComponent2D::Found found = PointerComponent2D::find(component);
    return found.pointers->isDragging(*found.target);
}

void Pointer2D::cancel() const {
    const PointerComponent2D::Found found = PointerComponent2D::find(component);
    found.pointers->cancel(*found.target);
}

} // namespace haylen::graphics2d
