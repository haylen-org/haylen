#pragma once

#include <lua.hpp>

#include <cstdint>

namespace haylen::lua::physics {

// The Lua values of the bodies of one physics world of either dimension, one for each body by the serial that its world gives it, so a script finds what it keeps in a table under a body with the body of a hit or of an event. The table of the values holds them weakly, so a value that no script keeps goes with the collector, and a body that takes the slot and the id of one that went never gets its value.
class BodyValues final {
  public:
    // Adds the table of the values to the state of a world on top of the stack.
    static void addTo(lua_State* L);

    // Pushes the value of the body of the serial in the world at the index and returns true, or pushes nothing while it has none.
    [[nodiscard]] static bool push(lua_State* L, int world, std::uint64_t serial);

    // Keeps the value on top of the stack as the one of the body of the serial.
    static void keep(lua_State* L, int world, std::uint64_t serial);

  private:
    static constexpr const char* kField = "bodies";
};

} // namespace haylen::lua::physics
