#include "2d/nodes/NodeObjects2D.hpp"

namespace haylen::nodes2d {

NodeObjects2D::NodeObjects2D(core::TypeRegistry& types) : type(types.add<Node2D>().getId()) {}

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

} // namespace haylen::nodes2d
