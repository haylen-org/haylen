#include "runtime/ModulesService.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "toolkit/ModuleReplacement.hpp"

namespace haylen::lua {

void ModulesService::start(haylen::core::LifetimesClient lifetimes) {
    entries.emplace(ModulesClient::kName, lifetimes);
    entries->setLeaving([this](HaylenHandle handle) { forget(handle); });
}

void ModulesService::attach(lua_State* L) {
    state = L;
    for (auto& [name, layers] : names) {
        for (Layer& layer : layers) {
            place(name, layer, *entries->find(layer.handle));
        }
    }
}

void ModulesService::detach() noexcept {
    for (auto& [name, layers] : names) {
        for (Layer& layer : layers) {
            layer.loader.reset();
            layer.inner.reset();
            layer.inState = false;
        }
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
    const std::string key(name);
    std::vector<Layer>& layers = names[key];
    layers.push_back({.handle = handle, .replacement = replacement, .inState = false, .loader = {}, .inner = {}});
    if (state == nullptr) {
        return handle;
    }

    try {
        place(key, layers.back(), module);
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

// A module of source compiles at once, so a mistake in it fails the call that added it, and its chunk becomes the loader that `require` calls with the name of the module. A module of objects gets a loader that builds its table. A replacement stands in front of what the module held, which its function receives as `inner`, and drops the value that scripts required, so the next `require` gets the module of the plugin.
void ModulesService::place(const std::string& name, Layer& layer, const ModuleClient& module) {
    lua_State* L = state;
    if (layer.replacement && !isInState(name, "preload")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The Lua module \"{}\" is no module of the engine of this app, so there is nothing to replace.", name));
    }

    const std::string_view source = module.getSource();
    if (source.empty()) {
        lua_pushlightuserdata(L, this);
        lua_pushinteger(L, static_cast<lua_Integer>(layer.handle));
        lua_pushcclosure(L, &Binding::native<&ModulesService::buildObjects>, 2);
    } else {
        const std::string chunk = "=" + name;
        if (luaL_loadbufferx(L, source.data(), source.size(), chunk.c_str(), "t") != LUA_OK) {
            std::string message = lua_tostring(L, -1);
            lua_pop(L, 1);
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The source of the Lua module \"{}\" does not compile: {}", name, message));
        }
    }

    if (layer.replacement) {
        ModuleReplacement::push(L, name.c_str());
        layer.inner = Reference(L, -1);
        lua_pop(L, 1);
        layer.loader = Reference(L, -1);
    }

    ModuleReplacement::setLoader(L, name.c_str());
    layer.inState = true;
}

// A module that never reached the state, such as one that did not compile, leaves what is there under its name alone.
void ModulesService::forget(HaylenHandle handle) {
    for (auto entry = names.begin(); entry != names.end(); ++entry) {
        auto& [name, layers] = *entry;
        const auto leaving = std::ranges::find(layers, handle, &Layer::handle);
        if (leaving == layers.end()) {
            continue;
        }

        if (leaving->inState) {
            takeOut(name, layers, static_cast<std::size_t>(leaving - layers.begin()));
        }

        layers.erase(leaving);
        if (layers.empty()) {
            names.erase(entry);
        }

        return;
    }
}

// A module that leaves takes its loader and the value that scripts required out of the state, while the scripts that hold the value keep it. The last replacement gives the name back to what it stood in front of. One that leaves from between others hands what it stood in front of to the next one, and the ones above it build their modules again at the next `require`.
void ModulesService::takeOut(const std::string& name, std::vector<Layer>& layers, std::size_t index) {
    Layer& leaving = layers[index];
    if (!leaving.replacement) {
        lua_pushnil(state);
        ModuleReplacement::setLoader(state, name.c_str());
        return;
    }

    leaving.inner.push(state);
    if (index + 1 == layers.size()) {
        ModuleReplacement::restore(state, name.c_str());
        return;
    }

    Layer& above = layers[index + 1];
    above.loader.push(state);
    lua_insert(state, -2);
    ModuleReplacement::setInner(state);
    above.inner = std::move(leaving.inner);
    for (std::size_t upper = index + 2; upper < layers.size(); ++upper) {
        layers[upper].inner.push(state);
        ModuleReplacement::dropValue(state);
    }

    layers.back().loader.push(state);
    ModuleReplacement::setLoader(state, name.c_str());
}

// The loader of a module of objects, which `require` calls with the name of the module.
int ModulesService::buildObjects(lua_State* L) {
    const auto& service = *static_cast<const ModulesService*>(lua_touserdata(L, lua_upvalueindex(1)));
    const std::string_view name = luaL_checkstring(L, 1);
    const std::optional<ModuleClient> found = service.entries->find(static_cast<HaylenHandle>(lua_tointeger(L, lua_upvalueindex(2))));
    if (!found) {
        throw std::runtime_error(std::format("The Lua module \"{}\" left with the plugin that added it.", name));
    }

    const ModuleClient& module = *found;
    const haylen::core::TypeRegistry& types = Runtime::getEngine(L).getTypes();
    const std::uint32_t count = module.getFieldCount();
    lua_createtable(L, 0, static_cast<int>(count));
    for (std::uint32_t index = 0; index < count; ++index) {
        const ModuleClient::Field field = module.getField(index);
        if (field.object.type >= types.size()) {
            throw std::invalid_argument(std::format("The field \"{}\" of the Lua module \"{}\" holds an object of a type that the app never registered.", field.name, name));
        }

        RegisteredObjects::push(L, field.object);
        lua_setfield(L, -2, std::string(field.name).c_str());
    }

    return 1;
}

} // namespace haylen::lua
