#include "3d/graphics/Graphics3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <string_view>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"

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

int Graphics3DBinding::render(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    const haylen::graphics3d::Renderer3D::ViewOptions options = readViewOptions(L, 3);
    lua::Runtime::getEngine(L).getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer().render(world, camera, options);
    return 0;
}

int Graphics3DBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"newCamera", &lua::Binding::native<&Camera3DBinding::create>}, {"newMaterial", &lua::Binding::native<&Material3DBinding::create>}, {"newMesh", &lua::Binding::native<&Mesh3DBinding::create>}, {"newRenderWorld", &lua::Binding::native<&RenderWorld3DBinding::create>}, {"render", &lua::Binding::native<&render>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void Graphics3DBinding::install(lua_State* L) {
    Camera3DBinding::install(L);
    Material3DBinding::install(L);
    Mesh3DBinding::install(L);
    RenderWorld3DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics3d", &open);
}

} // namespace haylen::lua::graphics3d
