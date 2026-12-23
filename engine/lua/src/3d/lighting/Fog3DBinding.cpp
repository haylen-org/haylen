#include "3d/lighting/Fog3DBinding.hpp"

#include <lua.hpp>

#include <type_traits>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::lighting3d {

using haylen::lighting3d::Fog3D;

int Fog3DBinding::create(lua_State* L) {
    Fog3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("falloff", options.falloff);
        fields.read("color", options.color);
        fields.read("intensity", options.intensity);
        fields.read("environment", options.environment);
        fields.read("density", options.density);
        fields.read("height", options.height);
        fields.read("heightFalloff", options.heightFalloff);
        fields.read("startDistance", options.startDistance);
        fields.read("endDistance", options.endDistance);
        fields.read("maxOpacity", options.maxOpacity);
        fields.read("backgroundOpacity", options.backgroundOpacity);
        fields.read("scattering", options.scattering);
        fields.read("anisotropy", options.anisotropy);
        fields.read("volumetric", options.volumetric);
        fields.read("volumetricDistance", options.volumetricDistance);
    }

    lua::Userdata::emplace<Fog3D>(L, Fog3D::create(options));
    return 1;
}

template <auto Field> int Fog3DBinding::getOption(lua_State* L) {
    const Fog3D::Options& options = lua::Userdata::check<Fog3D>(L, 1).getOptions();
    lua::Stack::push(L, options.*Field);
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int Fog3DBinding::setOption(lua_State* L) {
    Fog3D& fog = lua::Userdata::check<Fog3D>(L, 1);
    Fog3D::Options options = fog.getOptions();
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    fog.setOptions(options);
    return 0;
}

void Fog3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Fog3D>(L).property("falloff", &lua::Binding::native<&getOption<&Fog3D::Options::falloff>>, &lua::Binding::native<&setOption<&Fog3D::Options::falloff>>).property("color", &lua::Binding::native<&getOption<&Fog3D::Options::color>>, &lua::Binding::native<&setOption<&Fog3D::Options::color>>).property("intensity", &lua::Binding::native<&getOption<&Fog3D::Options::intensity>>, &lua::Binding::native<&setOption<&Fog3D::Options::intensity>>).property("environment", &lua::Binding::native<&getOption<&Fog3D::Options::environment>>, &lua::Binding::native<&setOption<&Fog3D::Options::environment>>).property("density", &lua::Binding::native<&getOption<&Fog3D::Options::density>>, &lua::Binding::native<&setOption<&Fog3D::Options::density>>).property("height", &lua::Binding::native<&getOption<&Fog3D::Options::height>>, &lua::Binding::native<&setOption<&Fog3D::Options::height>>).property("heightFalloff", &lua::Binding::native<&getOption<&Fog3D::Options::heightFalloff>>, &lua::Binding::native<&setOption<&Fog3D::Options::heightFalloff>>).property("startDistance", &lua::Binding::native<&getOption<&Fog3D::Options::startDistance>>, &lua::Binding::native<&setOption<&Fog3D::Options::startDistance>>).property("endDistance", &lua::Binding::native<&getOption<&Fog3D::Options::endDistance>>, &lua::Binding::native<&setOption<&Fog3D::Options::endDistance>>).property("maxOpacity", &lua::Binding::native<&getOption<&Fog3D::Options::maxOpacity>>, &lua::Binding::native<&setOption<&Fog3D::Options::maxOpacity>>).property("backgroundOpacity", &lua::Binding::native<&getOption<&Fog3D::Options::backgroundOpacity>>, &lua::Binding::native<&setOption<&Fog3D::Options::backgroundOpacity>>).property("scattering", &lua::Binding::native<&getOption<&Fog3D::Options::scattering>>, &lua::Binding::native<&setOption<&Fog3D::Options::scattering>>).property("anisotropy", &lua::Binding::native<&getOption<&Fog3D::Options::anisotropy>>, &lua::Binding::native<&setOption<&Fog3D::Options::anisotropy>>).property("volumetric", &lua::Binding::native<&getOption<&Fog3D::Options::volumetric>>, &lua::Binding::native<&setOption<&Fog3D::Options::volumetric>>).property("volumetricDistance", &lua::Binding::native<&getOption<&Fog3D::Options::volumetricDistance>>, &lua::Binding::native<&setOption<&Fog3D::Options::volumetricDistance>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Fog3D>>).install();
}

} // namespace haylen::lua::lighting3d
