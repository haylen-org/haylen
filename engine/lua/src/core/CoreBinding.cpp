#include "core/CoreBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/CancellationBinding.hpp"
#include "core/ClassBinding.hpp"
#include "core/EventsBinding.hpp"
#include "core/TaskBinding.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/Autoloads.hpp"
#include "runtime/Config.hpp"

namespace haylen::lua::core {

// Stops the app with `haylen.quit(options)`, whose `status` option is the exit status of the process, 0 by default.
int CoreBinding::rootQuit(lua_State* L) {
    std::uint8_t status = 0;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kQuitFields});
        fields.read("status", status);
    }

    lua::Runtime::getEngine(L).quit(status);
    return 0;
}

// Runs the app package at a path of the file system with `haylen.launch(path, options)` once this frame ends, named after the option `address` that it came from when its `haylen.json` names no identifier, in development when the option `developmentServer` names the server that sends its saved files, without native code when `nativeAccess` is false, with the colors of `returnOverlay` and the gestures of `returnHold` for the hold that leaves it, and the app that launched it starts again when it quits.
int CoreBinding::rootLaunch(lua_State* L) {
    haylen::core::Engine::Launch launch{.package = lua::Stack::read<std::string_view>(L, 1)};
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fieldsAt2(L, 2, {kLaunchFields});
        lua_getfield(L, 2, "address");
        const bool named = !lua_isnil(L, -1);
        lua_pop(L, 1);
        if (named) {
            std::string address;
            fieldsAt2.read("address", address);
            launch.address = std::move(address);
        }
        fieldsAt2.read("developmentServer", launch.developmentServer);
        fieldsAt2.read("nativeAccess", launch.nativeAccess);

        lua_getfield(L, 2, "returnOverlay");
        if (!lua_isnil(L, -1)) {
            lua::Table::requireType(L, "returnOverlay", LUA_TTABLE);
            const lua::Options topFields(L, -1, {kReturnOverlayFields});
            topFields.read("panel", launch.returnOverlay.panel);
            topFields.read("border", launch.returnOverlay.border);
            topFields.read("text", launch.returnOverlay.text);
            topFields.read("track", launch.returnOverlay.track);
            topFields.read("progress", launch.returnOverlay.progress);
        }
        lua_pop(L, 1);

        lua_getfield(L, 2, "returnHold");
        if (!lua_isnil(L, -1)) {
            lua::Table::requireType(L, "returnHold", LUA_TTABLE);
            const lua::Options topFields(L, -1, {kReturnHoldFields});
            topFields.read("escape", launch.returnHold.escape);
            topFields.read("playPause", launch.returnHold.playPause);
            topFields.read("gamepad", launch.returnHold.gamepad);
            topFields.read("fingers", launch.returnHold.fingers);
            topFields.read("back", launch.returnHold.back);
        }
        lua_pop(L, 1);
    }

    lua::Runtime::getEngine(L).requestLaunch(std::move(launch));
    return 0;
}

// Opens the package and reads its `haylen.json` and the logo of its splash, which a package without one leaves empty. A package that cannot open fails with the reason.
CoreBinding::PackageInfo CoreBinding::readPackageInfo(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        throw std::invalid_argument("No app package is at \"" + path.string() + "\". Name a folder or a zip file that holds \"haylen.json\".");
    }

    const std::unique_ptr<haylen::io::Package> package = haylen::io::Package::open(path);
    const haylen::core::AppConfig config = haylen::core::AppConfig::fromPackageKeepingSections(*package);
    PackageInfo info{.name = config.name, .identifier = config.identifier, .version = config.version, .build = config.build, .logo = config.splash.logo};
    if (!info.logo.empty()) {
        info.logoBytes = package->read(haylen::io::Path::asset(info.logo));
    }

    return info;
}

void CoreBinding::pushPackageInfo(lua_State* L, const PackageInfo& info) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, info.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, info.identifier);
    lua_setfield(L, -2, "identifier");
    lua::Stack::push(L, info.version);
    lua_setfield(L, -2, "version");
    lua_pushinteger(L, info.build);
    lua_setfield(L, -2, "build");

    if (info.logo.empty()) {
        return;
    }

    lua::Stack::push(L, info.logo);
    lua_setfield(L, -2, "logo");
    lua_pushlstring(L, reinterpret_cast<const char*>(info.logoBytes.data()), info.logoBytes.size());
    lua_setfield(L, -2, "logoBytes");
}

