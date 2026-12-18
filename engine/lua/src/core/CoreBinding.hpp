#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/viewport/ViewportClient.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs the `haylen` module with the engine version, platform and configuration, the clock, the pause, the app state, the lifecycle options, autoloads and classes, and `haylen.log` and `haylen.viewport`.
class CoreBinding final {
  public:
    static void install(lua_State* L);

  private:
    // Pushes the record of an error with the phase it happened in, the same record that the platform and the web page receive, which the events of an error carry.
    static void pushErrorRecord(lua_State* L, const haylen::core::AppError& error, std::string_view phase);
    template <typename Report> static void pushErrorEvent(lua_State* L, const Report& event);
    static void pushPackageChanged(lua_State* L, const haylen::core::Engine::PackageChanged& event);

    // What an app package says about itself, which `haylen.packageInfo` reads on the I/O pool.
    struct PackageInfo {
        std::string name;
        std::string identifier;
        std::string version;
        std::uint32_t build = 1;
        std::string logo;
        std::vector<std::uint8_t> logoBytes{};
    };

    static constexpr std::array<std::string_view, 1> kQuitFields{"status"};
    static constexpr std::array<std::string_view, 4> kLaunchFields{"address", "developmentServer", "nativeAccess", "returnOverlay"};
    static constexpr std::array<std::string_view, 5> kReturnOverlayFields{"panel", "border", "text", "track", "progress"};
    static constexpr std::array<std::string_view, 3> kLifecycleFields{"pauseOnBackground", "pauseOnFocusLoss", "muteOnFocusLoss"};

    [[nodiscard]] static std::string joinArguments(lua_State* L);
    [[nodiscard]] static PackageInfo readPackageInfo(const std::filesystem::path& path);
    static void pushPackageInfo(lua_State* L, const PackageInfo& info);
    template <haylen::core::Log::Level Level> static int logMessage(lua_State* L);
    static int openLog(lua_State* L);

    static int rootQuit(lua_State* L);
    static int rootLaunch(lua_State* L);
    static int rootLaunched(lua_State* L);
    static int rootLaunchArguments(lua_State* L);
    static int rootLaunchReason(lua_State* L);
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
    static int rootLifecycle(lua_State* L);
    static int rootSetLifecycle(lua_State* L);
    static int rootAutoload(lua_State* L);
    static int openRoot(lua_State* L);

    static int viewportDesignSize(lua_State* L);
    static int viewportVisibleRect(lua_State* L);
    static int viewportSafeRect(lua_State* L);
    static int viewportCutouts(lua_State* L);
    static int viewportReservedInsets(lua_State* L);
    static int viewportPixelRect(lua_State* L);
    static int viewportPixelsPerUnit(lua_State* L);
    static int viewportToDesign(lua_State* L);
    static int viewportToFramebuffer(lua_State* L);
    static int viewportScaling(lua_State* L);
    [[nodiscard]] static haylen::viewport::ViewportClient getViewport(lua_State* L);
    static int viewportSetScaling(lua_State* L);
    static int viewportSetDesignSize(lua_State* L);
    static int viewportSafeAreaSimulation(lua_State* L);
    static int viewportSetSafeAreaSimulation(lua_State* L);
    static int openViewport(lua_State* L);
};

} // namespace haylen::lua::core
