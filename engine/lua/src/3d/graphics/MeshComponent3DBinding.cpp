#include "3d/graphics/MeshComponent3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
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

// Gives a mesh component the weights of its morph targets with `setMorphWeights(component, weights)`, a list of one number for each target, or an empty list for none.
int MeshComponent3DBinding::setMorphWeights(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    std::vector<float> weights;
    weights.reserve(static_cast<std::size_t>(count));
    for (lua_Integer target = 1; target <= count; ++target) {
        lua_rawgeti(L, 2, target);
        lua::Table::requireItemType(L, "weights", target, LUA_TNUMBER);
        weights.push_back(static_cast<float>(lua_tonumber(L, -1)));
        lua_pop(L, 1);
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setMorphWeights(component, std::move(weights));
    return 0;
}

// Returns the list of the weights of the morph targets that a mesh component starts from with `morphWeights(component)`.
int MeshComponent3DBinding::getMorphWeights(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::span<const float> weights = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getMorphWeights(component);
    lua_createtable(L, static_cast<int>(weights.size()), 0);
    for (std::size_t target = 0; target < weights.size(); ++target) {
        lua_pushnumber(L, weights[target]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(target + 1));
    }

    return 1;
}

} // namespace haylen::lua::graphics3d
