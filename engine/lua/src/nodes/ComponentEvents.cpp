#include "nodes/ComponentEvents.hpp"

#include <format>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::nodes {

ComponentEvents::ComponentEvents(lua_State* mainThread, std::string typeName, std::shared_ptr<lua::Owners::Function> source) : main(mainThread), name(std::move(typeName)), function(std::move(source)) {}

void ComponentEvents::pushSources(lua_State* L) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kSources);
}

void ComponentEvents::add(lua_State* L, const char* typeName, lua_CFunction source) {
    pushSources(L);
    lua_pushcfunction(L, source);
    lua_setfield(L, -2, typeName);
    lua_pop(L, 1);
}

int ComponentEvents::addSource(lua_State* L) {
    std::string typeName = lua::Stack::read<std::string>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    pushSources(L);
    const int sources = lua_gettop(L);
    if (lua_getfield(L, sources, typeName.c_str()) != LUA_TNIL) {
        throw std::invalid_argument(std::format("A function returns the events of the component type \"{}\" already.", typeName));
    }

    const auto link = std::make_shared<ComponentEvents>(lua::Runtime::getMainThread(L), typeName, listener.function);
    new (lua_newuserdatauv(L, sizeof(std::shared_ptr<ComponentEvents>), 0)) std::shared_ptr<ComponentEvents>(link);
    if (lua::Userdata::newMetatable(L, kLinkType)) {
        lua_pushcfunction(L, &collect);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    lua_pushcclosure(L, &lua::Binding::native<&callSource>, 1);
    lua_setfield(L, sources, typeName.c_str());
    lua::Owners::pushConnection(L, listener, haylen::core::Connection(link));
    return 1;
}

int ComponentEvents::collect(lua_State* L) {
    std::destroy_at(static_cast<std::shared_ptr<ComponentEvents>*>(lua_touserdata(L, 1)));
    return 0;
}

int ComponentEvents::callSource(lua_State* L) {
    const std::shared_ptr<ComponentEvents> link = *static_cast<const std::shared_ptr<ComponentEvents>*>(lua_touserdata(L, lua_upvalueindex(1)));
    if (link->blocked || !link->function->push(L)) {
        throw std::invalid_argument(std::format("The function that returns the events of the component type \"{}\" is blocked or its owner ended.", link->name));
    }

    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, 1);
    return 1;
}

void ComponentEvents::push(lua_State* L, int component, const std::string& typeName) {
    const int held = lua_absindex(L, component);
    pushSources(L);
    if (lua_getfield(L, -1, typeName.c_str()) == LUA_TNIL) {
        throw std::invalid_argument(std::format("Nothing tells the events of the component type \"{}\". Add a function that returns them with \"nodes.addComponentEvents\".", typeName));
    }

    lua_remove(L, -2);
    lua_pushvalue(L, held);
    lua_call(L, 1, 1);
}

void ComponentEvents::disconnect() {
    if (!std::exchange(connected, false)) {
        return;
    }

    pushSources(main);
    lua_pushnil(main);
    lua_setfield(main, -2, name.c_str());
    lua_pop(main, 1);
}

} // namespace haylen::lua::nodes
