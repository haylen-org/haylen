#include "3d/lighting/Environment3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>

#include "3d/lighting/Fog3DBinding.hpp"
#include "3d/lighting/LightHarmonics3DBinding.hpp"
#include "3d/lighting/LightProbes3DBinding.hpp"
#include "3d/lighting/LightProfile3DBinding.hpp"
#include "3d/lighting/TimeOfDay3DBinding.hpp"
#include "graphics/ShaderValueBinding.hpp"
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
        lua_getfield(L, 1, "gradient");
        if (!lua_isnil(L, -1)) {
            options.gradient = readGradient(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "atmosphere");
        if (!lua_isnil(L, -1)) {
            options.atmosphere = readAtmosphere(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "clouds");
        if (!lua_isnil(L, -1)) {
            options.clouds = readClouds(L, lua_gettop(L));
        }
        lua_pop(L, 1);
        if (fields.push("shader")) {
            options.shader = lua::Stack::read<haylen::graphics::Shader>(L, -1);
            lua_pop(L, 1);
        }
        if (fields.push("values")) {
            readValues(L, lua_gettop(L), options);
            lua_pop(L, 1);
        }
        fields.read("lightInterval", options.lightInterval);
        fields.read("starIntensity", options.starIntensity);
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

void Environment3DBinding::readValues(lua_State* L, int index, Environment3D::Options& options) {
    luaL_checktype(L, index, LUA_TTABLE);
    if (!options.shader.isValid()) {
        throw std::runtime_error("The \"values\" of an environment belong to its sky shader. Give it one with the option \"shader\".");
    }

    lua::graphics::ShaderValueBinding::readValues(L, index, options.shader, options.values, std::span<const std::string_view>());
}

int Environment3DBinding::getShader(lua_State* L) {
    const haylen::graphics::Shader& shader = lua::Userdata::check<Environment3D>(L, 1).getOptions().shader;
    if (!shader.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, shader);
    return 1;
}

// Another shader starts without values, since the ones that the environment holds were set for the uniforms of the shader before it.
int Environment3DBinding::setShader(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    const haylen::graphics::Shader shader = lua_isnil(L, 3) ? haylen::graphics::Shader() : lua::Stack::read<haylen::graphics::Shader>(L, 3);
    if (shader != options.shader) {
        options.shader = shader;
        options.values = {};
    }

    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getValue(lua_State* L) {
    const Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    lua::graphics::ShaderValueBinding::push(L, environment.requireShader(), environment.getOptions().values, lua::Stack::read<std::string_view>(L, 2));
    return 1;
}

int Environment3DBinding::setValue(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, 3, environment.requireShader(), name);
    if (value.texture) {
        environment.setTexture(name, value.image);
    } else {
        environment.set(name, value.numbers);
    }

    return 0;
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

int Environment3DBinding::getGradient(lua_State* L) {
    pushGradient(L, lua::Userdata::check<Environment3D>(L, 1).getOptions().gradient);
    return 1;
}

// A table sets the gradient with the defaults for what it leaves out, and `nil` takes every default back.
int Environment3DBinding::setGradient(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.gradient = lua_isnil(L, 3) ? Environment3D::Gradient{} : readGradient(L, 3);
    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getAtmosphere(lua_State* L) {
    pushAtmosphere(L, lua::Userdata::check<Environment3D>(L, 1).getOptions().atmosphere);
    return 1;
}

// A table sets the atmosphere with the defaults for what it leaves out, and `nil` takes every default back.
int Environment3DBinding::setAtmosphere(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.atmosphere = lua_isnil(L, 3) ? Environment3D::Atmosphere{} : readAtmosphere(L, 3);
    environment.setOptions(options);
    return 0;
}

int Environment3DBinding::getClouds(lua_State* L) {
    const Environment3D::Options options = lua::Userdata::check<Environment3D>(L, 1).getOptions();
    lua_Integer count = 0;
    for (const std::optional<Environment3D::CloudLayer>& layer : options.clouds) {
        if (!layer) {
            continue;
        }

        if (count == 0) {
            lua_createtable(L, static_cast<int>(options.clouds.size()), 0);
        }

        lua_createtable(L, 0, static_cast<int>(kCloudFields.size()));
        lua::Stack::push(L, layer->coverage);
        lua_setfield(L, -2, "coverage");
        lua::Stack::push(L, layer->density);
        lua_setfield(L, -2, "density");
        lua::Stack::push(L, layer->height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, layer->size);
        lua_setfield(L, -2, "size");
        lua::Stack::push(L, layer->wind);
        lua_setfield(L, -2, "wind");
        lua::Stack::push(L, layer->color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, layer->shadow);
        lua_setfield(L, -2, "shadow");
        lua::Stack::push(L, layer->thickness);
        lua_setfield(L, -2, "thickness");
        lua::Stack::push(L, layer->erosion);
        lua_setfield(L, -2, "erosion");
        ++count;
        lua_rawseti(L, -2, count);
    }

    if (count == 0) {
        lua_pushnil(L);
    }
    return 1;
}

int Environment3DBinding::setClouds(lua_State* L) {
    Environment3D& environment = lua::Userdata::check<Environment3D>(L, 1);
    Environment3D::Options options = environment.getOptions();
    options.clouds = {};
    if (!lua_isnil(L, 3)) {
        options.clouds = readClouds(L, 3);
    }
    environment.setOptions(options);
    return 0;
}

std::array<std::optional<Environment3D::CloudLayer>, Environment3D::kMaxCloudLayers> Environment3DBinding::readClouds(lua_State* L, int index) {
    std::array<std::optional<Environment3D::CloudLayer>, Environment3D::kMaxCloudLayers> layers;
    if (!lua_istable(L, index) || lua_rawlen(L, index) == 0 || lua_rawlen(L, index) > layers.size()) {
        throw std::runtime_error(kCloudsList);
    }

    for (std::size_t place = 0; place < lua_rawlen(L, index); ++place) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(place + 1));
        if (!lua_istable(L, -1)) {
            throw std::runtime_error(kCloudsList);
        }

        const lua::Options fields(L, lua_gettop(L), {kCloudFields});
        Environment3D::CloudLayer& layer = layers[place].emplace(Environment3D::CloudLayer{});
        fields.read("coverage", layer.coverage);
        fields.read("density", layer.density);
        fields.read("height", layer.height);
        fields.read("size", layer.size);
        fields.read("wind", layer.wind);
        fields.read("color", layer.color);
        fields.read("shadow", layer.shadow);
        fields.read("thickness", layer.thickness);
        fields.read("erosion", layer.erosion);
        lua_pop(L, 1);
    }
    return layers;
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

void Environment3DBinding::pushGradient(lua_State* L, const Environment3D::Gradient& gradient) {
    lua_createtable(L, 0, static_cast<int>(kGradientFields.size()));
    lua::Stack::push(L, gradient.zenithColor);
    lua_setfield(L, -2, "zenithColor");
    lua::Stack::push(L, gradient.horizonColor);
    lua_setfield(L, -2, "horizonColor");
    lua::Stack::push(L, gradient.groundColor);
    lua_setfield(L, -2, "groundColor");
}

void Environment3DBinding::pushAtmosphere(lua_State* L, const Environment3D::Atmosphere& atmosphere) {
    lua_createtable(L, 0, static_cast<int>(kAtmosphereFields.size()));
    lua::Stack::push(L, atmosphere.airDensity);
    lua_setfield(L, -2, "airDensity");
    lua::Stack::push(L, atmosphere.hazeDensity);
    lua_setfield(L, -2, "hazeDensity");
    lua::Stack::push(L, atmosphere.ozoneDensity);
    lua_setfield(L, -2, "ozoneDensity");
    lua::Stack::push(L, atmosphere.airScattering);
    lua_setfield(L, -2, "airScattering");
    lua::Stack::push(L, atmosphere.airHeight);
    lua_setfield(L, -2, "airHeight");
    lua::Stack::push(L, atmosphere.hazeScattering);
    lua_setfield(L, -2, "hazeScattering");
    lua::Stack::push(L, atmosphere.hazeAbsorption);
    lua_setfield(L, -2, "hazeAbsorption");
    lua::Stack::push(L, atmosphere.hazeHeight);
    lua_setfield(L, -2, "hazeHeight");
    lua::Stack::push(L, atmosphere.hazeAnisotropy);
    lua_setfield(L, -2, "hazeAnisotropy");
    lua::Stack::push(L, atmosphere.ozoneAbsorption);
    lua_setfield(L, -2, "ozoneAbsorption");
    lua::Stack::push(L, atmosphere.groundColor);
    lua_setfield(L, -2, "groundColor");
    lua::Stack::push(L, atmosphere.planetRadius);
    lua_setfield(L, -2, "planetRadius");
    lua::Stack::push(L, atmosphere.thickness);
    lua_setfield(L, -2, "thickness");
    lua::Stack::push(L, atmosphere.seaLevel);
    lua_setfield(L, -2, "seaLevel");
    lua::Stack::push(L, atmosphere.dimsLights);
    lua_setfield(L, -2, "dimsLights");
    lua::Stack::push(L, atmosphere.moonPhases);
    lua_setfield(L, -2, "moonPhases");
    lua::Stack::push(L, atmosphere.aerialPerspective);
    lua_setfield(L, -2, "aerialPerspective");
}

void Environment3DBinding::pushBackground(lua_State* L, const Environment3D::Background& background) {
    lua_createtable(L, 0, static_cast<int>(kBackgroundFields.size()));
    lua::Stack::push(L, background.blur);
    lua_setfield(L, -2, "blur");
    lua::Stack::push(L, background.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, background.rotation);
    lua_setfield(L, -2, "rotation");
    if (!background.ground) {
        return;
    }

    lua_createtable(L, 0, static_cast<int>(kGroundFields.size()));
    lua::Stack::push(L, background.ground->center);
    lua_setfield(L, -2, "center");
    lua::Stack::push(L, background.ground->radius);
    lua_setfield(L, -2, "radius");
    lua::Stack::push(L, background.ground->height);
    lua_setfield(L, -2, "height");
    lua_setfield(L, -2, "ground");
}

Environment3D::Gradient Environment3DBinding::readGradient(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kGradientFields});
    Environment3D::Gradient gradient;
    fields.read("zenithColor", gradient.zenithColor);
    fields.read("horizonColor", gradient.horizonColor);
    fields.read("groundColor", gradient.groundColor);
    return gradient;
}

Environment3D::Atmosphere Environment3DBinding::readAtmosphere(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kAtmosphereFields});
    Environment3D::Atmosphere atmosphere;
    fields.read("airDensity", atmosphere.airDensity);
    fields.read("hazeDensity", atmosphere.hazeDensity);
    fields.read("ozoneDensity", atmosphere.ozoneDensity);
    fields.read("airScattering", atmosphere.airScattering);
    fields.read("airHeight", atmosphere.airHeight);
    fields.read("hazeScattering", atmosphere.hazeScattering);
    fields.read("hazeAbsorption", atmosphere.hazeAbsorption);
    fields.read("hazeHeight", atmosphere.hazeHeight);
    fields.read("hazeAnisotropy", atmosphere.hazeAnisotropy);
    fields.read("ozoneAbsorption", atmosphere.ozoneAbsorption);
    fields.read("groundColor", atmosphere.groundColor);
    fields.read("planetRadius", atmosphere.planetRadius);
    fields.read("thickness", atmosphere.thickness);
    fields.read("seaLevel", atmosphere.seaLevel);
    fields.read("dimsLights", atmosphere.dimsLights);
    fields.read("moonPhases", atmosphere.moonPhases);
    fields.read("aerialPerspective", atmosphere.aerialPerspective);
    return atmosphere;
}

