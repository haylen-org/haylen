#include "haylen/lua/Application.hpp"

#include <memory>
#include <string>

#include "development/DebuggerPlugin.hpp"
#include "development/ExecutionBudgetPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "runtime/Autoloads.hpp"
#include "runtime/Config.hpp"
#include "runtime/Environment.hpp"

namespace haylen::lua {

const std::array<std::string_view, 1> Application::kSections{Config::kSection};

void Application::configure(haylen::core::AppConfig& config) {
    (void)Config::fromConfig(config);
}

// The tools of development follow the Lua state, so they start after the script plugin made it.
void Application::configurePlugins(haylen::core::PluginSet& set) {
    set.addBuiltIn(std::make_unique<ScriptPlugin>());
    set.addBuiltIn(std::make_unique<lua::development::ExecutionBudgetPlugin>());
    set.addBuiltIn(std::make_unique<lua::development::DebuggerPlugin>());
}

void Application::start(haylen::core::Engine& engine) {
    ScriptPlugin& script = engine.getService<ScriptPlugin>();
    for (const std::string& module : script.getConfig().autoloads) {
        script.getAutoloads().add(script.getState(), Autoloads::getName(module), module);
    }

    Environment::runModule(script.getState(), engine.getPackage(), std::string(haylen::io::Path::kSourceDirectory) + "/main.lua");
}

void Application::stop(haylen::core::Engine& engine) {
    engine.getService<ScriptPlugin>().getAutoloads().stop(engine);
}

} // namespace haylen::lua
