#include "3d/graphics/XrControllers3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::XrControllers3D;

int XrControllers3DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    XrControllers3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFields});
        fields.read("models", options.models);
        fields.read("beams", options.beams);
        fields.read("rayLength", options.rayLength);
        fields.read("rayLayers", options.rayLayers);
        fields.read("layers", options.layers);
        fields.read("color", options.color);
        fields.read("activeColor", options.activeColor);
        fields.read("beamColor", options.beamColor);
    }

    lua::Userdata::emplace<XrControllers3D>(L, std::make_shared<XrControllers3D>(lua::Runtime::getEngine(L).getGraphics(), world, options));
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int XrControllers3DBinding::update(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 2);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 3);
    controllers.update(session, camera);
    return 0;
}

// Each ray is `{source, ray, hit}`, where `source` is the number of its source of input, `ray` the ray in the world up to its length and `hit` what `world:raycast` reports for the first mesh it meets, absent where it meets none.
int XrControllers3DBinding::rays(lua_State* L) {
    const XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    lua::Userdata::pushField(L, 1, "world");
    const int world = lua_gettop(L);
    const std::span<const XrControllers3D::Ray> all = controllers.getRays();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const XrControllers3D::Ray& ray = all[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, ray.source);
        lua_setfield(L, -2, "source");
        lua::Stack::push(L, ray.ray);
        lua_setfield(L, -2, "ray");
        if (ray.hit) {
            RenderWorld3DBinding::pushHit(L, *ray.hit, world);
            lua_setfield(L, -2, "hit");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int XrControllers3DBinding::models(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrControllers3D>(L, 1).getOptions().models);
    return 1;
}

int XrControllers3DBinding::setModels(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    XrControllers3D::Options options = controllers.getOptions();
    options.models = lua::Stack::read<bool>(L, 2);
    controllers.setOptions(options);
    return 0;
}

int XrControllers3DBinding::beams(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrControllers3D>(L, 1).getOptions().beams);
    return 1;
}

int XrControllers3DBinding::setBeams(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    XrControllers3D::Options options = controllers.getOptions();
    options.beams = lua::Stack::read<bool>(L, 2);
    controllers.setOptions(options);
    return 0;
}

int XrControllers3DBinding::rayLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrControllers3D>(L, 1).getOptions().rayLength);
    return 1;
}

int XrControllers3DBinding::setRayLength(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    XrControllers3D::Options options = controllers.getOptions();
    options.rayLength = lua::Stack::read<float>(L, 2);
    controllers.setOptions(options);
    return 0;
}

void XrControllers3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<XrControllers3D>(L)
        .function("update", &lua::Binding::native<&update>)
        .property("rays", &lua::Binding::native<&rays>)
        .property("models", &lua::Binding::native<&models>, &lua::Binding::native<&setModels>)
        .property("beams", &lua::Binding::native<&beams>, &lua::Binding::native<&setBeams>)
        .property("rayLength", &lua::Binding::native<&rayLength>, &lua::Binding::native<&setRayLength>)
        .meta("__eq", &lua::Userdata::equal<XrControllers3D>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
