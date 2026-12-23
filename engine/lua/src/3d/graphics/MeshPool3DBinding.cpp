#include "3d/graphics/MeshPool3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::MeshPool3D;

void MeshPool3DBinding::install(lua_State* L) {
    lua::ClassBuilder<MeshPool3D>(L).property("attributes", &lua::Binding::native<&getAttributes>).property("layout", &lua::Binding::method<&MeshPool3D::getLayout>).property("meshCount", &lua::Binding::method<&MeshPool3D::getMeshCount>).property("vertexCount", &lua::Binding::method<&MeshPool3D::getVertexCount>).property("indexCount", &lua::Binding::method<&MeshPool3D::getIndexCount>).property("vertexCapacity", &lua::Binding::method<&MeshPool3D::getVertexCapacity>).property("indexCapacity", &lua::Binding::method<&MeshPool3D::getIndexCapacity>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<MeshPool3D>>).install();
}

int MeshPool3DBinding::create(lua_State* L) {
    MeshPool3D::Options options;
    std::string label;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kOptionFields});
        fields.read("attributes", options.attributes);
        fields.read("layout", options.layout);
        fields.read("vertices", options.vertices);
        fields.read("indices", options.indices);
        fields.read("label", label);
        options.label = label;
    }

    lua::Userdata::emplace<MeshPool3D>(L, MeshPool3D::create(lua::Runtime::getEngine(L).getGraphics(), options));
    return 1;
}

int MeshPool3DBinding::getAttributes(lua_State* L) {
    const std::span<const Mesh3D::Attribute> attributes = lua::Userdata::check<MeshPool3D>(L, 1).getAttributes();
    lua_createtable(L, static_cast<int>(attributes.size()), 0);
    for (std::size_t place = 0; place < attributes.size(); ++place) {
        lua::Stack::push(L, attributes[place].semantic);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

} // namespace haylen::lua::graphics3d
