#include "haylen/3d/physics/BodyEvents3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/physics/BodyComponent3D.hpp"

namespace haylen::physics3d {

BodyEvents3D::BodyEvents3D(nodes::Component body) : component(std::move(body)) {
    if (dynamic_cast<const BodyComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("The events of a body need a component of the type \"body3d\".");
    }
}

core::Connection BodyEvents3D::onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options) const {
    return BodyComponent3D::getSignals(component)[static_cast<std::size_t>(kind)].connect(std::move(slot), std::move(options));
}

} // namespace haylen::physics3d
