#include "3d/graphics/MeshComponent3DBinding.hpp"

#include <lua.hpp>

#include <utility>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

// Gives a mesh component its mesh and materials with `setMesh(component, mesh, materials)`.
int MeshComponent3DBinding::setMesh(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::graphics3d::Mesh3D& mesh = lua::Userdata::check<haylen::graphics3d::Mesh3D>(L, 2);
    std::vector<haylen::graphics3d::Material3D> materials = RenderWorld3DBinding::readMaterials(L, 3, "materials");
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setMesh(component, mesh, std::move(materials));
    return 0;
}

} // namespace haylen::lua::graphics3d
