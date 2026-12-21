#include "core/TimerBinding.hpp"

#include <lua.hpp>
#include <optional>

#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "core/ScriptedScene.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

// Shared by `after` and `every` of the module and of a scheduler: `timer.after(seconds, fn, options)` and `timer.every(seconds, fn, options)`, which return the handle of the timer. A timer with an owner holds its function through the owner and ends with it, and one that inherits its process mode follows the mode of its owner.
int TimerBinding::start(lua_State* L, haylen::core::TimerScheduler& timers, int first, bool repeating) {
    const auto seconds = lua::Stack::read<float>(L, first);
    luaL_checktype(L, first + 1, LUA_TFUNCTION);
    haylen::core::TimerScheduler::Options options;
    int count = -1;
    const std::span<const std::string_view> accepted(kTimerFields);
    const std::optional<lua::Options> fields = lua::Options::find(L, first + 2, {repeating ? accepted : accepted.first(3)});
    if (fields) {
        fields->read("count", count);
    }

    const int owner = pushOwner(L, fields, options, first == 1 ? 0 : 1);
    auto function = std::make_shared<lua::Owners::Function>(L, first + 1, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto callback = [function, main] {
        if (function->push(main)) {
            lua::Runtime::protectedCall(main, 0, 0);
        }
    };
    // clang-format on

    haylen::core::Connection connection = repeating ? timers.every(seconds, std::move(callback), count, std::move(options)) : timers.after(seconds, std::move(callback), std::move(options));

    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<Timer>(L, Timer{.connection = std::move(connection)});
    return 1;
}

// Reads the `processMode` and `unscaled` of the options table at index and gives the timer the `owner` of the table, or the default owner, or the value at `fallback` without either, whose index on the stack it returns, or 0 without one. A timer that inherits its process mode follows the mode of its owner, while the scheduler of a simulation that owns its timers has no mode, since its steps run them.
int TimerBinding::pushOwner(lua_State* L, const std::optional<lua::Options>& fields, haylen::core::TimerScheduler::Options& timerOptions, int fallback) {
    if (fields) {
        fields->read("processMode", timerOptions.processMode);
        fields->read("unscaled", timerOptions.unscaled);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    if (owner == 0 && fallback != 0) {
        lua_pushvalue(L, fallback);
        const int scheduler = lua_gettop(L);
        timerOptions.owner = lua::Owners::getLifetime(L, scheduler);
        return scheduler;
    }

    if (owner == 0) {
        return 0;
    }

    timerOptions.owner = lua::Owners::getLifetime(L, owner);
    if (timerOptions.processMode == haylen::core::ProcessMode::Inherit) {
        timerOptions.parentMode = lua::core::ScriptedScene::followOwnerMode(L, owner);
    }

    return owner;
}

// Waits with `timer.waitAsync(seconds, {owner, processMode, unscaled, cancel})` on the clock of the timers, so the wait stops with the pause and follows the time scale, and returns a promise that resolves with `true` once the time passed. An owner or a cancellation that ends first stops the timer and rejects the promise with the code `cancelled`.
int TimerBinding::waitAsync(lua_State* L) {
    const auto seconds = lua::Stack::read<float>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kWaitFields, kCancelFields});
    haylen::core::TimerScheduler::Options options;
    static_cast<void>(pushOwner(L, fields, options, 0));
    const lua::Promise promise(lua::Runtime::getEngine(L));
    // clang-format off
    auto settle = [promise] {
        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    };
    // clang-format on

    auto connection = std::make_shared<haylen::core::Connection>(getTimers(L).after(seconds, std::move(settle), std::move(options)));
    promise.tie(L, 2, "timer.waitAsync", [connection] { connection->disconnect(); });
    promise.push(L);
    return 1;
}

haylen::core::TimerScheduler& TimerBinding::getTimers(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::core::TimerScheduler>();
}

int TimerBinding::after(lua_State* L) {
    return start(L, getTimers(L), 1, false);
}

int TimerBinding::every(lua_State* L) {
    return start(L, getTimers(L), 1, true);
}

// Makes the scheduler of a simulation with `timer.newScheduler()`, whose timers run only when `scheduler:advance(seconds)` counts a step.
int TimerBinding::newScheduler(lua_State* L) {
    lua::Userdata::emplace<haylen::core::TimerScheduler>(L);
    return 1;
}

int TimerBinding::schedulerAfter(lua_State* L) {
    return start(L, lua::Userdata::check<haylen::core::TimerScheduler>(L, 1), 2, false);
}

int TimerBinding::schedulerEvery(lua_State* L) {
    return start(L, lua::Userdata::check<haylen::core::TimerScheduler>(L, 1), 2, true);
}

int TimerBinding::advance(lua_State* L) {
    lua::Userdata::check<haylen::core::TimerScheduler>(L, 1).advance(lua::Stack::read<float>(L, 2));
    return 0;
}

int TimerBinding::getSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::TimerScheduler>(L, 1).size());
    return 1;
}

int TimerBinding::cancel(lua_State* L) {
    lua::Userdata::check<Timer>(L, 1).connection.disconnect();
    return 0;
}

int TimerBinding::isPaused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Timer>(L, 1).connection.isBlocked());
    return 1;
}

int TimerBinding::setPaused(lua_State* L) {
    lua::Userdata::check<Timer>(L, 1).connection.setBlocked(lua::Stack::read<bool>(L, 3));
    return 0;
}

int TimerBinding::isActive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Timer>(L, 1).connection.isConnected());
    return 1;
}

int TimerBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"after", &lua::Binding::native<&after>}, {"every", &lua::Binding::native<&every>}, {"waitAsync", &lua::Binding::native<&waitAsync>}, {"newScheduler", &lua::Binding::native<&newScheduler>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void TimerBinding::install(lua_State* L) {
    lua::ClassBuilder<Timer>(L).function("cancel", &lua::Binding::native<&cancel>).property("paused", &isPaused, &lua::Binding::native<&setPaused>).property("active", &isActive).install();
    lua::ClassBuilder<haylen::core::TimerScheduler>(L).function("after", &lua::Binding::native<&schedulerAfter>).function("every", &lua::Binding::native<&schedulerEvery>).function("advance", &lua::Binding::native<&advance>).property("size", &lua::Binding::native<&getSize>).install();
    lua::SnapshotSubjects::add<haylen::core::TimerScheduler>(L);
    lua::Binding::preload(L, "haylen.timer", &open);
}

} // namespace haylen::lua::core
