#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/lighting/TimeOfDay3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lighting3d::TimeOfDay3D> {
    static constexpr const char* kName = "haylen.TimeOfDay3D";
    using Storage = haylen::lighting3d::TimeOfDay3D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting3d {

// Installs the `TimeOfDay3D` class of `haylen.lighting3d`, a moment of a day at a place of a planet, whose properties are its options and the directions of its sun, its moon and its stars.
class TimeOfDay3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a moment with `timeOfDay([options])`, whose options are the properties that it takes.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"hour", "day", "latitude", "north", "moonAge"};

    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
    template <auto Getter> static int read(lua_State* L);
};

} // namespace haylen::lua::lighting3d
