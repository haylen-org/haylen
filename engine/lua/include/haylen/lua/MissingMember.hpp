#pragma once

#include <lua.hpp>

#include <initializer_list>
#include <string>

#include "haylen/core/SimilarName.hpp"

namespace haylen::lua {

// Raises the error of a name that a type or a module of Lua does not have, which ends with the closest name that it has.
class MissingMember final {
  public:
    MissingMember() = delete;

    // The subject says what lacks the name, such as `The type "haylen.Vec3" has no member`, the name is the value at `key`, and the names to choose from are the keys of the tables, besides those that `similar` already heard.
    [[noreturn]] static void raise(lua_State* L, const std::string& subject, int key, std::initializer_list<int> tables);
    [[noreturn]] static void raise(lua_State* L, const std::string& subject, int key, std::initializer_list<int> tables, haylen::core::SimilarName similar);

    // Lets the table of the module on the top of the stack refuse the names that it does not have, unless the module answers them itself.
    static void guard(lua_State* L, const char* module);

  private:
    static int refuse(lua_State* L);
};

} // namespace haylen::lua
