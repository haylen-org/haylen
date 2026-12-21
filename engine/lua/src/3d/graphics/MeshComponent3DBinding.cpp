#include "3d/graphics/MeshComponent3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

// Attaches a tree to a render world with `attachTree(tree, world)`, so the meshes of the tree show in that world from the next frame.
int MeshComponent3DBinding::attachTree(lua_State* L) {
    const std::shared_ptr<haylen::nodes3d::NodeTree3D>& tree = lua::Userdata::checkShared<haylen::nodes3d::NodeTree3D>(L, 1);
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().attachTree(tree, world);
    return 0;
}

int MeshComponent3DBinding::detachTree(lua_State* L) {
    const haylen::nodes3d::NodeTree3D& tree = lua::Userdata::check<haylen::nodes3d::NodeTree3D>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().detachTree(tree);
    return 0;
}

// Gives a mesh component its mesh and materials with `setMesh(component, mesh, materials)`.
int MeshComponent3DBinding::setMesh(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::graphics3d::Mesh3D& mesh = lua::Userdata::check<haylen::graphics3d::Mesh3D>(L, 2);
    std::vector<haylen::graphics3d::Material3D> materials = RenderWorld3DBinding::readMaterials(L, 3, "materials");
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setMesh(component, mesh, std::move(materials));
    return 0;
}

} // namespace haylen::lua::graphics3d