// Reads what an app package says about itself with `haylen.packageInfoAsync(path, {owner, cancel})` on the I/O pool, such as the name and the logo that a list of downloaded apps shows, and resolves on a later frame. A read that the owner or the cancellation gives up before it starts never runs, and one that already runs finishes without reaching the app.
int CoreBinding::rootPackageInfo(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::filesystem::path path(lua::Stack::read<std::string_view>(L, 1));
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([path = std::move(path)] { return readPackageInfo(path); }, [promise](haylen::core::Result<PackageInfo> result) {
        if (result.isOk()) {
            promise.settle(std::move(result), &pushPackageInfo);
            return;
        }

        haylen::core::Failure failure = std::move(result).getFailure();
        failure.message = "The app package could not be read. " + failure.message;
        promise.reject(std::move(failure));
    }, {.owner = cancellation->getLifetime(), .pool = haylen::core::JobSystem::Pool::Io});
    // clang-format on
    promise.tie(L, 2, "haylen.packageInfoAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int CoreBinding::rootLaunched(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isLaunched());
    return 1;
}

int CoreBinding::rootLaunchReason(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getLaunchReason());
    return 1;
}

int CoreBinding::rootAppVariant(lua_State* L) {
    const haylen::core::Engine::AppVariant variant = lua::Runtime::getEngine(L).getAppVariant();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Engine::AppVariant>::name(variant));
    return 1;
}

// Returns the launch arguments of the app as a new list of strings.
int CoreBinding::rootLaunchArguments(lua_State* L) {
    const std::span<const std::string> arguments = lua::Runtime::getEngine(L).getLaunchArguments();
    lua_createtable(L, static_cast<int>(arguments.size()), 0);
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        lua::Stack::push(L, arguments[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

int CoreBinding::rootCanQuit(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().canQuit());
    return 1;
}

// Starts the app again from its package once the frame ends, the way a hot reload does.
int CoreBinding::rootRequestRestart(lua_State* L) {
    lua::Runtime::getEngine(L).requestRestart();
    return 0;
}

int CoreBinding::rootElapsed(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getElapsed());
    return 1;
}

int CoreBinding::rootDelta(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getDelta());
    return 1;
}

int CoreBinding::rootUnscaledDelta(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getUnscaledDelta());
    return 1;
}

int CoreBinding::rootFrameIndex(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getFrameIndex());
    return 1;
}

int CoreBinding::rootTimeScale(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getTimeScale());
    return 1;
}

int CoreBinding::rootSetTimeScale(lua_State* L) {
    lua::Runtime::getEngine(L).getClock().setTimeScale(lua::Stack::read<double>(L, 1));
    return 0;
}

int CoreBinding::rootFixedStep(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getFixedStep());
    return 1;
}

int CoreBinding::rootInterpolation(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getInterpolation());
    return 1;
}

int CoreBinding::rootOwedSteps(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClock().getOwedFixedSteps());
    return 1;
}

// Stops the app with the message and the stack of the Lua code that reported it.
int CoreBinding::rootReportError(lua_State* L) {
    lua::Runtime::getEngine(L).reportError(lua::Runtime::captureError(L, lua::Stack::read<std::string>(L, 1), 1));
    return 0;
}

int CoreBinding::rootRecoverable(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isRecoverable());
    return 1;
}

int CoreBinding::rootSetRecoverable(lua_State* L) {
    lua::Runtime::getEngine(L).setRecoverable(lua::Stack::read<bool>(L, 1));
    return 0;
}

int CoreBinding::rootRecover(lua_State* L) {
    lua::Runtime::getEngine(L).recover();
    return 0;
}

int CoreBinding::rootPaused(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isPaused());
    return 1;
}

int CoreBinding::rootSetPaused(lua_State* L) {
    lua::Runtime::getEngine(L).setPaused(lua::Stack::read<bool>(L, 1));
    return 0;
}

int CoreBinding::rootAppState(lua_State* L) {
    const haylen::core::Engine::AppState state = lua::Runtime::getEngine(L).getAppState();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Engine::AppState>::name(state));
    return 1;
}

int CoreBinding::rootAppCovered(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isAppCovered());
    return 1;
}

int CoreBinding::rootNetworkState(lua_State* L) {
    const haylen::core::Engine::NetworkState state = lua::Runtime::getEngine(L).getNetworkState();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Engine::NetworkState>::name(state));
    return 1;
}

