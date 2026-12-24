#include "haylen/nodes/Component.hpp"

#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes {

bool Component::isValid() const noexcept {
    return type && node.isValid() && node.getTree().getComponents().has(node, *type);
}

core::Variant Component::get(std::string_view property) const {
    return node.getTree().getComponents().get(node, *type, property);
}

void Component::set(std::string_view property, const core::Variant& value) {
    node.getTree().getComponents().set(node, *type, property, value);
}

core::Json Component::save() const {
    return node.getTree().getComponents().save(node, *type);
}

void Component::remove() {
    node.getTree().getComponents().remove(node, *type);
}

core::Connection Component::on(std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options) const {
    static_cast<void>(node.getTree().getComponents().locate(node, *type));
    return type->listen(*this, event, std::move(slot), std::move(options));
}

} // namespace haylen::nodes
