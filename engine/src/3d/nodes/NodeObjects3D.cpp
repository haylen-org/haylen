#include "3d/nodes/NodeObjects3D.hpp"

namespace haylen::nodes3d {

NodeObjects3D::NodeObjects3D(core::TypeRegistry& types) : type(types.add<Node3D>().getId()) {}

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

} // namespace haylen::nodes3d
