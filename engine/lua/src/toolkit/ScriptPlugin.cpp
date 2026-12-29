#include "haylen/lua/ScriptPlugin.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "development/Development.hpp"
#include "development/ExecutionBudget.hpp"
#include "development/ModuleHotReload.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/lua/AppModules.hpp"
#include "haylen/lua/AutoloadsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SearchersClient.hpp"
#include "haylen/lua/ServicesClient.hpp"
#include "haylen/lua/TypeTable.hpp"
#include "haylen/net/HttpInterceptorChain.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Window.hpp"
#include "modules/BuiltInModules.hpp"
#include "runtime/Autoloads.hpp"
#include "runtime/AutoloadsService.hpp"
#include "runtime/Collector.hpp"
#include "runtime/Config.hpp"
#include "runtime/Environment.hpp"
#include "runtime/Jobs.hpp"
#include "runtime/ModulesService.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PublishedServices.hpp"
#include "runtime/SearchersService.hpp"
#include "runtime/Warnings.hpp"
#include "storage/StorageBinding.hpp"
#include "varn/http/HttpClientModule.h"
#include "varn/runtime/Runtime.h"

namespace haylen::lua {

void ScriptPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua");
    definition.setName("Lua");
    definition.provide(*this);
    definition.provide(ModulesClient::kName, addedModules->getObject());
    definition.provide(SearchersClient::kName, searchers->getObject());
    definition.provide(AutoloadsClient::kName, addedAutoloads->getObject());
    definition.provide(ServicesClient::kName, publishedServices->getObject());
    definition.require(haylen::core::PluginsClient::kName, pluginsObject);
    definition.require(haylen::core::LifetimesClient::kName, lifetimesObject);
    definition.require(haylen::net::HttpInterceptorChain::kService, httpChainObject);
    definition.hook<&ScriptPlugin::requestFrames>(haylen::core::Stages::kPlatform);
    definition.readSection(Config::kSection);
    definition.hook<&ScriptPlugin::fixedUpdate>(haylen::core::Stages::kFixedUpdate);
    definition.hook<&ScriptPlugin::update>(haylen::core::Stages::kUpdate);
    definition.hook<&ScriptPlugin::lateUpdate>(haylen::core::Stages::kLateUpdate);
    definition.hook<&ScriptPlugin::render>(haylen::core::Stages::kRender);
    definition.hook<&ScriptPlugin::ui>(haylen::core::Stages::kUi);
    definition.hook<&ScriptPlugin::endFrame>(haylen::core::Stages::kEndFrame);
    definition.hook<&ScriptPlugin::overlay>(haylen::core::Stages::kOverlay, {.before = {"haylen.content", "haylen.platform.return-hold", "haylen.debug"}, .after = {}});
}

ScriptPlugin::ScriptPlugin() : warnings(std::make_unique<Warnings>()), addedModules(std::make_unique<ModulesService>()), searchers(std::make_unique<SearchersService>()), publishedServices(std::make_unique<PublishedServices>()), autoloads(std::make_unique<Autoloads>()), addedAutoloads(std::make_unique<AutoloadsService>(*autoloads)), jobs(std::make_unique<Jobs>()) {
    lua::modules::BuiltInModules::addAll(modules, AppModules::getEntries());
}

ScriptPlugin::~ScriptPlugin() = default;

// Every service released the Lua values it held by now, so the Lua state closes here, after the owner of the scripts ended with what they registered through the contract and after the modules, and the execution budget of development counts the memory that the state frees as it closes.
void ScriptPlugin::releaseObjects() noexcept {
    if (scripts != 0) {
        getLifetimes().end(scripts);
    }

    jobs.reset();
    addedAutoloads.reset();
    autoloads.reset();
    modules.clear();
    addedModules->detach();
    if (runtime != nullptr) {
        Environment::withdrawEngine(runtime->luaState());
    }

    collector.reset();
    runtime.reset();

    if (const std::shared_ptr<development::ExecutionBudget> budget = getBudget()) {
        budget->detach();
    }
}

