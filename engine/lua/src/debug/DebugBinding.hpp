#pragma once

#include <array>
#include <span>
#include <string_view>

#include "haylen/gpu/Device.hpp"

struct lua_State;

namespace haylen::debug {
class DebugPlugin;
class Stats;
} // namespace haylen::debug

namespace haylen::lua::debug {
// Installs `haylen.debug`, which switches the statistics display, reads the statistics, frame times and profiler scopes, profiles Lua code, adds monitors, turns object events on and returns recent log lines.
class DebugBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the list `{name, milliseconds, compute}` of the passes that the GPU timed.
    static void pushPasses(lua_State* L, std::span<const gpu::Device::PassTime> passes);

  private:
    static constexpr std::array<std::string_view, 1> kOwnerFields{"owner"};

    [[nodiscard]] static haylen::debug::DebugPlugin& getPlugin(lua_State* L);
    static void pushStats(lua_State* L, const haylen::debug::Stats& snapshot);

    static int setStatsMode(lua_State* L);
    static int statsMode(lua_State* L);
    static int setStatsItem(lua_State* L);
    static int statsItem(lua_State* L);
    static int statsItems(lua_State* L);
    static int setToggleKey(lua_State* L);
    static int toggleKey(lua_State* L);
    static int setDrawing(lua_State* L);
    static int drawing(lua_State* L);
    static int drawings(lua_State* L);
    static int drawingNames(lua_State* L);
    static int setDrawKey(lua_State* L);
    static int drawKey(lua_State* L);
    static int addDrawer(lua_State* L);
    static int setObjectEvents(lua_State* L);
    static int objectEvents(lua_State* L);
    static int setPassTiming(lua_State* L);
    static int passTiming(lua_State* L);
    static int stats(lua_State* L);
    static int addMonitor(lua_State* L);
    static int removeMonitor(lua_State* L);
    static int monitors(lua_State* L);
    static int frame(lua_State* L);
    static int frameHistory(lua_State* L);
    static int beginScope(lua_State* L);
    static int endScope(lua_State* L);
    static int profile(lua_State* L);
    static int recentLog(lua_State* L);
    static int breakpoint(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::debug
