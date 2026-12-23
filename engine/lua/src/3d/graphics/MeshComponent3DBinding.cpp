#include "3d/graphics/MeshComponent3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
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

// Gives a mesh component the attributes that its surface shaders read with `setAttributes(component, attributes)`, a list of vectors, or an empty list for none.
int MeshComponent3DBinding::setAttributes(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    auto attributes = lua::Stack::read<std::vector<haylen::math::Vec4>>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setAttributes(component, std::move(attributes));
    return 0;
}

// Returns the list of the attributes of a mesh component with `attributes(component)`.
int MeshComponent3DBinding::getAttributes(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::span<const haylen::math::Vec4> attributes = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getAttributes(component);
    lua::Stack::push(L, std::vector<haylen::math::Vec4>(attributes.begin(), attributes.end()));
    return 1;
}

// Draws an outline around every mesh at a node and below it with `setOutline(node, outline)`, whose outline is `true`, a table or nil, as the property `outline` of an instance takes it.
int MeshComponent3DBinding::setOutline(lua_State* L) {
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    lua_settop(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setOutline(node, RenderWorld3DBinding::readOutline(L));
    return 0;
}

// Returns the outline of the mesh nearest to a node, at it or below it, that draws one with `outline(node)`, or nil without one.
int MeshComponent3DBinding::getOutline(lua_State* L) {
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    RenderWorld3DBinding::pushOutline(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getOutline(node));
    return 1;
}

// Draws the mesh of a mesh component once for each copy with `setBatch(component, copies[, {tints, customData, attributes, lightMapPlaces, visible}])`, as `world:setBatch` draws an instance.
int MeshComponent3DBinding::setBatch(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::span<const float> copies = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setBatch(component, copies, RenderWorld3DBinding::readCopyFloats(L, 3));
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
