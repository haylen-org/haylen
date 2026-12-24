#include "haylen/lua/ScriptedProvider.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/Promise.hpp"
#include "runtime/Task.hpp"

namespace haylen::lua {

ScriptedProvider::~ScriptedProvider() {
    releaseTable();
}

void ScriptedProvider::bindTable(Reference value) noexcept {
    mainState = Runtime::getMainThread(value.getState());
    table = std::move(value);
}

void ScriptedProvider::unbindTable() noexcept {
    keepForRunningCalls();
    releaseTable();
    unbindObjects();
}

void ScriptedProvider::releaseTable() noexcept {
    for (const std::weak_ptr<Task>& answer : std::exchange(answers, {})) {
        if (const std::shared_ptr<Task> task = answer.lock()) {
            task->cancel();
        }
    }

    table.reset();
    if (runningCalls == 0) {
        mainState = nullptr;
    }
}

// The state stays for the failure of a method that ended its own provider, which reaches the app like any other. The providers of the services of a plugin have one owner, the plugin, which no method ends.
void ScriptedProvider::keepForRunningCalls() noexcept {
    std::shared_ptr<ScriptedProvider> kept = weak_from_this().lock();
    if (runningCalls == 0 || mainState == nullptr || kept == nullptr) {
        return;
    }

    Runtime::getEngine(mainState).getFrameQueue().post([kept = std::move(kept)] { kept->mainState = nullptr; });
}

void ScriptedProvider::holdUntilRelease(const std::shared_ptr<ScriptedProvider>& provider) noexcept {
    provider->held = provider;
}

bool ScriptedProvider::gives(std::string_view service, const void* value) const noexcept {
    if (service != serviceName || !table.isValid()) {
        return false;
    }

    lua_State* L = table.getState();
    table.push(L);
    const bool same = lua_topointer(L, -1) == value;
    lua_pop(L, 1);
    return same;
}

bool ScriptedProvider::isFinished() const noexcept {
    return ended && runningCalls == 0 && std::ranges::all_of(answers, [](const std::weak_ptr<Task>& answer) { return answer.expired(); });
}

void ScriptedProvider::finish() noexcept {
    keepForRunningCalls();
    const std::shared_ptr<ScriptedProvider> last = std::move(held);
    table.reset();
    ended = true;
}

lua_State* ScriptedProvider::requireState(const char* function) const {
    if (!table.isValid()) {
        throw std::runtime_error(std::format("The function \"{}\" of the service \"{}\" was called while the Lua part of the plugin that provides it is not running.", function, serviceName));
    }

    return Runtime::getMainThread(table.getState());
}

bool ScriptedProvider::pushMethod(lua_State* L, const char* function) const {
    table.push(L);
    lua_getfield(L, -1, function);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 2);
        return false;
    }

    lua_insert(L, -2);
    return true;
}

std::string ScriptedProvider::findMissing(lua_State*, int) const {
    return {};
}

std::string ScriptedProvider::nameMissing(lua_State* L, int index, std::initializer_list<const char*> functions) {
    const auto missing = std::ranges::find_if(functions, [L, index](const char* function) { return !hasMethod(L, index, function); });
    return missing == functions.end() ? std::string() : std::format("the function \"{}\"", *missing);
}

bool ScriptedProvider::hasMethod(lua_State* L, int index, const char* function) {
    const bool given = lua_getfield(L, index, function) == LUA_TFUNCTION;
    lua_pop(L, 1);
    return given;
}

void ScriptedProvider::failMissing(const char* function) const {
    throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The table that gives \"{}\" lost its function \"{}\" since it was handed over. Keep every function in the table while the plugin runs.", serviceName, function));
}

void ScriptedProvider::callMethod(lua_State* L, int arguments, int results) {
    lua_call(L, arguments + 1, results);
}

// A copy of the completion, the last argument, waits below the method, so what the method returns completes it once the call returned.
void ScriptedProvider::callCompleting(lua_State* L, const char* function, int arguments, const FailedAnswer& failure) {
    lua_pushvalue(L, -1);
    lua_insert(L, -(arguments + 3));
    lua_call(L, arguments + 1, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 2);
        return;
    }

    if (!Promise::isPromise(L, -1)) {
        if (!lua_istable(L, -1)) {
            failAnswer(L, -1);
        }

        lua_call(L, 1, 0);
        return;
    }

    const int promise = lua_gettop(L);
    lua_pushcfunction(L, &awaitAnswer);
    lua_pushvalue(L, promise);
    lua_pushvalue(L, promise - 1);
    new (lua_newuserdatauv(L, sizeof(PendingAnswer), 0)) PendingAnswer{.failure = failure, .function = function, .service = serviceName};

    // clang-format off
    const std::shared_ptr<Task> task = Task::start(L, promise + 1, 3, 0, [main = Runtime::getMainThread(L)](const std::optional<haylen::core::AppError>& error) {
        if (error) {
            Runtime::reportError(main, *error);
        }
    });
    // clang-format on
    lua_settop(L, promise - 2);

    if (task->isActive()) {
        std::erase_if(answers, [](const std::weak_ptr<Task>& answer) { return answer.expired(); });
        answers.push_back(task);
    }
}

