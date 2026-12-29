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
#include "haylen/lua/ContractClients.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/ScriptedProviders.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PublishedServices.hpp"

namespace haylen::lua {

ScriptedPlugin::ScriptedPlugin(std::string plugin, std::string member, const Declared& declared) : pluginId(std::move(plugin)), memberId(std::move(member)) {
    for (const std::string& name : declared.provides) {
        addProvided(name, false);
    }

    for (const std::string& name : declared.wraps) {
        addProvided(name, true);
    }

    for (const std::string& name : declared.contributes) {
        if (!ContractClients::findContribution(name)) {
            throw std::invalid_argument(std::format("The plugin \"{}\" declares \"{}\" in \"parts.lua.contributes\" of its \"plugin.json\", which is no registry of the plugin contract whose entries end with an owner. Name a registry, such as \"haylen.localization.CatalogSources\".", pluginId, name));
        }

        contributed.push_back({.name = name, .registry = {}});
    }
}

// A service that the contract describes but whose functions Lua cannot run is refused with the reason, and a name that it does not describe with the way to name one.
void ScriptedPlugin::addProvided(const std::string& name, bool wraps) {
    std::unique_ptr<ScriptedProvider> provider = ScriptedProviders::create(name);
    if (provider == nullptr) {
        const std::string_view refusal = ScriptedProviders::findRefusal(name);
        const std::string reason = refusal.empty() ? std::string("The plugin contract describes no service of that name, so name a service of the engine, such as \"haylen.storage.Preferences\".") : std::string(refusal);
        throw std::invalid_argument(std::format("The plugin \"{}\" declares the service \"{}\" in \"parts.lua.{}\" of its \"plugin.json\". {}", pluginId, name, wraps ? "wraps" : "provides", reason));
    }

    provided.push_back({.name = name, .provider = std::move(provider), .wraps = wraps, .bound = false});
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
        set.add(std::make_unique<ScriptedPlugin>(plugin.id, std::move(member), readDeclared(package, plugin.id)));
    }
}

bool ScriptedPlugin::hasFile(const haylen::io::Package& package, const std::string& id) {
    return package.exists(haylen::io::Path::plugin(id, haylen::io::Path::kSourceDirectory) + "/plugin.lua");
}

// The services of the contract that the Lua part provides, wraps and contributes to come from `parts.lua` of the `plugin.json` of the plugin, since the plugin set checks them before any Lua runs.
ScriptedPlugin::Declared ScriptedPlugin::readDeclared(const haylen::io::Package& package, const std::string& id) {
    const std::string path = haylen::io::Path::plugin(id, haylen::io::Path::kPluginManifestFile);
    const haylen::core::Json document = haylen::core::JsonReader::parse(package.readText(path), path);
    const haylen::core::JsonReader manifest(document, path);
    const std::optional<haylen::core::JsonReader> parts = manifest.find("parts");
    const std::optional<haylen::core::JsonReader> part = parts ? parts->find("lua") : std::nullopt;
    Declared declared;
    if (!part) {
        return declared;
    }

    for (const auto& [key, names] : {std::pair{"provides", &declared.provides}, std::pair{"wraps", &declared.wraps}, std::pair{"contributes", &declared.contributes}}) {
        const std::optional<haylen::core::JsonReader> list = part->find(key);
        for (std::size_t index = 0; list && index < list->size(); ++index) {
            names->push_back(list->item(index).readText());
        }
    }

    return declared;
}

void ScriptedPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId(memberId);
    definition.setName(pluginId);
    definition.require(ScriptPlugin::kService, scriptObject);
    for (Provided& service : provided) {
        if (service.wraps) {
            definition.wrap(service.name, service.provider->getProvidedObject(), *service.provider->findProvidedInner());
            continue;
        }

        definition.provide(service.name, service.provider->getProvidedObject());
    }

    for (Contributed& registry : contributed) {
        definition.require(registry.name, registry.registry);
    }
}

