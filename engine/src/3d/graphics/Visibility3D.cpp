#include "haylen/3d/graphics/Visibility3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/graphics/VisibilityComponent3D.hpp"

namespace haylen::graphics3d {

Visibility3D::Visibility3D(nodes::Component visibility) : component(std::move(visibility)) {
    if (dynamic_cast<const VisibilityComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("The visibility of a node needs a component of the type \"visibility3d\".");
    }
}

bool Visibility3D::isOnScreen() const {
    return VisibilityComponent3D::find(component)->settings.onScreen;
}

core::Connection Visibility3D::onEnter(core::Signal<>::Slot slot, core::Signal<>::Options options) const {
    return VisibilityComponent3D::find(component)->entered.connect(std::move(slot), std::move(options));
}

core::Connection Visibility3D::onExit(core::Signal<>::Slot slot, core::Signal<>::Options options) const {
    return VisibilityComponent3D::find(component)->exited.connect(std::move(slot), std::move(options));
}

} // namespace haylen::graphics3d
