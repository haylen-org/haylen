#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/net/MatchClock.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::MatchClock> {
    static constexpr const char* kName = "haylen.MatchClock";
    using Storage = haylen::net::MatchClock;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `MatchClock` class, the clock of the fixed steps of a match, which a script advances once in each frame and feeds the answers of the authority to its pings.
class MatchClockBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newMatchClock` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 14> kOptions{"stepRate", "maxSteps", "maxSpeedChange", "settleTime", "maxDrift", "lead", "minInputDelay", "maxInputDelay", "maxInputRise", "calmTime", "viewMargin", "minViewDelay", "maxViewDelay", "samples"};

    static int newMatchClock(lua_State* L);
    static int advance(lua_State* L);
    static int addSample(lua_State* L);
    static int addArrival(lua_State* L);
    static int getTime(lua_State* L);
    static int getStep(lua_State* L);
    static int getAlpha(lua_State* L);
    static int getPreciseStep(lua_State* L);
    static int getSpeed(lua_State* L);
    static int isSynced(lua_State* L);
    static int getRoundTrip(lua_State* L);
    static int getJitter(lua_State* L);
    static int getInputDelay(lua_State* L);
    static int getInputRise(lua_State* L);
    static int getInputStep(lua_State* L);
    static int getViewStep(lua_State* L);
    static int getViewDelay(lua_State* L);
    static int getResyncCount(lua_State* L);
    static int getStepRate(lua_State* L);
};

} // namespace haylen::lua::net
