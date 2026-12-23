#include "3d/graphics/OccluderMesh3DBinding.hpp"

#include <lua.hpp>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::OccluderMesh3D;

void OccluderMesh3DBinding::install(lua_State* L) {
    lua::ClassBuilder<const OccluderMesh3D>(L).property("triangleCount", &lua::Binding::native<&getTriangleCount>).property("closed", &lua::Binding::native<&getClosed>).property("sphere", &lua::Binding::native<&getSphere>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<const OccluderMesh3D>>).install();
}

int OccluderMesh3DBinding::create(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    OccluderMesh3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kOptionFields});
        fields.read("triangles", options.triangles);
        fields.read("maxError", options.maxError);
    }

    lua::Userdata::emplace<const OccluderMesh3D>(L, OccluderMesh3D::create(data, options));
    return 1;
}

int OccluderMesh3DBinding::getTriangleCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const OccluderMesh3D>(L, 1).getTriangleCount());
    return 1;
}

int OccluderMesh3DBinding::getClosed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const OccluderMesh3D>(L, 1).isClosed());
    return 1;
}

int OccluderMesh3DBinding::getSphere(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const OccluderMesh3D>(L, 1).getBounds());
    return 1;
}

} // namespace haylen::lua::graphics3d
