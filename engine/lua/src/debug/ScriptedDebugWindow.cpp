#include "debug/ScriptedDebugWindow.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::debug {

ScriptedDebugWindow::ScriptedDebugWindow(lua_State* L, std::string windowTitle, Side windowSide, math::Vec2 windowSize, Functions windowFunctions) : state(lua::Runtime::getMainThread(L)), title(std::move(windowTitle)), side(windowSide), size(windowSize), functions(std::move(windowFunctions)) {}

// An empty table reads as an empty object, which is an empty body too.
core::Json ScriptedDebugWindow::buildBody() {
    refreshing = false;
    const lua::StackScope scope(state);
    if (!functions.body->push(state)) {
        return core::Json::array();
    }

    lua::Runtime::protectedCall(state, 0, 1);
    if (!lua_istable(state, -1)) {
        throw std::invalid_argument("The body function of the debug window \"" + title + "\" returns a list of node tables of \"haylen.ui\".");
    }

    core::Json body = lua::JsonConverter::read(state, -1);
    if (body.is_object() && body.empty()) {
        return core::Json::array();
    }

    if (!body.is_array()) {
        throw std::invalid_argument("The body function of the debug window \"" + title + "\" returns a list of node tables of \"haylen.ui\".");
    }

    return body;
}

void ScriptedDebugWindow::update(ui::Gui& gui, double) {
    if (refreshing) {
        gui.replaceChildren(kBodyId, buildBody());
    }
}

// The listener takes one table with the fields of the event, its `id` and its `name`, as the handlers of `haylen.ui` take it.
void ScriptedDebugWindow::hear(ui::Gui&, const ui::NodeEvent& event) {
    const lua::StackScope scope(state);
    if (!functions.listener || !functions.listener->push(state)) {
        return;
    }

    lua::VariantConverter::pushFields(state, event.getType(), event.getValue());
    lua::Stack::push(state, event.getId());
    lua_setfield(state, -2, "id");
    lua::Stack::push(state, event.getName());
    lua_setfield(state, -2, "name");
    lua::Runtime::protectedCall(state, 1, 0);
}

void ScriptedDebugWindow::close() {
    shown = false;
    const lua::StackScope scope(state);
    if (functions.closed && functions.closed->push(state)) {
        lua::Runtime::protectedCall(state, 0, 0);
    }
}

void ScriptedDebugWindow::remove() {
    shown = false;
    connection.disconnect();
}

} // namespace haylen::lua::debug
