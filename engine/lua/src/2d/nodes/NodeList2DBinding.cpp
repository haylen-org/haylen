#include "2d/nodes/NodeList2DBinding.hpp"

#include "2d/nodes/Nodes2DBinding.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::nodes2d {

haylen::nodes2d::Node2D NodeList2DBinding::checkNode(lua_State* L, int tree, int value) {
    const haylen::nodes2d::Node2D& node = lua::Userdata::check<haylen::nodes2d::Node2D>(L, value);
    if (!node.isValid()) {
        luaL_error(L, "The 2D node was destroyed.");
    }
    if (&node.getTree() != &lua::Userdata::check<haylen::nodes2d::NodeTree2D>(L, tree)) {
        luaL_error(L, "This 2D node belongs to another 2D node tree.");
    }

    return node;
}

} // namespace haylen::lua::nodes2d
