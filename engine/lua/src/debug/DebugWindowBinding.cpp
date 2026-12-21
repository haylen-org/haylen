#include "debug/DebugWindowBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::debug {

void DebugWindowBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedDebugWindow>(L).method<&ScriptedDebugWindow::refresh>("refresh").function("remove", &lua::Binding::native<&remove>).property("title", &lua::Binding::method<&ScriptedDebugWindow::getTitle>).accessor<&ScriptedDebugWindow::isShown, &ScriptedDebugWindow::setShown>("shown").install();
}

void DebugWindowBinding::addFunctions(lua_State* L) {
    const luaL_Reg functions[] = {{"addWindow", &lua::Binding::native<&addWindow>}, {nullptr, nullptr}};
    luaL_setfuncs(L, functions, 0);
}

// Reads the function of a field of the description of a window at index 1, or nothing for a field without one.
std::shared_ptr<lua::Owners::Function> DebugWindowBinding::readFunction(lua_State* L, const char* field, int owner) {
    if (lua_getfield(L, 1, field) == LUA_TNIL) {
        lua_pop(L, 1);
        return nullptr;
    }

    luaL_argexpected(L, lua_isfunction(L, -1), 1, "a function");
    auto function = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), owner);
    lua_pop(L, 1);
    return function;
}

// Adds a window with `addWindow({title, body, on, onClose, side, width, height}, {owner})`, where `body` returns the node tables of its body, `on` hears every event of its nodes as one table and `onClose` runs when the person closes it. The window shows at once and lives until `remove` or the end of its owner.
int DebugWindowBinding::addWindow(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kWindowFields});
    int owner = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kOwnerFields});
        if (lua_getfield(L, 2, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    lua_getfield(L, 1, "title");
    std::string title = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);
    if (title.empty()) {
        throw std::invalid_argument("A debug window needs a \"title\".");
    }

    haylen::debug::DebugWindow::Side side = haylen::debug::DebugWindow::Side::Start;
    if (lua_getfield(L, 1, "side") != LUA_TNIL) {
        side = lua::Stack::read<haylen::debug::DebugWindow::Side>(L, -1);
    }

    math::Vec2 size = haylen::debug::DebugWindow::kSize;
    if (lua_getfield(L, 1, "width") != LUA_TNIL) {
        size.x = lua::Stack::read<float>(L, -1);
    }

    if (lua_getfield(L, 1, "height") != LUA_TNIL) {
        size.y = lua::Stack::read<float>(L, -1);
    }

    lua_pop(L, 3);
    ScriptedDebugWindow::Functions functions{.body = readFunction(L, "body", owner), .listener = readFunction(L, "on", owner), .closed = readFunction(L, "onClose", owner)};
    if (!functions.body) {
        throw std::invalid_argument("A debug window needs a \"body\" function that returns the node tables of its body.");
    }

    auto window = std::make_shared<ScriptedDebugWindow>(L, std::move(title), side, size, std::move(functions));
    haylen::core::Connection connection = lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().addWindow(window);
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    window->setConnection(std::move(connection));
    lua::Userdata::emplace<ScriptedDebugWindow>(L, window);
    return 1;
}

// The handle keeps the window while it leaves the tools, which let go of it then, and a window that already left stays gone.
int DebugWindowBinding::remove(lua_State* L) {
    const auto* storage = static_cast<const std::weak_ptr<ScriptedDebugWindow>*>(luaL_checkudata(L, 1, lua::Type<ScriptedDebugWindow>::kName));
    if (const std::shared_ptr<ScriptedDebugWindow> window = storage->lock()) {
        window->remove();
    }

    return 0;
}

} // namespace haylen::lua::debug
