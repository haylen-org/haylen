#include "haylen/2d/physics/BodyEvents2D.hpp"

#include <stdexcept>
#include <utility>

#include "2d/physics/BodyComponent2D.hpp"

namespace haylen::physics2d {

BodyEvents2D::BodyEvents2D(nodes::Component body) : component(std::move(body)) {
    if (dynamic_cast<const BodyComponent2D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("The events of a body need a component of the type \"body2d\".");
    }
}

core::Connection BodyEvents2D::onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options) const {
    return BodyComponent2D::getSignals(component)[static_cast<std::size_t>(kind)].connect(std::move(slot), std::move(options));
}

} // namespace haylen::physics2d
