#include "2d/nodes/NodeObjects2D.hpp"

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::nodes2d {

NodeObjects2D::NodeObjects2D(core::TypeRegistry& types) : type(types.add<Node2D>().getId()) {}

nodes::Node NodeObjects2D::add(nodes::NodeTree& tree, const nodes::Node& parent, std::string_view name) {
    auto& typed = static_cast<NodeTree2D&>(tree);
    NodeProperties2D properties;
    properties.name = name;
    return parent.isValid() ? typed.add(Node2D::from(parent), properties) : typed.add(properties);
}

// The objects point into the handles, so they are taken once every handle has its place.
std::span<const HaylenInstance> NodeObjects2D::lend(std::span<const nodes::Node> nodes) {
    handles.clear();
    for (const nodes::Node& node : nodes) {
        handles.push_back(Node2D::from(node));
    }

    objects.clear();
    for (Node2D& handle : handles) {
        objects.push_back({.type = type, .pointer = &handle});
    }

    return objects;
}

HaylenInstance NodeObjects2D::show(const nodes::Node& node) {
    shown = Node2D::from(node);
    return {.type = type, .pointer = &shown};
}

void NodeObjects2D::writeTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<const float> values) {
    static_cast<NodeTree2D&>(tree).writeTransforms(find(tree, keys), values);
}

void NodeObjects2D::readWorldTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<float> values) {
    static_cast<NodeTree2D&>(tree).readWorldTransforms(find(tree, keys), values);
}

void NodeObjects2D::resetInterpolation(const nodes::Node& node) {
    Node2D::from(node).resetInterpolation();
}

std::span<const Node2D> NodeObjects2D::find(const nodes::NodeTree& tree, std::span<const std::uint64_t> keys) {
    moved.clear();
    for (const std::uint64_t key : keys) {
        moved.push_back(Node2D::from(nodes::NodeKeys::require(tree, key)));
    }

    return moved;
}

} // namespace haylen::nodes2d
