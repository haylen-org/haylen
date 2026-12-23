#include "development/HotReloadBinding.hpp"

#include <array>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "development/ModuleGraph.hpp"
#include "development/ScriptedReloadHandler.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "modules/HotReloadModule.hpp"
#include "runtime/Config.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::development {

int HotReloadBinding::active(lua_State* L) {
    Stack::push(L, Runtime::getEngine(L).getService<haylen::platform::HotReloadPlugin>().isActive());
    return 1;
}

int HotReloadBinding::mode(lua_State* L) {
    Stack::push(L, haylen::core::EnumNames<haylen::lua::Config::Reload>::name(Runtime::getEngine(L).getService<ScriptPlugin>().getConfig().reload));
    return 1;
}

// Returns `keep(key, create)`: the value the module kept under the key in its previous load, or the result of `create()`, which it keeps. Outside development every call creates.
int HotReloadBinding::keep(lua_State* L) {
    luaL_checktype(L, 1, LUA_TSTRING);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_settop(L, 2);
    ModuleGraph* graph = Runtime::getEngine(L).getService<ScriptPlugin>().getModule<modules::HotReloadModule>().getGraph();
    if (graph == nullptr) {
        lua_call(L, 0, 1);
        return 1;
    }

    if (graph->getLoading().empty()) {
        throw std::runtime_error("The function \"keep\" works only while a module loads.");
    }

    graph->pushKept(L, lua_tostring(L, 1), 2);
    return 1;
}

// Marks the module that loads, so that a change to its file restarts the app instead of reloading the module.
int HotReloadBinding::restartOnChange(lua_State* L) {
    ModuleGraph* graph = Runtime::getEngine(L).getService<ScriptPlugin>().getModule<modules::HotReloadModule>().getGraph();
    if (graph == nullptr) {
        return 0;
    }

    ModuleGraph::Module* module = graph->find(graph->getLoading());
    if (module == nullptr) {
        throw std::runtime_error("The function \"restartOnChange\" works only while a module loads.");
    }

    module->restartOnChange = true;
    return 0;
}

// Adds a handler with `addHandler({folder, extension}, fn, {owner})`, where `fn(path)` answers the change of each file it takes and the sentence that tells why, and returns its connection.
int HotReloadBinding::addHandler(lua_State* L) {
    const std::optional<Options> fields = Options::find(L, 1, {kRuleFields});
    luaL_argexpected(L, fields.has_value(), 1, "table");
    haylen::io::PackageWatcher::Rule rule;
    fields->read("folder", rule.folder);
    fields->read("extension", rule.extension);
    luaL_checktype(L, 2, LUA_TFUNCTION);

    const Owners::Listener listener = Owners::readListener(L, 2, 3);
    auto handler = std::make_shared<ScriptedReloadHandler>(Runtime::getMainThread(L), listener.function);
    haylen::platform::HotReloadPlugin& plugin = Runtime::getEngine(L).getService<haylen::platform::HotReloadPlugin>();
    haylen::core::Connection connection = plugin.addHandler(std::move(rule), std::move(handler), listener.lifetime);
    Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int HotReloadBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"active", &Binding::native<&active>},
        {"mode", &Binding::native<&mode>},
        {"keep", &Binding::native<&keep>},
        {"restartOnChange", &Binding::native<&restartOnChange>},
        {"addHandler", &Binding::native<&addHandler>},
        {nullptr, nullptr},
    });
    Binding::newModule(L, functions.data());
    return 1;
}

void HotReloadBinding::install(lua_State* L) {
    Binding::preload(L, "haylen.hotReload", &Binding::native<&open>);
}

} // namespace haylen::lua::development
