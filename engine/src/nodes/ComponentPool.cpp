#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::nodes {

void ComponentPool::apply(std::size_t) {}

void ComponentPool::limit(std::size_t, std::span<const core::TypeDescriptor::Property* const>) {}

void ComponentPool::leave(std::size_t) {}

void ComponentPool::gatherQuestions(Phase, const Batch&) {}

void ComponentPool::copy(std::size_t index, const Node& node) {
    add(node);
    const std::size_t made = size() - 1;
    const core::TypeDescriptor& values = type.getValues();
    for (const core::TypeDescriptor* owner = &values; owner != nullptr; owner = owner->getBase()) {
        for (const core::TypeDescriptor::Property& property : owner->getProperties()) {
            if (!property.isReadOnly()) {
                values.write(getValues(made), property, values.read(getValues(index), property));
            }
        }
    }

    apply(made);
}

bool ComponentPool::isAnimating(std::span<const std::uint8_t>) const {
    return false;
}

} // namespace haylen::nodes
