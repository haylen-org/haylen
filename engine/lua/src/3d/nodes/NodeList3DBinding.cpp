#include "3d/nodes/NodeList3DBinding.hpp"

#include <stdexcept>

#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::nodes3d {

haylen::nodes3d::Node3D NodeList3DBinding::checkNode(lua_State* L, int tree, int value) {
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, value);
    if (!node.isValid()) {
        throw std::runtime_error("The 3D node was destroyed.");
    }
    if (&node.getTree() != &lua::Userdata::check<haylen::nodes3d::NodeTree3D>(L, tree)) {
        throw std::runtime_error("This 3D node belongs to another 3D node tree.");
    }

    return node;
}

} // namespace haylen::lua::nodes3d
