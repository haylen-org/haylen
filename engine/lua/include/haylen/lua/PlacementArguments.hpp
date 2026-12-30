#pragma once

#include <lua.hpp>

#include <span>
#include <string_view>

namespace haylen::lua {

// Guards the calls that build a transform from a position and from parts, such as a rotation and a scale, that are arguments of their own.
class PlacementArguments final {
  public:
    PlacementArguments() = delete;

    // Throws when the position at `index` is a table that holds one of `parts` while the call gives none of the arguments after it, since a vector reads its components alone and the part would be lost in silence.
    // The text `call` shows the call with the names of its arguments.
    static void check(lua_State* L, int index, std::span<const std::string_view> parts, std::string_view call);
};

} // namespace haylen::lua
