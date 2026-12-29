#include "3d/nodes/NodeObjects3D.hpp"

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::nodes3d {

NodeObjects3D::NodeObjects3D(core::TypeRegistry& types) : type(types.add<Node3D>().getId()) {}

nodes::Node NodeObjects3D::add(nodes::NodeTree& tree, const nodes::Node& parent, std::string_view name) {
    auto& typed = static_cast<NodeTree3D&>(tree);
    NodeProperties3D properties;
    properties.name = name;
    return parent.isValid() ? typed.add(Node3D::from(parent), properties) : typed.add(properties);
}

// The objects point into the handles, so they are taken once every handle has its place.
std::span<const HaylenInstance> NodeObjects3D::lend(std::span<const nodes::Node> nodes) {
    handles.clear();
    for (const nodes::Node& node : nodes) {
        handles.push_back(Node3D::from(node));
    }

    objects.clear();
    for (Node3D& handle : handles) {
        objects.push_back({.type = type, .pointer = &handle});
    }

    return objects;
}

HaylenInstance NodeObjects3D::show(const nodes::Node& node) {
    shown = Node3D::from(node);
    return {.type = type, .pointer = &shown};
}

void NodeObjects3D::writeTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<const float> values) {
    static_cast<NodeTree3D&>(tree).writeTransforms(find(tree, keys), values);
}

void NodeObjects3D::readWorldTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<float> values) {
    static_cast<NodeTree3D&>(tree).readWorldTransforms(find(tree, keys), values);
}

void NodeObjects3D::resetInterpolation(const nodes::Node& node) {
    Node3D::from(node).resetInterpolation();
}

std::span<const Node3D> NodeObjects3D::find(const nodes::NodeTree& tree, std::span<const std::uint64_t> keys) {
    moved.clear();
    for (const std::uint64_t key : keys) {
        moved.push_back(Node3D::from(nodes::NodeKeys::require(tree, key)));
    }

    return moved;
}

} // namespace haylen::nodes3d
