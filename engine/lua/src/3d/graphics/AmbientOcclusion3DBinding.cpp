#include "3d/graphics/AmbientOcclusion3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::AmbientOcclusion3D;

int AmbientOcclusion3DBinding::create(lua_State* L) {
    AmbientOcclusion3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "intensity", options.intensity);
        lua::Table::readField(L, 1, "bias", options.bias);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<AmbientOcclusion3D>(L, std::make_shared<AmbientOcclusion3D>(engine.getGraphics(), engine.getJobs(), options));
    return 1;
}

template <auto Field> int AmbientOcclusion3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AmbientOcclusion3D>(L, 1).getOptions().*Field);
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int AmbientOcclusion3DBinding::setOption(lua_State* L) {
    AmbientOcclusion3D& occlusion = lua::Userdata::check<AmbientOcclusion3D>(L, 1);
    AmbientOcclusion3D::Options options = occlusion.getOptions();
    options.*Field = lua::Stack::read<float>(L, 3);
    occlusion.setOptions(options);
    return 0;
}

void AmbientOcclusion3DBinding::install(lua_State* L) {
    lua::ClassBuilder<AmbientOcclusion3D>(L).property("radius", &lua::Binding::native<&getOption<&AmbientOcclusion3D::Options::radius>>, &lua::Binding::native<&setOption<&AmbientOcclusion3D::Options::radius>>).property("intensity", &lua::Binding::native<&getOption<&AmbientOcclusion3D::Options::intensity>>, &lua::Binding::native<&setOption<&AmbientOcclusion3D::Options::intensity>>).property("bias", &lua::Binding::native<&getOption<&AmbientOcclusion3D::Options::bias>>, &lua::Binding::native<&setOption<&AmbientOcclusion3D::Options::bias>>).meta("__eq", &lua::Userdata::equal<AmbientOcclusion3D>).install();
}

} // namespace haylen::lua::graphics3d
