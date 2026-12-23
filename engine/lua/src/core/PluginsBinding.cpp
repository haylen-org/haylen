#include "core/PluginsBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeObjects.hpp"
#include "runtime/PublishedServices.hpp"

namespace haylen::lua::core {

// Returns a new list of the plugins of the engine of the app, in the order of the plugin set, each `{id, name, version, scope, started}`.
int PluginsBinding::list(lua_State* L) {
    const haylen::core::PluginsClient plugins = Runtime::getEngine(L).getService<ScriptPlugin>().getPlugins();
    const std::uint32_t count = plugins.getCount();
    lua_createtable(L, static_cast<int>(count), 0);
    for (std::uint32_t index = 0; index < count; ++index) {
        const haylen::core::PluginsClient::Info info = plugins.describe(index);
        lua_createtable(L, 0, 5);
        Stack::push(L, info.id);
        lua_setfield(L, -2, "id");
        Stack::push(L, info.name);
        lua_setfield(L, -2, "name");
        Stack::push(L, info.version);
        lua_setfield(L, -2, "version");
        Stack::push(L, info.scope);
        lua_setfield(L, -2, "scope");
        Stack::push(L, info.started);
        lua_setfield(L, -2, "started");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

// Returns the service that a plugin published last under the name with `service(name)`, or nil when no plugin publishes one.
int PluginsBinding::service(lua_State* L) {
    const std::string_view name = Stack::read<std::string_view>(L, 1);
    haylen::core::Engine& engine = Runtime::getEngine(L);
    const std::optional<PublishedServices::Published> found = engine.getService<ScriptPlugin>().getPublishedServices().find(name);
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    if (found->table != nullptr) {
        found->table->push(L);
        return 1;
    }

    const HaylenInstance instance = found->service->getInstance();
    const haylen::core::TypeRegistry& types = engine.getTypes();
    if (instance.type >= types.size()) {
        throw std::invalid_argument(std::format("The service \"{}\" holds an object of a type that the app never registered.", name));
    }

    TypeObjects::push(L, types.at(instance.type), instance.pointer);
    return 1;
}

// Returns a new table of a section of `haylen.json` that a plugin of the app reads with `section(name)`, or nil when `haylen.json` has no section of that name.
int PluginsBinding::section(lua_State* L) {
    const std::string_view name = Stack::read<std::string_view>(L, 1);
    const haylen::core::AppConfig& config = Runtime::getEngine(L).getConfig();
    const auto found = config.sections.find(name);
    if (found == config.sections.end()) {
        lua_pushnil(L);
        return 1;
    }

    JsonConverter::push(L, found->second);
    return 1;
}

int PluginsBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"list", &Binding::native<&list>},
        {"section", &Binding::native<&section>},
        {"service", &Binding::native<&service>},
        {nullptr, nullptr},
    });
    Binding::newModule(L, functions.data());
    return 1;
}

void PluginsBinding::install(lua_State* L) {
    Binding::preload(L, "haylen.plugins", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
