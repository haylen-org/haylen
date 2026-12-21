#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/net/CommandHistory.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::CommandHistory> {
    static constexpr const char* kName = "haylen.CommandHistory";
    using Storage = haylen::net::CommandHistory;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `CommandHistory` class, the commands of the players of a match by step, whose commands are the bytes of strings and whose players count from 1.
class CommandHistoryBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newCommandHistory` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kOptions{"players", "steps", "commandSize"};

    [[nodiscard]] static std::size_t readPlayer(lua_State* L, int index);
    static int newCommandHistory(lua_State* L);
    static int add(lua_State* L);
    static int get(lua_State* L);
    static int takeMismatch(lua_State* L);
    static int getUnconfirmedStep(lua_State* L);
    static int getFirstStep(lua_State* L);
    static int getPlayers(lua_State* L);
};

} // namespace haylen::lua::net
