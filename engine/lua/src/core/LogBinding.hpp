#pragma once

#include <array>
#include <string>
#include <string_view>

#include "haylen/core/Log.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.log`, which writes lines to the log of the engine at a level, reads and sets the current level and adds sinks that hear the lines of the log once in each frame.
class LogBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kSinkFields{"owner", "level"};

    [[nodiscard]] static std::string joinArguments(lua_State* L);
    static int addSink(lua_State* L);
    template <haylen::core::Log::Level Level> static int logMessage(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
