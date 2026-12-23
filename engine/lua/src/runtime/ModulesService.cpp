#include "runtime/ModulesService.hpp"

#include <lua.hpp>

#include <cstdint>
#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeObjects.hpp"

namespace haylen::lua {

void ModulesService::start(haylen::core::LifetimesClient lifetimes) {
    entries.emplace(ModulesClient::kName, lifetimes);
    entries->setLeaving([this](HaylenHandle handle) { forget(handle); });
}

void ModulesService::attach(lua_State* L) {
    state = L;
    for (auto& [name, placed] : names) {
        place(name, placed, *entries->find(placed.handle));
    }
}

void ModulesService::detach() noexcept {
    for (auto& [name, placed] : names) {
        placed.replaced.reset();
        placed.inState = false;
    }

    state = nullptr;
}

HaylenHandle ModulesService::add(std::string_view name, ModuleClient module, HaylenOwner owner) {
    checkName(name);
    return enter(name, module, owner, false);
}

HaylenHandle ModulesService::replace(std::string_view name, ModuleClient module, HaylenOwner owner) {
    checkReplaced(name);
    return enter(name, module, owner, true);
}

HaylenHandle ModulesService::enter(std::string_view name, ModuleClient module, HaylenOwner owner, bool replacement) {
    const HaylenHandle handle = entries->add(module, owner);
    const auto [placed, added] = names.emplace(std::string(name), Placed{.handle = handle, .replacement = replacement, .inState = false, .replaced = {}});
    if (state == nullptr) {
        return handle;
    }

    try {
        place(placed->first, placed->second, module);
    } catch (...) {
        entries->remove(handle);
        throw;
    }

    return handle;
}

void ModulesService::remove(HaylenHandle module) {
    entries->remove(module);
}

void ModulesService::checkName(std::string_view name) const {
    if (name.empty()) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "A Lua module needs a name, which \"require\" takes, such as \"maps\".");
    }

    if (name == "haylen" || name.starts_with("haylen.")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The Lua module \"{}\" takes the prefix \"haylen.\", which only the modules of the engine take. Name it after the plugin, such as \"maps\", or replace the module of the engine with \"replace\".", name));
    }

    if (names.contains(name) || isInState(name, "preload") || isInState(name, "loaded")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The Lua module \"{}\" is already added. Give the module of each plugin a name of its own.", name));
    }
}

void ModulesService::checkReplaced(std::string_view name) const {
    if (name != "haylen" && !name.starts_with("haylen.")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The Lua module \"{}\" is no module of the engine, so there is nothing to replace. Add it with \"add\".", name));
    }

    if (names.contains(name)) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("Another plugin replaces the Lua module \"{}\" already. Remove its module first.", name));
    }
}

// A name that the engine or Varn gives a module of their own, such as `dataview`, is in the loaders or the loaded modules of the state.
bool ModulesService::isInState(std::string_view name, const char* table) const {
    if (state == nullptr) {
        return false;
    }

    const std::string key(name);
    const int top = lua_gettop(state);
    lua_getglobal(state, "package");
    const bool found = lua_getfield(state, top + 1, table) == LUA_TTABLE && lua_getfield(state, -1, key.c_str()) != LUA_TNIL;
    lua_settop(state, top);
    return found;
}

// A module of source compiles at once, so a mistake in it fails the call that added it, and its chunk becomes the loader that `require` calls with the name of the module. A module of objects gets a loader that builds its table. A replacement keeps the loader of the module of the engine and drops the value that scripts required, so the next `require` gets the module of the plugin.
void ModulesService::place(const std::string& name, Placed& placed, const ModuleClient& module) {
    lua_State* L = state;
    if (placed.replacement && !isInState(name, "preload")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The Lua module \"{}\" is no module of the engine of this app, so there is nothing to replace.", name));
    }

    lua_getglobal(L, "package");
    lua_getfield(L, -1, "preload");
    const std::string_view source = module.getSource();
    if (source.empty()) {
        lua_pushlightuserdata(L, this);
        lua_pushcclosure(L, &Binding::native<&ModulesService::buildObjects>, 1);
    } else {
        const std::string chunk = "=" + name;
        if (luaL_loadbufferx(L, source.data(), source.size(), chunk.c_str(), "t") != LUA_OK) {
            std::string message = lua_tostring(L, -1);
            lua_pop(L, 3);
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The source of the Lua module \"{}\" does not compile: {}", name, message));
        }
    }

    if (placed.replacement) {
        lua_getfield(L, -2, name.c_str());
        placed.replaced = Reference(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, -3, "loaded");
        lua_pushnil(L);
        lua_setfield(L, -2, name.c_str());
        lua_pop(L, 1);
    }

    lua_setfield(L, -2, name.c_str());
    lua_pop(L, 2);
    placed.inState = true;
}

// A module that leaves takes its loader and the value that scripts required out of the state, while the scripts that hold the value keep it, and a replacement puts the loader of the module of the engine back. A module that never reached the state, such as one that did not compile, leaves what is there under its name alone.
void ModulesService::forget(HaylenHandle handle) {
    for (auto entry = names.begin(); entry != names.end(); ++entry) {
        if (entry->second.handle != handle) {
            continue;
        }

        if (entry->second.inState) {
            lua_getglobal(state, "package");
            lua_getfield(state, -1, "preload");
            if (entry->second.replaced.isValid()) {
                entry->second.replaced.push(state);
            } else {
                lua_pushnil(state);
            }

            lua_setfield(state, -2, entry->first.c_str());
            lua_getfield(state, -2, "loaded");
            lua_pushnil(state);
            lua_setfield(state, -2, entry->first.c_str());
            lua_pop(state, 3);
        }

        names.erase(entry);
        return;
    }
}

// The loader of a module of objects, which `require` calls with the name of the module.
int ModulesService::buildObjects(lua_State* L) {
    const auto& service = *static_cast<const ModulesService*>(lua_touserdata(L, lua_upvalueindex(1)));
    const std::string_view name = luaL_checkstring(L, 1);
    const auto found = service.names.find(name);
    if (found == service.names.end()) {
        throw std::runtime_error(std::format("The Lua module \"{}\" left with the plugin that added it.", name));
    }

    const ModuleClient module = *service.entries->find(found->second.handle);
    const haylen::core::TypeRegistry& types = Runtime::getEngine(L).getTypes();
    const std::uint32_t count = module.getFieldCount();
    lua_createtable(L, 0, static_cast<int>(count));
    for (std::uint32_t index = 0; index < count; ++index) {
        const ModuleClient::Field field = module.getField(index);
        if (field.object.type >= types.size()) {
            throw std::invalid_argument(std::format("The field \"{}\" of the Lua module \"{}\" holds an object of a type that the app never registered.", field.name, name));
        }

        TypeObjects::push(L, types.at(field.object.type), field.object.pointer);
        lua_setfield(L, -2, std::string(field.name).c_str());
    }

    return 1;
}

} // namespace haylen::lua
