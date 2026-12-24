#include "haylen/2d/animation/SkeletonModifiers2D.hpp"

#include <utility>

namespace haylen::animation2d {

// An empty function stays empty, so the registry refuses it.
core::Connection SkeletonModifiers2D::add(std::string name, Factory factory, core::Lifetime owner) {
    animation::ModifierKinds::Factory made = factory ? animation::ModifierKinds::Factory(std::move(factory)) : nullptr;
    return kinds.add(std::move(name), std::move(made), std::move(owner));
}

// Every modifier behind the pointers of the registry came from a function of this type.
std::shared_ptr<SkeletonModifier2D> SkeletonModifiers2D::make(const core::JsonReader& description) const {
    return std::static_pointer_cast<SkeletonModifier2D>(kinds.make(description));
}

bool SkeletonModifiers2D::has(std::string_view name) const {
    return kinds.has(name);
}

std::vector<std::string> SkeletonModifiers2D::getKinds() const {
    return kinds.getNames();
}

} // namespace haylen::animation2d
