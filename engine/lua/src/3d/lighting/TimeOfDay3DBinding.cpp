#include "3d/lighting/TimeOfDay3DBinding.hpp"

#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::lighting3d {

using haylen::lighting3d::TimeOfDay3D;

void TimeOfDay3DBinding::install(lua_State* L) {
    using Options = TimeOfDay3D::Options;
    lua::ClassBuilder<TimeOfDay3D>(L).property("hour", &lua::Binding::native<&getOption<&Options::hour>>, &lua::Binding::native<&setOption<&Options::hour>>).property("day", &lua::Binding::native<&getOption<&Options::day>>, &lua::Binding::native<&setOption<&Options::day>>).property("latitude", &lua::Binding::native<&getOption<&Options::latitude>>, &lua::Binding::native<&setOption<&Options::latitude>>).property("north", &lua::Binding::native<&getOption<&Options::north>>, &lua::Binding::native<&setOption<&Options::north>>).property("moonAge", &lua::Binding::native<&getOption<&Options::moonAge>>, &lua::Binding::native<&setOption<&Options::moonAge>>).property("sunDirection", &lua::Binding::native<&read<&TimeOfDay3D::getSunDirection>>).property("moonDirection", &lua::Binding::native<&read<&TimeOfDay3D::getMoonDirection>>).property("starRotation", &lua::Binding::native<&read<&TimeOfDay3D::getStarRotation>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<TimeOfDay3D>>).install();
}

int TimeOfDay3DBinding::create(lua_State* L) {
    TimeOfDay3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("hour", options.hour);
        fields.read("day", options.day);
        fields.read("latitude", options.latitude);
        fields.read("north", options.north);
        fields.read("moonAge", options.moonAge);
    }

    lua::Userdata::emplace<TimeOfDay3D>(L, TimeOfDay3D(options));
    return 1;
}

template <auto Field> int TimeOfDay3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TimeOfDay3D>(L, 1).getOptions().*Field);
    return 1;
}

template <auto Field> int TimeOfDay3DBinding::setOption(lua_State* L) {
    TimeOfDay3D& time = lua::Userdata::check<TimeOfDay3D>(L, 1);
    TimeOfDay3D::Options options = time.getOptions();
    options.*Field = lua::Stack::read<float>(L, 3);
    time = TimeOfDay3D(options);
    return 0;
}

template <auto Getter> int TimeOfDay3DBinding::read(lua_State* L) {
    lua::Stack::push(L, (lua::Userdata::check<TimeOfDay3D>(L, 1).*Getter)());
    return 1;
}

} // namespace haylen::lua::lighting3d
