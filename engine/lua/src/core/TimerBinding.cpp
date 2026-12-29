#include "core/TimerBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "core/ScriptedProcessModeSource.hpp"
#include "core/ScriptedScene.hpp"
#include "haylen/core/ContractCallback.hpp"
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

std::optional<lua::Options> TimerBinding::findOptions(lua_State* L, int index, bool repeating) {
    const std::span<const std::string_view> accepted(kTimerFields);
    return lua::Options::find(L, index, {repeating ? accepted : accepted.first(3)});
}

// Scripts write a negative count for a timer that repeats until it is cancelled, which the contract tells with 0.
std::uint32_t TimerBinding::readCount(const lua::Options& fields) {
    std::int32_t count = -1;
    fields.read("count", count);
    if (count == 0) {
        throw std::invalid_argument("A repeating timer needs a positive count, or a negative count to repeat until it is cancelled.");
    }

    return count < 0 ? 0U : static_cast<std::uint32_t>(count);
}

// Shared by `timer.after(seconds, fn, options)` and `timer.every(seconds, fn, options)`, which return the handle of the timer. A timer with an owner holds its function through the owner and ends with it, and one that inherits its process mode follows the mode of its owner.
int TimerBinding::start(lua_State* L, bool repeating) {
    const auto seconds = lua::Stack::read<double>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const std::optional<lua::Options> fields = findOptions(L, 3, repeating);
    haylen::timers::TimersClient::Options options{.processMode = haylen::core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = 0, .owner = 0, .next = nullptr};
    if (fields) {
        fields->read("processMode", options.processMode);
        fields->read("unscaled", options.unscaled);
        options.count = readCount(*fields);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    auto function = std::make_shared<lua::Owners::Function>(L, 2, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto run = [function, main] {
        if (function->push(main)) {
            lua::Runtime::protectedCall(main, 0, 0);
        }
    };
    // clang-format on

    haylen::core::Connection connection = startService(L, owner, options, seconds, repeating, std::move(run));
    lua::Userdata::emplace<Timer>(L, Timer{.connection = std::move(connection)});
    lua::Owners::hold(L, owner);
    return 1;
}

// The timers of a scheduler of a simulation follow no mode of an owner, since the steps of the simulation run them.
int TimerBinding::startScheduled(lua_State* L, bool repeating) {
    haylen::core::TimerScheduler& timers = lua::Userdata::check<haylen::core::TimerScheduler>(L, 1);
    const auto seconds = lua::Stack::read<double>(L, 2);
    luaL_checktype(L, 3, LUA_TFUNCTION);
    const std::optional<lua::Options> fields = findOptions(L, 4, repeating);
    haylen::core::TimerScheduler::Options options;
    if (fields) {
        fields->read("processMode", options.processMode);
        fields->read("unscaled", options.unscaled);
        fields->read("count", options.count);
    }

    int owner = lua::Owners::pushOwner(L, fields);
    if (owner == 0) {
        lua_pushvalue(L, 1);
        owner = lua_gettop(L);
    } else if (options.processMode == haylen::core::ProcessMode::Inherit) {
        options.parentMode = lua::core::ScriptedScene::followOwnerMode(L, owner);
    }

    options.owner = lua::Owners::getLifetime(L, owner);
    auto function = std::make_shared<lua::Owners::Function>(L, 3, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto callback = [function, main] {
        if (function->push(main)) {
            lua::Runtime::protectedCall(main, 0, 0);
        }
    };
    // clang-format on

    haylen::core::Connection connection = repeating ? timers.every(seconds, std::move(callback), std::move(options)) : timers.after(seconds, std::move(callback), std::move(options));
    lua::Owners::add(L, owner, connection);
    lua::Userdata::emplace<Timer>(L, Timer{.connection = std::move(connection)});
    lua::Owners::hold(L, owner);
    return 1;
}

// The callback keeps the link of the timer alive until the service releases it, so the handle reads the timer while it lives and the end of the owner cancels it through the service.
haylen::core::Connection TimerBinding::startService(lua_State* L, int owner, haylen::timers::TimersClient::Options options, double seconds, bool repeating, std::function<void()> run) {
    const haylen::timers::TimersClient timers = getClient(L);
    auto timer = std::make_shared<ServiceTimer>(timers);
    options.parent = lua::core::ScriptedProcessModeSource::lend(L, owner, options.processMode);
    // clang-format off
    const HaylenCallback fired = haylen::core::ContractCallback::make<haylen::timers::TimersClient::Fired>([timer, run = std::move(run)](const haylen::timers::TimersClient::Fired&) {
        run();
    });
    // clang-format on

    timer->attach(repeating ? timers.every(seconds, fired, options) : timers.after(seconds, fired, options));
    haylen::core::Connection connection(timer);
    lua::Owners::add(L, owner, connection);

    return connection;
}

// Waits with `timer.waitAsync(seconds, {owner, processMode, unscaled, cancel})` on the clock of the timers, so the wait stops with the pause and follows the time scale, and returns a promise that resolves with `true` once the time passed. An owner or a cancellation that ends first stops the timer and rejects the promise with the code `cancelled`.
int TimerBinding::waitAsync(lua_State* L) {
    lua_settop(L, 2);
    const auto seconds = lua::Stack::read<double>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kWaitFields, kCancelFields});
    haylen::timers::TimersClient::Options options{.processMode = haylen::core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = 0, .owner = 0, .next = nullptr};
    if (fields) {
        fields->read("processMode", options.processMode);
        fields->read("unscaled", options.unscaled);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    // clang-format off
    auto settle = [promise] {
        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    };
    // clang-format on

    auto connection = std::make_shared<haylen::core::Connection>(startService(L, owner, options, seconds, false, std::move(settle)));
    promise.tie(L, 2, "timer.waitAsync", [connection] { connection->disconnect(); });
    promise.push(L);
    return 1;
}

haylen::timers::TimersClient TimerBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::timers::TimersClient>();
}

int TimerBinding::after(lua_State* L) {
    return start(L, false);
}

int TimerBinding::every(lua_State* L) {
    return start(L, true);
}

// Makes the scheduler of a simulation with `timer.newScheduler()`, whose timers run only when `scheduler:advance(seconds)` counts a step.
int TimerBinding::newScheduler(lua_State* L) {
    lua::Userdata::emplace<haylen::core::TimerScheduler>(L);
    return 1;
}

int TimerBinding::schedulerAfter(lua_State* L) {
    return startScheduled(L, false);
}

int TimerBinding::schedulerEvery(lua_State* L) {
    return startScheduled(L, true);
}

int TimerBinding::advance(lua_State* L) {
    lua::Userdata::check<haylen::core::TimerScheduler>(L, 1).advance(lua::Stack::read<double>(L, 2));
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

// A timer that ended has nothing left to cancel, pause or resume.
void TimerBinding::ServiceTimer::disconnect() {
    if (timers.isActive(handle)) {
        timers.cancel(handle);
    }
}

bool TimerBinding::ServiceTimer::isConnected() const noexcept {
    return timers.isActive(handle);
}

void TimerBinding::ServiceTimer::setBlocked(bool value) {
    if (!timers.isActive(handle)) {
        return;
    }

    if (value) {
        timers.pause(handle);
    } else {
        timers.resume(handle);
    }
}

bool TimerBinding::ServiceTimer::isBlocked() const noexcept {
    return timers.isPaused(handle);
}

int TimerBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"after", &lua::Binding::native<&after>},
        {"every", &lua::Binding::native<&every>},
        {"waitAsync", &lua::Binding::native<&waitAsync>},
        {"newScheduler", &lua::Binding::native<&newScheduler>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void TimerBinding::install(lua_State* L) {
    lua::ClassBuilder<Timer>(L).function("cancel", &lua::Binding::native<&cancel>).property("paused", &lua::Binding::native<&isPaused>, &lua::Binding::native<&setPaused>).property("active", &lua::Binding::native<&isActive>).install();
    lua::ClassBuilder<haylen::core::TimerScheduler>(L).function("after", &lua::Binding::native<&schedulerAfter>).function("every", &lua::Binding::native<&schedulerEvery>).function("advance", &lua::Binding::native<&advance>).property("size", &lua::Binding::native<&getSize>).install();
    lua::SnapshotSubjects::add<haylen::core::TimerScheduler>(L);
    lua::Binding::preload(L, "haylen.timer", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
