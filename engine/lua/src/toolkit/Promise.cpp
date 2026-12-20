#include "haylen/lua/Promise.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "varn/async/Promise.h"
#include "varn/runtime/Runtime.h"

namespace haylen::lua {

Promise::Promise(haylen::core::Engine& engine) : runtime(&engine.getService<lua::ScriptPlugin>().getRuntime()), promise(std::make_shared<varn::async::Promise>(*runtime)) {}

bool Promise::isPromise(lua_State* L, int index) {
    return luaL_testudata(L, index, kVarnType) != nullptr;
}

void Promise::push(lua_State* L) const {
    varn::async::Promise::push(L, promise);
}

// A value Lua cannot hold would fail while the awaiting coroutines resume and leave them waiting forever, so it rejects the promise instead.
void Promise::resolve(haylen::core::Json value) const {
    try {
        JsonConverter::validate(value);
    } catch (const std::invalid_argument& error) {
        reject(error.what());
        return;
    }

    promise->resolveCustom([value = std::move(value)](lua_State* L) { JsonConverter::push(L, value); });
}

void Promise::resolveWith(std::function<void(lua_State* L)> pushValue) const {
    promise->resolveCustom(std::move(pushValue));
}

void Promise::reject(std::string message) const {
    promise->reject(std::move(message));
}

void Promise::rejectHandled(std::string message) const {
    promise->rejectReported(std::move(message));
}

void Promise::reject(Failure failure) const {
    rejectDescribed(std::move(failure), false);
}

void Promise::rejectHandled(Failure failure) const {
    rejectDescribed(std::move(failure), true);
}

// Native code may fail from any thread, so the table of the failure is made on the loop of the frame thread, and only while the loop still drives the Lua state.
void Promise::rejectDescribed(Failure failure, bool handled) const {
    JsonConverter::validate(failure.data);

    varn::runtime::Runtime* owner = runtime;
    // clang-format off
    runtime->scheduler().mainLoop().post([owner, target = promise, described = std::move(failure), handled] {
        if (owner->stopped()) {
            return;
        }

        lua_State* L = owner->luaState();
        pushFailure(L, described);
        target->rejectFailure(L, described.message.c_str(), handled);
    });
    // clang-format on
}

void Promise::pushFailure(lua_State* L, const Failure& failure) {
    lua_createtable(L, 0, 3);
    lua_pushlstring(L, failure.message.data(), failure.message.size());
    lua_setfield(L, -2, "message");
    lua_pushlstring(L, failure.code.data(), failure.code.size());
    lua_setfield(L, -2, "code");

    if (!failure.data.is_null()) {
        JsonConverter::push(L, failure.data);
        lua_setfield(L, -2, "data");
    }
}

void Promise::rejectFailure(lua_State* L) const {
    promise->rejectFailure(L, "The promise failed.");
}

void Promise::rejectHandledFailure(lua_State* L) const {
    promise->rejectFailure(L, "The promise failed.", true);
}

bool Promise::isSettled() const {
    return promise->state() != varn::async::Promise::State::Pending;
}

} // namespace haylen::lua
