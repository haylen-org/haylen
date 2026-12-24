#include "3d/particles/ParticleEffect3DBinding.hpp"

#include <cstddef>

#include "3d/particles/ParticleOptions3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::ParticleEffect3D;

void ParticleEffect3DBinding::pushTexturePath(lua_State* L, const ParticleEffect3D::Files& files) {
    if (files.texture.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, files.texture);
    }
}

int ParticleEffect3DBinding::getTexturePath(lua_State* L) {
    pushTexturePath(L, lua::Userdata::check<ParticleEffect3D>(L, 1).files);
    return 1;
}

int ParticleEffect3DBinding::getConfig(lua_State* L) {
    const ParticleEffect3D& effect = lua::Userdata::check<ParticleEffect3D>(L, 1);
    if (effect.isComposite()) {
        lua_pushnil(L);
    } else {
        ParticleOptions3D::pushConfig(L, effect.config);
    }

    return 1;
}

int ParticleEffect3DBinding::getParts(lua_State* L) {
    const ParticleEffect3D& effect = lua::Userdata::check<ParticleEffect3D>(L, 1);
    lua_createtable(L, static_cast<int>(effect.parts.size()), 0);
    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const ParticleEffect3D::Part& part = effect.parts[index];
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

void ParticleEffect3DBinding::install(lua_State* L) {
    lua::RegisteredObjects::add<ParticleEffect3D>(L);
    // clang-format off
    lua::ClassBuilder<ParticleEffect3D>(L)
        .property("composite", &lua::Binding::method<&ParticleEffect3D::isComposite>)
        .property("texturePath", &lua::Binding::native<&getTexturePath>)
        .property("config", &lua::Binding::native<&getConfig>)
        .property("parts", &lua::Binding::native<&getParts>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ParticleEffect3D>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::particles3d
