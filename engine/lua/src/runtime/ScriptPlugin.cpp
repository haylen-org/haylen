#include "haylen/lua/ScriptPlugin.hpp"

#include <lua.hpp>

#include <limits>
#include <string>
#include <vector>

#include "debug/ExecutionBudget.hpp"
#include "development/Development.hpp"
#include "development/ModuleHotReload.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "modules/BuiltInModules.hpp"
#include "runtime/Autoloads.hpp"
#include "runtime/Config.hpp"
#include "runtime/Environment.hpp"
#include "runtime/Jobs.hpp"
#include "runtime/Warnings.hpp"
#include "storage/StorageBinding.hpp"
#include "varn/runtime/Runtime.h"

namespace haylen::lua {

void ScriptPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua");
    definition.setName("Lua");
    definition.provide(*this);
    definition.hook<&ScriptPlugin::requestFrames>(haylen::core::Stages::kPlatform);
    definition.readSection(Config::kSection);
    definition.hook<&ScriptPlugin::fixedUpdate>(haylen::core::Stages::kFixedUpdate);
    definition.hook<&ScriptPlugin::update>(haylen::core::Stages::kUpdate);
    definition.hook<&ScriptPlugin::lateUpdate>(haylen::core::Stages::kLateUpdate);
    definition.hook<&ScriptPlugin::render>(haylen::core::Stages::kRender);
    definition.hook<&ScriptPlugin::ui>(haylen::core::Stages::kUi);
}

ScriptPlugin::ScriptPlugin() : warnings(std::make_unique<Warnings>()), autoloads(std::make_unique<Autoloads>()), jobs(std::make_unique<Jobs>()) {
    lua::modules::BuiltInModules::registerAll(modules);
}

// The engine lets go of its plugins once every service released the Lua values it held, so the Lua state closes here, after the modules, and the execution budget of development counts the memory that the state frees as it closes.
ScriptPlugin::~ScriptPlugin() {
    jobs.reset();
    autoloads.reset();
    modules.clear();
    runtime.reset();

    if (session != nullptr) {
        Development::of(*session).getExecutionBudget().detach();
    }
}

// The plugin reads the settings of the `lua` section of `haylen.json` as it starts, which the application validated before the engine started.
void ScriptPlugin::start(haylen::core::Engine& engine) {
    config = std::make_unique<const Config>(Config::fromConfig(engine.getConfig()));
    owner = &engine;
    session = engine.getDevelopmentSession();
    runtime = std::make_unique<varn::runtime::Runtime>(engine.getJobs().getScheduler(), std::vector<std::string>{"haylen", std::string(engine.getPackage().getName())}, 1);

    // The events of the Lua layer register before any script listens to an event by its name.
    haylen::core::TypeRegistry& types = engine.getTypes();
    Autoloads::registerEvents(types);
    lua::storage::StorageBinding::registerEvents(types);
    ModuleHotReload::registerEvents(types);

    lua_State* L = runtime->luaState();
    Environment::install(engine, L);
    warnings->install(L);
    for (std::size_t index = 0; index < modules.size(); ++index) {
        install(modules[index]);
    }

    if (session != nullptr) {
        attachBudget(engine, L);
    }

    if (!engine.hasNativeAccess()) {
        Environment::withholdNativeAccess(L);
    }

    Environment::checkModules(engine);

    // The app stops while the error screen shows, so its autoloads hear no input, like its scenes.
    // clang-format off
    engine.getInput().listen([this, &engine](const haylen::platform::Event& event) {
        if (engine.getError() == nullptr) {
            autoloads->event(engine, event);
        }
    }, getLifetime());
    // clang-format on
}

void ScriptPlugin::install(Module& module) {
    module.install(*owner, runtime->luaState());
}

// The budget of development holds the hooks of Lua from before the code of the app runs until the state closed, so `debug.sethook` is refused, and it cancels the app through the engine once its code ran too long in one entry of the host or took too much memory.
void ScriptPlugin::attachBudget(haylen::core::Engine& engine, lua_State* L) {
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
    Development::of(*session).getExecutionBudget().attach(L, {.time = config->executionBudget, .memory = config->memoryBudget}, cancel, stage);

    lua::debug::ExecutionBudget::guardMessageHandlers(L);
    lua::debug::ExecutionBudget::guardFinalizers(L);
    lua_getglobal(L, "debug");
    lua_pushcfunction(L, &refuseHook);
    lua_setfield(L, -2, "sethook");
    lua_pop(L, 1);
}

int ScriptPlugin::refuseHook(lua_State* L) {
    return luaL_error(L, "The function \"debug.sethook\" is not available in development, where the execution budget and the debugger of the engine hold the hooks of Lua.");
}

// The app stops its autoloads before the plugins stop, and the jobs and the modules let go of their Lua values here, while every plugin of the engine still runs.
void ScriptPlugin::stop(haylen::core::Engine& engine) {
    autoloads->stop(engine);
    jobs->stop();
    for (std::size_t index = modules.size(); index > 0; --index) {
        modules[index - 1].stop(engine);
    }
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
    const haylen::core::SceneView& view = *context.view;
    if (view.current) {
        autoloads->ui();
    }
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

Autoloads& ScriptPlugin::getAutoloads() noexcept {
    return *autoloads;
}

Jobs& ScriptPlugin::getJobs() noexcept {
    return *jobs;
}

} // namespace haylen::lua
