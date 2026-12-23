#pragma once

#include <lua.hpp>

#include <cstdint>
#include <optional>

namespace haylen::lua {

// The objects that a Lua object keeps alive until they end, such as the helpers and the senses that act on a physics world of either dimension, so each one acts while the app keeps no handle of it. The keeper holds them in its user value, so the collector still frees the keeper and all it keeps together. An object may depend on a part of its keeper that a number names, such as a body of a world by its id, and ends with that part.
class KeptObjects final {
  public:
    // The keeper at the index holds the object at the other index until `release`, `endPart` or `take` lets go of it.
    static void keep(lua_State* L, int keeper, int object, std::optional<std::uint64_t> part = std::nullopt);

    // Lets go of the object, or does nothing for one that the keeper does not hold.
    static void release(lua_State* L, int keeper, int object);

    // Lets go of every object that depends on the part and calls its method `destroy`.
    static void endPart(lua_State* L, int keeper, std::uint64_t part);

    // Lets go of every object at once and pushes the value that still holds them, so they live until the caller pops it.
    static void take(lua_State* L, int keeper);

  private:
    static constexpr const char* kField = "helpers";
};

} // namespace haylen::lua
