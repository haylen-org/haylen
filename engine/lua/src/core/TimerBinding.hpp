#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.timer`, whose timers call Lua functions after a delay or at an interval, or settle the promise of a wait, on scaled or unscaled time and with a process mode, the `haylen.Timer` handle that `timer.after` and `timer.every` return, and the `haylen.TimerScheduler` of a simulation, whose timers run by the steps that the simulation advances and roll back with its snapshots.
class TimerBinding final {
  public:
    // The handle of a timer, which cancels and pauses it through the connection of the timer.
    struct Timer {
        haylen::core::Connection connection;
    };

    static void install(lua_State* L);

  private:
    // A timer of `after` takes the first three fields, and only a timer of `every` takes a count.
    static constexpr std::array<std::string_view, 4> kTimerFields{"owner", "processMode", "unscaled", "count"};
    static constexpr std::array<std::string_view, 3> kWaitFields{"owner", "processMode", "unscaled"};
    static constexpr std::array<std::string_view, 1> kCancelFields{"cancel"};

    // Starts a timer on the scheduler with the arguments from index `first`, the seconds, the function and the options. The timers of a scheduler of a simulation, whose userdata is at index 1, belong to it unless they name an owner, so the scheduler ends them once it is collected.
    static int start(lua_State* L, haylen::core::TimerScheduler& timers, int first, bool repeating);
    static int pushOwner(lua_State* L, const std::optional<lua::Options>& fields, haylen::core::TimerScheduler::Options& timerOptions, int fallback);
    [[nodiscard]] static haylen::core::TimerScheduler& getTimers(lua_State* L);
    static int after(lua_State* L);
    static int every(lua_State* L);
    static int waitAsync(lua_State* L);
    static int newScheduler(lua_State* L);
    static int schedulerAfter(lua_State* L);
    static int schedulerEvery(lua_State* L);
    static int advance(lua_State* L);
    static int getSize(lua_State* L);
    static int cancel(lua_State* L);
    static int isPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int isActive(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core

namespace haylen::lua {

template <> struct Type<lua::core::TimerBinding::Timer> {
    static constexpr const char* kName = "haylen.Timer";
    using Storage = lua::core::TimerBinding::Timer;
};

template <> struct Type<haylen::core::TimerScheduler> {
    static constexpr const char* kName = "haylen.TimerScheduler";
    using Storage = haylen::core::TimerScheduler;
};

} // namespace haylen::lua
