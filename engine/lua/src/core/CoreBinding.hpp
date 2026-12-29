#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs the `haylen` module with the engine version, platform and configuration, the clock, the pause, the app state, the lifecycle options, autoloads and classes.
class CoreBinding final {
  public:
    static void install(lua_State* L);

  private:
    // Pushes the record of an error with the phase it happened in, the same record that the platform and the web page receive, which the events of an error carry.
    static void pushErrorRecord(lua_State* L, const haylen::core::AppError& error, std::string_view phase);
    template <typename Report> static void pushErrorEvent(lua_State* L, const Report& event);
    static void pushPackageChanged(lua_State* L, const haylen::core::Engine::PackageChanged& event);
    static void pushFilesDropped(lua_State* L, const haylen::core::Engine::FilesDropped& event);

    // What an app package says about itself, which `haylen.packageInfoAsync` reads on the I/O pool.
    struct PackageInfo {
        std::string name;
        std::string identifier;
        std::string version;
        std::uint32_t build = 1;
        std::string logo;
        std::vector<std::uint8_t> logoBytes{};
    };

    static constexpr std::array<std::string_view, 1> kQuitFields{"status"};
    static constexpr std::array<std::string_view, 5> kLaunchFields{"address", "developmentServer", "nativeAccess", "returnOverlay", "returnHold"};
    static constexpr std::array<std::string_view, 5> kReturnOverlayFields{"panel", "border", "text", "track", "progress"};
    static constexpr std::array<std::string_view, 5> kReturnHoldFields{"escape", "playPause", "gamepad", "fingers", "back"};
    static constexpr std::array<std::string_view, 2> kLifecycleFields{"halt", "muteOnFocusLoss"};
    static constexpr std::array<std::string_view, 1> kFinishFields{"succeeded"};

    [[nodiscard]] static PackageInfo readPackageInfo(const std::filesystem::path& path);
    static void pushPackageInfo(lua_State* L, const PackageInfo& info);

    static int rootQuit(lua_State* L);
    static int rootLaunch(lua_State* L);
    static int rootLaunched(lua_State* L);
    static int rootLaunchArguments(lua_State* L);
    static int rootLaunchReason(lua_State* L);
    static int rootAppVariant(lua_State* L);
    static int rootPackageInfo(lua_State* L);
    static int rootCanQuit(lua_State* L);
    static int rootRequestRestart(lua_State* L);
    static int rootElapsed(lua_State* L);
    static int rootDelta(lua_State* L);
    static int rootUnscaledDelta(lua_State* L);
    static int rootFrameIndex(lua_State* L);
    static int rootTimeScale(lua_State* L);
    static int rootSetTimeScale(lua_State* L);
    static int rootFixedStep(lua_State* L);
    static int rootInterpolation(lua_State* L);
    static int rootOwedSteps(lua_State* L);
    static int rootReportError(lua_State* L);
    static int rootRecoverable(lua_State* L);
    static int rootSetRecoverable(lua_State* L);
    static int rootRecover(lua_State* L);
    static int rootPaused(lua_State* L);
    static int rootSetPaused(lua_State* L);
    static int rootAppState(lua_State* L);
    static int rootAppCovered(lua_State* L);
    static int rootNetworkState(lua_State* L);
    static int rootHalted(lua_State* L);
    static int rootDrawing(lua_State* L);
    static int rootFrameComplete(lua_State* L);
    static int rootLifecycle(lua_State* L);
    static int rootSetLifecycle(lua_State* L);
    static int rootAutoload(lua_State* L);
    static int rootBackgroundTasks(lua_State* L);
    static int rootFinishBackgroundTask(lua_State* L);
    static int openRoot(lua_State* L);
};

} // namespace haylen::lua::core
