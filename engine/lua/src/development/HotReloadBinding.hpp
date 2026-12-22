#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

namespace haylen::lua::development {

// The Lua module `haylen.hotReload`, which every app has: whether the app runs in development, how changed modules apply, values that a module keeps across its reloads, modules that restart the app when they change, and handlers that decide how the files of a folder or an extension reload. Apps that ship use the same calls, which then keep nothing and never reload.
class HotReloadBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kRuleFields{"folder", "extension"};

    static int open(lua_State* L);
    static int active(lua_State* L);
    static int mode(lua_State* L);
    static int keep(lua_State* L);
    static int restartOnChange(lua_State* L);
    static int addHandler(lua_State* L);
};

} // namespace haylen::lua::development
