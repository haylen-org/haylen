#include "3d/lighting/Environment3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <type_traits>

#include "3d/lighting/LightProfile3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::lighting3d {

using haylen::lighting3d::Environment3D;

int Environment3DBinding::create(lua_State* L) {
    Environment3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("sky", options.sky);
        fields.read("color", options.color);
        lua_getfield(L, 1, "texture");
        if (!lua_isnil(L, -1)) {
            options.texture = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "faces");
        if (!lua_isnil(L, -1)) {
            options.faces = readFaces(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "procedural");
        if (!lua_isnil(L, -1)) {
            options.procedural = readProcedural(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        fields.read("intensity", options.intensity);
        fields.read("rotation", options.rotation);
        fields.read("ambient", options.ambient);
        fields.read("ambientColor", options.ambientColor);
        fields.read("groundColor", options.groundColor);
        lua_getfield(L, 1, "ambientHarmonics");
        if (!lua_isnil(L, -1)) {
            options.ambientHarmonics = readHarmonics(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        fields.read("ambientIntensity", options.ambientIntensity);
        fields.read("reflectionIntensity", options.reflectionIntensity);
        lua_getfield(L, 1, "background");
        if (!lua_isnil(L, -1)) {
            options.background = readBackground(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        fields.read("resolution", options.resolution);
    }

    lua::Userdata::emplace<Environment3D>(L, Environment3D::create(options));
    return 1;
}

template <auto Field> int Environment3DBinding::getOption(lua_State* L) {
    const Environment3D::Options& options = lua::Userdata::check<Environment3D>(L, 1).getOptions();
    lua::Stack::push(L, options.*Field);
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int Environment3DBinding::setOption(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getTexture(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<Environment3D>(L, 1).getOptions().texture;
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

int Environment3DBinding::setTexture(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.texture = lua_isnil(L, 3) ? haylen::graphics::Texture() : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getFaces(lua_State* L) {
    const std::array<haylen::graphics::Texture, 6>& faces = lua::Userdata::check<Environment3D>(L, 1).getOptions().faces;
    if (!faces[0].isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, static_cast<int>(faces.size()), 0);
    for (std::size_t index = 0; index < faces.size(); ++index) {
        lua::Stack::push(L, faces[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

int Environment3DBinding::setFaces(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.faces = lua_isnil(L, 3) ? std::array<haylen::graphics::Texture, 6>{} : readFaces(L, 3);
    environment.setOptions(options);
    return 0;
}

std::array<haylen::graphics::Texture, 6> Environment3DBinding::readFaces(lua_State* L, int index) {
    if (!lua_istable(L, index) || lua_rawlen(L, index) != 6) {
        throw std::runtime_error("The faces of an environment need a list of six textures, the faces +X, -X, +Y, -Y, +Z and -Z.");
    }

    std::array<haylen::graphics::Texture, 6> faces;
    for (std::size_t face = 0; face < faces.size(); ++face) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(face + 1));
        faces[face] = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        lua_pop(L, 1);
    }
    return faces;
}

int Environment3DBinding::getAmbientHarmonics(lua_State* L) {
    const std::array<haylen::math::Vec3, 9>& harmonics = lua::Userdata::check<Environment3D>(L, 1).getOptions().ambientHarmonics;
    lua_createtable(L, static_cast<int>(harmonics.size()), 0);
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        lua::Stack::push(L, harmonics[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

int Environment3DBinding::setAmbientHarmonics(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.ambientHarmonics = readHarmonics(L, 3);
    environment.setOptions(options);
    return 0;
}

std::array<haylen::math::Vec3, 9> Environment3DBinding::readHarmonics(lua_State* L, int index) {
    if (!lua_istable(L, index) || lua_rawlen(L, index) != 9) {
        throw std::runtime_error("The ambient harmonics of an environment need a list of nine vectors, one for each harmonic of the first three bands.");
    }

    std::array<haylen::math::Vec3, 9> harmonics;
    for (std::size_t harmonic = 0; harmonic < harmonics.size(); ++harmonic) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(harmonic + 1));
        harmonics[harmonic] = lua::Stack::read<haylen::math::Vec3>(L, -1);
        lua_pop(L, 1);
    }
    return harmonics;
}

int Environment3DBinding::getProcedural(lua_State* L) {
    pushProcedural(L, lua::Userdata::check<Environment3D>(L, 1).getOptions().procedural);
    return 1;
}

// A table sets the procedural sky with the defaults of a procedural sky for what it leaves out, and `nil` takes every default back.
int Environment3DBinding::setProcedural(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.procedural = lua_isnil(L, 3) ? Environment3D::ProceduralSky{} : readProcedural(L, 3);
    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getBackground(lua_State* L) {
    pushBackground(L, lua::Userdata::check<Environment3D>(L, 1).getOptions().background);
    return 1;
}

// A table sets the background with the defaults of a background for what it leaves out, and `nil` takes every default back.
int Environment3DBinding::setBackground(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.background = lua_isnil(L, 3) ? Environment3D::Background{} : readBackground(L, 3);
    environment.setOptions(options);
    return 0;
}

void Environment3DBinding::pushProcedural(lua_State* L, const Environment3D::ProceduralSky& procedural) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, procedural.sunDirection);
    lua_setfield(L, -2, "sunDirection");
    lua::Stack::push(L, procedural.sunRadius);
    lua_setfield(L, -2, "sunRadius");
    lua::Stack::push(L, procedural.sunIntensity);
    lua_setfield(L, -2, "sunIntensity");
    lua::Stack::push(L, procedural.zenithColor);
    lua_setfield(L, -2, "zenithColor");
    lua::Stack::push(L, procedural.horizonColor);
    lua_setfield(L, -2, "horizonColor");
    lua::Stack::push(L, procedural.groundColor);
    lua_setfield(L, -2, "groundColor");
}

void Environment3DBinding::pushBackground(lua_State* L, const Environment3D::Background& background) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, background.blur);
    lua_setfield(L, -2, "blur");
    lua::Stack::push(L, background.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, background.rotation);
    lua_setfield(L, -2, "rotation");
}

Environment3D::ProceduralSky Environment3DBinding::readProcedural(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kProceduralFields});
    Environment3D::ProceduralSky procedural;
    fields.read("sunDirection", procedural.sunDirection);
    fields.read("sunRadius", procedural.sunRadius);
    fields.read("sunIntensity", procedural.sunIntensity);
    fields.read("zenithColor", procedural.zenithColor);
    fields.read("horizonColor", procedural.horizonColor);
    fields.read("groundColor", procedural.groundColor);
    return procedural;
}

Environment3D::Background Environment3DBinding::readBackground(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kBackgroundFields});
    Environment3D::Background background;
    fields.read("blur", background.blur);
    fields.read("intensity", background.intensity);
    fields.read("rotation", background.rotation);
    return background;
}

void Environment3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Environment3D>(L).property("sky", &lua::Binding::native<&getOption<&Environment3D::Options::sky>>, &lua::Binding::native<&setOption<&Environment3D::Options::sky>>).property("color", &lua::Binding::native<&getOption<&Environment3D::Options::color>>, &lua::Binding::native<&setOption<&Environment3D::Options::color>>).property("texture", &lua::Binding::native<&getTexture>, &lua::Binding::native<&setTexture>).property("faces", &lua::Binding::native<&getFaces>, &lua::Binding::native<&setFaces>).property("procedural", &lua::Binding::native<&getProcedural>, &lua::Binding::native<&setProcedural>).property("intensity", &lua::Binding::native<&getOption<&Environment3D::Options::intensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::intensity>>).property("rotation", &lua::Binding::native<&getOption<&Environment3D::Options::rotation>>, &lua::Binding::native<&setOption<&Environment3D::Options::rotation>>).property("ambient", &lua::Binding::native<&getOption<&Environment3D::Options::ambient>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambient>>).property("ambientColor", &lua::Binding::native<&getOption<&Environment3D::Options::ambientColor>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambientColor>>).property("groundColor", &lua::Binding::native<&getOption<&Environment3D::Options::groundColor>>, &lua::Binding::native<&setOption<&Environment3D::Options::groundColor>>).property("ambientHarmonics", &lua::Binding::native<&getAmbientHarmonics>, &lua::Binding::native<&setAmbientHarmonics>).property("ambientIntensity", &lua::Binding::native<&getOption<&Environment3D::Options::ambientIntensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambientIntensity>>).property("reflectionIntensity", &lua::Binding::native<&getOption<&Environment3D::Options::reflectionIntensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::reflectionIntensity>>).property("background", &lua::Binding::native<&getBackground>, &lua::Binding::native<&setBackground>).property("resolution", &lua::Binding::native<&getOption<&Environment3D::Options::resolution>>, &lua::Binding::native<&setOption<&Environment3D::Options::resolution>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Environment3D>>).install();

    lua::Binding::preload(L, "haylen.lighting3d", &lua::Binding::native<&open>);
}

int Environment3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newEnvironment", &lua::Binding::native<&create>},
        {"newLightProfile", &lua::Binding::native<&LightProfile3DBinding::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

} // namespace haylen::lua::lighting3d
