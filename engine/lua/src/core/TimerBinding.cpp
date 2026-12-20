#include "core/TimerBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "core/ScriptedScene.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

// Shared by `after` and `every`: `timer.after(seconds, fn, options)` and `timer.every(seconds, fn, options)`, which return the handle of the timer. A timer with an owner holds its function through the owner and ends with it, and one that inherits its process mode follows the mode of its owner.
int TimerBinding::start(lua_State* L, bool repeating) {
    const auto seconds = lua::Stack::read<float>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    haylen::core::TimerScheduler::Options options;
    int count = -1;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const std::span<const std::string_view> fields(kTimerFields);
        lua::Table::checkFields(L, 3, {repeating ? fields : fields.first(3)});
        lua::Table::readField(L, 3, "count", count);
    }

    const int owner = pushOwner(L, 3, options);
    auto function = std::make_shared<lua::Owners::Function>(L, 2, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto callback = [function, main] {
        if (function->push(main)) {
            lua::Runtime::protectedCall(main, 0, 0);
        }
    };
    // clang-format on

    haylen::core::TimerScheduler& timers = lua::Runtime::getEngine(L).getService<haylen::core::TimerScheduler>();
    haylen::core::Connection connection = repeating ? timers.every(seconds, std::move(callback), count, std::move(options)) : timers.after(seconds, std::move(callback), std::move(options));

    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<Timer>(L, Timer{.connection = std::move(connection)});
    return 1;
}

// Reads the `processMode` and `unscaled` of the options table at index and gives the timer the `owner` of the table, or the default owner, whose index on the stack it returns, or 0 without one. A timer that inherits its process mode follows the mode of its owner.
int TimerBinding::pushOwner(lua_State* L, int options, haylen::core::TimerScheduler::Options& timerOptions) {
    int owner = 0;
    if (lua_istable(L, options)) {
        lua::Table::readField(L, options, "processMode", timerOptions.processMode);
        lua::Table::readField(L, options, "unscaled", timerOptions.unscaled);
        if (lua_getfield(L, options, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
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
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kWaitFields, kCancelFields});
    }

    haylen::core::TimerScheduler::Options options;
    static_cast<void>(pushOwner(L, 2, options));
    const lua::Promise promise(lua::Runtime::getEngine(L));
    // clang-format off
    auto settle = [promise] {
        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    };
    // clang-format on

    haylen::core::TimerScheduler& timers = lua::Runtime::getEngine(L).getService<haylen::core::TimerScheduler>();
    auto connection = std::make_shared<haylen::core::Connection>(timers.after(seconds, std::move(settle), std::move(options)));
    promise.tie(L, 2, "timer.waitAsync", [connection] { connection->disconnect(); });
    promise.push(L);
    return 1;
}

int TimerBinding::after(lua_State* L) {
    return start(L, false);
}

int TimerBinding::every(lua_State* L) {
    return start(L, true);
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
        {"after", &lua::Binding::native<&after>},
        {"every", &lua::Binding::native<&every>},
        {"waitAsync", &lua::Binding::native<&waitAsync>},
        {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void TimerBinding::install(lua_State* L) {
    lua::ClassBuilder<Timer>(L).function("cancel", &lua::Binding::native<&cancel>).property("paused", &isPaused, &lua::Binding::native<&setPaused>).property("active", &isActive).install();
    lua::Binding::preload(L, "haylen.timer", &open);
}

} // namespace haylen::lua::core
