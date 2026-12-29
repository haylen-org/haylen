#include "core/ScriptedTransition.hpp"

#include <lua.hpp>

#include <stdexcept>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::core {

// An effect that covers the screen at its `switchProgress` exits there, and only an effect that shows both scenes, with a `switchProgress` of 0, chooses where the leaving scenes exit, at the end by default.
ScriptedTransition::ScriptedTransition(lua_State* L, int index) : table(L, index) {
    const int effect = lua_absindex(L, index);
    const lua::Options fields = lua::Options::unchecked(L, effect);
    fields.read("switchProgress", switchProgress);
    if (switchProgress < 0.0F || switchProgress > 1.0F) {
        throw std::invalid_argument("A transition effect needs a \"switchProgress\" between 0 and 1.");
    }

    lua_getfield(L, effect, "exitProgress");
    const bool exitGiven = !lua_isnil(L, -1);
    lua_pop(L, 1);

    if (exitGiven && switchProgress > 0.0F) {
        throw std::invalid_argument("A transition effect that covers the screen at its \"switchProgress\" takes no \"exitProgress\".");
    }

    exitProgress = switchProgress > 0.0F ? switchProgress : 1.0F;
    fields.read("exitProgress", exitProgress);

    if (exitProgress < 0.0F || exitProgress > 1.0F) {
        throw std::invalid_argument("A transition effect needs an \"exitProgress\" between 0 and 1.");
    }

    const bool drawable = lua_getfield(L, effect, "render") == LUA_TFUNCTION;
    lua_pop(L, 1);

    if (!drawable) {
        throw std::invalid_argument("A transition effect needs a \"render\" method.");
    }
}

// The effect draws through `haylen.graphics2d`, which reaches the same renderer.
// The script receives one table with the progress and the textures of the outgoing and incoming images.
void ScriptedTransition::render(haylen::core::Engine&, const Frames& frames, float progress) {
    // clang-format off
    Runtime::protectedRun(table.getState(), [this, &frames, progress](lua_State* L) {
        table.push(L);
        lua_getfield(L, -1, "render");
        lua_insert(L, -2);
        lua_createtable(L, 0, 3);
        lua_pushnumber(L, progress);
        lua_setfield(L, -2, "progress");
        Stack::push(L, frames.outgoing.getTexture());
        lua_setfield(L, -2, "outgoing");
        Stack::push(L, frames.incoming.getTexture());
        lua_setfield(L, -2, "incoming");
        lua_call(L, 2, 0);
    });
    // clang-format on
}

} // namespace haylen::lua::core
