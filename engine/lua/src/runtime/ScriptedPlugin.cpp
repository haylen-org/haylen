#include "runtime/ScriptedPlugin.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/StagesBinding.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/ScriptedProviders.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PublishedServices.hpp"

namespace haylen::lua {

// A service that the contract describes but whose functions Lua cannot run, or carry the values of, is refused with the reason, and a name that it does not describe with the way to name one.
ScriptedPlugin::ScriptedPlugin(std::string plugin, std::string member, const std::vector<std::string>& declared) : pluginId(std::move(plugin)), memberId(std::move(member)) {
    for (const std::string& name : declared) {
        std::unique_ptr<ScriptedProvider> provider = ScriptedProviders::create(name);
        if (provider == nullptr) {
            const std::string_view refusal = ScriptedProviders::findRefusal(name);
            const std::string reason = refusal.empty() ? std::string("The plugin contract describes no service of that name, so name a service of the engine, such as \"haylen.storage.Preferences\".") : std::string(refusal);
            throw std::invalid_argument(std::format("The plugin \"{}\" declares the service \"{}\" in \"parts.lua.provides\" of its \"plugin.json\". {}", pluginId, name, reason));
        }

        provided.push_back({.name = name, .provider = std::move(provider), .bound = false});
    }
}

void ScriptedPlugin::addAll(haylen::core::PluginSet& set, const haylen::io::Package& package) {
    const std::map<std::string, haylen::core::AppConfig::Plugin> plugins = haylen::core::AppConfig::readPlugins(package);
    const bool any = std::ranges::any_of(plugins | std::views::keys, [&package](const std::string& id) { return hasFile(package, id); });
    if (!any) {
        return;
    }

    for (const haylen::platform::NativePlugin& plugin : haylen::platform::NativePlugin::readAll(package, plugins)) {
        if (!hasFile(package, plugin.id)) {
            continue;
        }

        std::string member = set.contains(plugin.id) ? plugin.id + std::string(kEnginePartSuffix) : plugin.id;
        set.add(std::make_unique<ScriptedPlugin>(plugin.id, std::move(member), readProvided(package, plugin.id)));
    }
}

bool ScriptedPlugin::hasFile(const haylen::io::Package& package, const std::string& id) {
    return package.exists(haylen::io::Path::plugin(id, haylen::io::Path::kSourceDirectory) + "/plugin.lua");
}

// The services of the contract that the Lua part provides come from `parts.lua.provides` of the `plugin.json` of the plugin, since the plugin set checks them before any Lua runs.
std::vector<std::string> ScriptedPlugin::readProvided(const haylen::io::Package& package, const std::string& id) {
    const std::string path = haylen::io::Path::plugin(id, haylen::io::Path::kPluginManifestFile);
    const haylen::core::Json document = haylen::core::JsonReader::parse(package.readText(path), path);
    const haylen::core::JsonReader manifest(document, path);
    const std::optional<haylen::core::JsonReader> parts = manifest.find("parts");
    const std::optional<haylen::core::JsonReader> part = parts ? parts->find("lua") : std::nullopt;
    const std::optional<haylen::core::JsonReader> list = part ? part->find("provides") : std::nullopt;
    std::vector<std::string> names;
    if (!list) {
        return names;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        names.push_back(list->item(index).readText());
    }

    return names;
}

void ScriptedPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId(memberId);
    definition.setName(pluginId);
    definition.require(ScriptPlugin::kService, scriptObject);
    for (Provided& service : provided) {
        definition.provide(service.name, service.provider->getProvidedObject());
    }
}

ScriptedPlugin::Provided* ScriptedPlugin::findProvided(std::string_view name) noexcept {
    const auto found = std::ranges::find(provided, name, &Provided::name);
    return found == provided.end() ? nullptr : &*found;
}

// The plugin keeps its table from the moment it loaded, so a `start` that fails still lets go of what the plugin added when it stops. What `start` registers without an owner belongs to the table of the plugin.
void ScriptedPlugin::start(haylen::core::Engine& engine) {
    ScriptPlugin& script = engine.getService<ScriptPlugin>();
    published = &script.getPublishedServices();
    lua_State* L = Runtime::getMainThread(script.getState());
    Runtime::protectedRun(L, [this](lua_State* state) { load(state); });

    table.push(L);
    const Owners::DefaultScope owned(L, lua_gettop(L));
    lua_pop(L, 1);
    call(table, "start");
}