ScriptedPlugin::Provided* ScriptedPlugin::findProvided(std::string_view name, bool wraps) noexcept {
    const auto found = std::ranges::find_if(provided, [name, wraps](const Provided& service) { return service.name == name && service.wraps == wraps; });
    return found == provided.end() ? nullptr : &*found;
}

// What `start` registers without an owner belongs to the table of the plugin.
void ScriptedPlugin::start(haylen::core::Engine& engine) {
    script = &engine.getService<ScriptPlugin>();
    published = &script->getPublishedServices();
    owner = script->getLifetimes().create({});
    lua_State* L = Runtime::getMainThread(script->getState());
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
        throw std::invalid_argument(std::format("The file \"plugins/{}/source/plugin.lua\" returns a {}, not the table of the plugin \"{}\". Return a table with its \"start\", \"stop\", \"hooks\", \"provides\", \"wraps\" and \"contributes\".", pluginId, luaL_typename(L, -1), pluginId));
    }

    const int index = lua_gettop(L);
    checkField(L, index, "start", LUA_TFUNCTION);
    checkField(L, index, "stop", LUA_TFUNCTION);
    checkField(L, index, "hooks", LUA_TTABLE);
    checkField(L, index, "provides", LUA_TTABLE);
    checkField(L, index, "wraps", LUA_TTABLE);
    checkField(L, index, "contributes", LUA_TTABLE);
    table = Reference(L, index);
    ContractClients::install(L);
    addHooks(L, index);
    publish(L, index);
    wrap(L, index);
    for (const Provided& service : provided) {
        if (!service.bound) {
            const char* key = service.wraps ? "wraps" : "provides";
            throw std::invalid_argument(std::format("The plugin \"{}\" declares the service \"{}\" in \"parts.lua.{}\" of its \"plugin.json\", while the \"{}\" of its plugin file gives nothing for it. Add it under the name of the service.", pluginId, service.name, key, key));
        }
    }

    contribute(L, index);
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
        if (Provided* service = findProvided(name, false)) {
            if (const std::string missing = service->provider->findMissing(L, lua_gettop(L)); !missing.empty()) {
                throw std::invalid_argument(std::format("The table that the plugin \"{}\" provides for the service \"{}\" needs {}. Add what it lacks to the table.", pluginId, name, missing));
            }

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

// Each wrapper is a function that receives the client of the provider inside it, which ends as the plugin stops, and returns the table of the wrapper.
void ScriptedPlugin::wrap(lua_State* L, int index) {
    lua_getfield(L, index, "wraps");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    const int wraps = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, wraps) != 0) {
        const std::string name = lua_type(L, -2) == LUA_TSTRING ? Stack::read<std::string>(L, -2) : std::string();
        Provided* service = findProvided(name, true);
        if (service == nullptr || !lua_isfunction(L, -1)) {
            throw std::invalid_argument(std::format("The \"wraps\" of the plugin \"{}\" maps the names of the services that \"parts.lua.wraps\" of its \"plugin.json\" declares to functions that return the table of each wrapper.", pluginId));
        }

        ContractValues::pushObject(L, *service->provider->findProvidedInner(), service->name.c_str());
        clients.emplace_back(L, -1);
        lua_call(L, 1, 1);
        if (!lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The wrapper of the service \"{}\" of the plugin \"{}\" returns a {}, not the table of the wrapper.", name, pluginId, luaL_typename(L, -1)));
        }
        if (const std::string missing = service->provider->findMissing(L, lua_gettop(L)); !missing.empty()) {
            throw std::invalid_argument(std::format("The table that the plugin \"{}\" puts in front of the service \"{}\" needs {}. Add what it lacks to the table, or hand it to the provider inside.", pluginId, name, missing));
        }

        service->provider->bindTable(Reference(L, -1));
        service->bound = true;
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

