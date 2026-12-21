#include "haylen/nodes/Prefab.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/nodes/NodeSerializer.hpp"

namespace haylen::nodes {

Prefab Prefab::parse(core::Json value) {
    NodeSerializer::validate(value);
    Prefab prefab;
    prefab.dimension = NodeSerializer::getDimension(value);
    prefab.description = std::move(value);
    return prefab;
}

Node Prefab::instantiate(NodeTree& tree, const Node& parent, const core::Json& overrides, const ComponentTypes& types) const {
    if (!overrides.is_object()) {
        throw std::invalid_argument("The overrides of a prefab must be an object of the keys of a description.");
    }

    if (overrides.empty()) {
        return NodeSerializer::load(tree, parent, description, types);
    }

    core::Json root = description;
    for (const auto& [key, value] : overrides.items()) {
        root[key] = value;
    }

    return NodeSerializer::load(tree, parent, root, types);
}

} // namespace haylen::nodes
