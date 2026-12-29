#pragma once

#include <lua.hpp>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/lua/HandleList.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::nodes2d {

// Checks the nodes that join a `NodeList2D` of `haylen.nodes2d`, the list that `tree:newNodeList` makes and that `tree:writeTransforms` and `tree:readWorldTransforms` read in place.
class NodeList2DBinding final {
  public:
    // Returns the node at `value`, and raises an error unless it is a live node of the tree at `tree`.
    [[nodiscard]] static haylen::nodes2d::Node2D checkNode(lua_State* L, int tree, int value);
};

using NodeList2D = lua::HandleList<haylen::nodes2d::Node2D, &NodeList2DBinding::checkNode>;

} // namespace haylen::lua::nodes2d

namespace haylen::lua {

template <> struct Type<nodes2d::NodeList2D> {
    static constexpr const char* kName = "haylen.NodeList2D";
    using Storage = nodes2d::NodeList2D;
};

} // namespace haylen::lua
