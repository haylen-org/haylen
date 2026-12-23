#include "haylen/3d/nodes/PathFollower3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/nodes/PathFollowerComponent3D.hpp"

namespace haylen::nodes3d {

PathFollower3D::PathFollower3D(nodes::Component follower) : component(std::move(follower)) {
    if (dynamic_cast<const PathFollowerComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A path follower needs a component of the type \"pathFollower3d\".");
    }
}

std::optional<Path3D> PathFollower3D::getPath() const {
    nodes::Component path = static_cast<const PathFollowerComponent3D&>(*component.getType()).findPath(*PathFollowerComponent3D::find(component));
    return path.isValid() ? std::optional<Path3D>(std::move(path)) : std::nullopt;
}

core::Connection PathFollower3D::onComplete(core::Signal<const Passage&>::Slot slot, core::Signal<const Passage&>::Options options) const {
    return PathFollowerComponent3D::find(component)->completed.connect(std::move(slot), std::move(options));
}

core::Connection PathFollower3D::onLoop(core::Signal<const Passage&>::Slot slot, core::Signal<const Passage&>::Options options) const {
    return PathFollowerComponent3D::find(component)->looped.connect(std::move(slot), std::move(options));
}

} // namespace haylen::nodes3d
