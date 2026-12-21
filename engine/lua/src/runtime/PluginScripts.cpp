#include "runtime/PluginScripts.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <format>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "core/StagesBinding.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PublishedServices.hpp"

namespace haylen::lua {

// The manifests of the plugins give their order only when a plugin has a file to run, so an app whose plugins have none reads no manifest as it starts.
void PluginScripts::start(haylen::core::Engine& engine, lua_State* L, PublishedServices& services) {
    published = &services;
    const haylen::core::Engine::PhaseScope scope(engine, haylen::core::Engine::Phase::Lifecycle);
    const bool any = std::ranges::any_of(engine.getConfig().plugins | std::views::keys, [&engine](const std::string& id) { return hasFile(engine, id); });
    if (!any) {
        return;
    }

    for (const haylen::platform::NativePlugin& plugin : engine.getNativePlugins()) {
        if (hasFile(engine, plugin.id)) {
            startPlugin(Runtime::getMainThread(L), plugin.id);
        }
    }
}

bool PluginScripts::hasFile(haylen::core::Engine& engine, const std::string& id) {
    return engine.getPackage().exists(haylen::io::Path::plugin(id, haylen::io::Path::kSourceDirectory) + "/plugin.lua");
}

// The plugin keeps its table from the moment it loaded, so a `start` that fails still lets go of what the plugin added when the app stops. What `start` registers without an owner belongs to the table of the plugin.
void PluginScripts::startPlugin(lua_State* L, const std::string& id) {
    Runtime::protectedRun(L, [this, &id](lua_State* state) { load(state, id); });
    const Reference& table = entries.back().table;
    table.push(L);
    const Owners::DefaultScope owned(L, lua_gettop(L));
    lua_pop(L, 1);
    call(table, "start");
}

void PluginScripts::load(lua_State* L, const std::string& id) {
    lua_getglobal(L, "require");
    Stack::push(L, id + std::string(kModule));
    lua_call(L, 1, 1);
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The file \"plugins/{}/source/plugin.lua\" returns a {}, not the table of the plugin \"{}\". Return a table with its \"start\", \"stop\", \"hooks\" and \"provides\".", id, luaL_typename(L, -1), id));
    }

    const int table = lua_gettop(L);
    checkField(L, table, id, "start", LUA_TFUNCTION);
    checkField(L, table, id, "stop", LUA_TFUNCTION);
    checkField(L, table, id, "hooks", LUA_TTABLE);
    checkField(L, table, id, "provides", LUA_TTABLE);
    entries.push_back({.id = id, .table = Reference(L, table), .services = {}});
    addHooks(L, table, id);
    publish(L, table, entries.back());
}

void PluginScripts::checkField(lua_State* L, int table, const std::string& id, const char* name, int type) {
    lua_getfield(L, table, name);
    const int found = lua_type(L, -1);
    lua_pop(L, 1);
    if (found != LUA_TNIL && found != type) {
        throw std::invalid_argument(std::format("The \"{}\" of the plugin \"{}\" is a {}, not a {}.", name, id, lua_typename(L, found), lua_typename(L, type)));
    }
}

// Each hook is a table with the name of its `stage`, its function `run` and its `before` and `after`, which belongs to the plugin, so the hooks of other plugins and the functions of scripts order themselves around it by the id of the plugin.
void PluginScripts::addHooks(lua_State* L, int table, const std::string& id) {
    lua_getfield(L, table, "hooks");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    const int hooks = lua_gettop(L);
    const lua_Integer count = luaL_len(L, hooks);
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, hooks, index);
        if (!lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The hook {} of the plugin \"{}\" is a {}, not a table with its \"stage\" and its function \"run\".", index, id, luaL_typename(L, -1)));
        }

        const Options fields(L, lua_gettop(L), {kHookFields});
        std::string stage;
        std::vector<std::string> before;
        std::vector<std::string> after;
        fields.read("stage", stage);
        fields.read("before", before);
        fields.read("after", after);
        lua_getfield(L, -1, "run");
        if (stage.empty() || !lua_isfunction(L, -1)) {
            throw std::invalid_argument(std::format("The hook {} of the plugin \"{}\" needs the name of its \"stage\" and its function \"run\".", index, id));
        }

        const std::shared_ptr<Owners::Function> function = std::make_shared<Owners::Function>(L, lua_gettop(L), table);
        haylen::core::Connection connection = lua::core::StagesBinding::addHook(L, stage, {.plugin = id, .before = before, .after = after}, function);
        Owners::add(L, table, std::move(connection));
        lua_pop(L, 2);
    }

    lua_pop(L, 1);
}

// The names of the services of a plugin start with its id, such as `maps.Geocoder` of the plugin `maps`.
void PluginScripts::publish(lua_State* L, int table, Entry& entry) {
    lua_getfield(L, table, "provides");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    const int provides = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, provides) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || !(lua_istable(L, -1) || lua_isuserdata(L, -1))) {
            throw std::invalid_argument(std::format("The \"provides\" of the plugin \"{}\" maps the names of its services to their tables, such as \"{}.Geocoder\".", entry.id, entry.id));
        }

        const std::string name = Stack::read<std::string>(L, -2);
        if (!name.starts_with(entry.id + ".")) {
            throw std::invalid_argument(std::format("The plugin \"{}\" provides the service \"{}\", whose name does not start with the id of the plugin. Name it like \"{}.Geocoder\".", entry.id, name, entry.id));
        }

        entry.services.push_back(published->addTable(name, Reference(L, -1)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

// A plugin that fails to stop still lets go of its services and of what it owns, and the other plugins still stop.
void PluginScripts::stop(haylen::core::Engine& engine) {
    const haylen::core::Engine::PhaseScope scope(engine, haylen::core::Engine::Phase::Lifecycle);
    std::vector<Entry> stopping = std::exchange(entries, {});
    std::exception_ptr failure;
    for (auto entry = stopping.rbegin(); entry != stopping.rend(); ++entry) {
        for (const std::uint64_t service : entry->services) {
            published->removeTable(service);
        }

        try {
            call(entry->table, "stop");
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }

        try {
            release(entry->table);
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }
    }

    if (failure) {
        std::rethrow_exception(failure);
    }
}

bool PluginScripts::hasModule(std::string_view module) const noexcept {
    return std::ranges::any_of(entries, [module](const Entry& entry) { return module.size() == entry.id.size() + kModule.size() && module.starts_with(entry.id) && module.ends_with(kModule); });
}

void PluginScripts::call(const Reference& table, const char* name) {
    // clang-format off
    Runtime::protectedRun(table.getState(), [&table, name](lua_State* L) {
        table.push(L);
        lua_getfield(L, -1, name);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 2);
            return;
        }

        lua_insert(L, -2);
        lua_call(L, 1, 0);
    });
    // clang-format on
}

void PluginScripts::release(const Reference& table) {
    // clang-format off
    Runtime::protectedRun(table.getState(), [&table](lua_State* L) {
        table.push(L);
        Owners::release(L, lua_gettop(L));
    });
    // clang-format on
}

} // namespace haylen::lua