int CoreBinding::rootHalted(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isHalted());
    return 1;
}

int CoreBinding::rootDrawing(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isDrawing());
    return 1;
}

int CoreBinding::rootFrameComplete(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isFrameComplete());
    return 1;
}

int CoreBinding::rootLifecycle(lua_State* L) {
    const haylen::core::AppConfig::Lifecycle& lifecycle = lua::Runtime::getEngine(L).getLifecycle();
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, lifecycle.halt);
    lua_setfield(L, -2, "halt");
    lua::Stack::push(L, lifecycle.muteOnFocusLoss);
    lua_setfield(L, -2, "muteOnFocusLoss");
    return 1;
}

// Changes the lifecycle options that the table names and keeps the others.
int CoreBinding::rootSetLifecycle(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kLifecycleFields});
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::core::AppConfig::Lifecycle lifecycle = engine.getLifecycle();
    fields.read("halt", lifecycle.halt);
    fields.read("muteOnFocusLoss", lifecycle.muteOnFocusLoss);
    engine.setLifecycle(lifecycle);
    return 0;
}

// Loads a module as an autoload with `haylen.autoload(name, module)` and returns its table. The name defaults to the last part of the module in camel case.
int CoreBinding::rootAutoload(lua_State* L) {
    const std::string module = lua::Stack::read<std::string>(L, lua_isnoneornil(L, 2) ? 1 : 2);
    const std::string name = lua_isnoneornil(L, 2) ? lua::Autoloads::getName(module) : lua::Stack::read<std::string>(L, 1);
    lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getAutoloads().add(L, name, module);
    lua::Autoloads::pushTable(L);
    lua_getfield(L, -1, name.c_str());
    return 1;
}

// Returns the background tasks that the system runs the app for with `backgroundTasks()`, each `{task, name, seconds}` with the seconds that it has left.
int CoreBinding::rootBackgroundTasks(lua_State* L) {
    std::vector<haylen::core::BackgroundTasks::Running> running;
    lua::Runtime::getEngine(L).getKernel().getBackgroundTasks().read(running);
    lua_createtable(L, static_cast<int>(running.size()), 0);
    for (std::size_t index = 0; index < running.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, running[index].id);
        lua_setfield(L, -2, "task");
        lua::Stack::push(L, running[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, running[index].seconds);
        lua_setfield(L, -2, "seconds");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

// Tells the system that the app finished a background task with `finishBackgroundTask(task, {succeeded})` and returns `false` for a task that ended already, such as one whose time the system took back, whose end the app hears with `backgroundTaskEnded`.
int CoreBinding::rootFinishBackgroundTask(lua_State* L) {
    const auto task = lua::Stack::read<std::uint64_t>(L, 1);
    bool succeeded = true;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFinishFields});
        fields.read("succeeded", succeeded);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getKernel().getBackgroundTasks().finish(task, succeeded));
    return 1;
}

