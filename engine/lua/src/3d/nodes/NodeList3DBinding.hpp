#pragma once

#include <lua.hpp>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/lua/HandleList.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::nodes3d {

// Checks the nodes that join a `NodeList3D` of `haylen.nodes3d`, the list that `tree:newNodeList` makes and that `tree:writeTransforms` and `tree:readWorldTransforms` read in place.
class NodeList3DBinding final {
  public:
    // Returns the node at `value`, and raises an error unless it is a live node of the tree at `tree`.
    [[nodiscard]] static haylen::nodes3d::Node3D checkNode(lua_State* L, int tree, int value);
};

using NodeList3D = lua::HandleList<haylen::nodes3d::Node3D, &NodeList3DBinding::checkNode>;

} // namespace haylen::lua::nodes3d

namespace haylen::lua {

template <> struct Type<nodes3d::NodeList3D> {
    static constexpr const char* kName = "haylen.NodeList3D";
    using Storage = nodes3d::NodeList3D;
};

} // namespace haylen::lua