Environment3D::Background Environment3DBinding::readBackground(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kBackgroundFields});
    Environment3D::Background background;
    fields.read("blur", background.blur);
    fields.read("intensity", background.intensity);
    fields.read("rotation", background.rotation);
    if (fields.push("ground")) {
        luaL_checktype(L, -1, LUA_TTABLE);
        const lua::Options place(L, lua_gettop(L), {kGroundFields});
        Environment3D::Ground& ground = background.ground.emplace(Environment3D::Ground{});
        place.read("center", ground.center);
        place.read("radius", ground.radius);
        place.read("height", ground.height);
        lua_pop(L, 1);
    }

    return background;
}

void Environment3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Environment3D>(L).property("sky", &lua::Binding::native<&getOption<&Environment3D::Options::sky>>, &lua::Binding::native<&setOption<&Environment3D::Options::sky>>).property("color", &lua::Binding::native<&getOption<&Environment3D::Options::color>>, &lua::Binding::native<&setOption<&Environment3D::Options::color>>).property("texture", &lua::Binding::native<&getTexture>, &lua::Binding::native<&setTexture>).property("faces", &lua::Binding::native<&getFaces>, &lua::Binding::native<&setFaces>).property("gradient", &lua::Binding::native<&getGradient>, &lua::Binding::native<&setGradient>).property("atmosphere", &lua::Binding::native<&getAtmosphere>, &lua::Binding::native<&setAtmosphere>).property("clouds", &lua::Binding::native<&getClouds>, &lua::Binding::native<&setClouds>).property("shader", &lua::Binding::native<&getShader>, &lua::Binding::native<&setShader>).property("lightInterval", &lua::Binding::native<&getOption<&Environment3D::Options::lightInterval>>, &lua::Binding::native<&setOption<&Environment3D::Options::lightInterval>>).function("set", &lua::Binding::native<&setValue>).function("get", &lua::Binding::native<&getValue>).named(&lua::Binding::native<&getValue>, &lua::Binding::native<&setValue>).property("starIntensity", &lua::Binding::native<&getOption<&Environment3D::Options::starIntensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::starIntensity>>).property("intensity", &lua::Binding::native<&getOption<&Environment3D::Options::intensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::intensity>>).property("rotation", &lua::Binding::native<&getOption<&Environment3D::Options::rotation>>, &lua::Binding::native<&setOption<&Environment3D::Options::rotation>>).property("ambient", &lua::Binding::native<&getOption<&Environment3D::Options::ambient>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambient>>).property("ambientColor", &lua::Binding::native<&getOption<&Environment3D::Options::ambientColor>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambientColor>>).property("groundColor", &lua::Binding::native<&getOption<&Environment3D::Options::groundColor>>, &lua::Binding::native<&setOption<&Environment3D::Options::groundColor>>).property("ambientHarmonics", &lua::Binding::native<&getAmbientHarmonics>, &lua::Binding::native<&setAmbientHarmonics>).property("ambientIntensity", &lua::Binding::native<&getOption<&Environment3D::Options::ambientIntensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::ambientIntensity>>).property("reflectionIntensity", &lua::Binding::native<&getOption<&Environment3D::Options::reflectionIntensity>>, &lua::Binding::native<&setOption<&Environment3D::Options::reflectionIntensity>>).property("background", &lua::Binding::native<&getBackground>, &lua::Binding::native<&setBackground>).property("resolution", &lua::Binding::native<&getOption<&Environment3D::Options::resolution>>, &lua::Binding::native<&setOption<&Environment3D::Options::resolution>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Environment3D>>).install();

    lua::Binding::preload(L, "haylen.lighting3d", &lua::Binding::native<&open>);
}

int Environment3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newEnvironment", &lua::Binding::native<&create>},
        {"newFog", &lua::Binding::native<&Fog3DBinding::create>},
        {"newLightHarmonics", &lua::Binding::native<&LightHarmonics3DBinding::create>},
        {"newLightProbes", &lua::Binding::native<&LightProbes3DBinding::create>},
        {"newLightProfile", &lua::Binding::native<&LightProfile3DBinding::create>},
        {"newLightProfileFromSamples", &lua::Binding::native<&LightProfile3DBinding::createFromSamples>},
        {"timeOfDay", &lua::Binding::native<&TimeOfDay3DBinding::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

} // namespace haylen::lua::lighting3d