int CoreBinding::openRoot(lua_State* L) {
    haylen::core::Engine& owner = lua::Runtime::getEngine(L);
    const auto functions = std::to_array<luaL_Reg>({
        {"quit", &lua::Binding::native<&rootQuit>}, {"canQuit", &lua::Binding::native<&rootCanQuit>}, {"launch", &lua::Binding::native<&rootLaunch>}, {"launched", &lua::Binding::native<&rootLaunched>}, {"launchArguments", &lua::Binding::native<&rootLaunchArguments>}, {"launchReason", &lua::Binding::native<&rootLaunchReason>}, {"appVariant", &lua::Binding::native<&rootAppVariant>}, {"packageInfoAsync", &lua::Binding::native<&rootPackageInfo>}, {"requestRestart", &lua::Binding::native<&rootRequestRestart>}, {"elapsed", &lua::Binding::native<&rootElapsed>}, {"delta", &lua::Binding::native<&rootDelta>}, {"unscaledDelta", &lua::Binding::native<&rootUnscaledDelta>}, {"frameIndex", &lua::Binding::native<&rootFrameIndex>}, {"timeScale", &lua::Binding::native<&rootTimeScale>}, {"setTimeScale", &lua::Binding::native<&rootSetTimeScale>}, {"fixedStep", &lua::Binding::native<&rootFixedStep>}, {"interpolation", &lua::Binding::native<&rootInterpolation>}, {"owedSteps", &lua::Binding::native<&rootOwedSteps>}, {"reportError", &lua::Binding::native<&rootReportError>}, {"recoverable", &lua::Binding::native<&rootRecoverable>}, {"setRecoverable", &lua::Binding::native<&rootSetRecoverable>}, {"recover", &lua::Binding::native<&rootRecover>}, {"paused", &lua::Binding::native<&rootPaused>}, {"setPaused", &lua::Binding::native<&rootSetPaused>}, {"appState", &lua::Binding::native<&rootAppState>}, {"appCovered", &lua::Binding::native<&rootAppCovered>}, {"networkState", &lua::Binding::native<&rootNetworkState>}, {"halted", &lua::Binding::native<&rootHalted>}, {"drawing", &lua::Binding::native<&rootDrawing>}, {"frameComplete", &lua::Binding::native<&rootFrameComplete>}, {"lifecycle", &lua::Binding::native<&rootLifecycle>}, {"setLifecycle", &lua::Binding::native<&rootSetLifecycle>}, {"autoload", &lua::Binding::native<&rootAutoload>}, {"backgroundTasks", &lua::Binding::native<&rootBackgroundTasks>}, {"finishBackgroundTask", &lua::Binding::native<&rootFinishBackgroundTask>}, {"spawn", &lua::Binding::native<&TaskBinding::spawn>}, {"newCancellation", &lua::Binding::native<&CancellationBinding::newCancellation>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    ClassBinding::push(L);
    lua_setfield(L, -2, "class");
    lua::Autoloads::pushTable(L);
    lua_setfield(L, -2, "autoloads");
    lua::Stack::push(L, haylen::core::Version::kString);
    lua_setfield(L, -2, "version");
    lua::Stack::push(L, owner.getPlatformName());
    lua_setfield(L, -2, "platform");
    lua::Stack::push(L, owner.getGraphics().getApiName());
    lua_setfield(L, -2, "graphicsApi");
    haylen::core::Json config = owner.getConfig().toJson();
    config[lua::Config::kSection] = owner.getService<lua::ScriptPlugin>().getConfig().toJson();
    lua::JsonConverter::push(L, config);
    lua_setfield(L, -2, "config");
    return 1;
}

void CoreBinding::pushErrorRecord(lua_State* L, const haylen::core::AppError& error, std::string_view phase) {
    haylen::core::Json record = error.toJson();
    record["phase"] = phase;
    lua::JsonConverter::push(L, record);
}

template <typename Report> void CoreBinding::pushErrorEvent(lua_State* L, const Report& event) {
    pushErrorRecord(L, event.error, event.phase);
}

void CoreBinding::pushPackageChanged(lua_State* L, const haylen::core::Engine::PackageChanged& event) {
    lua_createtable(L, 0, 1);
    lua_createtable(L, static_cast<int>(event.paths.size()), 0);
    for (std::size_t index = 0; index < event.paths.size(); ++index) {
        lua::Stack::push(L, event.paths[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "paths");
}

void CoreBinding::pushFilesDropped(lua_State* L, const haylen::core::Engine::FilesDropped& event) {
    lua_createtable(L, 0, 3);
    lua_createtable(L, static_cast<int>(event.files.size()), 0);
    for (std::size_t index = 0; index < event.files.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, event.files[index].path);
        lua_setfield(L, -2, "path");
        lua::Stack::push(L, event.files[index].name);
        lua_setfield(L, -2, "name");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "files");
    lua::Stack::push(L, event.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, event.y);
    lua_setfield(L, -2, "y");
}

void CoreBinding::install(lua_State* L) {
    EventsBinding::addPayload<haylen::core::Engine::AppErrorRaised>(&pushErrorEvent<haylen::core::Engine::AppErrorRaised>);
    EventsBinding::addPayload<haylen::core::Engine::AppRecovered>(&pushErrorEvent<haylen::core::Engine::AppRecovered>);
    EventsBinding::addPayload<haylen::core::Engine::PackageChanged>(&pushPackageChanged);
    EventsBinding::addPayload<haylen::core::Engine::FilesDropped>(&pushFilesDropped);
    CancellationBinding::install(L);
    TaskBinding::install(L);
    lua::Binding::preload(L, "haylen", &lua::Binding::native<&openRoot>);
}

} // namespace haylen::lua::core