// Each contribution is a table whose fields are the parameters of the `add` of its registry by their names, without the owner, which is the plugin.
void ScriptedPlugin::contribute(lua_State* L, int index) const {
    lua_getfield(L, index, "contributes");
    const int contributes = lua_gettop(L);
    for (const Contributed& registry : contributed) {
        if (lua_isnil(L, contributes) || lua_getfield(L, contributes, registry.name.c_str()) != LUA_TTABLE) {
            throw std::invalid_argument(std::format("The plugin \"{}\" declares the registry \"{}\" in \"parts.lua.contributes\" of its \"plugin.json\", while the \"contributes\" of its plugin file gives no list of entries for it. Add the list under the name of the registry.", pluginId, registry.name));
        }

        const ContractClients::Contribution shape = *ContractClients::findContribution(registry.name);
        const int entries = lua_gettop(L);
        const lua_Integer count = luaL_len(L, entries);
        for (lua_Integer position = 1; position <= count; ++position) {
            lua_rawgeti(L, entries, position);
            const int entry = lua_gettop(L);
            luaL_checktype(L, entry, LUA_TTABLE);
            Table::checkFields(L, entry, {shape.parameters});
            if (lua_getfield(L, entry, std::string(shape.parameters[shape.owner]).c_str()) != LUA_TNIL) {
                throw std::invalid_argument(std::format("The entry {} that the plugin \"{}\" contributes to \"{}\" names its owner, while the plugin owns every entry it contributes. Leave the owner out.", position, pluginId, registry.name));
            }

            lua_pop(L, 1);
            ContractValues::pushObject(L, registry.registry, registry.name.c_str());
            lua_getfield(L, -1, "add");
            lua_insert(L, -2);
            for (std::size_t parameter = 0; parameter < shape.parameters.size(); ++parameter) {
                if (parameter == shape.owner) {
                    ContractValues::pushOwner(L, owner);
                    continue;
                }

                lua_getfield(L, entry, std::string(shape.parameters[parameter]).c_str());
            }

            lua_call(L, static_cast<int>(shape.parameters.size()) + 1, 0);
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }

    if (!lua_isnil(L, contributes)) {
        lua_pushnil(L);
        while (lua_next(L, contributes) != 0) {
            const bool declared = lua_type(L, -2) == LUA_TSTRING && std::ranges::any_of(contributed, [L](const Contributed& registry) { return registry.name == lua_tostring(L, -2); });
            lua_pop(L, 1);
            if (!declared) {
                throw std::invalid_argument(std::format("The \"contributes\" of the plugin \"{}\" maps the names of the registries that \"parts.lua.contributes\" of its \"plugin.json\" declares to the lists of their entries.", pluginId));
            }
        }
    }

    lua_pop(L, 1);
}

void ScriptedPlugin::endClients() {
    if (clients.empty()) {
        return;
    }

    lua_State* L = clients.front().getState();
    for (const Reference& client : std::exchange(clients, {})) {
        client.push(L);
        ContractValues::endObject(L, -1);
        lua_pop(L, 1);
    }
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

    endClients();
    const HaylenOwner contributions = std::exchange(owner, 0);
    if (!table.isValid()) {
        script->getLifetimes().end(contributions);
        return;
    }

    const Reference stoppedTable = std::move(table);
    try {
        call(stoppedTable, "stop");
    } catch (...) {
        release(stoppedTable);
        script->getLifetimes().end(contributions);
        throw;
    }

    release(stoppedTable);
    script->getLifetimes().end(contributions);
}

// A plugin whose start failed never stops, so what it took before the failure goes here, before the Lua state closes.
void ScriptedPlugin::releaseObjects() noexcept {
    for (const std::uint64_t service : std::exchange(services, {})) {
        published->removeTable(service);
    }

    for (const Provided& service : provided) {
        service.provider->unbindTable();
    }

    clients.clear();
    table.reset();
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
