#include "core/CoreBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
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
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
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
        lua::Table::checkFields(L, 1, {kQuitFields});
        lua::Table::readField(L, 1, "status", status);
    }

    lua::Runtime::getEngine(L).quit(status);
    return 0;
}

// Runs the app package at a path of the file system with `haylen.launch(path, options)` once this frame ends, named after the option `address` that it came from when its `haylen.json` names no identifier, in development when the option `developmentServer` names the server that sends its saved files, without native code when `nativeAccess` is false, with the colors of `returnOverlay` and the gestures of `returnHold` for the hold that leaves it, and the app that launched it starts again when it quits.
int CoreBinding::rootLaunch(lua_State* L) {
    haylen::core::Engine::Launch launch{.package = lua::Stack::read<std::string_view>(L, 1)};
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kLaunchFields});
        lua_getfield(L, 2, "address");
        const bool named = !lua_isnil(L, -1);
        lua_pop(L, 1);
        if (named) {
            std::string address;
            lua::Table::readField(L, 2, "address", address);
            launch.address = std::move(address);
        }
        lua::Table::readField(L, 2, "developmentServer", launch.developmentServer);
        lua::Table::readField(L, 2, "nativeAccess", launch.nativeAccess);

        lua_getfield(L, 2, "returnOverlay");
        if (!lua_isnil(L, -1)) {
            luaL_checktype(L, -1, LUA_TTABLE);
            lua::Table::checkFields(L, -1, {kReturnOverlayFields});
            lua::Table::readField(L, -1, "panel", launch.returnOverlay.panel);
            lua::Table::readField(L, -1, "border", launch.returnOverlay.border);
            lua::Table::readField(L, -1, "text", launch.returnOverlay.text);
            lua::Table::readField(L, -1, "track", launch.returnOverlay.track);
            lua::Table::readField(L, -1, "progress", launch.returnOverlay.progress);
        }
        lua_pop(L, 1);

        lua_getfield(L, 2, "returnHold");
        if (!lua_isnil(L, -1)) {
            luaL_checktype(L, -1, LUA_TTABLE);
            lua::Table::checkFields(L, -1, {kReturnHoldFields});
            lua::Table::readField(L, -1, "escape", launch.returnHold.escape);
            lua::Table::readField(L, -1, "playPause", launch.returnHold.playPause);
            lua::Table::readField(L, -1, "gamepad", launch.returnHold.gamepad);
            lua::Table::readField(L, -1, "fingers", launch.returnHold.fingers);
            lua::Table::readField(L, -1, "back", launch.returnHold.back);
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
    const haylen::core::AppConfig config = haylen::core::AppConfig::fromPackage(*package, lua::Application::kSections);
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
    engine.getJobs().run([path = std::move(path)] { return readPackageInfo(path); }, [promise](haylen::core::JobSystem::Result<PackageInfo> result) {
        if (!result.isOk()) {
            result.error = "The app package could not be read. " + result.error;
        }

        promise.settle(std::move(result), &pushPackageInfo);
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

// Returns the plugins of the engine of the app with `plugins()`, in the order of the plugin set, each `{id, name, version, scope, started}`.
int CoreBinding::rootPlugins(lua_State* L) {
    const haylen::core::PluginsClient plugins = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getPlugins();
    const std::uint32_t count = plugins.getCount();
    lua_createtable(L, static_cast<int>(count), 0);
    for (std::uint32_t index = 0; index < count; ++index) {
        const haylen::core::PluginsClient::Info info = plugins.describe(index);
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, info.id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, info.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, info.version);
        lua_setfield(L, -2, "version");
        lua::Stack::push(L, info.scope);
        lua_setfield(L, -2, "scope");
        lua::Stack::push(L, info.started);
        lua_setfield(L, -2, "started");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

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

int CoreBinding::rootLifecycle(lua_State* L) {
    const haylen::core::AppConfig::Lifecycle& lifecycle = lua::Runtime::getEngine(L).getLifecycle();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, lifecycle.pauseOnBackground);
    lua_setfield(L, -2, "pauseOnBackground");
    lua::Stack::push(L, lifecycle.pauseOnFocusLoss);
    lua_setfield(L, -2, "pauseOnFocusLoss");
    lua::Stack::push(L, lifecycle.muteOnFocusLoss);
    lua_setfield(L, -2, "muteOnFocusLoss");
    return 1;
}

// Changes the lifecycle options that the table names and keeps the others.
int CoreBinding::rootSetLifecycle(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kLifecycleFields});
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::core::AppConfig::Lifecycle lifecycle = engine.getLifecycle();
    lua::Table::readField(L, 1, "pauseOnBackground", lifecycle.pauseOnBackground);
    lua::Table::readField(L, 1, "pauseOnFocusLoss", lifecycle.pauseOnFocusLoss);
    lua::Table::readField(L, 1, "muteOnFocusLoss", lifecycle.muteOnFocusLoss);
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

int CoreBinding::openRoot(lua_State* L) {
    haylen::core::Engine& owner = lua::Runtime::getEngine(L);
    const luaL_Reg functions[] = {
        {"quit", &rootQuit}, {"canQuit", &rootCanQuit}, {"launch", &lua::Binding::native<&rootLaunch>}, {"launched", &rootLaunched}, {"launchArguments", &rootLaunchArguments}, {"launchReason", &rootLaunchReason}, {"packageInfoAsync", &lua::Binding::native<&rootPackageInfo>}, {"requestRestart", &rootRequestRestart}, {"elapsed", &rootElapsed}, {"delta", &rootDelta}, {"unscaledDelta", &rootUnscaledDelta}, {"frameIndex", &rootFrameIndex}, {"timeScale", &rootTimeScale}, {"setTimeScale", &lua::Binding::native<&rootSetTimeScale>}, {"fixedStep", &rootFixedStep}, {"interpolation", &rootInterpolation}, {"reportError", &lua::Binding::native<&rootReportError>}, {"recoverable", &rootRecoverable}, {"setRecoverable", &lua::Binding::native<&rootSetRecoverable>}, {"recover", &rootRecover}, {"paused", &rootPaused}, {"setPaused", &lua::Binding::native<&rootSetPaused>}, {"appState", &rootAppState}, {"appCovered", &rootAppCovered}, {"networkState", &rootNetworkState}, {"halted", &rootHalted}, {"drawing", &rootDrawing}, {"lifecycle", &rootLifecycle}, {"setLifecycle", &lua::Binding::native<&rootSetLifecycle>}, {"autoload", &lua::Binding::native<&rootAutoload>}, {"plugins", &lua::Binding::native<&rootPlugins>}, {"spawn", &lua::Binding::native<&TaskBinding::spawn>}, {"newCancellation", &lua::Binding::native<&CancellationBinding::newCancellation>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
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

void CoreBinding::install(lua_State* L) {
    EventsBinding::addPayload<haylen::core::Engine::AppErrorRaised>(&pushErrorEvent<haylen::core::Engine::AppErrorRaised>);
    EventsBinding::addPayload<haylen::core::Engine::AppRecovered>(&pushErrorEvent<haylen::core::Engine::AppRecovered>);
    EventsBinding::addPayload<haylen::core::Engine::PackageChanged>(&pushPackageChanged);
    CancellationBinding::install(L);
    TaskBinding::install(L);
    lua::Binding::preload(L, "haylen", &lua::Binding::native<&openRoot>);
}

} // namespace haylen::lua::core
