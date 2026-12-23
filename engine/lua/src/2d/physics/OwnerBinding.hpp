#pragma once

#include <lua.hpp>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>

#include "2d/physics/ScriptedOwner.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics2d {

// What every helper that `world:addX` makes in a 2D world shares: the world keeps it until its `destroy`, the end of the body it depends on or the end of the world.
template <typename Owner> class OwnerBinding final {
  public:
    // Ties the new helper at the top of the stack to the world object at index 1, which keeps it, until the body with the id ends for a helper that depends on one.
    static void keep(lua_State* L, std::optional<std::uint64_t> body = std::nullopt) {
        lua_pushvalue(L, 1);
        lua_setiuservalue(L, -2, 1);
        lua::KeptObjects::keep(L, 1, -1, body);
    }

    // Returns the helper at index 1, and raises `The <name> was destroyed.` once it ended.
    [[nodiscard]] static Owner& check(lua_State* L, const char* name) {
        ScriptedOwner<Owner>& scripted = lua::Userdata::check<ScriptedOwner<Owner>>(L, 1);
        if (!scripted.isValid()) {
            throw std::runtime_error("The " + std::string(name) + " was destroyed.");
        }

        return *scripted.object;
    }

    // Ends the helper at once, and its world lets go of it. Ending an ended helper does nothing.
    static int destroy(lua_State* L) {
        std::optional<Owner>& object = lua::Userdata::check<ScriptedOwner<Owner>>(L, 1).object;
        if constexpr (requires { object->destroy(); }) {
            object->destroy();
        } else {
            object.reset();
        }

        lua_getiuservalue(L, 1, 1);
        lua::KeptObjects::release(L, -1, 1);
        return 0;
    }

    static int isValid(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<ScriptedOwner<Owner>>(L, 1).isValid());
        return 1;
    }
};

} // namespace haylen::lua::physics2d
