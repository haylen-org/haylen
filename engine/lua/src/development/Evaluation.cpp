#include "development/Evaluation.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Binding.hpp"

namespace haylen::lua::development {

Evaluation::Running Evaluation::running;

// The coroutine of the evaluation stands on the stack of `L` until its results moved over, and an evaluation that fails or yields is closed, since nothing resumes it.
Evaluation::Result Evaluation::run(lua_State* L, int environment, std::string_view source, std::chrono::milliseconds limit) {
    const int environmentIndex = lua_absindex(L, environment);
    lua_State* thread = lua_newthread(L);
    const int threadIndex = lua_gettop(L);

    const std::string expression = "return " + std::string(source);
    if (luaL_loadbufferx(thread, expression.data(), expression.size(), "=(evaluation)", "t") != LUA_OK) {
        lua_pop(thread, 1);

        if (luaL_loadbufferx(thread, source.data(), source.size(), "=(evaluation)", "t") != LUA_OK) {
            Result failed{.error = describeError(thread, -1)};
            lua_settop(L, threadIndex - 1);
            return failed;
        }
    }

    lua_pushvalue(L, environmentIndex);
    lua_xmove(L, thread, 1);
    static_cast<void>(lua_setupvalue(thread, -2, 1));

    const Running outer = running;
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + limit;
    std::chrono::milliseconds allowed = limit;
    if (outer.active && outer.deadline < deadline) {
        deadline = outer.deadline;
        allowed = outer.allowed;
    }

    running = {.active = true, .deadline = deadline, .allowed = allowed, .appHook = lua_gethook(L), .appMask = lua_gethookmask(L), .appCount = lua_gethookcount(L)};
    lua_sethook(thread, &onCount, LUA_MASKCOUNT, kCheckInstructions);
    int results = 0;
    const int status = lua_resume(thread, L, 0, &results);

    // The variables that an evaluation left open close within its time bound too.
    std::string error;
    if (status != LUA_OK) {
        error = status == LUA_YIELD ? "The evaluation tried to wait, which an evaluation cannot do." : describeError(thread, -1);
        static_cast<void>(lua_closethread(thread, L));
    }

    // The hook of the app stays for the coroutines that the evaluation created.
    if (outer.active) {
        running = outer;
    } else {
        running.active = false;
    }

    if (status != LUA_OK) {
        lua_settop(L, threadIndex - 1);
        return {.error = std::move(error)};
    }

    if (lua_checkstack(L, results) == 0) {
        lua_settop(L, threadIndex - 1);
        return {.error = "The evaluation returned more values than the stack holds."};
    }

    lua_xmove(thread, L, results);
    lua_remove(L, threadIndex);
    return {.ok = true, .count = results};
}

std::string Evaluation::describeError(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TSTRING || lua_type(L, index) == LUA_TNUMBER) {
        lua_pushvalue(L, index);
        std::string text = lua_tostring(L, -1);
        lua_pop(L, 1);
        return text;
    }

    return std::string("(error object is a ") + luaL_typename(L, index) + " value)";
}

// A coroutine that the evaluation created, such as a task that it spawned, inherited its hook and runs on after it as code of the app, so it takes the hook that the app had instead of the time bound of the evaluation.
void Evaluation::onCount(lua_State* L, lua_Debug*) {
    if (!running.active) {
        lua_sethook(L, running.appHook, running.appMask, running.appCount);
        return;
    }

    if (std::chrono::steady_clock::now() > running.deadline) {
        Binding::guarded(L, []() -> int { throw std::runtime_error(std::format("The evaluation ran longer than {} ms, so it stopped.", running.allowed.count())); });
    }
}

} // namespace haylen::lua::development
