#include "3d/graphics/PlanarCamera3DBinding.hpp"

#include <lua.hpp>
#include <optional>

#include <stdexcept>

#include "3d/graphics/Camera3DBinding.hpp"
#include "haylen/3d/graphics/PlanarCamera3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::PlanarCamera3D;

int PlanarCamera3DBinding::reflect(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (const auto* plane = lua::Userdata::test<haylen::math::Plane3D>(L, 2)) {
        return pushCamera(L, PlanarCamera3D::reflect(camera, *plane));
    }

    const Camera3D::Screen mirror = readSurface(L, 2);
    return pushCamera(L, PlanarCamera3D::reflect(camera, mirror));
}

int PlanarCamera3DBinding::refract(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const Camera3D::Screen surface = readSurface(L, 2);
    const auto indexOfRefraction = static_cast<float>(luaL_checknumber(L, 3));
    return pushCamera(L, PlanarCamera3D::refract(camera, surface, indexOfRefraction));
}

int PlanarCamera3DBinding::throughPortal(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const Camera3D::Screen entrance = readSurface(L, 2);
    const Camera3D::Screen exit = readSurface(L, 3);
    return pushCamera(L, PlanarCamera3D::throughPortal(camera, entrance, exit));
}

// A surface names all three of its corners, since no corner of a rectangle has a place of its own to keep.
Camera3D::Screen PlanarCamera3DBinding::readSurface(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kSurfaceFields});
    for (const std::string_view field : kSurfaceFields) {
        lua_getfield(L, index, field.data());
        const bool missing = lua_isnil(L, -1);
        lua_pop(L, 1);
        if (missing) {
            throw std::invalid_argument("A surface needs the three corners \"lowerLeft\", \"lowerRight\" and \"upperLeft\".");
        }
    }

    Camera3D::Screen surface;
    fields.read("lowerLeft", surface.lowerLeft);
    fields.read("lowerRight", surface.lowerRight);
    fields.read("upperLeft", surface.upperLeft);
    return surface;
}

int PlanarCamera3DBinding::pushCamera(lua_State* L, const std::optional<Camera3D>& camera) {
    if (!camera) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Camera3D>(L, *camera);
    return 1;
}

} // namespace haylen::lua::graphics3d
