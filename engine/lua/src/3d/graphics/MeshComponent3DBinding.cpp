#include "3d/graphics/MeshComponent3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Mat4.hpp"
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

// Draws the mesh of a mesh component once for each copy with `setBatch(component, copies, tints)`, from float buffers of 16 floats for each matrix and 4 floats for each tint.
int MeshComponent3DBinding::setBatch(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::span<const float> copies = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    std::span<const float> tints;
    if (!lua_isnoneornil(L, 3)) {
        tints = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setBatch(component, copies, tints);
    return 0;
}

int MeshComponent3DBinding::clearBatch(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().clearBatch(component);
    return 0;
}

// Returns a float buffer of the matrices of the copies of a batched mesh component with `batch(component)`, or nil for one without a batch.
int MeshComponent3DBinding::getBatch(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::graphics3d::Graphics3DPlugin& graphics = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>();
    if (!graphics.isBatched(component)) {
        lua_pushnil(L);
        return 1;
    }

    const std::span<const haylen::math::Mat4> copies = graphics.getBatch(component);
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(copies.size() * 16);
    for (std::size_t copy = 0; copy < copies.size(); ++copy) {
        buffer->set(copy * 16, copies[copy].values);
    }

    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

} // namespace haylen::lua::graphics3d
