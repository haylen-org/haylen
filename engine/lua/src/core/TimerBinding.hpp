#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/timers/TimersClient.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.timer`, whose timers call Lua functions after a delay or at an interval, or settle the promise of a wait, on scaled or unscaled time and with a process mode through `haylen.timers.Timers`, the `haylen.Timer` handle that `timer.after` and `timer.every` return, and the `haylen.TimerScheduler` of a simulation, whose timers run by the steps that the simulation advances and roll back with its snapshots.
class TimerBinding final {
  public:
    // The handle of a timer, which cancels and pauses it through the connection of the timer.
    struct Timer {
        haylen::core::Connection connection;
    };

    static void install(lua_State* L);

  private:
    // A timer of `haylen.timers.Timers` behind the connection of its handle and of its owner, which the callback of the timer keeps alive until the timer ended.
    class ServiceTimer final : public haylen::core::Connection::Link {
      public:
        explicit ServiceTimer(haylen::timers::TimersClient client) noexcept : timers(client) {}

        // Takes the handle that the service answered for the timer.
        void attach(HaylenHandle value) noexcept {
            handle = value;
        }

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;

      private:
        haylen::timers::TimersClient timers;
        HaylenHandle handle = 0;
    };

    // A timer of `after` takes the first three fields, and only a timer of `every` takes a count.
    static constexpr std::array<std::string_view, 4> kTimerFields{"owner", "processMode", "unscaled", "count"};
    static constexpr std::array<std::string_view, 3> kWaitFields{"owner", "processMode", "unscaled"};
    static constexpr std::array<std::string_view, 1> kCancelFields{"cancel"};

    [[nodiscard]] static std::optional<lua::Options> findOptions(lua_State* L, int index, bool repeating);
    [[nodiscard]] static std::uint32_t readCount(const lua::Options& fields);
    // Starts a timer of the service with the seconds, the function and the options from index 1.
    static int start(lua_State* L, bool repeating);
    // Starts a timer on the scheduler of a simulation, whose userdata is at index 1, with the arguments from index 2. Its timers belong to it unless they name an owner, so the scheduler ends them once it is collected.
    static int startScheduled(lua_State* L, bool repeating);
    // Hands the timer the owner that the options name, so its end cancels the timer, and returns the connection of the handle of the timer.
    [[nodiscard]] static haylen::core::Connection startService(lua_State* L, int owner, haylen::timers::TimersClient::Options options, double seconds, bool repeating, std::function<void()> run);
    [[nodiscard]] static haylen::timers::TimersClient getClient(lua_State* L);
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
