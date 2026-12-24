#include "3d/particles/Effect3DBinding.hpp"

#include <cstddef>

#include "3d/particles/ParticleOptions3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::Effect3D;

void Effect3DBinding::pushTexturePath(lua_State* L, const Effect3D::Files& files) {
    if (files.texture.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, files.texture);
    }
}

int Effect3DBinding::getTexturePath(lua_State* L) {
    pushTexturePath(L, lua::Userdata::check<Effect3D>(L, 1).files);
    return 1;
}

int Effect3DBinding::getConfig(lua_State* L) {
    const Effect3D& effect = lua::Userdata::check<Effect3D>(L, 1);
    if (effect.isComposite()) {
        lua_pushnil(L);
    } else {
        ParticleOptions3D::pushConfig(L, effect.config);
    }

    return 1;
}

int Effect3DBinding::getParts(lua_State* L) {
    const Effect3D& effect = lua::Userdata::check<Effect3D>(L, 1);
    lua_createtable(L, static_cast<int>(effect.parts.size()), 0);
    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const Effect3D::Part& part = effect.parts[index];
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, part.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, part.offset);
        lua_setfield(L, -2, "offset");
        lua::Stack::push(L, part.scale);
        lua_setfield(L, -2, "scale");
        pushTexturePath(L, part.files);
        lua_setfield(L, -2, "texturePath");
        ParticleOptions3D::pushConfig(L, part.config);
        lua_setfield(L, -2, "config");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Effect3DBinding::install(lua_State* L) {
    lua::RegisteredObjects::add<Effect3D>(L);
    // clang-format off
    lua::ClassBuilder<Effect3D>(L)
        .property("composite", &lua::Binding::method<&Effect3D::isComposite>)
        .property("texturePath", &lua::Binding::native<&getTexturePath>)
        .property("config", &lua::Binding::native<&getConfig>)
        .property("parts", &lua::Binding::native<&getParts>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Effect3D>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::particles3d