void ScriptedPlugin::load(lua_State* L) {
    lua_getglobal(L, "require");
    Stack::push(L, pluginId + std::string(kModule));
    lua_call(L, 1, 1);
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The file \"plugins/{}/source/plugin.lua\" returns a {}, not the table of the plugin \"{}\". Return a table with its \"start\", \"stop\", \"hooks\" and \"provides\".", pluginId, luaL_typename(L, -1), pluginId));
    }

    const int index = lua_gettop(L);
    checkField(L, index, "start", LUA_TFUNCTION);
    checkField(L, index, "stop", LUA_TFUNCTION);
    checkField(L, index, "hooks", LUA_TTABLE);
    checkField(L, index, "provides", LUA_TTABLE);
    table = Reference(L, index);
    addHooks(L, index);
    publish(L, index);
    for (const Provided& service : provided) {
        if (!service.bound) {
            throw std::invalid_argument(std::format("The plugin \"{}\" declares the service \"{}\" in \"parts.lua.provides\" of its \"plugin.json\", while the \"provides\" of its plugin file gives no table for it. Add the table of the service under its name.", pluginId, service.name));
        }
    }
}

void ScriptedPlugin::checkField(lua_State* L, int index, const char* name, int type) const {
    lua_getfield(L, index, name);
    const int found = lua_type(L, -1);
    lua_pop(L, 1);
    if (found != LUA_TNIL && found != type) {
        throw std::invalid_argument(std::format("The \"{}\" of the plugin \"{}\" is a {}, not a {}.", name, pluginId, lua_typename(L, found), lua_typename(L, type)));
    }
}

// Each hook is a table with the name of its `stage`, its function `run` and its `before` and `after`, which belongs to the plugin, so the hooks of other plugins and the functions of scripts order themselves around it by the id that the plugin takes in the set.
void ScriptedPlugin::addHooks(lua_State* L, int index) const {
    lua_getfield(L, index, "hooks");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    const int hooks = lua_gettop(L);
    const lua_Integer count = luaL_len(L, hooks);
    for (lua_Integer position = 1; position <= count; ++position) {
        lua_rawgeti(L, hooks, position);
        if (!lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The hook {} of the plugin \"{}\" is a {}, not a table with its \"stage\" and its function \"run\".", position, pluginId, luaL_typename(L, -1)));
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
            throw std::invalid_argument(std::format("The hook {} of the plugin \"{}\" needs the name of its \"stage\" and its function \"run\".", position, pluginId));
        }

        const std::shared_ptr<Owners::Function> function = std::make_shared<Owners::Function>(L, lua_gettop(L), index);
        haylen::core::Connection connection = lua::core::StagesBinding::addHook(L, stage, {.plugin = memberId, .before = before, .after = after}, function);
        Owners::add(L, index, std::move(connection));
        lua_pop(L, 2);
    }

    lua_pop(L, 1);
}

// The names of the services of a plugin for scripts start with its id, such as `maps.Geocoder` of the plugin `maps`, and the table of a service of the contract that its `plugin.json` declares goes to the provider of that service instead.
void ScriptedPlugin::publish(lua_State* L, int index) {
    lua_getfield(L, index, "provides");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    const int provides = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, provides) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || !(lua_istable(L, -1) || lua_isuserdata(L, -1))) {
            throw std::invalid_argument(std::format("The \"provides\" of the plugin \"{}\" maps the names of its services to their tables, such as \"{}.Geocoder\".", pluginId, pluginId));
        }

        const std::string name = Stack::read<std::string>(L, -2);
        if (Provided* service = findProvided(name)) {
            service->provider->bindTable(Reference(L, -1));
            service->bound = true;
            lua_pop(L, 1);
            continue;
        }

        if (name.starts_with(haylen::core::PluginSet::kReservedPrefix)) {
            throw std::invalid_argument(std::format("The plugin \"{}\" provides the service \"{}\" of the engine, which \"parts.lua.provides\" of its \"plugin.json\" does not declare. Declare it there, so the plugin set hands it to the plugins that use it.", pluginId, name));
        }

        if (!name.starts_with(pluginId + ".")) {
            throw std::invalid_argument(std::format("The plugin \"{}\" provides the service \"{}\", whose name does not start with the id of the plugin. Name it like \"{}.Geocoder\".", pluginId, name, pluginId));
        }

        services.push_back(published->addTable(name, Reference(L, -1)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

// A plugin that fails to stop still lets go of its services and of what it owns.
void ScriptedPlugin::stop(haylen::core::Engine&) {
    for (const std::uint64_t service : std::exchange(services, {})) {
        published->removeTable(service);
    }

    for (Provided& service : provided) {
        service.provider->unbindTable();
        service.bound = false;
    }

    if (!table.isValid()) {
        return;
    }

    const Reference stopping = std::move(table);
    try {
        call(stopping, "stop");
    } catch (...) {
        release(stopping);
        throw;
    }

    release(stopping);
}

void ScriptedPlugin::call(const Reference& target, const char* name) {
    // clang-format off
    Runtime::protectedRun(target.getState(), [&target, name](lua_State* L) {
        target.push(L);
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

void ScriptedPlugin::release(const Reference& target) {
    // clang-format off
    Runtime::protectedRun(target.getState(), [&target](lua_State* L) {
        target.push(L);
        Owners::release(L, lua_gettop(L));
    });
    // clang-format on
}

} // namespace haylen::lua