std::shared_ptr<development::ExecutionBudget> ScriptPlugin::getBudget() const noexcept {
    if (session != nullptr) {
        return development::Development::of(*session).getExecutionBudget();
    }

    return embeddedBudget;
}

// The plugin reads the settings of the `lua` section of `haylen.json` as it starts, which the application validated before the engine started.
void ScriptPlugin::start(haylen::core::Engine& engine) {
    config = std::make_unique<const Config>(Config::fromConfig(engine.getConfig()));
    owner = &engine;
    scripts = getLifetimes().create({});
    session = engine.getDevelopmentSession();
    runtime = std::make_unique<varn::runtime::Runtime>(engine.getJobs().getScheduler(), std::vector<std::string>{"haylen", std::string(engine.getPackage().getName())}, 1, varn::runtime::Runtime::Options{.seed = config->hashSeed});
    TypeTable::open(runtime->luaState());
    varn::http::HttpClientModule::setInterceptor(runtime->luaState(), engine.getService<haylen::net::HttpInterceptorChain>().getHook(haylen::net::HttpInterceptorChain::Origin::App));

    // The events of the Lua layer register before any script listens to an event by its name.
    haylen::core::TypeRegistry& types = engine.getTypes();
    Autoloads::addEvents(types);
    lua::storage::StorageBinding::addEvents(types);
    development::ModuleHotReload::addEvents(types);

    lua_State* L = runtime->luaState();
    Environment::install(engine, L);
    warnings->install(L);
    for (std::size_t index = 0; index < modules.size(); ++index) {
        install(modules[index]);
    }
    refuseUnlinked(L);

    addedModules->start(haylen::core::LifetimesClient(lifetimesObject));
    addedModules->attach(L);
    searchers->start(haylen::core::LifetimesClient(lifetimesObject));
    searchers->attach(L);
    addedAutoloads->start(haylen::core::LifetimesClient(lifetimesObject), engine);
    publishedServices->start(haylen::core::LifetimesClient(lifetimesObject));

    // An embedded app runs with a budget whether or not it runs in development, so a loop that never ends or a leak stops that app alone.
    if (session != nullptr) {
        attachBudget(engine, L, *development::Development::of(*session).getExecutionBudget());
    } else if (engine.getBudget().has_value()) {
        embeddedBudget = std::make_shared<development::ExecutionBudget>();
        attachBudget(engine, L, *embeddedBudget);
    }

    if (!engine.hasNativeAccess()) {
        Environment::withholdNativeAccess(L);
    }

    Environment::checkModules(engine);
    if (config->collector == Config::Collector::Engine) {
        startCollector(engine);
    } else {
        lua_gc(L, LUA_GCINC);
    }
}

// The memory that a scene held is free before the next one loads, and what only dead values of scripts held leaves with the assets that nothing holds as the system runs short of memory.
void ScriptPlugin::startCollector(haylen::core::Engine& engine) {
    collector = std::make_unique<Collector>(runtime->luaState());
    engine.getEvents().on<haylen::core::Engine::MemoryReclaim>([this](const haylen::core::Engine::MemoryReclaim&, haylen::core::EventBus::Event&) { collector->collect(); }, {.owner = getLifetime()});
}

// The steps of the collector take a part of the time that the frame has left once the GPU took it.
void ScriptPlugin::endFrame(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext&) {
    if (!collector) {
        return;
    }

    const float refresh = engine.getDisplays().getWindowDisplay().refreshRate;
    const std::optional<int> asked = engine.getWindow().getFrameRate();
    const double shown = refresh > 0.0F ? static_cast<double>(refresh) : kPlainRefresh;
    const double interval = 1.0 / (asked ? std::min(shown, static_cast<double>(*asked)) : shown);
    collector->step(Collector::Duration(interval - engine.getProfiler().getElapsedSeconds()));
}

