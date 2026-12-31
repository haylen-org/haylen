#include "haylen/lua/Application.hpp"

#include <memory>
#include <string>

#include "development/DebuggerPlugin.hpp"
#include "development/DeterminismCheckPlugin.hpp"
#include "development/Development.hpp"
#include "development/ExecutionBudgetPlugin.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "runtime/Autoloads.hpp"
#include "runtime/AutoloadsService.hpp"
#include "runtime/Config.hpp"
#include "runtime/Environment.hpp"
#include "runtime/ScriptedPlugin.hpp"

namespace haylen::lua {

void Application::configure(haylen::core::AppConfig& config) {
    static_cast<void>(Config::fromConfig(config));
}

// The tools of development follow the Lua state, so they start after the script plugin made it, and the Lua parts of the plugins of the app start after them, so the debugger halts in their files.
void Application::configurePlugins(haylen::core::PluginSet& set) {
    set.addBuiltIn(std::make_unique<ScriptPlugin>());
    set.addBuiltIn(std::make_unique<lua::development::ExecutionBudgetPlugin>());
    set.addBuiltIn(std::make_unique<lua::development::DebuggerPlugin>());
    set.addBuiltIn(std::make_unique<lua::development::DeterminismCheckPlugin>());
    if (const haylen::io::Package* package = set.findPackage()) {
        ScriptedPlugin::addAll(set, *package);
    }
}

void Application::prepareDevelopment(haylen::platform::DevelopmentSession& session) {
    static_cast<void>(lua::development::Development::of(session));
}

// An engine that a background task started runs `source/background.lua` where the app has it, without the autoloads, which belong to the app that people see, and starts again as that app once the app comes to the foreground, such as when its window opens. The start waits for what holds it, such as the content that the app needs, so the app may have come to the foreground before it, and that moment tells the listeners nothing any more. The engine then starts again at once and leaves the script out, which draws nothing for the person who looks at the window.
void Application::start(haylen::core::Engine& engine) {
    ScriptPlugin& script = engine.getService<ScriptPlugin>();
    const std::string background = std::string(haylen::io::Path::kSourceFolder) + "/background.lua";
    if (engine.getLaunchReason() == haylen::core::BackgroundTasks::kLaunchReason && engine.getPackage().exists(background)) {
        if (isInForeground(engine)) {
            engine.requestRestart();
            return;
        }

        const haylen::core::EventBus::Options options{.channel = {}, .priority = haylen::core::EventBus::kAfterApp, .once = false, .owner = script.getLifetime(), .filter = {}};
        engine.getEvents().on<haylen::core::Engine::AppActive>([&engine](const haylen::core::Engine::AppActive&, haylen::core::EventBus::Event&) { engine.requestRestart(); }, options);
        engine.getEvents().on<haylen::core::Engine::AppInactive>([&engine](const haylen::core::Engine::AppInactive&, haylen::core::EventBus::Event&) { engine.requestRestart(); }, options);
        Environment::runModule(script.getState(), engine.getPackage(), background);
        return;
    }

    script.getAddedAutoloads().begin(script.getState());
    for (const std::string& module : script.getConfig().autoloads) {
        script.getAutoloads().add(script.getState(), Autoloads::getName(module), module);
    }

    Environment::runModule(script.getState(), engine.getPackage(), std::string(haylen::io::Path::kSourceFolder) + "/main.lua");
}

// An engine without a window is in the foreground only while a display of a plugin shows it, which leaves it inactive, and it counts as active until the player told it the state of the platform.
bool Application::isInForeground(const haylen::core::Engine& engine) noexcept {
    return engine.isWindowAttached() || engine.getAppState() == haylen::core::Engine::AppState::Inactive;
}

void Application::stop(haylen::core::Engine& engine) {
    ScriptPlugin& script = engine.getService<ScriptPlugin>();
    script.getAddedAutoloads().end();
    script.getAutoloads().stop(engine);
}

} // namespace haylen::lua
