#pragma once

#include <lua.hpp>

#include <string>

namespace haylen::lua::nodes {

// How the method `on` of a component and the hooks of a component type of Lua hear the events of the types of the engine with the values that scripts work with, such as nodes instead of their keys: for each of those types a function that takes the component and returns the object whose method `on` hears its events, such as `physics3d.bodyEvents` for `body3d`, which its binding adds as it installs.
class ComponentEvents final {
  public:
    static void add(lua_State* L, const char* typeName, lua_CFunction source);

    // Pushes the object of the events of the component at the index and returns `true`, or pushes nothing and returns `false` for a type without a function.
    [[nodiscard]] static bool push(lua_State* L, int component, const std::string& typeName);

  private:
    // The table of the registry that holds the functions by the names of their types.
    static constexpr const char* kSources = "haylen.componentEvents";
};

} // namespace haylen::lua::nodes
