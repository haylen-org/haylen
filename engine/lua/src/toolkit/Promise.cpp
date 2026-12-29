#include "haylen/lua/Promise.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Table.hpp"
#include "varn/async/Promise.h"

namespace haylen::lua {

Promise::Promise(haylen::core::Engine& engine) : promise(std::make_shared<varn::async::Promise>(engine.getService<lua::ScriptPlugin>().getRuntime())), call(std::make_shared<Cancellation::Call>()) {}

void Promise::checkOptions(lua_State* L, int index, Table::FieldNames own) {
    if (lua_isnoneornil(L, index)) {
        return;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    Table::checkFields(L, index, {kTieOptions, own});
    Cancellation::check(L, index);
}

bool Promise::isPromise(lua_State* L, int index) {
    return luaL_testudata(L, index, kVarnType) != nullptr;
}

void Promise::push(lua_State* L) const {
    varn::async::Promise::push(L, promise);
}

// The link holds the pieces of the promise and not the promise, which holds the link. The promise rejects before the work stops, so a stop that fails, such as the unload of a scene, never leaves it waiting, and whoever awaits it goes on only in a later turn of the event loop.
void Promise::tie(lua_State* L, int options, std::string_view function, std::function<void()> stop) const {
    haylen::core::Failure cancelled{.code = "cancelled", .message = std::format("The call \"{}\" was cancelled.", function)};
    // clang-format off
    call->setGiveUp([target = promise, cancelled = std::move(cancelled), stop = std::move(stop)] {
        rejectDescribed(target, cancelled, true);
        if (stop) {
            stop();
        }
    });
    // clang-format on
    Cancellation::tie(L, options, call);
}

bool Promise::begin(lua_State* L, int options, std::string_view function) const {
    tie(L, options, function);
    return !isSettled();
}

bool Promise::claim() const noexcept {
    return call->finish();
}

// A value Lua cannot hold would fail while the awaiting coroutines resume and leave them waiting forever, so it rejects the promise instead.
void Promise::resolve(haylen::core::Json value) const {
    try {
        JsonConverter::validate(value);
    } catch (const std::invalid_argument& error) {
        reject(error.what());
        return;
    }

    if (!claim()) {
        return;
    }

    promise->resolveCustom([value = std::move(value)](lua_State* L) { JsonConverter::push(L, value); });
}

void Promise::resolveWith(std::function<void(lua_State* L)> pushValue) const {
    if (!claim()) {
        return;
    }

    promise->resolveCustom(std::move(pushValue));
}

void Promise::settle(haylen::core::Result<void> result) const {
    if (result.isOk()) {
        resolve(true);
    } else {
        reject(std::move(result).getFailure());
    }
}

void Promise::reject(std::string message) const {
    reject(haylen::core::Failure{.message = std::move(message)});
}

void Promise::rejectHandled(std::string message) const {
    rejectHandled(haylen::core::Failure{.message = std::move(message)});
}

void Promise::reject(haylen::core::Failure failure) const {
    const bool handled = failure.code == haylen::core::Failure::kCancelled;
    rejectOnce(std::move(failure), handled);
}

void Promise::rejectHandled(haylen::core::Failure failure) const {
    rejectOnce(std::move(failure), true);
}

// Data that Lua cannot hold would fail while the awaiting coroutines resume and leave them waiting forever, so the failure goes without it and says so.
void Promise::rejectOnce(haylen::core::Failure failure, bool handled) const {
    try {
        JsonConverter::validate(failure.data);
    } catch (const std::invalid_argument& error) {
        failure.message.append(" ").append(error.what());
        failure.data = nullptr;
    }

    if (claim()) {
        rejectDescribed(promise, std::move(failure), handled);
    }
}

// Native code may fail from any thread, so the table of the failure is made on the frame thread for each coroutine that awaits the promise.
void Promise::rejectDescribed(const std::shared_ptr<varn::async::Promise>& target, haylen::core::Failure failure, bool handled) {
    std::string message = failure.message;
    const auto described = std::make_shared<const haylen::core::Failure>(std::move(failure));
    target->rejectCustom(std::move(message), [described](lua_State* L) { pushFailure(L, *described); }, handled);
}

void Promise::pushFailure(lua_State* L, const haylen::core::Failure& failure) {
    CodedError::push(L, failure.code, failure.message, failure.data);
}

void Promise::rejectFailure(lua_State* L) const {
    if (!claim()) {
        lua_pop(L, 1);
        return;
    }

    promise->rejectFailure(L, "The promise failed.");
}

void Promise::rejectHandledFailure(lua_State* L) const {
    if (!claim()) {
        lua_pop(L, 1);
        return;
    }

    promise->rejectFailure(L, "The promise failed.", true);
}

bool Promise::isSettled() const {
    return promise->state() != varn::async::Promise::State::Pending;
}

} // namespace haylen::lua