int ScriptedProvider::awaitAnswer(lua_State* L) {
    lua_getfield(L, 1, "await");
    lua_pushvalue(L, 1);
    lua_callk(L, 1, 3, 0, &finishAnswer);
    return finishAnswer(L, LUA_OK, 0);
}

// The promise answers its value, or nothing with the message and the failure. A promise that resolves with nothing leaves the completion to the method, as a method that returns nothing does.
int ScriptedProvider::finishAnswer(lua_State* L, int, lua_KContext) {
    // clang-format off
    return Binding::guarded(L, [L] {
        const int reason = lua_gettop(L);
        const int message = reason - 1;
        const int value = reason - 2;
        const PendingAnswer pending = *static_cast<const PendingAnswer*>(lua_touserdata(L, 3));
        if (lua_isnil(L, message)) {
            if (lua_isnil(L, value)) {
                return 0;
            }

            if (!lua_istable(L, value)) {
                failAnswer(L, value);
            }

            lua_pushvalue(L, 2);
            lua_pushvalue(L, value);
            lua_call(L, 1, 0);
            return 0;
        }

        const std::string sentence = luaL_tolstring(L, message, nullptr);
        lua_pushvalue(L, 2);
        pushFailedAnswer(L, pending.failure, sentence, reason);
        lua_call(L, 1, 0);

        if (pending.failure.message == nullptr && !Cancellation::isFailure(L, reason)) {
            throw std::runtime_error(std::format("The function \"{}\" of the service \"{}\" gave no answer. {}", pending.function, pending.service, sentence));
        }

        return 0;
    });
    // clang-format on
}

void ScriptedProvider::pushFailedAnswer(lua_State* L, const FailedAnswer& failure, std::string_view sentence, int reason) {
    lua_newtable(L);
    if (failure.message == nullptr) {
        return;
    }

    const int answer = lua_gettop(L);
    if (failure.holder != nullptr) {
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, answer, failure.holder);
    }

    const int fields = lua_gettop(L);
    lua_pushlstring(L, sentence.data(), sentence.size());
    lua_setfield(L, fields, failure.message);

    const bool described = lua_istable(L, reason);
    if (failure.code != nullptr) {
        const bool coded = described && lua_getfield(L, reason, "code") == LUA_TSTRING;
        const std::string_view code = coded ? std::string_view(lua_tostring(L, -1)) : haylen::core::Failure::kFailed;
        lua_pushlstring(L, code.data(), code.size());
        lua_setfield(L, fields, failure.code);
    }

    if (failure.state != nullptr) {
        std::string_view state = failure.states.front();
        if (described && lua_getfield(L, reason, "code") == LUA_TSTRING) {
            const std::string_view code = lua_tostring(L, -1);
            state = std::ranges::find(failure.states, code) != failure.states.end() ? code : state;
        }

        lua_pushlstring(L, state.data(), state.size());
        lua_setfield(L, fields, failure.state);
    }

    if (failure.data != nullptr && described && lua_getfield(L, reason, "data") == LUA_TTABLE) {
        lua_getfield(L, -1, failure.data);
        lua_setfield(L, fields, failure.data);
    }

    lua_settop(L, answer);
}

void ScriptedProvider::failAnswer(lua_State* L, int index) {
    throw std::runtime_error(std::format("A function that answers through its last argument returned a {}. Return the table of the answer, a promise of it, or nothing once it calls the last argument itself.", luaL_typename(L, index)));
}

// A call that comes while the plugin does not run, before it started or after it stopped, is a mistake of a caller that does not require the service, which the log reports as the development checks of the contract report theirs, since the Lua state that would show it may be gone.
void ScriptedProvider::reportFailure(const std::exception& failure) const noexcept {
    if (mainState == nullptr) {
        haylen::core::Log::error("{}", failure.what());
        return;
    }

    Runtime::reportError(mainState, failure);
}

} // namespace haylen::lua
