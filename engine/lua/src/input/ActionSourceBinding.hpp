#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::input {

// Installs the `ActionSource` class of `haylen.input`, a source of an app action that `input.addActionSource` added for a system with bindings of its own.
class ActionSourceBinding final {
  public:
    // A source that Lua holds to set what it reads and to remove it.
    struct Source {
        std::uint64_t id = 0;
        std::string action;
        std::vector<std::string> layouts{};
    };

    static void install(lua_State* L);

    // Adds a source with `input.addActionSource(action, layouts, {owner})` and returns it.
    static int add(lua_State* L);

  private:
    static int update(lua_State* L);
    static int remove(lua_State* L);
    static int action(lua_State* L);
    static int layouts(lua_State* L);
    static int removed(lua_State* L);
};

} // namespace haylen::lua::input

namespace haylen::lua {

template <> struct Type<lua::input::ActionSourceBinding::Source> {
    static constexpr const char* kName = "haylen.ActionSource";
    using Storage = lua::input::ActionSourceBinding::Source;
};

} // namespace haylen::lua