void ScriptPlugin::install(Module& module) {
    lua_State* L = runtime->luaState();
    // A replacement whose plugin the app leaves out keeps the module of the engine.
    if (!holdsPlugin(module.getPlugin())) {
        if (module.isReplacement()) {
            return;
        }

        const std::string name(module.getName());
        Binding::preload(L, name.c_str(), &Binding::native<&ScriptPlugin::refuseModule>);
        return;
    }

    module.install(*owner, L);
    installed.push_back(&module);
}

bool ScriptPlugin::holdsPlugin(std::string_view id) const {
    const haylen::core::PluginsClient plugins = getPlugins();
    const std::uint32_t count = plugins.getCount();
    for (std::uint32_t index = 0; index < count; ++index) {
        if (plugins.describe(index).id == id) {
            return true;
        }
    }

    return false;
}

// The modules of the optional plugins that the program of the app does not link answer `require` with the plugin they need, as the modules of the plugins that the app removes do.
void ScriptPlugin::refuseUnlinked(lua_State* L) {
    for (const AppModules::Optional& optional : AppModules::kOptional) {
        if (!hasModule(optional.name)) {
            const std::string name(optional.name);
            Binding::preload(L, name.c_str(), &Binding::native<&ScriptPlugin::refuseModule>);
        }
    }
}

bool ScriptPlugin::hasModule(std::string_view name) const {
    for (std::size_t index = 0; index < modules.size(); ++index) {
        if (modules[index].getName() == name) {
            return true;
        }
    }

    return false;
}

// The loader of a module whose plugin the app left out, which `require` calls with the name of the module.
int ScriptPlugin::refuseModule(lua_State* L) {
    const std::string_view name = luaL_checkstring(L, 1);
    const Modules& added = Runtime::getEngine(L).getService<ScriptPlugin>().modules;
    std::string plugin(AppModules::findPlugin(name));
    for (std::size_t index = 0; index < added.size(); ++index) {
        if (added[index].getName() == name && !added[index].isReplacement()) {
            plugin = std::string(added[index].getPlugin());
        }
    }

    const std::string removal = haylen::core::Engine::findPluginRemoval(Runtime::getEngine(L).getConfig().engine.remove, plugin);
    if (!removal.empty() && removal != plugin) {
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" needs the plugin \"" + plugin + "\", which builds on \"" + removal + "\", and this app leaves both out. Take \"" + removal + "\" out of \"engine.remove\" in \"haylen.json\".");
    }

    if (!plugin.empty()) {
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" needs the plugin \"" + plugin + "\", which this app leaves out. Take \"" + plugin + "\" out of \"engine.remove\" in \"haylen.json\", or add the plugin in the application.");
    }

    // A script can hand the loader to another name, which no module of the engine has.
    throw std::runtime_error("The Lua module \"" + std::string(name) + "\" is no module of the engine, so it has no plugin that this app leaves out.");
}

// The budget holds the hooks of Lua from before the code of the app runs until the state closed, so `debug.sethook` is refused, and it cancels the app through the engine once its code ran too long in one entry of the host or took too much memory. The budget of an embedded app takes the limits that the app around it gives, and the budget of development those of the `lua` section of `haylen.json`.
void ScriptPlugin::attachBudget(haylen::core::Engine& engine, lua_State* L, development::ExecutionBudget& budget) {
    // clang-format off
    const auto cancel = [&engine](const haylen::core::AppError& error) {
        engine.cancel(error);
    };
    const auto stage = [&engine]() -> std::string_view {
        if (engine.getPhase() == haylen::core::Engine::Phase::Reload) {
            return "reload";
        }
        return engine.getProfiler().getScopeName();
    };
    // clang-format on
    const std::optional<haylen::core::Engine::Budget>& embedded = engine.getBudget();
    const development::ExecutionBudget::Limits limits = embedded ? development::ExecutionBudget::Limits{.time = embedded->time, .memory = embedded->memory} : development::ExecutionBudget::Limits{.time = config->executionBudget, .memory = config->memoryBudget};
    budget.attach(L, limits, cancel, stage);

    lua::development::ExecutionBudget::guardMessageHandlers(L);
    lua::development::ExecutionBudget::guardFinalizers(L);
    lua_getglobal(L, "debug");
    lua_pushcfunction(L, &Binding::native<&refuseHook>);
    lua_setfield(L, -2, "sethook");
    lua_pop(L, 1);
}

