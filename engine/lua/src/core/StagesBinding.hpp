#pragma once

#include <string_view>

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.stages`, which adds Lua functions to the stages of the frame among the hooks of the plugins of the engine.
class StagesBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::string_view kAddFields[] = {"before", "after", "owner"};

    // The plugin that the hooks of scripts belong to, which the `before` and `after` of other hooks name.
    static constexpr std::string_view kPlugin = "haylen.lua";

    static int add(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
