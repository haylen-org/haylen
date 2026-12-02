#include "3d/graphics/Graphics3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "3d/graphics/AmbientOcclusion3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

haylen::graphics3d::Renderer3D::ViewOptions Graphics3DBinding::readViewOptions(lua_State* L, int index) {
    haylen::graphics3d::Renderer3D::ViewOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kViewFields, {}, [L, &options](std::string_view key) {
        lua::Table::readValue(L, key, options.order);
    });
    // clang-format on
    return options;
}

int Graphics3DBinding::colorFormat(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer().getColorFormat());
    return 1;
}

int Graphics3DBinding::render(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    const haylen::graphics3d::Renderer3D::ViewOptions options = readViewOptions(L, 3);
    lua::Runtime::getEngine(L).getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer().render(world, camera, options);
    return 0;
}

int Graphics3DBinding::addEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    const std::shared_ptr<haylen::graphics3d::AmbientOcclusion3D>& effect = lua::Userdata::checkShared<haylen::graphics3d::AmbientOcclusion3D>(L, 2);
    int owner = 0;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kEffectFields});
        if (lua_getfield(L, 3, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        } else {
            lua_pop(L, 1);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer();
    haylen::core::Connection connection = renderer.addEffect(std::move(name), effect, lifetime);
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    return 1;
}

int Graphics3DBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"addEffect", &lua::Binding::native<&addEffect>}, {"colorFormat", &lua::Binding::native<&colorFormat>}, {"newAmbientOcclusion", &lua::Binding::native<&AmbientOcclusion3DBinding::create>}, {"newCamera", &lua::Binding::native<&Camera3DBinding::create>}, {"newMaterial", &lua::Binding::native<&Material3DBinding::create>}, {"newMesh", &lua::Binding::native<&Mesh3DBinding::create>}, {"newRenderWorld", &lua::Binding::native<&RenderWorld3DBinding::create>}, {"render", &lua::Binding::native<&render>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void Graphics3DBinding::install(lua_State* L) {
    AmbientOcclusion3DBinding::install(L);
    Camera3DBinding::install(L);
    Material3DBinding::install(L);
    Mesh3DBinding::install(L);
    RenderWorld3DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics3d", &open);
}

} // namespace haylen::lua::graphics3d
