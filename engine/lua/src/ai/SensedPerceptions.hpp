#pragma once

#include <lua.hpp>

#include <cstddef>

#include "ai/PerceptionBinding.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::ai {

// The Lua perceptions that the senses of a physics world of either dimension publish into, in the user value of the Lua object of those senses. The senses keep a perception through their own user values, and a perception whose last sense ended stays until the listeners of its next update heard it lose its targets.
class SensedPerceptions final {
  public:
    // Adds the perception at the index to the ones of the senses object.
    static void add(lua_State* L, int senses, int perception);

    // Keeps the perception at the index, whose sense ended, until the next `dispatch`.
    static void hold(lua_State* L, int senses, int perception);

    // Calls the listeners of the events of every perception that the senses updated last. A listener may step the world, which updates other perceptions, or end it, which ends the senses, so the loop reads them by index while there are as many and stops once the senses ended under it.
    template <typename Senses> static void dispatch(lua_State* L, int senses, const Senses& source) {
        const int base = lua_gettop(L);
        const int owner = lua_absindex(L, senses);
        lua::Userdata::pushField(L, owner, kEnded);
        if (!lua_isnil(L, -1)) {
            lua_pushnil(L);
            lua::Userdata::setField(L, owner, kEnded, -1);
        }

        lua::Userdata::pushField(L, owner, kPerceptions);
        const int perceptions = lua_gettop(L);
        const bool live = source.isValid();
        const std::size_t count = lua_istable(L, perceptions) ? source.getPerceptions().size() : 0;
        for (std::size_t index = 0; index < count && index < source.getPerceptions().size() && source.isValid() == live; ++index) {
            if (lua_rawgetp(L, perceptions, source.getPerceptions()[index]) != LUA_TNIL) {
                PerceptionBinding::dispatch(L, -1);
            }
            lua_settop(L, perceptions);
        }

        lua_settop(L, base);
    }

  private:
    // The perceptions by their address, held weakly, so a perception goes with its last sense.
    static constexpr const char* kPerceptions = "perceptions";
    static constexpr const char* kEnded = "ended";
};

} // namespace haylen::lua::ai
