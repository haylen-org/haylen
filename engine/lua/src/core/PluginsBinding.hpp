#pragma once

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.plugins`, which lists the plugins of the engine of the app and returns the sections of `haylen.json` that plugins read and the services that plugins publish for scripts.
class PluginsBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int list(lua_State* L);
    static int section(lua_State* L);
    static int service(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
