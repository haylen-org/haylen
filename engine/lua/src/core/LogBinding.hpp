#pragma once

#include <string>

#include "haylen/core/Log.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.log`, which writes lines to the log of the engine at a level and reads and sets the current level.
class LogBinding final {
  public:
    static void install(lua_State* L);

  private:
    [[nodiscard]] static std::string joinArguments(lua_State* L);
    template <haylen::core::Log::Level Level> static int logMessage(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
