#include "runtime/SearchersService.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Binding.hpp"

namespace haylen::lua {

void SearchersService::start(haylen::core::LifetimesClient lifetimes) {
    entries.emplace(SearchersClient::kName, lifetimes);
    entries->setLeaving([this](HaylenHandle handle) { std::erase(order, handle); });
}

void SearchersService::attach(lua_State* L) {
    lua_getglobal(L, "package");
    lua_getfield(L, -1, "searchers");
    const auto next = static_cast<lua_Integer>(lua_rawlen(L, -1)) + 1;
    lua_pushlightuserdata(L, this);
    lua_pushcclosure(L, &Binding::native<&SearchersService::search>, 1);
    lua_rawseti(L, -2, next);
    lua_pop(L, 2);
}

HaylenHandle SearchersService::add(SearcherClient searcher, HaylenOwner owner) {
    const HaylenHandle handle = entries->add(searcher, owner);
    order.push_back(handle);
    return handle;
}

void SearchersService::remove(HaylenHandle searcher) {
    entries->remove(searcher);
}

// The searcher that `require` calls with the name of a module: the loader of the first source that a searcher of a plugin gives, or the sentence that `require` adds to its error when plugins added searchers and none knows the name. A searcher may remove another as it searches, so the searchers of the call are the ones of its start.
int SearchersService::search(lua_State* L) {
    const auto& service = *static_cast<const SearchersService*>(lua_touserdata(L, lua_upvalueindex(1)));
    const std::string name = luaL_checkstring(L, 1);
    const std::vector<HaylenHandle> searchers = service.order;
    for (const HaylenHandle handle : searchers) {
        const std::optional<SearcherClient> searcher = service.entries->find(handle);
        if (!searcher) {
            continue;
        }

        const std::string_view source = searcher->find(name);
        if (source.empty()) {
            continue;
        }

        const std::string chunk = "=" + name;
        if (luaL_loadbufferx(L, source.data(), source.size(), chunk.c_str(), "t") != LUA_OK) {
            std::string message = lua_tostring(L, -1);
            lua_pop(L, 1);
            throw std::runtime_error("The source of the Lua module \"" + name + "\" that a searcher of a plugin found does not compile: " + message);
        }

        lua_pushstring(L, name.c_str());
        return 2;
    }

    if (searchers.empty()) {
        return 0;
    }

    lua_pushliteral(L, "No searcher of a plugin finds it.");
    return 1;
}

} // namespace haylen::lua
