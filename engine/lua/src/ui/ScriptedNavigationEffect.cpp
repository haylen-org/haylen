#include "ui/ScriptedNavigationEffect.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::ui {

ScriptedNavigationEffect::ScriptedNavigationEffect(lua_State* L, std::shared_ptr<lua::Owners::Function> function) : state(lua::Runtime::getMainThread(L)), poser(std::move(function)) {}

// The function receives the frame as one table, `{distance, across, below, above, reducedMotion}`.
haylen::ui::Transform ScriptedNavigationEffect::pose(const Frame& frame) const {
    const lua::StackScope scope(state);
    if (!poser->push(state)) {
        return {};
    }

    lua_createtable(state, 0, 5);
    lua::Stack::push(state, frame.distance);
    lua_setfield(state, -2, "distance");
    lua::Stack::push(state, frame.across);
    lua_setfield(state, -2, "across");
    lua::Stack::push(state, frame.below);
    lua_setfield(state, -2, "below");
    lua_pushboolean(state, frame.above ? 1 : 0);
    lua_setfield(state, -2, "above");
    lua_pushboolean(state, frame.reducedMotion ? 1 : 0);
    lua_setfield(state, -2, "reducedMotion");
    lua::Runtime::protectedCall(state, 1, 1);

    if (!lua_istable(state, -1)) {
        throw std::invalid_argument("The function of a navigation effect returns a table of \"offset\", \"scale\", \"opacity\" and \"tint\".");
    }

    haylen::ui::Transform result;
    const lua::Options fields(state, -1, {kPoseFields});
    fields.read("offset", result.offset);
    fields.read("scale", result.scale);
    fields.read("opacity", result.opacity);
    fields.read("tint", result.tint);
    return result;
}

} // namespace haylen::lua::ui