int ScriptPlugin::refuseHook(lua_State*) {
    throw std::runtime_error("The function \"debug.sethook\" is not available in development or in an embedded app, where the execution budget and the debugger of the engine hold the hooks of Lua.");
}

// The app stops its autoloads before the plugins of the engine stop, after the Lua parts of the plugins of the app, which stop first since they start last. The scenes that the stop of the app or of an autoload brought back leave next, and then every owner of the scripts ends, with what registered without one, while every plugin of the engine and the Lua state still run, so nothing of the engine keeps a function of the app until the state closed. The jobs and the modules let go of their Lua values last, and every step runs even when one before it fails.
void ScriptPlugin::stop(haylen::core::Engine& engine) {
    // clang-format off
    const auto attempt = [&engine](const auto& step) {
        try {
            step();
        } catch (const std::exception& exception) {
            engine.reportError(exception);
        }
    };
    // clang-format on

    attempt([this, &engine] { autoloads->stop(engine); });
    if (haylen::core::SceneManager* scenes = engine.findService<haylen::core::SceneManager>()) {
        attempt([scenes] { scenes->close(); });
    }

    Owners::releaseAll(runtime->luaState());
    attempt([this] { jobs->stop(); });
    for (std::size_t index = installed.size(); index > 0; --index) {
        attempt([this, &engine, index] { installed[index - 1]->stop(engine); });
    }

    installed.clear();
}

void ScriptPlugin::fixedUpdate(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    autoloads->fixedUpdate(engine, stepSeconds);
}

void ScriptPlugin::update(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    autoloads->update(engine, deltaSeconds);
    jobs->update();
}

void ScriptPlugin::lateUpdate(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    autoloads->lateUpdate(engine, deltaSeconds);
}

// The autoloads draw once in each frame, in the view of the current scenes.
void ScriptPlugin::render(haylen::core::Engine&, const haylen::core::Plugin::StageContext& context) {
    if (!context.view->current) {
        return;
    }

    autoloads->render();
}

void ScriptPlugin::ui(haylen::core::Engine&, const haylen::core::Plugin::StageContext& context) {
    if (context.view->current) {
        autoloads->ui();
    }
}

// The autoloads draw above every view and its transition once in each frame that draws, under the update screen, the hold of a launched app and the debug tools, and an app that failed draws none.
void ScriptPlugin::overlay(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext&) {
    if (engine.getError() != nullptr) {
        return;
    }

    autoloads->overlay();
}

void ScriptPlugin::requestFrames(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool ScriptPlugin::isMoving() const {
    return jobs->isAnimating();
}

lua_State* ScriptPlugin::getState() const noexcept {
    return runtime->luaState();
}

varn::runtime::Runtime& ScriptPlugin::getRuntime() noexcept {
    return *runtime;
}

const Config& ScriptPlugin::getConfig() const noexcept {
    return *config;
}

AutoloadsService& ScriptPlugin::getAddedAutoloads() noexcept {
    return *addedAutoloads;
}

Autoloads& ScriptPlugin::getAutoloads() noexcept {
    return *autoloads;
}

Jobs& ScriptPlugin::getJobs() noexcept {
    return *jobs;
}

PublishedServices& ScriptPlugin::getPublishedServices() noexcept {
    return *publishedServices;
}

haylen::core::PluginsClient ScriptPlugin::getPlugins() const noexcept {
    return haylen::core::PluginsClient(pluginsObject);
}

haylen::core::LifetimesClient ScriptPlugin::getLifetimes() const noexcept {
    return haylen::core::LifetimesClient(lifetimesObject);
}

HaylenOwner ScriptPlugin::getScripts() const noexcept {
    return scripts;
}

} // namespace haylen::lua
