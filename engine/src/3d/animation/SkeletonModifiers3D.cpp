#include "haylen/3d/animation/SkeletonModifiers3D.hpp"

#include <utility>

namespace haylen::animation3d {

// An empty function stays empty, so the registry refuses it.
core::Connection SkeletonModifiers3D::add(std::string name, Factory factory, core::Lifetime owner) {
    animation::ModifierKinds::Factory made = factory ? animation::ModifierKinds::Factory(std::move(factory)) : nullptr;
    return kinds.add(std::move(name), std::move(made), std::move(owner));
}

// Every modifier behind the pointers of the registry came from a function of this type.
std::shared_ptr<SkeletonModifier3D> SkeletonModifiers3D::make(const core::JsonReader& description) const {
    return std::static_pointer_cast<SkeletonModifier3D>(kinds.make(description));
}

bool SkeletonModifiers3D::has(std::string_view name) const {
    return kinds.has(name);
}

std::vector<std::string> SkeletonModifiers3D::getKinds() const {
    return kinds.getNames();
}

} // namespace haylen::animation3d
